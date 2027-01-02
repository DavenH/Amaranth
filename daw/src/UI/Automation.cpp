#include "UI/Workspace.h"
#include "Hosting/Automation.h"
#include "Midi/ControlCurveView.h"

namespace Daw {

using namespace juce;
using Control = Amaranth::PresetMidiControl;
using Region = Amaranth::PresetMidiEditor::ControlRegion;

static PopupMenu parameterItems(const AudioProcessorParameterGroup& group,
        const std::function<void(String, String)>& choose) {
    PopupMenu menu;
    for (auto* node : group) {
        if (auto* child = node->getGroup()) {
            auto items = parameterItems(*child, choose);
            if (items.getNumItems()) {
                menu.addSubMenu(child->getName().isEmpty() ? String("Parameters") : child->getName(), items);
            }
        } else if (auto* parameter = node->getParameter()) {
            const auto id = automationId(*parameter);
            if (id.isEmpty()) {
                continue;
            }
            const auto name = parameterTitle(*parameter);
            menu.addItem(name, [choose, id, name] { choose(id, name); });
        }
    }
    return menu;
}

PopupMenu Workspace::pluginAutomationMenu(Tree track, Tree slot, double start, double length) {
    auto* instance = session.audio().plugin(slot["id"]);
    if (!instance) {
        return {};
    }
    auto items = parameterItems(instance->getParameterTree(),
            [safe = SafePointer<Workspace>(this), track, slot, start, length](String id, String name) {
        if (!safe || !slot.isAChildOf(safe->session.project())) {
            return;
        }
        if (pluginSlot(track, slot["id"]) != slot) {
            return;
        }
        const int lane = parameterLane(track, slot["id"], id);
        safe->insertClip(track, lane, start, length, object({ { "slotId", slot["id"] }, { "parameterId", id },
                { "name", automationLabel(name, slot["name"]) } }));
    });
    items.setLookAndFeel(&style);
    return items;
}

static void forEachPlugin(Tree track, const std::function<void(Tree, const String&)>& visit) {
    if (auto instrument = instrumentSlot(track); instrument.isValid()) {
        visit(instrument, {});
    }
    int index = 0;
    for (auto slot : effectSlots(track)) {
        ++index;
        if (slot.isValid()) {
            visit(slot, "FX " + String(index) + "  ");
        }
    }
}

PopupMenu Workspace::automationMenu(Tree track, double start, double length) {
    PopupMenu menu;
    if (!track.hasType("master")) {
        menu = controllerMenu([this, track, start, length](int controller) {
            insertClip(track, controller, start, length);
        }, -1, -1, track["audio"]);
    }
    menu.addSeparator();
    forEachPlugin(track, [&](Tree slot, const String& prefix) {
        auto items = pluginAutomationMenu(track, slot, start, length);
        if (items.getNumItems()) {
            menu.addSubMenu(prefix + slot["name"].toString(), items);
        }
    });
    if (!menu.getNumItems()) {
        menu.addItem(1, "No automatable parameters", false);
    }
    return menu;
}

void Workspace::Preview::refresh(Tree clip, double bpm) {
    const auto& source = clip[laneOf(clip) >= 0 ? "cc" : "notes"];
    const bool sameWindow = phrase.tempoBpm == bpm && length == (double) clip["lengthBeats"]
            && offset == (double) clip["offset"];
    if (sameWindow && events.getArray() == source.getArray()) {
        return;
    }
    auto updated = Daw::phrase(clip, bpm);
    if (!sameWindow || laneOf(clip) < 0) {
        automationImage = {};
    } else if (automationImage.isValid()) {
        const auto span = Amaranth::ControlCurve::changedSpan(phrase.controls, updated.controls,
                { 0., updated.durationSeconds });
        if (span) {
            const auto x = [&](double seconds) {
                return imageBounds.getX() + roundToInt(seconds * imageBounds.getWidth() / updated.durationSeconds);
            };
            const Range<int> columns(x(span->getStart()) - 3, x(span->getEnd()) + 3);
            dirtyColumns = dirtyColumns.isEmpty() ? columns : dirtyColumns.getUnionWith(columns);
        }
    }
    phrase = std::move(updated);
    events = source;
    length = clip["lengthBeats"];
    offset = clip["offset"];
}

void Workspace::refreshLanes(Tree root) {
    tracks.clear();
    std::vector<Lane> previousRows;
    previousRows.swap(rows);
    for (auto& [id, signal] : signals) {
        signal.index = -1;
    }
    std::map<String, Preview> old;
    old.swap(previews);
    const double bpm = root["tempo"];
    for (auto track : root) {
        std::map<int, Lane> lanes;
        if (track.hasType("track")) {
            tracks.push_back(track);
            lanes.emplace(-1, Lane { track, -1 });
            if (auto it = signals.find(track["id"].toString()); it != signals.end()) {
                it->second.index = (int) rows.size();
            }
        }
        for (auto item : track) {
            if (item.hasType("clip")) {
                const int controller = laneOf(item);
                auto& lane = lanes.try_emplace(controller, track, controller).first->second;
                const auto beats = Range<double>::withStartAndLength(item["startBeat"], item["lengthBeats"]);
                lane.end = jmax(lane.end, beats.getEnd());
                if (controller >= 0) {
                    lane.sources.push_back({ item, item["cc"], beats, item["offset"] });
                }
                if (isAudioClip(item)) {
                    continue;
                }
                const String id = item["id"];
                if (auto previous = old.extract(id)) {
                    previews.insert(std::move(previous));
                }
                previews[id].refresh(item, bpm);
            }
        }
        std::map<String, String> prefixes;
        if (!lanes.empty() && isParameterLane(lanes.rbegin()->first)) {
            forEachPlugin(track, [&](Tree slot, const String& prefix) {
                prefixes.emplace(slot["id"], prefix);
            });
        }
        for (auto& [controller, lane] : lanes) {
            lane.tempo = bpm;
            if (isParameterLane(controller)) {
                const auto source = lane.sources.front().clip;
                const auto it = prefixes.find(source["slotId"]);
                lane.parameterLabel = (it == prefixes.end() ? String("Missing  ") : it->second)
                        + clipLabel(source);
            }
            if (controller >= 0 && rows.size() < previousRows.size()) {
                auto& prior = previousRows[rows.size()];
                if (prior.track == track && prior.controller == controller && prior.tempo == bpm
                        && prior.sources == lane.sources) {
                    lane.values = std::move(prior.values);
                }
            }
            rows.push_back(std::move(lane));
        }
    }
    for (auto it = signals.begin(); it != signals.end();) {
        it = it->first != "master" && it->second.index < 0 ? signals.erase(it) : std::next(it);
    }
}

void Workspace::paintAutomationGrid(Graphics& g, Area visible) const {
    Graphics::ScopedSaveState save(g);
    const double step = gridStep();
    const int ticksPerBar = roundToInt(4. / step);
    const int first = (int) std::ceil(beatAt(visible.getX()) / step);
    const int last = (int) std::floor(beatAt(visible.getRight() - 1) / step);
    for (int tick = first; tick <= last; ++tick) {
        const bool bar = tick % ticksPerBar == 0;
        g.setColour(palette.grid.withAlpha(bar ? 0.14f : 0.06f));
        g.drawVerticalLine(xAt(tick * step), (float) visible.getY(), (float) visible.getBottom());
    }
    g.setColour(palette.grid.withAlpha(0.055f));
    for (int level = 1; level < 4; ++level) {
        g.drawHorizontalLine(visible.getY() + level * visible.getHeight() / 4,
                (float) visible.getX(), (float) visible.getRight());
    }
}

void Workspace::paintAutomationPreview(Graphics& g, Tree clip, Area bounds, Colour tint) {
    const auto visible = bounds.getIntersection(timeline.withTrimmedLeft(laneStart()));
    auto& cache = auditionScore.isValid() ? auditionPreviews : previews;
    const auto it = cache.find(clip["id"]);
    if (visible.isEmpty() || bounds.getWidth() <= 2 || it == cache.end()) {
        return;
    }
    paintAutomationGrid(g, visible);
    auto& preview = it->second;
    const auto relative = bounds - visible.getPosition();
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto pixels = (visible.withZeroOrigin().toFloat() * scale).toNearestInt();
    if (preview.imageBounds != relative || preview.imageScale != scale || preview.automationImage.getBounds() != pixels) {
        preview.imageBounds = relative;
        preview.imageScale = scale;
        preview.automationImage = Image(Image::ARGB, pixels.getWidth(), pixels.getHeight(), true);
        preview.dirtyColumns = { 0, visible.getWidth() };
    }
    if (preview.automationTint != tint) {
        preview.automationTint = tint;
        preview.dirtyColumns = { 0, visible.getWidth() };
    }
    // Match the roll's logical tessellation strips, then clear just those device pixels.
    const auto columns = Amaranth::ControlCurve::paintColumns(preview.dirtyColumns, visible.getWidth());
    preview.dirtyColumns = {};
    if (!columns.isEmpty()) {
        const auto dirty = pixels.withLeft(roundToInt(columns.getStart() * scale))
                .withRight(roundToInt(columns.getEnd() * scale));
        preview.automationImage.clear(dirty);
        Graphics layer(preview.automationImage);
        layer.reduceClipRegion(dirty);
        layer.addTransform(AffineTransform::scale(scale));
        Amaranth::MidiPatternMiniMap::paintControls(layer, preview.phrase, relative.toFloat(), laneOf(clip), tint);
    }
    g.drawImageTransformed(preview.automationImage, AffineTransform::scale(1.f / scale)
            .translated((float) visible.getX(), (float) visible.getY()));
    const auto& take = recorder.preview();
    if (clip != boundClip || take.empty()) {
        return;
    }
    const double perPixel = preview.phrase.durationSeconds / bounds.getWidth();
    const double from = (visible.getX() - bounds.getX()) * perPixel;
    const auto seconds = Range<double>::withStartAndLength(from, visible.getWidth() * perPixel);
    Graphics::ScopedSaveState clipTrace(g);
    g.reduceClipRegion(visible);
    g.setColour(palette.border);
    g.fillRect(visible.toFloat().withX((float) (bounds.getX() + take.front().timeSeconds / perPixel))
            .withRight((float) (bounds.getX() + take.back().timeSeconds / perPixel)));
    trace.paint(g, take, visible.toFloat(), seconds, false);
}

void Workspace::refreshAutomation(bool force) {
    const double start = boundClip["startBeat"];
    const double scale = 60. / boundTempo;
    const int lane = laneOf(boundClip);
    std::vector<Source> sources;
    if (lane >= 0) {
        roll->setAutomationLimit((availableClipRange(boundClip).getEnd() - start) * scale);
        sources.push_back({ boundClip, boundClip["cc"], { 0., boundLength }, -(double) boundClip["offset"] });
    } else {
        const auto window = Range<double>::withStartAndLength(start, boundLength);
        for (auto item : boundClip.getParent()) {
            if (!item.hasType("clip") || laneOf(item) < 0) {
                continue;
            }
            const auto extent = Range<double>::withStartAndLength(item["startBeat"], item["lengthBeats"]);
            if (window.intersects(extent)) {
                sources.push_back({ item, item["cc"], window.getIntersectionWith(extent) - start,
                        extent.getStart() - start - (double) item["offset"] });
            }
        }
    }
    if (!force && sources == automation) {
        return;
    }
    automation = std::move(sources);
    owners.clear();
    std::vector<Control> points;
    std::vector<Region> regions;
    for (size_t i = 0; i < automation.size(); ++i) {
        auto& source = automation[i];
        // A mouse edit refreshes the roll before the asynchronous arrangement
        // update. Both paths must see the same immutable event array.
        auto& preview = previews[source.clip["id"]];
        preview.refresh(source.clip, boundTempo);
        const auto& sequence = preview.phrase;
        if (lane >= 0) {
            recorder.bind(boundClip, sequence);
            recorder.setPlaybackPosition((displayPosition.beat - start) * scale);
            trace = {};
        }
        const auto bounds = source.beats;
        Region region { laneOf(source.clip), { bounds.getStart() * scale, bounds.getEnd() * scale },
                points.size(), 0, {}, {} };
        const double shift = ((double) source.clip["startBeat"] - start) * scale;
        for (size_t j = 0; j < sequence.controls.size(); ++j) {
            auto point = sequence.controls[j];
            point.timeSeconds += shift;
            if (point.timeSeconds < region.seconds.getStart() - 1.e-9 * scale) {
                if (!region.before || point.timeSeconds > region.before->timeSeconds) {
                    region.before = point;
                    source.precedingIndex = (int) j;
                }
            } else if (point.timeSeconds > region.seconds.getEnd() + 1.e-9 * scale) {
                if (!region.after || point.timeSeconds < region.after->timeSeconds) {
                    region.after = point;
                }
            } else {
                point.timeSeconds = region.seconds.clipValue(point.timeSeconds);
                points.push_back(point);
                owners.emplace_back(i, (int) j);
                ++region.count;
            }
        }
        regions.push_back(region);
    }
    roll->setControlRegions(std::move(points), std::move(regions), lane);
    if (!automation.empty() && editEmptyModulation) {
        // Keep the lane open after drawing the first point.
        showAutomation = true;
        editEmptyModulation = false;
    }
    controllers.setToggleState(automation.empty() ? editEmptyModulation : showAutomation, dontSendNotification);
    roll->setLaneVisibility(velocity.getToggleState(), controllers.getToggleState());
}

void Workspace::bendControl(size_t source, int index, const Amaranth::ControlBend& bend) {
    const auto& lane = automation[source];
    const int event = index < 0 ? lane.precedingIndex : owners[(size_t) index].second;
    auto patch = object({ { "index", event }, { "bend", writeBend(bend) } });
    send(object({ { "type", "editCCPoints" }, { "clipId", lane.clip["id"] },
            { "edits", Array<var> { patch } }, { "keepSelection", true } }));
    refreshAutomation(true);
}

void Workspace::pasteControls(size_t index, Range<double> range, const std::vector<Control>& points) {
    const auto& source = automation.at(index);
    if (source.clip["cc"].getArray() != source.events.getArray()) {
        refreshAutomation(true);
        return;
    }
    Array<var> events;
    if (const auto* current = source.events.getArray()) {
        for (const auto& event : *current) {
            const double t = ((double) event["beat"] + source.origin) * 60. / boundTempo;
            if (t < range.getStart() - 1.e-8 || t > range.getEnd() + 1.e-8) {
                events.add(event);
            }
        }
    }
    for (const auto& point : points) {
        events.add(controlEvent(point, jmax(0., point.timeSeconds * boundTempo / 60. - source.origin)));
    }
    send(object({ { "type", "setCCLane" }, { "clipId", source.clip["id"] },
            { "cc", std::move(events) }, { "keepSelection", true } }));
    refreshAutomation(true);
}

void Workspace::removeControls(const std::set<int>& indices) {
    // Linked placements publish to the same pattern. Remove their union once.
    struct Removal {
        Tree clip;
        std::vector<bool> points;
    };
    std::map<std::pair<bool, String>, Removal> removals;
    // The editor lists points by source. Resolve each placement once.
    for (auto it = indices.begin(); it != indices.end();) {
        const auto source = owners[(size_t) *it].first;
        const auto clip = automation[source].clip;
        // Another edit can publish a new array before the UI refreshes.
        if (clip["cc"].getArray() != automation[source].events.getArray()) {
            refreshAutomation(true);
            return;
        }
        const bool linked = clip.hasProperty("patternId");
        auto& removal = removals[{ linked, clip[linked ? "patternId" : "id"].toString() }];
        if (!removal.clip.isValid()) {
            removal.clip = clip;
            removal.points.resize((size_t) clip["cc"].size());
        }
        while (it != indices.end()) {
            const auto [placement, point] = owners[(size_t) *it];
            if (placement != source) {
                break;
            }
            removal.points[(size_t) point] = true;
            ++it;
        }
    }
    Array<var> commands;
    for (const auto& entry : removals) {
        const auto& removal = entry.second;
        const auto& events = *removal.clip["cc"].getArray();
        Array<var> retained;
        retained.ensureStorageAllocated(events.size());
        for (int i = 0; i < events.size(); ++i) {
            if (!removal.points[(size_t) i]) {
                retained.add(events.getReference(i));
            }
        }
        commands.add(object({ { "type", "setCCLane" }, { "clipId", removal.clip["id"] },
                { "cc", std::move(retained) } }));
    }
    send(object({ { "type", "batch" }, { "commands", commands }, { "keepSelection", true } }));
    refreshAutomation(true);
}

void Workspace::editControl(int index, const Control* point) {
    const double beat = point ? point->timeSeconds * boundTempo / 60. : 0.;
    const Source* target = nullptr;
    int eventIndex = -1;
    Range<double> gap(0., boundLength);
    if (isPositiveAndBelow(index, (int) owners.size())) {
        const auto [source, event] = owners[(size_t) index];
        target = &automation[source];
        eventIndex = event;
    } else if (point) {
        for (const auto& source : automation) {
            if (laneOf(source.clip) != point->controller) {
                continue;
            }
            if (source.beats.contains(beat) || (beat >= boundLength && source.beats.getEnd() == boundLength)) {
                target = &source;
                break;
            }
            if (source.beats.getEnd() <= beat) {
                gap.setStart(jmax(gap.getStart(), source.beats.getEnd()));
            } else {
                gap.setEnd(jmin(gap.getEnd(), source.beats.getStart()));
            }
        }
    }
    if (!target && !point) {
        return;
    }
    const double origin = target ? target->origin : gap.getStart();
    Array<var> events;
    if (target && target->events.isArray()) {
        events = *target->events.getArray();
    }
    if (point) {
        auto value = controlEvent(*point, jmax(0., beat - origin));
        events.set(eventIndex < 0 ? events.size() : eventIndex, value);
    } else {
        events.remove(eventIndex);
    }
    auto cmd = target ? object({ { "type", "setCCLane" }, { "clipId", target->clip["id"] } })
            : object({ { "type", "createAutomationClip" }, { "trackId", boundClip.getParent()["id"] },
                    { "controller", point->controller }, { "startBeat", (double) boundClip["startBeat"] + origin },
                    { "lengthBeats", gap.getLength() } });
    cmd.getDynamicObject()->setProperty("cc", events);
    if (target && target->clip == boundClip && beat > boundLength + 1.e-9) {
        const double limit = availableClipRange(boundClip).getEnd() - (double) boundClip["startBeat"];
        const double length = jmin(limit, 4. * std::ceil((beat - 1.e-9) / 4.));
        auto resize = object({ { "type", "resizeClip" }, { "clipId", boundId }, { "lengthBeats", length } });
        cmd = object({ { "type", "batch" }, { "commands", Array<var> { resize, cmd } } });
    }
    cmd.getDynamicObject()->setProperty("keepSelection", true);
    send(cmd);
    refreshAutomation(true);
}

}
