#include <cmath>
#include <utility>

#include "Unison.h"

Unison::Unison(SingletonRepo* repo) :
        Effect              (repo, "Unison")
    ,   updateAllAction     (UpdateAll)
    ,   changeOrderAction   (ChangeOrder)
    ,   removeVoiceAction   (RemoveVoice)
    ,   addVoiceAction      (AddVoice)
    ,   setVoicesAction     (SetVoices) {
    actions.add(&removeVoiceAction);
    actions.add(&addVoiceAction);
    actions.add(&changeOrderAction);
    actions.add(&updateAllAction);
    actions.add(&setVoicesAction);

    ParamGroup* groups[] = { &audioParams, &graphicParams };

    for (auto* group : groups) {
        group->voices.emplace_back();
    }

    prepareSnapshotStorage();
    for (int i = 0; i < 2; ++i) {
        bool isAudioThread = i == 0;

        updatePanning(isAudioThread);
        updatePhases(isAudioThread);
        updateTunings(isAudioThread);
    }
}

Unison::CommandLock::CommandLock(const Unison& unison) :
        audioLock (unison.sourceLock != nullptr ? *unison.sourceLock : unison.standaloneLock)
    ,   stateLock (unison.stateMutex) {
}

void Unison::bindOrderChanged(std::function<void()> callback, juce::CriticalSection& audioLock) {
    sourceLock = &audioLock;
    orderChanged = std::move(callback);
}

void Unison::notifyOrderChanged() {
    if (orderChanged) {
        orderChanged();
    }
}

// Unison is consumed by oscillator voices, not as a post-processing buffer effect.
void Unison::processBuffer(AudioSampleBuffer& buffer) {
}

int Unison::getOrder(bool isAudio) {
    if (!isEnabled()) {
        return 1;
    }

    ParamGroup& group = isAudio ? audioParams : graphicParams;
    return isGroupMode() ? group.groupModeOrder : group.voices.size();
}

void Unison::updateTunings(bool isAudio, bool force) {
    ParamGroup& group = isAudio ? audioParams : graphicParams;
    int order = getOrder(isAudio);

    jassert(group.voices.size() >= order);

    if (isGroupMode() || force) {
        CycleDsp::UnisonGroupConfiguration configuration;
        configuration.order = order;
        configuration.detuneWidthCents = group.width;
        configuration.jitter = group.jitterScale;
        const auto layout = CycleDsp::UnisonCore::makeGroupLayout(configuration);
        for (int i = 0; i < layout.order; ++i) {
            if (!isAudio) {
                preserveSnapshotVoice((size_t) i);
            }
            ++work.layoutVoiceVisits;
            group.voices[i].finePct = layout[i].detunePosition;
            group.voices[i].fine = layout[i].detuneCents;
        }
    } else {
        for (int i = 0; i < order; ++i) {
            if (!isAudio) {
                preserveSnapshotVoice((size_t) i);
            }
            ++work.layoutVoiceVisits;
            group.voices[i].fine = CycleDsp::UnisonCore::detuneCentsFromPosition(
                    group.voices[i].finePct,
                    group.width);
        }
    }
}

void Unison::updatePanning(bool isAudio, bool force) {
    ParamGroup& group = isAudio ? audioParams : graphicParams;
    int order = getOrder(isAudio);

    jassert(group.voices.size() >= order);

    if (isGroupMode() || force) {
        CycleDsp::UnisonGroupConfiguration configuration;
        configuration.order = order;
        configuration.panSpread = group.panScale;
        const auto layout = CycleDsp::UnisonCore::makeGroupLayout(configuration);
        for (int i = 0; i < layout.order; ++i) {
            if (!isAudio) {
                preserveSnapshotVoice((size_t) i);
            }
            ++work.layoutVoiceVisits;
            group.voices[i].pan = layout[i].pan;
        }
    }
}

void Unison::updatePhases(bool isAudio, bool force) {
    ParamGroup& group = isAudio ? audioParams : graphicParams;
    int order = getOrder(isAudio);

    jassert(group.voices.size() >= order);

    if (isGroupMode() || force) {
        CycleDsp::UnisonGroupConfiguration configuration;
        configuration.order = order;
        configuration.phaseSpread = group.phaseScale;
        configuration.jitter = group.jitterScale;
        const auto layout = CycleDsp::UnisonCore::makeGroupLayout(configuration);
        for (int i = 0; i < layout.order; ++i) {
            if (!isAudio) {
                preserveSnapshotVoice((size_t) i);
            }
            ++work.layoutVoiceVisits;
            group.voices[i].phase = layout[i].phaseCycles;
        }
    }
}

int Unison::calcOrder(double value) {
    return CycleDsp::UnisonCore::orderFromUnitValue(value);
}

bool Unison::isEnabled() const {
    return enabled.load(std::memory_order_relaxed);
}

bool Unison::setEnabled(bool value, bool updateOrders) {
    const CommandLock lock(*this);
    if (enabled.exchange(value, std::memory_order_relaxed) == value) {
        return false;
    }
    ++stateRevision;
    if (updateOrders) {
        changeAllOrdersImplicit();
    }
    return true;
}

bool Unison::isGroupMode() const {
    return groupMode;
}

double Unison::getDetune(int unisonIndex, bool isAudio) {
    ParamGroup& group = isAudio ? audioParams : graphicParams;

    float& fine = group.voices[unisonIndex].fine;

    return isEnabled() ? fine : 0.f;
}

double Unison::getPhase(int unisonIndex, bool isAudio) {
    ParamGroup& group = isAudio ? audioParams : graphicParams;

    return isEnabled() ? group.voices[unisonIndex].phase : 0.f;
}

double Unison::getPan(int unisonIndex, bool isAudio) {
    ParamGroup& group = isAudio ? audioParams : graphicParams;

    return isEnabled() ? group.voices[unisonIndex].pan : 0.5f;
}

bool Unison::isStereo() {
    if (!isGroupMode()) {
        if (audioParams.voices.size() == 1) {
            return false;
        }

        for (auto& voice: audioParams.voices) {
            if (voice.pan != 0.5f) {
                return true;
            }
        }

        return false;
    }

    return audioParams.groupModeOrder > 1 &&
           audioParams.panScale != 0.;
}

bool Unison::isPhased() {
    if (!isGroupMode()) {
        if (audioParams.voices.size() == 1) {
            return false;
        }

        for (auto& voice: audioParams.voices) {
            if (voice.phase != 0.f) {
                return true;
            }
        }

        return false;
    }

    return audioParams.phaseScale != 0;
}

void Unison::audioThreadUpdate() {
    const CommandLock lock(*this);
    for (auto action: actions) {
        if (!action->isPending()) {
            continue;
        }

        switch (action->getId()) {
            case RemoveVoice: {
                int idx = removeVoiceAction.getValue();

                if (idx < audioParams.voices.size()) {
                    audioParams.voices.erase(audioParams.voices.begin() + idx);
                }
                break;
            }

            case AddVoice:
                audioParams.voices.push_back(addVoiceAction.getValue());
                break;

            case ChangeOrder: {
                int order = changeOrderAction.getValue();

                audioParams.groupModeOrder = order;

                increaseVoicesToGroupOrder(true);

                if (isGroupMode()) {
                    updateAll(true);
                }

                break;
            }

            case UpdateAll: {
                bool force = updateAllAction.getValue();

                updateAll(true, force);
                break;
            }

            case SetVoices:
                audioParams.voices = setVoicesAction.getValue();
                updateTunings(true);
                break;

            default:
                throw std::runtime_error("Unison::audioThreadUpdate: Invalid action id");
        }

        action->dismiss();
    }
}

bool Unison::doParamChange(int index, double value, bool doFurtherUpdate) {
    // Individual voice commands must identify their voice explicitly.
    return setParameter(index, value, -1, doFurtherUpdate);
}

bool Unison::setParameter(int index, double value, int voiceIndex, bool doFurtherUpdate) {
    if (!isPositiveAndBelow(index, numParams) || !std::isfinite(value)) {
        return false;
    }
    const CommandLock lock(*this);
    if (!isGroupMode() && (!isPositiveAndBelow(voiceIndex, voiceCount()) ||
                          !isPositiveAndBelow(voiceIndex, (int) audioParams.voices.size()))) {
        return false;
    }
    parameterValues[(size_t) index] = jlimit(0.0, 1.0, value);
    if (index == Order) {
        orderCommand = value;
    }
    ++stateRevision;
    return applyParameter(index, value, voiceIndex, doFurtherUpdate);
}

bool Unison::applyParameter(int index, double value, int voiceIndex, bool doFurtherUpdate) {
    if (isGroupMode()) {
        if (index == Order) {
            changeOrderFromValue(false, value);

            return changeOrderFromValue(true, value);
        }

        ParamGroup* groups[] = { &audioParams, &graphicParams };
        for (int i = 0; i < 2; ++i) {
            ParamGroup& group = *groups[i];

            switch (index) {
                case Width: {
                    double detune = value * CycleDsp::maximumUnisonDetuneCents;

                    group.width = detune;
                    updateTunings(i == 0);
                    break;
                }

                case PanSpread:
                    group.panScale = value;
                    updatePanning(i == 0);
                    break;

                case Phase:
                    group.phaseScale = value;
                    updatePhases(i == 0);
                    break;

                case Jitter:
                    group.jitterScale = value;
                    updateTunings(i == 0);
                    updatePhases(i == 0);
                    break;

                default:
                    break;
            }
        }
    } else {
        const int uniIndex = voiceIndex;

        ParamGroup* groups[] = { &audioParams, &graphicParams };

        jassert(! addVoiceAction.isPending());
        jassert(! setVoicesAction.isPending());

        for (int i = 0; i < 2; ++i) {
            ParamGroup& group = *groups[i];
            UnivoiceData& data = group.voices[uniIndex];

            switch (index) {
                case Width: {
                    float detune = value * CycleDsp::maximumUnisonDetuneCents;

                    group.width = detune;
                    updateTunings(i == 0);
                    break;
                }

                case Fine: {
                    if (i == 1) {
                        preserveSnapshotVoice((size_t) uniIndex);
                    }
                    ++work.indexedVoiceUpdates;
                    data.finePct = value;
                    data.fine = CycleDsp::UnisonCore::detuneCentsFromPosition(
                            value,
                            group.width);
                    break;
                }

                case Phase: {
                    if (i == 1) {
                        preserveSnapshotVoice((size_t) uniIndex);
                    }
                    ++work.indexedVoiceUpdates;
                    data.phase = value;
                    break;
                }

                case Pan: {
                    if (i == 1) {
                        preserveSnapshotVoice((size_t) uniIndex);
                    }
                    ++work.indexedVoiceUpdates;
                    data.pan = value;
                    break;
                }

                default:
                    break;
            }
        }
    }

    return true;
}

void Unison::changeAllOrdersImplicit() {
    changeOrderTo(true, -1);
    changeOrderTo(false, -1);
}

void Unison::reconcileLoadedState() {
    const CommandLock lock(*this);
    ++stateRevision;
    if (isGroupMode()) {
        ParamGroup* groups[] = { &audioParams, &graphicParams };

        for (int i = 0; i < 2; ++i) {
            ParamGroup& group = *groups[i];
            group.width       = parameterValues[Width] * CycleDsp::maximumUnisonDetuneCents;
            group.panScale    = parameterValues[PanSpread];
            group.phaseScale  = parameterValues[Phase];
            group.jitterScale = parameterValues[Jitter];
        }

        int newOrder = isEnabled() ? calcOrder(parameterValues[Order]) : 1;
        changeOrderTo(true, newOrder);
        changeOrderTo(false, newOrder);
        updateAll(false, true);
        return;
    }

    // Legacy loads reconcile the first restored voice before the deferred list copy.
    // A presenter's current projection must never retarget that reconciliation.
    preserveSnapshotVoice(0);
    const auto restored = graphicParams.voices.front();
    ParamGroup* groups[] = { &audioParams, &graphicParams };
    for (auto* group : groups) {
        group->width = parameterValues[Width] * CycleDsp::maximumUnisonDetuneCents;
        auto& data = group->voices.front();
        data.finePct = jlimit(0.f, 1.f, restored.finePct);
        data.fine = CycleDsp::UnisonCore::detuneCentsFromPosition(data.finePct, group->width);
        data.pan = jlimit(0.f, 1.f, restored.pan);
        data.phase = jlimit(0.f, 1.f, restored.phase);
    }
}

bool Unison::changeOrderFromValue(bool isAudio, double orderValue) {
    if (orderValue < 0) {
        orderValue = parameterValues[Order];
    }

    int newOrder = isEnabled() ? calcOrder(orderValue) : 1;

    return changeOrderTo(isAudio, newOrder);
}

bool Unison::changeOrderTo(bool isAudio, int newOrder) {
    const CommandLock lock(*this);
    if (newOrder < 0) {
        double orderValue = parameterValues[Order];
        newOrder = isEnabled() ? calcOrder(orderValue) : 1;
    }
    ParamGroup& group = isAudio ? audioParams : graphicParams;
    int oldOrder = getOrder(isAudio); // group.groupModeOrder;

    if (isAudio) {
        changeOrderAction.setValueAndTrigger(newOrder);
    } else {
        group.groupModeOrder = newOrder;

        // audio voice values will be updated at note start
        updateAll(false);
        notifyOrderChanged();
    }

    return oldOrder != newOrder;
}

void Unison::setGroupMode(bool isGroupMode) {
    const CommandLock lock(*this);
    groupMode = isGroupMode;
    ++stateRevision;
}

void Unison::setMode(bool group, int projectedVoice) {
    const CommandLock lock(*this);
    setGroupMode(group);
    projectModePhase(projectedVoice);
    modeChanged(projectedVoice);
}

void Unison::updateAll(bool isAudio, bool force) {
    if (!isAudio) {
        ++stateRevision;
    }
    increaseVoicesToGroupOrder(isAudio);
    updateTunings(isAudio, force);
    updatePanning(isAudio, force);
    updatePhases(isAudio, force);
}

void Unison::increaseVoicesToGroupOrder(bool isAudio) {
    ParamGroup& group = isAudio ? audioParams : graphicParams;

    while ((int) group.voices.size() < group.groupModeOrder) {
        group.voices.emplace_back();
    }
    if (!isAudio) {
        prepareSnapshotStorage();
    }
}

void Unison::setVoiceData(int unisonIdx, float fine, float pan, float phase) {
    const CommandLock lock(*this);
    ++stateRevision;

    ParamGroup* groups[] = { &audioParams, &graphicParams };

    for (auto& i : groups) {
        ParamGroup& group = *i;

        while (group.voices.size() <= unisonIdx) {
            group.voices.emplace_back();
        }

        if (&group == &graphicParams) {
            prepareSnapshotStorage();
            preserveSnapshotVoice((size_t) unisonIdx);
        }
        UnivoiceData& data = group.voices[unisonIdx];
        data = UnivoiceData(pan, fine, phase);
        data.fine = CycleDsp::UnisonCore::detuneCentsFromPosition(
                data.finePct,
                group.width);

        if (!isGroupMode()) {
            group.groupModeOrder = group.voices.size();
        }
    }
}

bool Unison::removeVoice(int unisonIdx) {
    const CommandLock lock(*this);
    if (removeVoiceAction.isPending() || voiceCount() <= 1 ||
        !isPositiveAndBelow(unisonIdx, voiceCount())) {
        return false;
    }

    preserveSnapshotRange((size_t) unisonIdx, graphicParams.voices.size());
    graphicParams.voices.erase(graphicParams.voices.begin() + unisonIdx);
    ++stateRevision;
    removeVoiceAction.setValueAndTrigger(unisonIdx);
    notifyOrderChanged();

    return true;
}

bool Unison::addVoice(const UnivoiceData& data, bool async) {
    const CommandLock lock(*this);
    if (async) {
        if (addVoiceAction.isPending()) {
            return false;
        }

        graphicParams.voices.push_back(data);
        addVoiceAction.setValueAndTrigger(data);
    } else {
        graphicParams.voices.push_back(data);
        audioParams.voices.push_back(data);
    }
    prepareSnapshotStorage();

    ++stateRevision;
    notifyOrderChanged();

    return true;
}

void Unison::modeChanged(int projectedVoice) {
    int numVoices = 1;

    if (!isEnabled()) {
        return;
    }

    numVoices = isGroupMode()
                    ? jmin<int>(maxUnisonOrder, (int) graphicParams.voices.size())
                    : jmax<int>((int) graphicParams.voices.size(),
                                calcOrder(orderCommand));

    changeOrderTo(true, numVoices);
    changeOrderTo(false, numVoices);

    if (isGroupMode()) {
        parameterValues[Order] = numVoices / double(maxUnisonOrder + 0.5f);
    } else {
        updateAll(false, true);
        projectVoiceParameters(projectedVoice);
    }
    ++stateRevision;
}

void Unison::setVoices(const std::vector<UnivoiceData>& data) {
    const CommandLock lock(*this);
    jassert(!isGroupMode());
    if (data.empty()) {
        return;
    }

    preserveSnapshotRange(0, graphicParams.voices.size());
    graphicParams.voices = data;
    prepareSnapshotStorage();
    updateTunings(false);

    setVoicesAction.setValueAndTrigger(data);
    ++stateRevision;
    notifyOrderChanged();
}

void Unison::resetParameters() {
    const CommandLock lock(*this);
    preserveSnapshotRange(0, graphicParams.voices.size());
    ++stateRevision;
    ParamGroup* groups[] = { &audioParams, &graphicParams };

    for (auto& i : groups) {
        ParamGroup& group = *i;
        group.voices.clear();
        group.voices.emplace_back();

        group.groupModeOrder = 1;
        group.jitterScale = 0;
        group.panScale = 0;
        group.phaseScale = 0;
        group.width = CycleDsp::maximumUnisonDetuneCents * 0.5f;
    }
}

void Unison::trimVoicesToOrder() {
    const CommandLock lock(*this);
    ++stateRevision;
    ParamGroup* groups[] = { &audioParams, &graphicParams };

    for (auto& i : groups) {
        ParamGroup& group = *i;

        while ((int) group.voices.size() > group.groupModeOrder) {
            if (&group == &graphicParams) {
                preserveSnapshotVoice(group.voices.size() - 1);
            }
            group.voices.pop_back();
        }
    }
}
