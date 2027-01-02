#include "UI/Workspace.h"
#include "Hosting/VoiceTargets.h"
#include "UI/ConnectionPanel.h"
#include "UI/NoteReview.h"
#include "UserSettings.h"
#include "UI/SampleBrowser.h"
#include "Midi/PlaybackCursor.h"

namespace Daw {

using namespace juce;

Workspace::Workspace(Session& owner, File recentStore) :
        session(owner)
    ,   recentFile(recentStore == File() ? settingsDirectory().getChildFile("recent.txt") : recentStore) {
    style.setColour(ComboBox::outlineColourId, Colours::transparentBlack);
    setLookAndFeel(&style);
    tooltips.setOpaque(false);
    tooltips.setInterceptsMouseClicks(false, false);
    setWantsKeyboardFocus(true);
    for (auto* button : std::initializer_list<TextButton*> { &project, &variation, &undo, &redo, &editHistory, &home, &play, &stop, &loop, &agent, &render,
            &addPlugin, &addSteps, &stepMode, &routing, &samples, &xy, &expand, &velocity, &controllers, &focus, &zoomIn, &zoomOut, &rollIn, &rollOut, &clear, &snap, &simplify }) {
        addAndMakeVisible(button);
        button->setWantsKeyboardFocus(false);
        button->setMouseClickGrabsKeyboardFocus(false);
    }
    recorder.notice = [this](const String& text) { notice(text); };
    addChildComponent(audioEditor);
    audioEditor.notice = [this](const String& text) { notice(text); };
    addChildComponent(steps);
    steps.send = [this](var command) { send(command); };
    steps.chooseSample = [this](int row) { chooseKitSample(row); };
    addPlugin.setTooltip("Add plugin track\t" + KeyPress('T', ModifierKeys::commandModifier, 0).getTextDescriptionWithIcons());
    addPlugin.onClick = [this] {
        auto result = send(object({ { "type", "addTrack" }, { "name", "Track " + String(tracks.size() + 1) } }));
        if (result.isObject()) {
            currentTrack = result["id"].toString();
            revealLastTrack();
        }
    };
    addSteps.setTooltip("Add a drum track");
    addSteps.onClick = [this] { createStepsTrack(); };
    stepMode.onClick = [this] { toggleSteps(boundClip.getParent()); };
    addChildComponent(pad);
    pad.notice = recorder.notice;
    xy.setClickingTogglesState(true);
    xy.onClick = [this] {
        recorder.cancel();
        resized();
        if (isShowing()) {
            grabKeyboardFocus();
        }
    };
    addChildComponent(idleRoll);
    idleRoll.setInterceptsMouseClicks(false, false);
    idleRoll.setEnabled(false);
    idleRoll.setLaneVisibility(false, false);
    idleRoll.setAlpha(0.46f);
    snap.setToggleState(true, dontSendNotification);
    snap.setClickingTogglesState(true);
    snap.onClick = [this] {
        if (roll) {
            roll->setSnapEnabled(snap.getToggleState());
        }
    };
    simplify.onClick = [this] { simplifyAutomation(); };
    clear.onClick = [this] { confirmClear(); };
    recent.setMaxNumberOfItems(10);
    recent.restoreFromString(recentFile.loadFileAsString());
    session.fileChanged = [this](const File& file) { remember(file); };
    connections = std::make_unique<ConnectionPanel>(*this);
    addChildComponent(*connections);
    routing.onClick = [this] { connections->open(); };
    samples.setTooltip("Sample browser\tB");
    samples.onClick = [this] { toggleSamples(); };
    project.setTooltip("File menu and recent projects");
    zoomIn.onClick = [this] { zoomTimeline(2., 0.5); };
    zoomOut.onClick = [this] { zoomTimeline(0.5, 0.5); };
    rollIn.onClick = [this] {
        if (roll) {
            roll->zoom(2.);
        }
    };
    rollOut.onClick = [this] {
        if (roll) {
            roll->zoom(0.5);
        }
    };
    project.onClick = [this] {
        auto items = fileMenu();
        menu(items, project.getBounds().getBottomLeft());
    };
    variation.setName("Variations and versions");
    variation.setTooltip("Variations and versions");
    variation.onClick = [this] {
        auto items = versionMenu();
        menu(items, variation.getBounds().getBottomLeft());
    };
    undo.onClick = [this] { simple("undo"); };
    redo.onClick = [this] { simple("redo"); };
    editHistory.onClick = [this] { toggleEditHistory(); };
    home.onClick = [this] { seekTimeline(0.); };
    play.onClick = [this] { togglePlay(); };
    stop.onClick = [this] {
        simple("stop");
        auto root = session.project();
        send(object({ { "type", "seek" }, { "beat", (bool) root["loop"] ? (double) root["loopStart"] : 0. } }));
    };
    loop.onClick = [this] { toggleLoop(); };
    agent.onClick = [this] { showActivity(); };
    render.onClick = [this] { renderOptions(); };
    expand.onClick = [this] {
        mode = mode == Mode::Mixer ? Mode::Dock : Mode::Mixer;
        resized();
    };
    for (auto* toggle : { &velocity, &controllers }) {
        toggle->setToggleState(true, dontSendNotification);
        toggle->setClickingTogglesState(true);
        toggle->onClick = [this, toggle] {
            if (roll) {
                if (toggle == &controllers) {
                    if (automation.empty()) {
                        editEmptyModulation = controllers.getToggleState();
                    } else {
                        showAutomation = controllers.getToggleState();
                    }
                }
                roll->setLaneVisibility(velocity.getToggleState(), controllers.getToggleState());
                resized();
            }
        };
    }
    focus.onClick = [this] {
        mode = mode == Mode::Roll ? Mode::Dock : Mode::Roll;
        resized();
        if (mode == Mode::Roll && roll && roll->isShowing()) {
            roll->grabKeyboardFocus();
        }
    };
    configurePitch();
    addAndMakeVisible(tempo);
    tempo.setFont(FontOptions(15.f));
    tempo.setJustification(Justification::centredRight);
    tempo.setIndents(0, 0);
    tempo.setBorder(BorderSize<int>(0, 3, 0, 3));
    tempo.setInputRestrictions(0, "0123456789.");
    tempo.setSelectAllWhenFocused(true);
    tempo.onEscapeKey = [this] {
        tempo.setText(displayedTempo, false);
        grabKeyboardFocus();
    };
    tempo.onFocusLost = [this] {
        const auto text = tempo.getText();
        if (text == displayedTempo) {
            return;
        }
        if (text.isEmpty() || text.indexOfChar('.') != text.lastIndexOfChar('.')) {
            tempo.setText(displayedTempo, false);
            return;
        }
        send(object({ { "type", "setTempo" }, { "tempo", text.getDoubleValue() } }));
        displayedTempo = text;
        triggerAsyncUpdate();
    };
    tempo.onReturnKey = [this] { grabKeyboardFocus(); };
    session.parameterMenu = [this](Tree target) { return automationAtSelection(target); };
    session.changed = [this] { triggerAsyncUpdate(); };
    session.screenshot = [this](const File& path) { return snapshot(path); };
    setSize(1392, 872);
    applyTheme(recentFile.withFileExtension("theme").loadFileAsString().trim() == "Mesa");
    handleAsyncUpdate();
    startTimerHz(25);
}

Workspace::~Workspace() {
    review.reset();
    stopTimer();
    display = {};
    session.changed = {};
    session.parameterMenu = {};
    session.fileChanged = {};
    session.screenshot = {};
    roll.reset();
    setLookAndFeel(nullptr);
}

bool Workspace::snapshot(const File& path) {
    if (!path.hasFileExtension("png")) {
        return false;
    }
    updateTransport();
    auto image = createComponentSnapshot(getLocalBounds());
    TemporaryFile temp(path);
    {
        FileOutputStream out(temp.getFile());
        if (!out.openedOk() || !PNGImageFormat().writeImageToStream(image, out)) {
            return false;
        }
    }
    return temp.overwriteTargetFileWithTemporary();
}

void Workspace::handleAsyncUpdate() {
    for (auto* button : { &undo, &redo }) {
        const bool back = button == &undo;
        const auto description = session.nextEdit(back);
        const auto label = button->getName() + (description.isEmpty() ? String() : " " + description);
        const int shift = back ? 0 : ModifierKeys::shiftModifier;
        button->setTitle(label);
        button->setTooltip(label + "\t" + KeyPress('Z', ModifierKeys::commandModifier | shift, 0).getTextDescriptionWithIcons());
        button->setEnabled(description.isNotEmpty() && !session.busy());
    }
    const auto root = session.project();
    const bool opening = displayedProject != root;
    if (review) {
        const bool edited = review->revision() != session.revision();
        if (!review->isVisible() || (opening && displayedProject["projectId"] != root["projectId"])
                || (edited && !review->browsing())) {
            review.reset();
            savedVersions = var();
            editHistory.setToggleState(false, dontSendNotification);
        } else if (review->browsing() && (edited || versionListRevision != session.versionListRevision())) {
            refreshEditHistory();
        }
    }
    if (review && review->browsing()) {
        review->bindTravel(undo, redo);
    }
    displayPosition = session.audiblePosition();
    if (opening) {
        signals.clear();
        signals.try_emplace("master");
        previews.clear();
        lastPitchHeight.reset();
        displayedProject = root;
        firstRow = insertOffset = 0;
        firstBeat = 0.;
        span = jlimit(96., 512., endBeat(root) + newClipLength);
        xy.setToggleState(false, dontSendNotification);
        currentTrack.clear();
        boundId.clear();
    }
    const auto clip = locate(root, session.selection());
    if (gesture != Gesture::Marquee) {
        for (auto it = selection.begin(); it != selection.end();) {
            it = it->second.isAChildOf(root) ? std::next(it) : selection.erase(it);
        }
        if (!selection.count(session.selection())) {
            selection.clear();
            if (clip.isValid()) {
                selection.emplace(session.selection(), clip);
            }
        }
    }
    if (sampleLane >= 0 && (sampleTrack != clip.getParent() || !(bool) sampleTrack["steps"]
            || instrumentSlot(sampleTrack).isValid() || laneOf(clip) >= 0)) {
        closeKitBrowser();
    }
    if (browser && browser->isVisible()) {
        browser->updateProject();
    }
    refreshLanes(root);
    connections->refresh();
    const double bpm = root["tempo"];
    if (clip.isValid() && clip["id"].toString() != boundId) {
        currentTrack = clip.getParent()["id"].toString();
    }
    if (!find(root, currentTrack).isValid()) {
        currentTrack = tracks.empty() ? String() : tracks.front()["id"].toString();
    }
    const bool useSteps = clip.isValid() && laneOf(clip) < 0 && !isAudioClip(clip) && (bool) clip.getParent()["steps"];
    if (useSteps && opening) {
        const double end = endBeat(root);
        if (end <= 32.) {
            span = jmax(20., end + 4.);
        }
    }
    steps.bind(useSteps ? clip : Tree());
    if (boundSteps != useSteps || clip != boundClip || boundTempo != bpm || boundLength != (double) clip["lengthBeats"]
            || boundOffset != (double) clip["offset"] || boundNotes != clip["notes"]) {
        boundSteps = useSteps;
        bindRoll(clip);
    } else if (roll) {
        refreshAutomation(false);
    }
    if (roll) {
        const auto slot = instrumentSlot(boundClip.getParent());
        roll->setVoiceTargets(voiceTargets(session.audio().plugin(slot["id"])).names);
        roll->setSnapEnabled(snap.getToggleState());
    }
    updateProjectTitle();
    updatePlaybackSettings(true);
    loop.setToggleState(root["loop"], dontSendNotification);
    if (!session.busy() && !session.audio().errors.isEmpty()) {
        notice(session.audio().errors.joinIntoString("    "));
    }
    resized();
    updateSignals();
}

void Workspace::bindRoll(Tree clip) {
    if (gesture == Gesture::PanRoll) {
        gesture = Gesture::None;
    }
    const bool restoreFocus = roll && roll->hasKeyboardFocus(true);
    if (roll && boundId.isNotEmpty()) {
        const auto view = roll->viewState();
        if (auto it = previews.find(boundId); it != previews.end()) {
            it->second.rollView = view;
        }
        if (laneOf(boundClip) < 0) {
            lastPitchHeight = view.rowHeight;
        }
    }
    auto prior = std::move(roll);
    const bool sameClip = prior && boundId == clip["id"].toString();
    if (clip != boundClip) {
        editEmptyModulation = false;
    }
    recorder.bind({}, {});
    boundId = clip["id"].toString();
    boundClip = clip;
    boundTempo = session.project()["tempo"];
    boundLength = clip["lengthBeats"];
    boundOffset = clip["offset"];
    boundNotes = clip["notes"];
    automation.clear();
    owners.clear();
    if (boundSteps || !clip.isValid() || isAudioClip(clip)) {
        return;
    }
    const String track = clip.getParent()["id"];
    auto commit = [this, clip](Phrase sequence) {
        const bool controls = laneOf(clip) >= 0;
        if (!controls) {
            sequence.controls.clear();
        }
        auto change = events(sequence);
        auto* data = change.getDynamicObject();
        data->removeProperty(controls ? "notes" : "cc");
        data->setProperty("type", controls ? "setCCLane" : "setNotes");
        data->setProperty("clipId", clip["id"]);
        data->setProperty("visibleOnly", true);
        send(change);
        boundNotes = clip["notes"];
    };
    auto audition = [this, track](int pitch, int, bool down) {
        send(object({ { "type", "audition" }, { "trackId", track }, { "pitch", down ? pitch : -1 } }));
    };
    const double cursor = (displayPosition.beat - (double) clip["startBeat"]) * 60 / boundTempo;
    auto seek = [this, clip](double seconds) {
        send(object({ { "type", "seek" }, { "beat", (double) clip["startBeat"] + seconds * boundTempo / 60 } }));
    };
    const auto& preview = previews.at(boundId);
    auto sequence = preview.phrase;
    sequence.controls.clear();
    roll = std::make_unique<Amaranth::PresetMidiEditor>(std::move(sequence), commit,
            [this] { togglePlay(); }, audition, Amaranth::PresetMidiEditor::PlaybackTimeCallback {},
            std::vector<int> { 1 }, seek, cursor, true);
    roll->noteClipboard = &copiedNotes;
    roll->noteTooltip = [this, clip](const String& eventId) {
        const int trackChannel = clip.getParent().getProperty("channel", 1);
        const auto voice = session.audio().expressionChannel(clip, eventId);
        auto text = "MIDI channel " + String(voice.value_or(trackChannel));
        if (voice) {
            text += *voice == trackChannel ? "\tNo free voice" : "\tIndependent voice";
        }
        return text;
    };
    roll->setPalette(palette);
    roll->setOpaque(true);
    roll->controlLabel = [owner = clip.getParent()](int lane) { return controllerLabel(lane, true, owner); };
    roll->onControlEdit = [this](int index, const Amaranth::PresetMidiControl* point) { editControl(index, point); };
    roll->onPasteControls = [this](size_t index, Range<double> range, const auto& points) {
        pasteControls(index, range, points);
    };
    roll->onRemoveControls = [this](const std::set<int>& indices) { removeControls(indices); };
    roll->onCurveEdit = [this](size_t source, int index, const Amaranth::ControlBend& bend) {
        bendControl(source, index, bend);
    };
    if (laneOf(clip) >= 0) {
        roll->addChildComponent(recorder);
        roll->recordingPreview = [this]() -> const auto& { return recorder.preview(); };
    }
    refreshAutomation(true);
    if (sameClip) {
        roll->restoreNoteTools(*prior);
    }
    roll->isVerticalPinch = [this] { return pinchAxis.vertical(); };
    if (preview.rollView) {
        roll->restoreView(*preview.rollView);
    } else if (lastPitchHeight && laneOf(clip) < 0) {
        auto view = roll->viewState();
        view.rowHeight = *lastPitchHeight;
        roll->restoreView(view);
    }
    roll->onViewChange = [this] { repaintRollPreview(); };
    addAndMakeVisible(*roll);
    if (restoreFocus && isShowing()) {
        roll->grabKeyboardFocus();
    }
}

void Workspace::prepareBrowser() {
    if (!browser) {
        browser = std::make_unique<SampleBrowser>(session, recentFile.withFileExtension("samples"));
        browser->setTheme(palette);
        browser->auditionStarted = [this] { startDisplay(); };
        browser->close = [this] {
            if (sampleLane >= 0) {
                closeKitBrowser();
            } else {
                toggleSamples();
            }
        };
        browser->insert = [this](const File& file, Range<int> range) {
            if (sampleLane >= 0) {
                useKitSample(file, range);
            } else {
                audioDrop(file, 0, 0, range);
            }
        };
        browser->resetSample = [this] {
            if (send(object({ { "type", "setKitSample" }, { "trackId", sampleTrack["id"] },
                    { "lane", sampleLane }, { "reset", true } })).isObject()) {
                closeKitBrowser();
            }
        };
        addChildComponent(*browser);
    }
}

void Workspace::chooseKitSample(int row) {
    prepareBrowser();
    sampleTrack = boundClip.getParent();
    sampleLane = row;
    browser->setTarget(Kit::names[row], sampleTrack.getChildWithProperty("kitLane", row));
    resized();
    browser->toFront(false);
    browser->enterModalState(browser->isShowing());
}

void Workspace::closeKitBrowser() {
    browser->exitModalState(0);
    browser->setVisible(false);
    browser->setTarget({}, {});
    sampleTrack = {};
    sampleLane = -1;
    if (steps.isShowing()) {
        steps.grabKeyboardFocus();
    }
    repaint();
}

void Workspace::useKitSample(const File& file, Range<int> region) {
    browser->withPreview(file, [this, file, region](AudioAsset::Ptr source) {
        auto command = object({ { "type", "setKitSample" }, { "trackId", sampleTrack["id"] },
                { "lane", sampleLane }, { "path", file.getFullPathName() }, { "preparedAudio", var(source.get()) } });
        if (!region.isEmpty()) {
            command.getDynamicObject()->setProperty("offsetFrames", region.getStart());
            command.getDynamicObject()->setProperty("durationFrames", region.getLength());
        }
        if (send(command).isObject()) {
            closeKitBrowser();
        }
    });
}

void Workspace::toggleSamples() {
    prepareBrowser();
    if (mode == Mode::Roll) {
        mode = Mode::Dock;
    }
    samples.setToggleState(!samples.getToggleState(), dontSendNotification);
    resized();
    if (isShowing()) {
        if (browser->isVisible()) {
            browser->grabKeyboardFocus();
        } else {
            grabKeyboardFocus();
        }
    }
}

void Workspace::resized() {
    updateHover({}, {});
    const auto target = selectedTrack();
    const bool browsing = samples.getToggleState();
    const bool available = !browsing && target.hasType("track") && !(bool) target["audio"];
    const bool showPad = available && xy.getToggleState();
    if (!showPad && !roll && !boundSteps && mode == Mode::Roll) {
        mode = Mode::Dock;
    }
    auto area = getLocalBounds();
    auto top = area.removeFromTop(header).reduced(10, 7);
    top.removeFromLeft(32);
    project.setBounds(top.removeFromLeft(110));
    const auto cells = top.removeFromLeft(90);
    render.setBounds(top.removeFromRight(78));
    agent.setBounds(top.removeFromRight(112).reduced(3, 0));
    auto centre = top.withSizeKeepingCentre(420, 28);
    constexpr int pitchStart = 4 * 34 - 2 + 10 + clockWidth + 8;
    constexpr int minimumPitchWidth = 116;
    centre.setX(jmin(centre.getX(), top.getRight() - pitchStart - minimumPitchWidth));
    layoutEdits(cells, centre.getX());
    const int pitchLeft = centre.getX() + pitchStart;
    for (auto* control : { &home, &play, &stop, &loop }) {
        control->setBounds(centre.removeFromLeft(34).reduced(2, 0));
    }
    centre.removeFromLeft(146);
    tempo.setBounds(centre.removeFromLeft(52));
    pitchSlider.setBounds(pitchLeft, top.getY(), jmin(158, top.getRight() - pitchLeft), top.getHeight());
    const bool singleKit = rows.size() == 1 && (bool) rows.front().track["steps"] && splitRatio == defaultSplit;
    const int height = singleKit ? minTracks : jlimit(minTracks, area.getHeight() - minRoll - splitHeight,
            roundToInt(area.getHeight() * splitRatio));
    timeline = area.removeFromTop(mode == Mode::Roll ? 0 : height);
    divider = area.removeFromTop(timeline.isEmpty() ? 0 : splitHeight);
    const int headerWidth = mode == Mode::Mixer ? jmax(minExpandedWidth, getWidth() / 2) : compactHeaderWidth;
    mixer = timeline.withWidth(headerWidth);
    masterLane = timeline.withTrimmedTop(ruler).withHeight(timeline.isEmpty() ? 0 : masterHeight);
    layoutTimeline();
    samples.setBounds(106, header + 2, 75, ruler - 4);
    routing.setBounds(182, header + 1, 26, 28);
    routing.setVisible(!timeline.isEmpty());
    connections->constrain();
    zoomOut.setBounds(laneStart() - 108, header + 1, 30, 28);
    zoomIn.setBounds(laneStart() - 76, header + 1, 30, 28);
    expand.setBounds(laneStart() - 40, header + 1, 30, 28);
    zoomIn.setVisible(!timeline.isEmpty());
    zoomOut.setVisible(!timeline.isEmpty());
    samples.setVisible(!timeline.isEmpty());
    if (browser) {
        const auto popup = getLocalBounds().withSizeKeepingCentre(jmin(1160, getWidth() - 48), jmin(520, getHeight() - 120));
        browser->setBounds(sampleLane >= 0 ? popup : area);
        browser->setVisible(browsing || sampleLane >= 0);
    }
    if (review && review->isVisible()) {
        if (browsing || sampleLane >= 0 || (!review->browsing() && review->revision() != session.revision())) {
            review->setVisible(false);
            editHistory.setToggleState(false, dontSendNotification);
        } else {
            auto bounds = area;
            if (review->browsing()) {
                const int width = jmin(getWidth() / 2 - 1, jlimit(497, 589, getWidth() * 414 / 1000));
                bounds = getLocalBounds().withTrimmedTop(header).removeFromRight(width);
            }
            review->setBounds(bounds);
            review->toFront(false);
        }
    }
    const bool editingAudio = !browsing && isAudioClip(boundClip);
    rail = area.removeFromRight(browsing || editingAudio ? 0 : 34);
    detail = area;
    audioEditor.bind(editingAudio ? boundClip : Tree(), palette, editingAudio ? colour(boundClip.getParent()) : Colour());
    audioEditor.setBounds(detail);
    audioEditor.setVisible(editingAudio && !detail.isEmpty());
    xy.setVisible(available);
    pad.bind(showPad ? target : Tree(), showPad ? boundClip : Tree());
    pad.setBounds(detail);
    pad.setVisible(showPad);
    steps.setBounds(detail);
    steps.setVisible(boundSteps && !browsing && !showPad);
    idleRoll.setVisible(!browsing && !showPad && !boundSteps && !roll && !isAudioClip(boundClip) && !detail.isEmpty());
    idleRoll.setBounds(detail);
    if (roll) {
        roll->setBounds(detail);
        recorder.setBounds(0, 0, 52, detail.getHeight());
        roll->setVisible(!browsing && !showPad && !detail.isEmpty());
    }
    expand.setVisible(!mixer.isEmpty());
    expand.show(mode == Mode::Mixer ? Icon::Compact : Icon::Mixer);
    focus.show(mode == Mode::Roll ? Icon::Restore : Icon::Expand);
    auto tools = rail.reduced(2, 3);
    const int size = jmin(28, (tools.getHeight() - 28) / 10);
    focus.setVisible(!browsing && (showPad || boundSteps || roll != nullptr));
    focus.setBounds(tools.removeFromTop(size));
    tools.removeFromTop(2);
    xy.setBounds(tools.removeFromTop(size));
    tools.removeFromTop(6);
    stepMode.setVisible(!browsing && !showPad && roll && laneOf(boundClip) < 0);
    if (stepMode.isVisible()) {
        stepMode.setBounds(tools.removeFromTop(size));
        tools.removeFromTop(2);
    }
    for (auto* button : { &snap, &clear }) {
        button->setVisible(!browsing && !showPad && roll != nullptr);
        button->setBounds(tools.removeFromTop(size));
        tools.removeFromTop(2);
    }
    simplify.setVisible(!browsing && !showPad && roll && !automation.empty()
            && (laneOf(boundClip) >= 0 || controllers.getToggleState()));
    simplify.setBounds(tools.removeFromTop(size));
    for (auto* button : { &rollOut, &rollIn }) {
        button->setVisible(!browsing && !showPad && roll != nullptr);
        button->setBounds(tools.removeFromBottom(size));
        tools.removeFromBottom(2);
    }
    tools.removeFromBottom(4);
    for (auto* button : { &controllers, &velocity }) {
        button->setVisible(!browsing && !showPad && roll != nullptr && laneOf(boundClip) < 0);
        button->setBounds(tools.removeFromBottom(size));
        tools.removeFromBottom(2);
    }
    layoutMixer();
    repaint();
}

void Workspace::paint(Graphics& g) {
    waveforms.beginPaint();
    g.fillAll(palette.canvasBackground);
    if (g.clipRegionIntersects(getLocalBounds().withHeight(header))) {
        g.setColour(palette.surface);
        g.fillRect(0, 0, getWidth(), header);
        paintBrand(g);
        const int steps = (int) (displayPosition.beat * 4);
        const auto time = String::formatted("%03d.%02d.%02d", steps / 16 + 1, steps / 4 % 4 + 1, steps % 4 + 1);
        g.setColour(palette.insetBackground);
        g.fillRoundedRectangle((float) loop.getRight() + 10, 6.f, (float) clockWidth, 32.f, 4.f);
        g.setColour(palette.text);
        g.setFont(FontOptions(Font::getDefaultMonospacedFontName(), 17.f, Font::bold));
        g.drawText(time, loop.getRight() + 14, 0, 130, header, Justification::centred);
        g.setFont(tempo.getFont());
        g.drawText("BPM", tempo.getRight(), 0, 34, header, Justification::centredLeft);
        g.setFont(FontOptions(13.f));
        g.drawText("4/4", tempo.getRight() + 34, 0, 36, header, Justification::centred);
    }
    if (g.clipRegionIntersects(timeline)) {
        paintTimeline(g);
        if (!sampleTarget.isEmpty()) {
            g.setColour(palette.copper.withAlpha(0.18f));
            g.fillRect(sampleTarget);
            g.setColour(palette.copper);
            g.fillRect(sampleTarget.withWidth(2));
        }
        if (displayPosition.beat >= firstBeat) {
            g.setColour(palette.text);
            Amaranth::PlaybackCursor::paint(g, playheadX(displayPosition.beat), (float) header, (float) timeline.getBottom(), 15.f);
        }
    }
    g.setColour(palette.surface);
    g.fillRect(rail);
    if (g.clipRegionIntersects(masterLane)) {
        paintMaster(g);
    }
    if (!rail.isEmpty()) {
        g.setColour(palette.divider);
        g.fillRect(rail.getX(), rail.getY(), 1, rail.getHeight());
    }
    if (!divider.isEmpty()) {
        palette.paintDivider(g, divider, detail.getCentreX(), Theme::DividerStyle::Panel,
                gesture == Gesture::Split || controlHover == divider);
    }
    if (!mixer.isEmpty()) {
        g.setColour(palette.border);
        g.fillRect(laneStart() - 1, masterLane.getY(), 1, timeline.getBottom() - masterLane.getY());
        g.fillRect(laneStart(), masterLane.getBottom() - 1, getWidth() - laneStart(), 1);
        for (int i = firstRow; i < (int) rows.size() && trackBounds(i).intersects(timeline); ++i) {
            const int bottom = trackBounds(i).getBottom();
            if (bottom >= timeline.getBottom()) {
                break;
            }
            const bool withinTrack = i + 1 < (int) rows.size() && rows[i + 1].track == rows[i].track;
            const float thickness = withinTrack ? 0.5f : 1.f;
            g.setColour(withinTrack ? palette.border.withAlpha(0.6f) : palette.border);
            const float start = withinTrack ? 40.f : i + 1 < (int) rows.size() ? (float) laneStart() : 0.f;
            g.fillRect(start, bottom - thickness, getWidth() - start, thickness);
        }
    }
}

void Workspace::paintOverChildren(Graphics& g) {
    paintConnection(g);
    auto workspace = getLocalBounds();
    const bool reviewing = review && review->isVisible();
    const bool history = reviewing && review->browsing();
    if (history) {
        const auto bounds = review->getBounds();
        workspace.setRight(bounds.getX());
        const float edge = (float) bounds.getX();
        g.setGradientFill(ColourGradient(Colours::transparentBlack, edge - 12.f, 0.f,
                Colours::black.withAlpha(.32f), edge, 0.f, false));
        g.fillRect(bounds.withWidth(12).translated(-12, 0));
        g.setColour(palette.border);
        g.fillRect(bounds.withWidth(1));
    }
    if (idleRoll.isVisible() && !connections->isVisible() && (!reviewing || history)) {
        const auto notes = idleRoll.noteGrid().toNearestInt().translated(detail.getX(), detail.getY());
        const auto grid = notes.getIntersection(workspace);
        const auto hint = grid.withSizeKeepingCentre(jmin(320, grid.getWidth()), 66);
        g.setColour(palette.insetBackground);
        g.fillRoundedRectangle(hint.toFloat(), 6.f);
        g.setColour(palette.text);
        g.setFont(Theme::boldFont(15.f));
        g.drawText("Piano roll", hint.withHeight(34), Justification::centred);
        g.setColour(palette.mutedText.brighter(0.28f));
        g.setFont(FontOptions(13.f));
        g.drawText(tracks.empty() ? "Select a MIDI clip to edit its notes" : "Select a clip or double-click an empty lane",
                hint.withTrimmedTop(28).withHeight(24), Justification::centred);
    }
    if (sampleLane >= 0) {
        Graphics::ScopedSaveState save(g);
        const auto bounds = browser->getBounds();
        g.excludeClipRegion(bounds);
        g.fillAll(Colours::black.withAlpha(.48f));
        g.setColour(palette.strongBorder);
        g.drawRect(bounds.expanded(1));
    }
    if (session.busy() || message.isNotEmpty() || scan.isNotEmpty()) {
        const auto text = session.busy() ? "Loading plugins..." : message.isEmpty() ? "Scanning plugins..." : message;
        const auto font = Theme::boldFont(15.f);
        const int width = jmin(720, workspace.getWidth() - 60, GlyphArrangement::getStringWidthInt(font, text) + 36);
        const auto area = workspace.withSizeKeepingCentre(width, 38).withY(header + 6);
        DropShadow(Colours::black.withAlpha(0.42f), 8, { 0, 3 }).drawForRectangle(g, area);
        g.setColour(palette.raisedSurface);
        g.fillRoundedRectangle(area.toFloat(), 5.f);
        g.setColour(palette.strongBorder);
        g.drawRoundedRectangle(area.toFloat().reduced(0.5f), 4.5f, 1.f);
        g.setColour(palette.text);
        g.setFont(font);
        g.drawText(text, area.reduced(12, 0), Justification::centred);
    }
}

void Workspace::timerCallback() {
    session.flushPluginEdits();
    if (auto error = session.pollRecovery(Time::getMillisecondCounter(),
            ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown()); error.isNotEmpty()) {
        notice("Automatic recovery failed. " + error);
    }
    if (showingDirty != session.dirty()) {
        updateProjectTitle();
    }
    session.transport().refreshLatency();
    if (!session.busy() && --buildCheck <= 0) {
        buildCheck = 50;
        if (const auto warning = session.audio().buildNotice(); warning != buildWarning) {
            buildWarning = warning;
            if (warning.isNotEmpty()) {
                notice(warning);
            }
        }
    }
    if (auto failure = session.transport().failedHelper(); failure != helperFailure) {
        helperFailure = failure;
        if (failure.isNotEmpty()) {
            notice(failure);
        }
    }
    if (waveforms.updated()) {
        repaint(trackViewport().withTrimmedLeft(laneStart()));
        if (isAudioClip(boundClip) || steps.isVisible()) {
            repaint(detail);
        }
    }
    if (Time::getMillisecondCounter() >= expires && message.isNotEmpty()) {
        message.clear();
        repaint();
    }
    if (job.isNotEmpty() || scan.isNotEmpty()) {
        const bool exporting = job.isNotEmpty();
        auto& token = exporting ? job : scan;
        auto result = send(object({ { "type", exporting ? "getRenderStatus" : "getScanStatus" }, { "jobId", token } }));
        if (result["status"].toString() != "running") {
            token.clear();
            render.setButtonText("Render");
            if (exporting) {
                const auto report = result["report"];
                String summary = result["error"];
                if (result["status"].toString() == "cancelled") {
                    summary = "Render cancelled";
                } else if (report.isObject()) {
                    summary = String((double) report["duration"], 2) + " seconds      Peak "
                            + Decibels::toString(Decibels::gainToDecibels((float) report["peak"]), 1)
                            + "      RMS " + Decibels::toString(Decibels::gainToDecibels((float) report["rms"]), 1)
                            + "\nClipped samples  " + report["clipped"].toString()
                            + "     Non-finite samples  " + report["nonFinite"].toString();
                    if (auto* errors = report["errors"].getArray()) {
                        for (const auto& error : *errors) {
                            summary += "\n" + error.toString();
                        }
                    }
                }
                showReport("Render report", summary);
            } else {
                String summary = result["found"].toString() + ((int) result["found"] == 1 ? " plugin found" : " plugins found");
                if ((int) result["failed"] > 0) {
                    summary += ", " + result["failed"].toString() + " failed";
                }
                notice(result["error"].toString().isEmpty() ? summary : result["error"].toString());
            }
        }
    }
    updateTransport();
}

void Workspace::updatePlaybackSettings(bool lanesChanged) {
    const auto root = session.transportProject();
    const bool listening = root != session.project();
    const double bpm = root["tempo"];
    const auto score = listening ? root : Tree();
    if (lanesChanged || auditionScore != score) {
        if (listening || auditionScore.isValid()) {
            refreshAuditionClips(score);
        }
        waveforms.refresh(root);
        repaint(timeline);
    }
    tempo.setReadOnly(listening);
    if (pitchSlider.getThumbBeingDragged() < 0) {
        pitchSlider.setValue(root.getProperty("pitchOffset", 0), dontSendNotification);
    }
    pitchSlider.setEnabled(!listening && !session.busy());
    const String value(bpm, bpm == (int) bpm ? 0 : 1);
    if (displayedTempo != value) {
        displayedTempo = value;
        tempo.setText(displayedTempo, false);
    }
}

void Workspace::updateTransport() {
    const bool playing = session.transport().playing;
    play.show(session.playRequested() ? Icon::Pause : Icon::Play);
    const bool auditioning = browser && browser->auditioning();
    if (playing || auditioning) {
        startDisplay();
    } else if (!display.isEmpty()) {
        display = {};
        lastDisplayTime = 0.;
    }
    // Keep detached editors and displays without frame callbacks up to date.
    const bool missingFrames = Time::getMillisecondCounter() - lastFrameMs > 80;
    if (auditioning && missingFrames) {
        browser->updateCursor(session.displayTime());
    }
    if (!playing || missingFrames) {
        updatePlayhead(session.audiblePosition());
    }
    if (!recorder.preview().empty()) {
        repaint(timeline);
        if (roll) {
            roll->repaint();
        }
    }
    updateMixer();
}

void Workspace::startDisplay() {
    if (display.isEmpty()) {
        display = VBlankAttachment(this, [this](double seconds) { displayFrame(seconds); });
    }
}

void Workspace::displayFrame(double seconds) {
    if (seconds > lastDisplayTime && seconds - lastDisplayTime < 1. / 96.) {
        return;
    }
    lastDisplayTime = seconds;
    lastFrameMs = Time::getMillisecondCounter();
    if (session.transport().playing) {
        updatePlayhead(session.audiblePosition(seconds));
    }
    if (browser && browser->auditioning()) {
        browser->updateCursor(session.displayTime(seconds));
    }
}

void Workspace::updatePlayhead(OutputClock::Position position) {
    const double beat = position.beat;
    if ((int) (displayPosition.beat * 4) != (int) (beat * 4)) {
        repaint(loop.getRight() + 14, 0, 130, header);
    }
    if (!timeline.isEmpty() && beat != displayPosition.beat) {
        for (auto x : { playheadX(displayPosition.beat), playheadX(beat) }) {
            if (x >= laneStart()) {
                repaint(timeline.getIntersection(Amaranth::PlaybackCursor::bounds(x, timeline.getHeight()).withY(header)));
            }
        }
    }
    displayPosition = position;
    if (review && review->isVisible()) {
        review->setPlaybackPosition(beat);
    }
    if (steps.isVisible()) {
        steps.setPosition(beat, session.playRequested());
    }
    updateSignals();
    if (roll) {
        const double seconds = (beat - (double) boundClip["startBeat"]) * 60 / boundTempo;
        roll->setPlaybackPosition(seconds);
        recorder.setPlaybackPosition(seconds);
    }
}

}
