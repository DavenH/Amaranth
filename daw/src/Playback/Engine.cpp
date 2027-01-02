#include "Hosting/Automation.h"
#include "Hosting/FlStudioState.h"
#include "Hosting/VoiceTargets.h"
#include "Playback/AudioClips.h"
#include "Playback/Engine.h"
#include "Playback/ChannelLink.h"
#include "Project/Connection.h"
#include "Playback/StudioKit.h"

namespace Daw {

using namespace juce;
using Update = AudioProcessorGraph::UpdateKind;

Engine::Engine(double sampleRate, int blockSize, bool render) :
        rate(sampleRate)
    ,   block(blockSize)
    ,   offline(render) {
    graph.setPlayConfigDetails(0, 2, rate, block);
    graph.setPlayHead(this);
    graph.setNonRealtime(offline);
    midi.ensureSize(32768);
}

Engine::~Engine() {
    removeListeners();
    graph.releaseResources();
}

void Engine::removeListeners() {
    for (auto& [id, listener] : pluginRevisions) {
        plugin(id)->removeListener(listener);
    }
    pluginRevisions.clear();
}

// Called on the message thread after detaching this graph from the device.
// Keep matching instruments alive across edits, even when their original
// track was deleted. Everything else belongs to the previous routing.
void Engine::clearRouting() {
    removeListeners();
    helpers.clear();
    levels.clear();
    parameters.clear();
    sources.clear();
    kits.clear();
    audioSources.clear();
    batch.clear();
    chains.clear();
    edges.clear();
    skipped = 0;
    errors.clear();
    std::set<Graph::NodeID> keep;
    for (const auto& [id, type] : instruments) {
        const auto& instrument = slots.at(id);
        if (offline) {
            keep.insert(instrument->nodeID);
        } else {
            const auto& source = placement.at(id);
            source.graph->keepInstrument(instrument->nodeID);
            keep.insert(source.node->nodeID);
        }
    }
    for (int i = graph.getNumNodes(); --i >= 0;) {
        auto node = graph.getNode(i);
        if (!keep.count(node->nodeID)) {
            graph.removeNode(node->nodeID, Update::none);
        }
    }
    const auto retainInstruments = [&](auto& index) {
        for (auto it = index.begin(); it != index.end();) {
            it = instruments.count(it->first) ? std::next(it) : index.erase(it);
        }
    };
    retainInstruments(slots);
    retainInstruments(placement);
}

void Engine::load(Tree root, Catalog& registry, Ready ready) {
    if (graph.getNumNodes()) {
        clearRouting();
    }
    catalog = &registry;
    loading = root;
    onReady = std::move(ready);
    decltype(instruments) previous;
    previous.swap(instruments);
    for (auto track : root) {
        for (auto slot : track) {
            if (!slot.hasProperty("plugin")) {
                continue;
            }
            const String id = slot["id"];
            auto it = previous.find(id);
            auto* isolated = IsolatedPlugin::from(plugin(id));
            const bool reusable = !isolated || (!isolated->failed() && loadedProject == root);
            const bool pinMatches = !slot.hasProperty("pinnedBuild")
                    || slot["pinnedBuild"] == loadedBuild(id)["fingerprint"];
            if (reusable && pinMatches && slot.hasType("instrument") && it != previous.end()
                    && it->second == slot["plugin"].toString()) {
                instruments.insert(previous.extract(it));
                auto* instance = plugin(id);
                instance->reset();
                if (auto* state = slot["state"].getBinaryData(); state && loadedProject != root) {
                    instance->setStateInformation(state->getData(), (int) state->getSize());
                }
            } else {
                pending.push_back(slot);
            }
        }
    }
    for (const auto& [id, type] : previous) {
        const auto& node = offline ? slots.at(id) : placement.at(id).node;
        graph.removeNode(node->nodeID, Update::none);
        placement.erase(id);
        slots.erase(id);
    }
    if (!offline) {
        placeInstruments(root);
    }
    loadNext();
}

void Engine::loadNext() {
    while (!pending.empty()) {
        auto slot = pending.back();
        pending.pop_back();
        auto type = catalog->resolve(slot);
        if (!type) {
            errors.add("Missing plugin " + slot["plugin"].toString());
            continue;
        }
        const auto path = type->fileOrIdentifier;
        const auto build = PluginBuild::read(path);
        if (slot.hasProperty("pinnedBuild") && slot["pinnedBuild"] != build["fingerprint"]) {
            errors.add(slot["name"].toString() + ": Pinned build unavailable");
            continue;
        }
        loader.load(catalog->formats, *type, slot, rate, block, offline,
                [weak = weak_from_this(), slot, build, path](std::unique_ptr<AudioPluginInstance> instance, const String& error) {
                    auto engine = weak.lock();
                    if (!engine) {
                        return;
                    }
                    engine->attachPlugin(slot, path, build, std::move(instance), error);
                    engine->loadNext();
                });
        return;
    }
    connect(loading);
    refresh(loading);
    loadedProject = loading;
    loading = {};
    auto done = std::move(onReady);
    done();
}

void Engine::attachPlugin(Tree slot, const String& path, var build,
        std::unique_ptr<AudioPluginInstance> instance, const String& error) {
    const bool instrument = slot.hasType("instrument");
    if (!instance || (instrument && (!instance->acceptsMidi() || instance->getMainBusNumOutputChannels() < 2))
            || (!instrument && (instance->getMainBusNumInputChannels() != 2 || instance->getMainBusNumOutputChannels() != 2))) {
        errors.add(slot["name"].toString() + ": " + (error.isEmpty() ? String("Unsupported channel layout") : error));
        return;
    }
    const bool isolated = IsolatedPlugin::from(instance.get()) != nullptr;
    if (build.isObject() && !isolated) {
        build = catalog->identifyLoaded(path, instance->getPluginDescription().version, build);
        if (!build.isObject() || (slot.hasProperty("pinnedBuild") && slot["pinnedBuild"] != build["fingerprint"])) {
            errors.add(slot["name"].toString() + ": Restart Strata to load the requested build");
            return;
        }
    }
    if (instrument) {
        instruments[slot["id"]] = slot["plugin"].toString();
    }
    instance->setNonRealtime(offline);
    if (auto* state = slot["state"].getBinaryData(); state && !isolated) {
        instance->setStateInformation(state->getData(), (int) state->getSize());
    }
    auto node = graphFor(slot).addNode(std::move(instance), {}, Update::none);
    node->properties.set("build", build);
    node->properties.set("path", path);
    slots[slot["id"]] = node;
}

void Engine::stereo(Node from, Node to, int firstChannel, int destination) {
    stereo(graph, from, to, firstChannel, destination);
}

void Engine::stereo(Graph& owner, Node from, Node to, int firstChannel, int destination) {
    for (int channel = 0; channel < 2; ++channel) {
        if (!owner.addConnection({ { from->nodeID, firstChannel + channel }, { to->nodeID, destination + channel } }, Update::none)) {
            errors.add("Stereo routing failed");
        }
    }
}

Engine::Node Engine::inserts(Tree track, Node from) {
    const bool liveTrack = !offline;
    auto level = std::make_unique<Level>(&clock, postTaps.count(track["id"]) != 0);
    if (liveTrack && track.hasType("track")) {
        level->revision.downstream = &levels.at("master")->revision.value;
    }
    level->revision.parameterInfoChanged = &parameterInfoChanged;
    level->revision.latencyChanged = &latencyChanged;
    levels[track["id"]] = level.get();
    Chain chain;
    chain.owner = &graph;
    chain.input = from;
    chain.id = track["id"];
    chain.firstChannel = 2 * ((int) track.getProperty("outputPair", 1) - 1);
    const auto listen = [&](Tree slot, Node node) {
        if (liveTrack) {
            node->getProcessor()->addListener(&level->revision);
            pluginRevisions.emplace(slot["id"].toString(), &level->revision);
        }
    };
    Chain prefix;
    if (auto slot = instrumentSlot(track); slot.isValid()) {
        listen(slot, from);
        if (liveTrack) {
            const auto& source = placement.at(slot["id"]);
            prefix.owner = source.graph;
            prefix.input = from;
            prefix.firstChannel = chain.firstChannel;
            prefix.destination = chain.firstChannel;
            using IO = Graph::AudioGraphIOProcessor;
            prefix.output = prefix.owner->addNode(std::make_unique<IO>(IO::audioOutputNode), {}, Update::none);
            chain.input = source.node;
        }
    }
    for (auto slot : track) {
        if (Connection::native(slot)) {
            auto link = std::make_unique<ChannelLink>(clock, Connection::send(slot));
            auto* processor = link.get();
            auto node = graph.addNode(std::move(link), {}, Update::none);
            edges.emplace(slot["id"].toString(), Edge { slot, node, processor });
            if (!Connection::send(slot)) {
                chain.effects.push_back(node);
            }
        } else if (slot.hasType("effect")) {
            if (auto node = slots[slot["id"]]) {
                listen(slot, node);
                auto& target = placement.count(slot["id"]) ? prefix : chain;
                target.effects.push_back(node);
            }
        }
    }
    if (prefix.owner) {
        route(prefix);
        chains.push_back(std::move(prefix));
    }
    chain.output = graph.addNode(std::move(level), {}, Update::none);
    route(chain);
    chains.push_back(std::move(chain));
    return chains.back().output;
}

void Engine::route(Chain& chain) {
    auto from = chain.input;
    int firstChannel = chain.firstChannel;
    for (auto& node : chain.effects) {
        if (monitoring && node->getProcessor()->getLatencySamples() > 0) {
            ++skipped;
            continue;
        }
        stereo(*chain.owner, from, node, firstChannel);
        firstChannel = 0;
        from = node;
    }
    chain.tap = from;
    chain.tapChannel = firstChannel;
    stereo(*chain.owner, from, chain.output, firstChannel, chain.destination);
}

void Engine::setLowLatency(bool enabled) {
    if (!offline && monitoring != enabled) {
        monitoring = enabled;
        latencyChanged = true;
        refreshLatency();
    }
}

void Engine::refreshLatency() {
    if (!latencyChanged.exchange(false)) {
        return;
    }
    // JUCE still compensates bypassed nodes. Rewire only the stereo insert
    // paths so instruments, open editors and saved plugin states survive.
    skipped = 0;
    for (const auto& [id, edge] : edges) {
        graph.disconnectNode(edge.node->nodeID, Update::none);
    }
    for (auto& chain : chains) {
        for (auto& node : chain.effects) {
            chain.owner->disconnectNode(node->nodeID, Update::none);
        }
        for (int ch = 0; ch < 2; ++ch) {
            chain.owner->removeConnection({ { chain.input->nodeID, chain.firstChannel + ch },
                    { chain.output->nodeID, chain.destination + ch } }, Update::none);
        }
        route(chain);
    }
    rebuildRouting(false);
}

void Engine::connect(Tree root) {
    indexTaps(root);
    for (const auto& [id, node] : slots) {
        if (auto* isolated = dynamic_cast<IsolatedPlugin*>(node->getProcessor())) {
            helpers.emplace_back(node->getProcessor()->getName(), isolated);
        }
    }
    // Enable secondary buses before preparing or connecting the processor.
    for (auto slot : root.getChildWithName("instruments")) {
        if (auto* processor = plugin(slot["id"])) {
            int required = 0;
            for (auto track : root) {
                if (track["instrumentId"] == slot["id"]) {
                    required = jmax(required, 2 * (int) track["outputPair"]);
                }
            }
            int enabled = processor->getMainBusNumOutputChannels();
            for (int i = 1; i < processor->getBusCount(false) && enabled < required; ++i) {
                auto* bus = processor->getBus(false, i);
                if (!bus->enable(true)) {
                    errors.add(slot["name"].toString() + ": cannot enable output " + bus->getName());
                    break;
                }
                enabled += bus->getNumberOfChannels();
            }
        }
    }
    if (!offline) {
        for (const auto& [id, type] : instruments) {
            auto& source = *placement.at(id).graph;
            const int channels = plugin(id)->getTotalNumOutputChannels();
            source.setPlayConfigDetails(0, channels, rate, block);
            if (channels == 2) {
                batch.add(source);
            }
        }
    }
    using IO = Graph::AudioGraphIOProcessor;
    auto output = graph.addNode(std::make_unique<IO>(IO::audioOutputNode), {}, Update::none);
    auto sum = graph.addNode(std::make_unique<Level>(), {}, Update::none);
    static_cast<Level*>(sum->getProcessor())->set(Tree("sum"), false);
    // Link every track to the master revision before registering plugin listeners.
    stereo(inserts(find(root, "master"), sum), output);
    for (auto track : root) {
        if (!track.hasType("track")) {
            continue;
        }
        if ((bool) track["room"]) {
            auto room = graph.addNode(std::make_unique<RoomReturn>(clock), {}, Update::none);
            stereo(inserts(track, room), sum);
            continue;
        }
        if ((bool) track["audio"]) {
            auto source = std::make_unique<AudioClips>(clock);
            audioSources[track["id"]] = source.get();
            stereo(inserts(track, graph.addNode(std::move(source), {}, Update::none)), sum);
            for (auto clip : track) {
                if (isAudioClip(clip) && !AudioAsset::from(clip)) {
                    errors.addIfNotAlreadyThere("Missing or changed audio " + clip["audioPath"].toString());
                }
            }
            continue;
        }
        const auto slot = instrumentSlot(track);
        auto instrument = slots[slot["id"]];
        if (!slot.isValid() && (bool) track["studioKit"]) {
            auto kit = std::make_unique<StudioKit>(clock, kitTaps.count(track["id"]) != 0);
            kits[track["id"]] = kit.get();
            instrument = graph.addNode(std::move(kit), {}, Update::none);
        }
        if (!instrument) {
            continue;
        }
        const int pair = track.getProperty("outputPair", 1);
        if (2 * pair > instrument->getProcessor()->getTotalNumOutputChannels()) {
            errors.add(track["name"].toString() + ": unavailable stereo output pair " + String(pair));
            continue;
        }
        auto source = std::make_unique<SequenceNode>(clock, track.getProperty("channel", 1));
        auto* processor = plugin(slot["id"]);
        source->acceptsUtilities = voiceTargets(processor).supported;
      #if JUCE_MAC
        if (processor && !track.hasProperty("instrumentId")
                && processor->getPluginDescription().fileOrIdentifier == flIdentifier) {
            source->expressionChannels = flStudioChannels(slot["state"].getBinaryData());
        }
      #endif
        sources[track["id"]] = source.get();
        auto& owner = graphFor(slot);
        auto input = owner.addNode(std::move(source), {}, Update::none);
        if (!owner.addConnection({ { input->nodeID, Graph::midiChannelIndex },
                { instrument->nodeID, Graph::midiChannelIndex } }, Update::none)) {
            errors.add("MIDI routing failed");
        }
        stereo(inserts(track, instrument), sum);
    }
    rebuildRouting(true);
}

AudioPluginInstance* Engine::plugin(const String& id) const {
    auto it = slots.find(id);
    return it != slots.end() && it->second ? dynamic_cast<AudioPluginInstance*>(it->second->getProcessor()) : nullptr;
}

String Engine::failedHelper() const {
    for (const auto& [name, helper] : helpers) {
        if (helper->failed()) {
            return name + (offline ? " export helper stopped" : " helper stopped. Open its editor to restart.");
        }
    }
    return {};
}

var Engine::loadedBuild(const String& id) const {
    const auto it = slots.find(id);
    return it != slots.end() && it->second ? it->second->properties["build"] : var();
}

void Engine::rememberBuilds(Tree project) const {
    for (auto track : project) {
        for (auto slot : track) {
            if (!slot.hasProperty("plugin") || !plugin(slot["id"])) {
                continue;
            }
            if (const auto build = loadedBuild(slot["id"]); build.isObject()) {
                slot.setProperty("savedBuild", build, nullptr);
            } else {
                slot.removeProperty("savedBuild", nullptr);
            }
        }
    }
}

String Engine::buildNotice() const {
    for (auto track : loadedProject) {
        for (auto slot : track) {
            if (!slot.hasProperty("plugin")) {
                continue;
            }
            const auto loaded = loadedBuild(slot["id"]);
            if (!loaded.isObject()) {
                continue;
            }
            const auto& node = slots.at(slot["id"].toString());
            const auto disk = PluginBuild::read(node->properties["path"]);
            if (PluginBuild::differs(loaded, disk)) {
                return slot["name"].toString() + ": Build on disk changed. Restart Strata to reload.";
            }
            if (PluginBuild::differs(slot["savedBuild"], loaded)) {
                return slot["name"].toString() + ": Loaded build differs from the saved project.";
            }
        }
    }
    return {};
}

void Engine::capture(Tree root) {
    for (auto track : root) {
        captureTrack(track);
    }
}

void Engine::captureTrack(Tree track) {
    for (auto child : track) {
        captureSlot(child);
    }
}

void Engine::captureSlot(Tree slot) {
    if (auto* processor = plugin(slot["id"])) {
        MemoryBlock state;
        processor->getStateInformation(state);
        slot.setProperty("state", var(state), nullptr);
    }
}

void Engine::previewMix(const String& track, float gainDb, float pan) {
    auto it = levels.find(track);
    if (it != levels.end()) {
        it->second->setMix(gainDb, pan);
    }
}

void Engine::audition(const String& track, int pitch) {
    auto it = sources.find(track);
    if (it != sources.end()) {
        it->second->audition = pitch;
    }
}

std::optional<int> Engine::expressionChannel(Tree clip, const String& eventId) const {
    const auto source = sources.find(clip.getParent()["id"]);
    if (source == sources.end()) {
        return {};
    }
    const auto& clips = source->second->clips;
    const auto placement = clips.find(clip["id"]);
    if (placement == clips.end()) {
        return {};
    }
    const auto& channels = placement->second.expressionChannels;
    if (auto it = channels.find(eventId); it != channels.end()) {
        return it->second;
    }
    return {};
}

uint64 Engine::channelRevision(const String& id) const {
    const auto it = levels.find(id);
    return it == levels.end() ? 0 : it->second->revision.value.load();
}

void Engine::programChanged(const String& slot) {
    const auto [first, last] = pluginRevisions.equal_range(slot);
    for (auto it = first; it != last; ++it) {
        it->second->advance();
    }
}

void Engine::monitorSpectrum(const String& id, std::shared_ptr<Amaranth::StftInput> input) {
    if (auto it = levels.find(id); it != levels.end()) {
        const SpinLock::ScopedLockType guard(lock);
        it->second->spectrum.swap(input);
    }
}

float Engine::peak(const String& id, int channel) const {
    auto it = levels.find(id);
    return it == levels.end() ? 0.f : it->second->peak[channel].load();
}

void Engine::prepareOutput(Tree root, double sampleRate, int blockSize) {
    if (rate == sampleRate && block == blockSize) {
        return;
    }
    graph.releaseResources();
    rate = sampleRate;
    block = blockSize;
    graph.prepareToPlay(rate, block);
    latencyChanged = true;
    refreshLatency();
    refresh(root);
    seek(position.load(), playing.load());
}

void Engine::scheduleParameter(Tree track, int controller) {
    const ParameterKey key { track["id"], controller };
    const auto clip = track.getChildWithProperty("controller", controller);
    const auto slot = pluginSlot(track, clip["slotId"]);
    const String parameterId = clip["parameterId"];
    decltype(parameters) prepared;
    if (auto* instance = plugin(slot["id"])) {
        for (auto* parameter : instance->getParameters()) {
            if (automationId(*parameter) != parameterId) {
                continue;
            }
            auto& curve = prepared[key];
            curve.target = parameter;
            parameterInfoChanged = true;
            curve.lane.bind(track, controller);
            for (const auto& region : curve.lane.regions()) {
                if (!region.points.empty()) {
                    curve.first = region.seconds.getStart();
                    break;
                }
            }
            break;
        }
    }
    // Construct and retire all storage outside the audio lock.
    decltype(parameters)::node_type previous;
    const SpinLock::ScopedLockType guard(lock);
    previous = parameters.extract(key);
    parameters.merge(prepared);
}

bool Engine::refreshParameterLabels() {
    if (!parameterInfoChanged.exchange(false)) {
        return false;
    }
    // The message thread owns bindings. Reuse the resolved target for each
    // lane and keep its last title in the project if the slot later goes away.
    bool changed = false;
    for (const auto& [key, curve] : parameters) {
        const auto& regions = curve.lane.regions();
        if (regions.empty()) {
            continue;
        }
        const auto& first = regions.front().clip;
        const auto slot = pluginSlot(first.getParent(), first["slotId"]);
        if (!slot.isValid()) {
            continue;
        }
        const auto label = automationLabel(parameterTitle(*curve.target), slot["name"]);
        for (const auto& region : regions) {
            auto clip = region.clip;
            if (clipLabel(clip) != label) {
                clip.setProperty("parameterLabel", label, nullptr);
                changed = true;
            }
        }
    }
    return changed;
}

void Engine::applyParameters() {
    const double seconds = clock.sample / rate;
    for (const auto& [key, curve] : parameters) {
        if (curve.touch >= 0) {
            curve.target->setValue(curve.touch / 127.f);
        } else if (clock.playing && seconds >= curve.first) {
            curve.target->setValue((float) curve.lane.read(seconds).value / 127.f);
        }
    }
}

void Engine::monitor(const String& track, int controller, int value, int second, int otherValue) {
    if (isParameterLane(controller) || isParameterLane(second)) {
        const SpinLock::ScopedLockType guard(lock);
        if (auto it = parameters.find({ track, controller }); it != parameters.end()) {
            it->second.touch = value;
        }
        if (auto it = parameters.find({ track, second }); it != parameters.end()) {
            it->second.touch = otherValue;
        }
    }
    if (auto it = levels.find(track); it != levels.end()) {
        it->second->monitorMix(controller, value, second, otherValue);
    }
    if (auto it = sources.find(track); it != sources.end()) {
        it->second->monitor(controller, value, second, otherValue);
    }
}

void Engine::refresh(Tree root, const ProjectChanges* changes) {
    const double tempo = root["tempo"];
    if (!changes || changes->pitch) {
        previewPitch(root.getProperty("pitchOffset", 0));
    }
    if (changes && changes->pitch) {
        for (const auto& [id, source] : sources) {
            if (source->followsPitch.load()) {
                levels.at(id)->revision.advance();
            }
        }
    }
    const bool solo = root.getChildWithProperty("solo", true).isValid();
    refreshEdges(root, solo, changes);
    auto update = [&](const ProjectChanges::Track& change) {
        const auto track = change.node;
        const String id = track["id"];
        for (int lane : change.parameters) {
            scheduleParameter(track, lane);
        }
        if (levels.count(id)) {
            auto* level = levels.at(id);
            level->set(track, solo && !track.hasType("master") && !(bool) track["room"] && !(bool) track["solo"]);
            if (change.mixAutomation && track.hasType("track")) {
                level->scheduleMix(track, lock);
            }
        }
        for (auto slot : track) {
            if (slot.hasType("effect") && slots.count(slot["id"]) && slots.at(slot["id"])) {
                slots.at(slot["id"])->setBypassed(slot["bypass"]);
            }
        }
        if (change.samples && kits.count(id) && !kits.at(id)->updateSamples(track, rate, lock, errors)) {
            errors.addIfNotAlreadyThere(AudioAsset::memoryError);
        }
        if (change.sequence && audioSources.count(id)) {
            if (!audioSources.at(id)->schedule(track, tempo, rate, lock)) {
                errors.addIfNotAlreadyThere(AudioAsset::memoryError);
            }
        }
        if (auto it = sources.find(id); it != sources.end()) {
            auto& source = *it->second;
            const bool melodic = !kits.count(id) && !(bool) track["steps"];
            if (source.followsPitch.exchange(melodic) != melodic && changes && pitchOffset.load() != 0) {
                levels.at(id)->revision.advance();
            }
            if (!change.sequence) {
                return;
            }
            SequenceNode::Schedule prepared(SequenceNode::prepare(track, tempo, rate,
                    offline ? nullptr : &source.clips, source.acceptsUtilities, source.expressionChannels));
            const SpinLock::ScopedLockType guard(lock);
            source.replace(prepared, change.controllersOnly);
        }
    };
    if (!changes || changes->tempo) {
        for (auto track : root) {
            ProjectChanges::Track all { track };
            for (auto clip : track) {
                if (isParameterLane(laneOf(clip))) {
                    all.parameters.insert(laneOf(clip));
                }
            }
            if (changes) {
                if (auto it = changes->tracks.find(track["id"]); it != changes->tracks.end()) {
                    all.parameters.insert(it->second.parameters.begin(), it->second.parameters.end());
                }
            }
            all.sequence = true;
            all.mixAutomation = true;
            all.samples = true;
            all.controllersOnly = false;
            update(all);
        }
    } else {
        for (const auto& [id, track] : changes->tracks) {
            update(track);
            if ((track.sequence || track.mix || track.samples || track.mixAutomation || !track.parameters.empty()) && levels.count(id)) {
                levels.at(id)->revision.advance();
            }
        }
        if (changes->solo) {
            for (auto track : root) {
                if (!changes->tracks.count(track["id"])) {
                    update({ track });
                }
            }
        }
    }
    const SpinLock::ScopedLockType guard(lock);
    if (bpm != tempo) {
        bpm = tempo;
        clock.sample = samples(position.load());
        clock.reset = true;
    }
    loopStart = samples(root["loopStart"]);
    loopEnd = samples(root["loopEnd"]);
    loop = !offline && (bool) root["loop"];
}

int64 Engine::samples(double beats) const {
    return std::llround(beats * 60 * rate / bpm);
}

void Engine::seek(double beat, bool start) {
    const SpinLock::ScopedLockType guard(lock);
    const auto pass = ++transportPass;
    if (clock.playing && (!start || beat == 0.)) {
        restartPass = pass;
    }
    outputClock.reset(pass);
    clock.sample = samples(beat);
    clock.playing = start;
    clock.reset = true;
    position = beat;
    playing = start;
}

Optional<AudioPlayHead::PositionInfo> Engine::getPosition() const {
    PositionInfo info;
    info.setBpm(bpm);
    info.setIsPlaying(clock.playing);
    info.setTimeInSamples(clock.sample);
    info.setTimeInSeconds(clock.sample / rate);
    info.setPpqPosition(clock.sample * bpm / (rate * 60));
    info.setTimeSignature(TimeSignature { 4, 4 });
    info.setIsLooping(loop);
    info.setLoopPoints(LoopPoints { loopStart * bpm / (rate * 60), loopEnd * bpm / (rate * 60) });
    return info;
}

void Engine::processSegment(AudioBuffer<float>& buffer, int offset, int count, RenderPool* pool) {
    AudioBuffer<float> segment(buffer.getArrayOfWritePointers(), 2, offset, count);
    clock.frames = count;
    clock.pitchOffset = pitchOffset.load();
    midi.clear();
    applyParameters();
    batch.process(pool, count);
    graph.processBlock(segment, midi);
    clock.reset = false;
    if (clock.playing) {
        clock.sample += count;
    }
}

void Engine::process(AudioBuffer<float>& buffer, double presentationTime, RenderPool* pool) {
    buffer.clear();
    const SpinLock::ScopedTryLockType guard(lock);
    if (!guard.isLocked()) {
        return;
    }
    for (int offset = 0; offset < buffer.getNumSamples();) {
        int count = jmin(block, buffer.getNumSamples() - offset);
        if (loop && clock.playing) {
            if (clock.sample >= loopEnd) {
                ++transportPass;
                clock.sample = loopStart;
                clock.reset = true;
            }
            count = (int) jmin<int64>(count, loopEnd - clock.sample);
        }
        clock.outputPass = 0;
        if (clock.playing && presentationTime > 0.) {
            clock.outputPass = transportPass.load();
            outputClock.publish(presentationTime + (offset + graphDelay.load()) / rate,
                    clock.sample * bpm / (rate * 60.), count / rate, bpm, clock.outputPass);
        }
        processSegment(buffer, offset, count, pool);
        offset += count;
    }
    position = clock.sample * bpm / (rate * 60);
}

}
