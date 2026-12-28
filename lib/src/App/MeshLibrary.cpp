#include <stdexcept>

#include "JuceHeader.h"
#include <Definitions.h>

#include "MeshLibrary.h"
#include "Doc/PresetJson.h"
#include "Doc/MeshLayerCodec.h"
#include "EditWatcher.h"
#include "SingletonRepo.h"
#include "../Curve/Mesh/Mesh.h"
#include "../Curve/Mesh/EnvelopeMesh.h"
#include "../Util/CommonEnums.h"
#include "../UI/IConsole.h"

namespace {
    uint64_t selectedSlotStamp(const MeshLibrary::LayerGroup& group) {
        return isPositiveAndBelow(group.current, group.size())
                ? group.layers[static_cast<std::size_t>(group.current)].mutationStamp : 0;
    }
}

MeshLibrary::ClipboardMesh::ClipboardMesh() :
        type    (CommonEnums::Null)
    ,   mesh    (std::make_unique<Mesh>())
    ,   envMesh (std::make_unique<EnvelopeMesh>(String())) {
}

MeshLibrary::ClipboardMesh::~ClipboardMesh() {
    mesh->destroy();
    envMesh->destroy();
}

MeshLibrary::MeshLibrary(SingletonRepo* repo) :
        SingletonAccessor(repo, "MeshLibrary")
    ,   clipboardMesh()
    ,   dummyGroup(TypeMesh)
    ,   dummyLayer() {
}

MeshLibrary::~MeshLibrary() {
    masterReference.clear();
    destroy();
}

MeshLibrary::ListenerSubscription::ListenerSubscription(MeshLibrary& library, Listener& listener) :
        library  (&library)
    ,   listener (&listener) {
}

MeshLibrary::ListenerSubscription::~ListenerSubscription() {
    if (auto* owner = library.get()) {
        owner->listeners.remove(listener);
    }
}

std::unique_ptr<MeshLibrary::ListenerSubscription> MeshLibrary::subscribe(Listener& listener) {
    jassert(!listeners.contains(&listener));
    auto subscription = std::unique_ptr<ListenerSubscription>(new ListenerSubscription(*this, listener));
    listeners.add(&listener);
    return subscription;
}

void MeshLibrary::notifyEffectiveMeshChanged(int groupId, Mesh* mesh, ChangeCause cause) {
    listeners.call([&](Listener& listener) { listener.effectiveMeshChanged(groupId, mesh, cause); });
}

void MeshLibrary::notifyLayerChanged(int group, int index, ChangeCause cause, int sourceGroup) {
    listeners.call([&](Listener& listener) { listener.layerChanged(group, index, cause, sourceGroup); });
}

void MeshLibrary::destroyLayer(Layer& layer, bool notifyEditWatcher) {
    if (layer.mesh != nullptr) {
        if (auto* envMesh = dynamic_cast<EnvelopeMesh*>(layer.mesh)) {
            DBG(String::formatted("MeshLibrary::destroyLayer deleting env mesh=%p name=%s verts=%d cubes=%d",
                                  envMesh,
                                  envMesh->getName().toRawUTF8(),
                                  envMesh->getNumVerts(),
                                  envMesh->getNumCubes()));
        }

        layer.mesh->destroy();
        delete layer.mesh;

        layer.mesh = nullptr;
    }

    if (layer.props != nullptr) {
        delete layer.props;
        layer.props = nullptr;
    }

    if (notifyEditWatcher) {
        getObj(EditWatcher).setHaveEditedWithoutUndo(true);
    }
}

void MeshLibrary::destroy() {
    ScopedLock sl(arrayLock);
    ++loadGeneration;

    for (auto& layerGroup : layerGroups) {
        for (auto& layer : layerGroup.layers) {
            destroyLayer(layer, false);
        }
    }

    layerGroups.clear();
}

void MeshLibrary::addGroup(int meshType) {
    ScopedLock sl(arrayLock);

    LayerGroup group(meshType);
    layerGroups.push_back(group);

    getObj(EditWatcher).setHaveEditedWithoutUndo(true);
}

void MeshLibrary::setGroupBindings(const GroupBindings& bindings) {
    groupBindings = bindings;
}

void MeshLibrary::stampSlots(LayerGroup& group, int first, int end) {
    for (int index = first; index < end; ++index) {
        group.layers[index].mutationStamp = ++slotMutationClock;
    }
}

void MeshLibrary::moveLayer(int groupId, int fromIndex, int toIndex) {
    {
        ScopedLock lock(arrayLock);
        if (!swapLayersLocked(groupId, fromIndex, toIndex)) {
            return;
        }
    }

    notifyLayerChanged(groupId, toIndex, ChangeCause::Content);
}

bool MeshLibrary::swapLayersLocked(int groupId, int fromIndex, int toIndex) {
    if (!isPositiveAndBelow(groupId, (int) layerGroups.size()) || fromIndex == toIndex) {
        return false;
    }
    LayerGroup& group = layerGroups[groupId];
    if (!MeshLayerCodec::canMutateLayers(group) || !isPositiveAndBelow(fromIndex, group.size())
            || !isPositiveAndBelow(toIndex, group.size())) {
        return false;
    }
    std::swap(group.layers[fromIndex], group.layers[toIndex]);
    stampSlots(group, fromIndex, fromIndex + 1);
    stampSlots(group, toIndex, toIndex + 1);
    return true;
}

MeshLibrary::LayerTarget MeshLibrary::moveDestination(const LayerTarget& source, bool up) const {
    ScopedLock lock(arrayLock);
    if (!matchesLayerTarget(source, true) || !MeshLayerCodec::canMutateLayers(layerGroups[source.group])) {
        return {};
    }
    const int next = source.layer + (up ? 1 : -1);
    return isPositiveAndBelow(next, layerGroups[source.group].size()) ? layerTargetLocked(source.group, next) : source;
}

MeshLibrary::LayerMoveResult MeshLibrary::moveCurrentLayer(const LayerTarget& source, bool up) {
    const auto destination = moveDestination(source, up);
    if (destination.group < 0) {
        return {};
    }
    if (destination.layer == source.layer) {
        return { LayerMoveResult::Status::Boundary, source };
    }
    if (!setCurrentIndex(source, destination)) {
        return {};
    }

    LayerTarget current;
    {
        ScopedLock lock(arrayLock);
        if (!matchesLayerTarget(source, false) || !matchesLayerTarget(destination, true)
                || !swapLayersLocked(source.group, source.layer, destination.layer)) {
            return {};
        }
        layerGroups[source.group].selected.clear();
        current = layerTargetLocked(source.group, destination.layer);
    }
    notifyLayerChanged(source.group, destination.layer, ChangeCause::Reorder);
    return { LayerMoveResult::Status::Moved, current };
}

MeshLibrary::LayerGroup& MeshLibrary::getLayerGroup(int group) {
    if (group == CommonEnums::Null || group >= layerGroups.size()) {
        return dummyGroup;
    }

    return layerGroups[group];
}

bool MeshLibrary::addLayer(int groupId) {
    return addLayer(groupId, nullptr, {}).accepted;
}

MeshLibrary::LayerMutation MeshLibrary::addLayer(const LayerTarget& context, const LayerPrepared& prepared) {
    return addLayer(context.group, &context, prepared);
}

bool MeshLibrary::isLayerMutationCurrent(const LayerMutation& mutation) const {
    const ScopedLock lock(arrayLock);
    return mutation.accepted && matchesLayerTarget(mutation.affected, false);
}

MeshLibrary::LayerMutation MeshLibrary::addLayer(int groupId, const LayerTarget* context, const LayerPrepared& prepared) {
    LayerMutation result;
    int index;
    ChangeCause cause;
    {
        ScopedLock lock(arrayLock);
        LayerGroup& group = getLayerGroup(groupId);
        if (!isPositiveAndBelow(groupId, getNumGroups()) || !MeshLayerCodec::canMutateLayers(group)
                || (context != nullptr && !matchesLayerTarget(*context, true))) {
            return {};
        }
        const auto previousSlot = selectedSlotStamp(group);
        const int previousIndex = group.current;
        group.layers.push_back(instantiateLayer(nullptr, group.meshType));
        stampSlots(group, group.size() - 1, group.size());
        cause = previousIndex != group.current || previousSlot != selectedSlotStamp(group)
                ? ChangeCause::Selection : ChangeCause::EmptyAppend;
        index = group.layers.size() - 1;
        result = { true, false, layerTargetLocked(groupId, index), layerTargetLocked(groupId, group.current) };
    }
    if (prepared) {
        prepared(result);
    }
    if (!isLayerMutationCurrent(result)) {
        return result;
    }
    if (context != nullptr) {
        cause = ChangeCause::PreparedMembership;
    }
    listeners.call([&](Listener& listener) { listener.layerAdded(groupId, index, cause); });
    Mesh* effectiveMesh;
    {
        const ScopedLock lock(arrayLock);
        if (!isLayerMutationCurrent(result) || (context != nullptr && !matchesLayerTarget(result.current, true))) {
            return result;
        }
        const auto& group = layerGroups[groupId];
        effectiveMesh = group.previewMesh != nullptr ? group.previewMesh : group.getCurrentMesh();
    }
    notifyEffectiveMeshChanged(groupId, effectiveMesh, cause);
    return result;
}

void MeshLibrary::setCurrentMesh(int groupId, Mesh* mesh) {
    replaceCurrentMesh(groupId, mesh, nullptr);
}

MeshLibrary::MeshReplacement MeshLibrary::replaceCurrentMesh(const LayerTarget& target, Mesh* mesh) {
    return replaceCurrentMesh(target.group, mesh, &target);
}

MeshLibrary::MeshReplacement MeshLibrary::replaceCurrentMesh(
        const LayerTarget& target, Mesh* mesh, const ReplacementPrepared& prepared) {
    return replaceCurrentMesh(target.group, mesh, &target, prepared);
}

MeshLibrary::MeshReplacement MeshLibrary::replaceCurrentMesh(
        int groupId, Mesh* mesh, const LayerTarget* target, const ReplacementPrepared& prepared) {
    Mesh* oldEffectiveMesh = nullptr;
    Mesh* newEffectiveMesh = nullptr;
    MeshReplacement result;

    {
        ScopedLock sl(arrayLock);

        LayerGroup& group = getLayerGroup(groupId);
        if (!canMutateLayers(groupId) || !isPositiveAndBelow(group.current, group.size())
                || (target != nullptr && !matchesLayerTarget(*target, true))) {
            return {};
        }
        oldEffectiveMesh = group.previewMesh != nullptr ? group.previewMesh : group.getCurrentMesh();
        auto& layer = group.layers[group.current];
        result.retired = layer.mesh != mesh ? layer.mesh : nullptr;
        layer.mesh = mesh;
        if (target != nullptr) {
            group.previewMesh = nullptr;
        }
        // Quarantine describes the imported encoding, not an explicit typed replacement.
        layer.availability = Availability::Available;
        layer.safeForGuidePreparation = mesh != nullptr;
        layer.rejectedJSON = juce::var();
        stampSlots(group, group.current, group.current + 1);
        newEffectiveMesh = group.previewMesh != nullptr ? group.previewMesh : group.getCurrentMesh();
        result.accepted = true;
        result.currentTarget = layerTargetLocked(groupId, group.current);
    }

    if (prepared) {
        prepared(result);
    }
    if (oldEffectiveMesh != newEffectiveMesh) {
        ChangeCause cause = target != nullptr ? ChangeCause::Replacement : ChangeCause::Content;
        if (prepared) {
            const ScopedLock model(arrayLock);
            if (!matchesLayerTarget(result.currentTarget, true)) {
                return result;
            }
            const auto& group = layerGroups[groupId];
            newEffectiveMesh = group.previewMesh != nullptr ? group.previewMesh : group.getCurrentMesh();
            cause = ChangeCause::PreparedContent;
        }
        notifyEffectiveMeshChanged(groupId, newEffectiveMesh, cause);
    }
    return result;
}

MeshLibrary::LayerTarget MeshLibrary::stampCurrentMesh(const LayerTarget& target) {
    const ScopedLock model(arrayLock);
    if (!matchesLayerTarget(target, true) || !canMutateLayers(target.group)) {
        return {};
    }
    auto& group = layerGroups[target.group];
    stampSlots(group, target.layer, target.layer + 1);
    return layerTargetLocked(target.group, target.layer);
}

bool MeshLibrary::publishCurrentMeshContent(const LayerTarget& target, ChangeCause cause) {
    Mesh* mesh = nullptr;
    {
        const ScopedLock model(arrayLock);
        if (!matchesLayerTarget(target, true)) {
            return false;
        }
        const auto& group = layerGroups[target.group];
        mesh = group.previewMesh != nullptr ? group.previewMesh : group.getCurrentMesh();
    }
    notifyEffectiveMeshChanged(target.group, mesh, cause);
    return true;
}

void MeshLibrary::beginPreviewMesh(int groupId, Mesh* mesh) {
    changePreviewMesh(groupId, mesh, nullptr, nullptr, false);
}

void MeshLibrary::endPreviewMesh(int groupId) {
    changePreviewMesh(groupId, nullptr, nullptr, nullptr, true);
}

bool MeshLibrary::beginPreviewMesh(const LayerTarget& target, Mesh* borrowedMesh) {
    return changePreviewMesh(target.group, borrowedMesh, &target, nullptr, false);
}

bool MeshLibrary::endPreviewMesh(const LayerTarget& target, Mesh* expectedPreview) {
    return changePreviewMesh(target.group, nullptr, &target, expectedPreview, true);
}

bool MeshLibrary::changePreviewMesh(int groupId, Mesh* mesh, const LayerTarget* target, Mesh* expected, bool ending) {
    Mesh* oldEffectiveMesh = nullptr;
    Mesh* newEffectiveMesh = nullptr;

    {
        ScopedLock sl(arrayLock);

        if (!isPositiveAndBelow(groupId, getNumGroups())) {
            return false;
        }
        LayerGroup& group = getLayerGroup(groupId);
        if (target != nullptr && (ending
                ? target->generation != loadGeneration || group.previewMesh != expected
                : !matchesLayerTarget(*target, true))) {
            return false;
        }
        oldEffectiveMesh = group.previewMesh != nullptr ? group.previewMesh : group.getCurrentMesh();
        group.previewMesh = mesh;
        newEffectiveMesh = group.previewMesh != nullptr ? group.previewMesh : group.getCurrentMesh();
    }

    if (oldEffectiveMesh != newEffectiveMesh) {
        notifyEffectiveMeshChanged(groupId, newEffectiveMesh, ChangeCause::Preview);
    }
    return true;
}

void MeshLibrary::setCurrentIndex(int groupId, int layerIndex) {
    setCurrentIndex(groupId, layerIndex, nullptr, nullptr, false);
}

MeshLibrary::LayerTarget MeshLibrary::layerTargetLocked(int group, int index) const {
    if (!isPositiveAndBelow(group, getNumGroups()) || !isPositiveAndBelow(index, layerGroups[group].size())) {
        return {};
    }
    return { loadGeneration, layerGroups[group].layers[static_cast<std::size_t>(index)].mutationStamp, group, index };
}

MeshLibrary::LayerTarget MeshLibrary::currentLayerTarget(int group) const {
    const ScopedLock lock(arrayLock);
    return isPositiveAndBelow(group, getNumGroups()) ? layerTargetLocked(group, layerGroups[group].current) : LayerTarget {};
}

bool MeshLibrary::matchesLayerTarget(const LayerTarget& target, bool current) const {
    const auto actual = layerTargetLocked(target.group, target.layer);
    return target.group >= 0 && actual.group == target.group && actual.generation == target.generation
            && actual.slot == target.slot && (!current || layerGroups[target.group].current == target.layer);
}

bool MeshLibrary::isLayerTarget(const LayerTarget& target) const {
    const ScopedLock lock(arrayLock);
    return matchesLayerTarget(target, false);
}

bool MeshLibrary::isCurrentLayerTarget(const LayerTarget& target) const {
    const ScopedLock lock(arrayLock);
    return matchesLayerTarget(target, true);
}

bool MeshLibrary::isCurrentEditableMesh(const LayerTarget& target, const Mesh* expected) const {
    if (expected == nullptr) {
        return false;
    }
    const ScopedLock lock(arrayLock);
    if (!matchesLayerTarget(target, true)) {
        return false;
    }
    const auto& group = layerGroups[static_cast<std::size_t>(target.group)];
    return group.layers[static_cast<std::size_t>(target.layer)].mesh == expected
            && (group.previewMesh == nullptr || group.previewMesh == expected);
}

MeshLibrary::LayerTarget MeshLibrary::layerTarget(const LayerTarget& context, int index) const {
    const ScopedLock lock(arrayLock);
    return matchesLayerTarget(context, true) ? layerTargetLocked(context.group, index) : LayerTarget {};
}

bool MeshLibrary::setCurrentIndex(const LayerTarget& context, const LayerTarget& destination, bool clearSelected) {
    return setCurrentIndex(destination.group, destination.layer, &context, &destination, clearSelected);
}

bool MeshLibrary::setCurrentIndex(int groupId, int layerIndex, const LayerTarget* context,
                                 const LayerTarget* destination, bool clearSelected) {
    Mesh* oldEffectiveMesh = nullptr;
    Mesh* newEffectiveMesh = nullptr;

    {
        ScopedLock sl(arrayLock);

        if (!isPositiveAndBelow(groupId, getNumGroups())) {
            return false;
        }
        LayerGroup& group = layerGroups[groupId];
        if (!isPositiveAndBelow(layerIndex, group.size()) || (context == nullptr && group.current == layerIndex)) {
            return false;
        }
        if (context != nullptr && (context->group != groupId || !matchesLayerTarget(*context, true)
                || destination == nullptr || !matchesLayerTarget(*destination, false))) {
            return false;
        }
        if (clearSelected) {
            group.selected.clear();
        }

        oldEffectiveMesh = group.previewMesh != nullptr ? group.previewMesh : group.getCurrentMesh();
        group.current = layerIndex;
        newEffectiveMesh = group.previewMesh != nullptr ? group.previewMesh : group.getCurrentMesh();
    }

    notifyLayerChanged(groupId, layerIndex, ChangeCause::Selection);

    if (oldEffectiveMesh != newEffectiveMesh) {
        notifyEffectiveMeshChanged(groupId, newEffectiveMesh, ChangeCause::Selection);
    }
    return true;
}

MeshLibrary::Layer& MeshLibrary::getCurrentLayer(int groupId) {
    LayerGroup& group = getLayerGroup(groupId);

    if (isPositiveAndBelow(group.current, (int) group.layers.size())) {
        return group.layers[group.current];
    }

    return dummyLayer;
}

Mesh* MeshLibrary::getEffectiveMesh(int groupId) {
    LayerGroup& group = getLayerGroup(groupId);
    return group.previewMesh != nullptr ? group.previewMesh : getCurrentLayer(groupId).mesh;
}

void MeshLibrary::copyToClipboard(Mesh* mesh, int type) {
    const ScopedLock model(arrayLock);
    if (mesh == nullptr) {
        return;
    }
    EnvelopeMesh* envMesh;
    if ((envMesh = dynamic_cast<EnvelopeMesh*>(mesh)) != nullptr) {
        clipboardMesh.envMesh->deepCopy(envMesh);
        clipboardMesh.source = clipboardMesh.envMesh.get();
    } else {
        clipboardMesh.mesh->deepCopy(mesh);
        clipboardMesh.source = clipboardMesh.mesh.get();
    }

    clipboardMesh.type = type;
    ++clipboardMesh.revision;
}

bool MeshLibrary::canPasteTo(int type) const {
    const ScopedLock model(arrayLock);
    return type == clipboardMesh.type;
}

MeshLibrary::ClipboardState MeshLibrary::clipboardState(int type) const {
    const ScopedLock model(arrayLock);
    const Mesh* source = clipboardMesh.source;
    const auto status = source == nullptr || source->getNumVerts() == 0 ? ClipboardState::Status::Empty
            : canPasteTo(type) ? ClipboardState::Status::Ready : ClipboardState::Status::Incompatible;
    return { status, clipboardMesh.revision };
}

void MeshLibrary::pasteFromClipboardTo(Mesh* mesh, int type) {
    const ScopedLock model(arrayLock);
    const auto status = clipboardState(type).status;
    if (status == ClipboardState::Status::Empty) {
        showConsoleMsg("Clipboard's mesh is empty.");
        return;
    }
    if (status == ClipboardState::Status::Ready) {
        mesh->deepCopy(clipboardMesh.source);

        // anything to change about guide curves here?
    } else {
        showConsoleMsg("Cannot paste between incompatible mesh types");
    }
}

bool MeshLibrary::canMutateLayers(int groupId) const {
    const ScopedLock lock(arrayLock);
    return isPositiveAndBelow(groupId, static_cast<int>(layerGroups.size()))
            && MeshLayerCodec::canMutateLayers(layerGroups[groupId]);
}

bool MeshLibrary::isScratchChannelActive(int channel) const {
    const ScopedLock lock(arrayLock);
    if (!isPositiveAndBelow(groupBindings.scratch, getNumGroups())) {
        return false;
    }
    const auto& group = layerGroups[static_cast<std::size_t>(groupBindings.scratch)];
    if (!isPositiveAndBelow(channel, group.size())) {
        return false;
    }
    const auto* properties = group.layers[static_cast<std::size_t>(channel)].props;
    return properties != nullptr && properties->active;
}

Vertex* MeshLibrary::resolveVertexTarget(const LayerTarget& target, int index, const Vertex* expected) const {
    const ScopedLock lock(arrayLock);
    if (!isLayerTarget(target)) {
        return nullptr;
    }
    auto* mesh = layerGroups[static_cast<std::size_t>(target.group)].layers[static_cast<std::size_t>(target.layer)].mesh;
    if (mesh == nullptr || !isPositiveAndBelow(index, mesh->getNumVerts())) {
        return nullptr;
    }
    auto* vertex = mesh->getVerts()[static_cast<std::size_t>(index)];
    return vertex == expected ? vertex : nullptr;
}

bool MeshLibrary::removeLayerKeepingOne(int groupId, int layer) {
    return removeLayerKeepingOne(groupId, layer, nullptr, {}).resetLast;
}

MeshLibrary::LayerMutation MeshLibrary::removeLayerKeepingOne(const LayerTarget& context, const LayerPrepared& prepared) {
    return removeLayerKeepingOne(context.group, context.layer, &context, prepared);
}

MeshLibrary::LayerMutation MeshLibrary::removeLayerKeepingOne(
        int groupId, int layer, const LayerTarget* context, const LayerPrepared& prepared) {
    LayerMutation result;
    ChangeCause cause { ChangeCause::Content };
    {
        ScopedLock lock(arrayLock);
        LayerGroup& group = getLayerGroup(groupId);
        if (!canMutateLayers(groupId) || !isPositiveAndBelow(layer, group.size())
                || (context != nullptr && !matchesLayerTarget(*context, true))) {
            return {};
        }
        if (group.layers.size() == 1) {
            auto replacement = instantiateLayer(nullptr, group.meshType);
            destroyLayer(group.layers.front());
            group.layers.front() = replacement;
            stampSlots(group, 0, 1);
            result.resetLast = true;
        } else {
            const auto previousSlot = selectedSlotStamp(group);
            const int previousIndex = group.current;
            destroyLayer(group.layers[layer]);
            group.layers.erase(group.layers.begin() + layer);
            group.current = jmin(group.current, group.size() - 1);
            stampSlots(group, layer, group.size());
            cause = previousIndex != group.current || previousSlot != selectedSlotStamp(group)
                    ? ChangeCause::Selection : ChangeCause::Content;
        }
        result.accepted = true;
        result.current = layerTargetLocked(groupId, group.current);
        result.affected = result.current;
    }
    if (prepared) {
        prepared(result);
    }
    if (!isLayerMutationCurrent(result)) {
        return result;
    }
    if (context != nullptr) {
        cause = ChangeCause::PreparedMembership;
    }
    if (!result.resetLast) {
        listeners.call([&](Listener& listener) { listener.layerRemoved(groupId, layer, cause); });
    }
    if (context != nullptr && isLayerMutationCurrent(result) && isCurrentLayerTarget(result.current)) {
        notifyLayerChanged(groupId, layer, cause);
    }
    return result;
}

MeshLibrary::Layer MeshLibrary::instantiateLayer(XmlElement* layerElem, int meshType) {
    Layer layer{};

    switch (meshType) {
        case TypeMesh:
            layer.mesh = new Mesh();
            layer.props = new Properties();
            break;

        case TypeMesh2D:
            layer.mesh = new Mesh();
            layer.props = nullptr;
            break;

        case TypeEnvelope:
            layer.mesh = new EnvelopeMesh(String());
            layer.props = new EnvProps();
            break;

        default: {
            throw std::runtime_error("Unsupported mesh type");
        }
    }

    if (layerElem != nullptr) {
        layer.mesh->readXML(layerElem);

        if (layer.props != nullptr) {
            layer.props->readXML(layerElem);
        }
    }

    return layer;
}

void MeshLibrary::writeXML(XmlElement* element) const {
    auto repoElem = std::make_unique<XmlElement>("MeshLibrary");

    ScopedLock sl(arrayLock);

    for (const auto& layerGroup : layerGroups) {
        if (layerGroup.availability == Availability::Quarantined) {
            throw std::runtime_error("Cannot export quarantined JSON mesh group as XML");
        }
        auto* groupElem = repoElem->createNewChildElement("Group");
        groupElem->setAttribute("mesh-type", layerGroup.meshType);

        for (const auto& layer : layerGroup.layers) {
            auto* layerElem = groupElem->createNewChildElement("Layer");
            MeshLayerCodec::writeXML(layer, *layerElem);
        }
    }

    element->addChildElement(repoElem.release());
}

bool MeshLibrary::readXML(const XmlElement* element) {
    XmlElement* repoElem = element->getChildByName("MeshLibrary");
    vector<Mesh*> effectiveMeshes;

    if (repoElem == nullptr) {
        return false;
    }

    {
        ScopedLock sl(arrayLock);

        destroy();
        layerGroups.clear();

        for(auto groupElem : repoElem->getChildWithTagNameIterator("Group")) {
            LayerGroup group(groupElem->getIntAttribute("mesh-type", TypeMesh));

            for(auto layerElem : groupElem->getChildWithTagNameIterator("Layer")) {
                Layer layer = instantiateLayer(layerElem, group.meshType);
                group.layers.push_back(layer);
            }

            layerGroups.push_back(group);
        }

        for (int i = 0; i < (int) layerGroups.size(); ++i) {
            stampSlots(layerGroups[i], 0, layerGroups[i].size());
            effectiveMeshes.emplace_back(layerGroups[i].getCurrentMesh());
        }
        rebuildLayerDependencies(groupBindings.scratch);
        rebuildLayerDependencies(groupBindings.guideCurve);
    }

    for (int i = 0; i < (int) layerGroups.size(); ++i) {
        listeners.call(&Listener::layerGroupAdded, i);
        notifyEffectiveMeshChanged(i, effectiveMeshes[i]);
    }

    return true;
}

var MeshLibrary::writeJSON() const {
    auto json = PresetJson::object();
    Array<var> groups;

    ScopedLock sl(arrayLock);

    for (const auto& layerGroup : layerGroups) {
        groups.add(MeshLayerCodec::writeGroupJSON(layerGroup));
    }

    json->setProperty("groups", var(groups));

    return PresetJson::toVar(json);
}

bool MeshLibrary::readJSON(const var& object) {
    const Array<var>* groups = PresetJson::getArray(PresetJson::property(object, "groups"));
    vector<Mesh*> effectiveMeshes;

    if (groups == nullptr) {
        return false;
    }

    {
        ScopedLock sl(arrayLock);

        destroy();
        layerGroups.clear();

        for (int index = 0; index < groups->size(); ++index) {
            layerGroups.push_back(MeshLayerCodec::readGroupJSON(
                    *this, groups->getReference(index), index == groupBindings.guideCurve));
        }

        for (int i = 0; i < (int) layerGroups.size(); ++i) {
            stampSlots(layerGroups[i], 0, layerGroups[i].size());
            effectiveMeshes.emplace_back(layerGroups[i].getCurrentMesh());
        }
        rebuildLayerDependencies(groupBindings.scratch);
        rebuildLayerDependencies(groupBindings.guideCurve);
    }

    for (int i = 0; i < (int) layerGroups.size(); ++i) {
        listeners.call(&Listener::layerGroupAdded, i);
        notifyEffectiveMeshChanged(i, effectiveMeshes[i]);
    }

    return true;
}

MeshLibrary::Properties::Properties() {
    active = true;
    range = 0.5f;
    pan.setValueDirect(0.5f);

    smoothedParameters.emplace_back(&pan);
    smoothedParameters.emplace_back(&fineTune);

    for(auto& p : pos) {
        smoothedParameters.emplace_back(&p.time);
        smoothedParameters.emplace_back(&p.red);
        smoothedParameters.emplace_back(&p.blue);
    }
}

MeshLibrary::EnvProps::EnvProps() :
        dynamic     (false)
    ,   tempoSync   (false)
    ,   global      (false)
    ,   logarithmic (false)
    ,   scale       (1)
    ,   tempoScale  (1.f) {
}

bool MeshLibrary::Properties::readXML(const XmlElement* layerElem) {
    active      = layerElem->getBoolAttribute("active", active);
    gain        = layerElem->getDoubleAttribute("gain", gain);
    mode        = layerElem->getIntAttribute("mode", mode);
    range       = layerElem->getDoubleAttribute("range", range);
    scratchChan = layerElem->getIntAttribute("scratch-chan", scratchChan);

    fineTune.setValueDirect(layerElem->getDoubleAttribute("fine-tune", fineTune.getTargetValue()));
    pan.setValueDirect(layerElem->getDoubleAttribute("pan", pan.getTargetValue()));

    return true;
}

bool MeshLibrary::EnvProps::readXML(const XmlElement* layerElem) {
    Properties::readXML(layerElem);

    dynamic     = layerElem->getBoolAttribute("dynamic", dynamic);
    global      = layerElem->getBoolAttribute("global", global);
    logarithmic = layerElem->getBoolAttribute("logarithmic", logarithmic);
    scale       = layerElem->getIntAttribute("scale", scale);
    tempoSync   = layerElem->getBoolAttribute("tempo-sync", tempoSync);

    return true;
}

void MeshLibrary::Properties::writeXML(XmlElement* layerElem) const {
    layerElem->setAttribute("active", active);
    layerElem->setAttribute("gain", gain);
    layerElem->setAttribute("range", range);
    layerElem->setAttribute("mode", mode);
    layerElem->setAttribute("scratch-chan", scratchChan);

    layerElem->setAttribute("fine-tune", fineTune.getTargetValue());
    layerElem->setAttribute("pan", pan.getTargetValue());
}

var MeshLibrary::Properties::writeJSON() const {
    auto json = PresetJson::object();

    json->setProperty("active", active);
    json->setProperty("gain", gain);
    json->setProperty("range", range);
    json->setProperty("mode", mode);
    json->setProperty("scratchChannel", scratchChan);
    json->setProperty("fineTune", fineTune.getTargetValue());
    json->setProperty("pan", pan.getTargetValue());

    return PresetJson::toVar(json);
}

bool MeshLibrary::Properties::readJSON(const var& object) {
    if (PresetJson::getObject(object) == nullptr) {
        return false;
    }

    active = PresetJson::boolProperty(object, "active", active);
    gain = PresetJson::doubleProperty(object, "gain", gain);
    range = PresetJson::doubleProperty(object, "range", range);
    mode = PresetJson::intProperty(object, "mode", mode);
    scratchChan = PresetJson::intProperty(object, "scratchChannel", scratchChan);

    fineTune.setValueDirect(PresetJson::doubleProperty(object, "fineTune", fineTune.getTargetValue()));
    pan.setValueDirect(PresetJson::doubleProperty(object, "pan", pan.getTargetValue()));

    return true;
}

void MeshLibrary::Properties::setDimValue(int index, int dim, float value) {
    if(dim == Vertex::Time) {
        pos[index][dim].setValueDirect(value);
    } else {
        pos[index][dim].setTargetValue(value);
    }
}

void MeshLibrary::Properties::updateSmoothedParameters(int sampleCount44k) {
    for(auto* p : smoothedParameters) {
        p->update(sampleCount44k);
    }
}

void MeshLibrary::Properties::updateToTarget(int voiceIndex) {
    pos[voiceIndex].time.updateToTarget();
    pos[voiceIndex].red.updateToTarget();
    pos[voiceIndex].blue.updateToTarget();
}

void MeshLibrary::Properties::updateParameterSmoothing(bool smooth) {
    for(auto* p : smoothedParameters) {
        p->setSmoothingActivity(smooth);
    }
    if(smooth) {
        for(auto* p : smoothedParameters) {
            p->updateToTarget();
        }
    }
}

void MeshLibrary::EnvProps::writeXML(XmlElement* layerElem) const {
    Properties::writeXML(layerElem);

    layerElem->setAttribute("dynamic", dynamic);
    layerElem->setAttribute("tempo-sync", tempoSync);
    layerElem->setAttribute("global", global);
    layerElem->setAttribute("logarithmic", logarithmic);
    layerElem->setAttribute("scale", scale);
}

var MeshLibrary::EnvProps::writeJSON() const {
    auto jsonValue = Properties::writeJSON();
    auto* json = PresetJson::getObject(jsonValue);

    if (json == nullptr) {
        return {};
    }

    json->setProperty("dynamic", dynamic);
    json->setProperty("tempoSync", tempoSync);
    json->setProperty("global", global);
    json->setProperty("logarithmic", logarithmic);
    json->setProperty("scale", scale);

    return jsonValue;
}

bool MeshLibrary::EnvProps::readJSON(const var& object) {
    if (!Properties::readJSON(object)) {
        return false;
    }

    dynamic = PresetJson::boolProperty(object, "dynamic", dynamic);
    tempoSync = PresetJson::boolProperty(object, "tempoSync", tempoSync);
    global = PresetJson::boolProperty(object, "global", global);
    logarithmic = PresetJson::boolProperty(object, "logarithmic", logarithmic);
    scale = PresetJson::intProperty(object, "scale", scale);

    return true;
}

bool MeshLibrary::Layer::hasActiveCrossSection() const {
    return props->active && mesh->hasEnoughCubesForCrossSection();
}

bool MeshLibrary::hasAnyValidLayers(int groupId, int* layerVisits) {
    const ScopedLock lock(arrayLock);
    const auto& group = getLayerGroup(groupId);
    int visited = 0;
    bool found = false;
    for (const auto& layer : group.layers) {
        ++visited;
        if (layer.hasActiveCrossSection()) {
            found = true;
            break;
        }
    }
    if (layerVisits != nullptr) {
        *layerVisits = visited;
    }
    return found;
}

int MeshLibrary::countActiveLayers(int groupId, int* layerVisits) {
    const ScopedLock lock(arrayLock);
    const auto& group = getLayerGroup(groupId);
    int count = 0;
    for (const auto& layer : group.layers) {
        if (layer.hasActiveCrossSection()) {
            ++count;
        }
    }
    if (layerVisits != nullptr) {
        *layerVisits = group.size();
    }
    return count;
}

MeshLibrary::EnvProps* MeshLibrary::getEnvProps(int group, int index) {
    return dynamic_cast<EnvProps*>(getProps(group, index));
}

EnvelopeMesh* MeshLibrary::getEnvMesh(int group, int index) {
    return dynamic_cast<EnvelopeMesh*>(getMesh(group, index));
}

EnvelopeMesh* MeshLibrary::getCurrentEnvMesh(int group) {
    return dynamic_cast<EnvelopeMesh*>(getCurrentMesh(group));
}

int MeshLibrary::guideReferenceAfterRemoval(int channel, int removedIndex) {
    if (removedIndex < 0) {
        return channel;
    }
    if (channel == removedIndex) {
        return -1;
    }
    return channel > removedIndex ? channel - 1 : channel;
}

bool MeshLibrary::layerRemoved(int layerGroup, int index) {
    const ScopedLock lock(arrayLock);
    bool changed = false;

    if (layerGroup == groupBindings.guideCurve && index >= 0
            && isPositiveAndBelow(layerGroup, getNumGroups())
            && !layerGroups[layerGroup].layers.empty()
            && MeshLayerCodec::canMutateLayers(layerGroups[layerGroup])) {
        for (auto& group : layerGroups) {
            for (auto& layer : group.layers) {
                for (auto* cube : layer.mesh->getCubes()) {
                    for (int k = Vertex::Time; k <= Vertex::Curve; ++k) {
                        char& chan = cube->guideCurveAt(k);

                        const int after = guideReferenceAfterRemoval(chan, index);
                        changed = changed || after != chan;
                        chan = static_cast<char>(after);
                    }
                }
                changed = MeshLayerCodec::remapRejectedGuideReferences(layer, group.meshType, index) || changed;
            }
        }
    }

    return changed;
}

bool MeshLibrary::layerChanged(int layerGroup, int index) {
    return layerChanged(layerGroup, index, ChangeCause::Content, -1);
}

bool MeshLibrary::layerChanged(int layerGroup, int index, ChangeCause cause, int sourceGroup) {
    rebuildLayerDependencies(layerGroup);
    notifyLayerChanged(layerGroup, index, cause, sourceGroup);
    return false;
}

void MeshLibrary::scratchRoutingChanged(int sourceGroup, int channel) {
    layerChanged(groupBindings.scratch, channel, ChangeCause::ScratchRoute, sourceGroup);
}

void MeshLibrary::rebuildLayerDependencies(int layerGroup) {
    const ScopedLock lock(arrayLock);
    if (!isPositiveAndBelow(layerGroup, getNumGroups())) {
        return;
    }
    LayerGroup& srcGroup = layerGroups[layerGroup];

    if (layerGroup == groupBindings.scratch || layerGroup == groupBindings.guideCurve) {
        ++dependencyRebuilds;
    }
    if (layerGroup == groupBindings.scratch) {
        srcGroup.sources.clear();

        for (int groupId : groupBindings.scratchSourceGroups) {
            if (!isPositiveAndBelow(groupId, (int) layerGroups.size())) {
                continue;
            }

            LayerGroup& group = layerGroups[groupId];

            for (int j = 0; j < group.size(); ++j) {
                if (group[j].props == nullptr) {
                    continue;
                }

                int chan = group[j].props->scratchChan;

                if (chan != CommonEnums::Null) {
                    srcGroup.sources[chan].add(groupId);
                }
            }
        }
    } else if (layerGroup == groupBindings.guideCurve) {
        srcGroup.sources.clear();

        for (int groupId : groupBindings.guideCurveSourceGroups) {
            if (groupId == groupBindings.guideCurve
                || !isPositiveAndBelow(groupId, (int) layerGroups.size())) {
                continue;
            }

            LayerGroup& group = layerGroups[groupId];

            for (int j = 0; j < group.size(); ++j) {
                if (group[j].mesh == nullptr) {
                    continue;
                }

                for(auto& cube : group[j].mesh->getCubes()) {
                    for (int d = 0; d <= Vertex::Curve; ++d) {
                        char& guideIndex = cube->guideCurveAt(d);

                        if (guideIndex >= 0) {
                            srcGroup.sources[guideIndex].add(groupId);
                        }
                    }
                }
            }
        }
    }
}

Array<int> MeshLibrary::getMeshTypesAffectedByCurrent(int layerGroup) {
    const ScopedLock lock(arrayLock);
    return isPositiveAndBelow(layerGroup, getNumGroups())
            ? getMeshTypesAffectedByLayer(layerGroup, layerGroups[layerGroup].current) : Array<int>();
}

Array<int> MeshLibrary::getMeshTypesAffectedByLayer(int layerGroup, int index) const {
    const ScopedLock lock(arrayLock);
    if (!isPositiveAndBelow(layerGroup, getNumGroups())) {
        return {};
    }
    const auto& sources = layerGroups[layerGroup].sources;
    const auto found = sources.find(index);
    return found != sources.end() ? found->second : Array<int>();
}

void MeshLibrary::updateSmoothedParameters(int voiceIndex, int numSamples44k) const {
    for(auto& group : layerGroups) {
        for(auto& layer : group.layers) {
            if(layer.props) {
                layer.props->pos[voiceIndex].update(numSamples44k);
            }
        }
    }
}

void MeshLibrary::updateAllSmoothedParamsToTarget(int voiceIndex) const {
    for(auto& group : layerGroups) {
        for(auto& layer : group.layers) {
            if(layer.props) {
                layer.props->pos[voiceIndex].updateToTarget();
            }
        }
    }
}
