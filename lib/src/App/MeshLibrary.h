#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "SingletonAccessor.h"
#include "Doc/Savable.h"
#include "../Obj/MorphPosition.h"
#include "../Util/CommonEnums.h"

using std::vector;
using std::map;

class Mesh;
class EnvelopeMesh;
class Vertex;

class MeshLibrary :
        public SingletonAccessor
    ,   public Savable {
public:
    enum {
        TypeMesh
    ,   TypeMesh2D
    ,   TypeEnvelope
    };

    /* ----------------------------------------------------------------------------- */

    // Causes annotate the original notification passes without changing their order.
    // ScratchRoute carries the edited source group; its layer group remains Scratch.
    // EmptyAppend certifies the factory's empty new layer and a retained selected slot.
    enum class ChangeCause { Content, Selection, ScratchRoute, EmptyAppend, Reorder, Preview, Replacement, LocalContent,
                             PreparedMembership, PreparedContent };

    struct LayerTarget {
        std::uint64_t generation {};
        std::uint64_t slot {};
        int group { -1 };
        int layer { -1 };
    };

    struct LayerMutation {
        bool accepted {};
        bool resetLast {};
        LayerTarget affected;
        LayerTarget current;
        explicit operator bool() const { return accepted; }
    };

    // Completes domain preparation outside the array gate before raw observers.
    // The callback is synchronous/nonthrowing; result targets precede publication.
    using LayerPrepared = std::function<void(const LayerMutation&)>;

    struct LayerMoveResult {
        enum class Status { Rejected, Boundary, Moved };
        Status status { Status::Rejected };
        LayerTarget currentTarget;
        explicit operator bool() const { return status != Status::Rejected; }
    };

    struct MeshReplacement {
        bool accepted {};
        Mesh* retired {};
        LayerTarget currentTarget;
        explicit operator bool() const { return accepted; }
    };

    // Ownership and slot identity are established before this synchronous hook.
    // Complete domain preparation outside the structural gate, before observers.
    using ReplacementPrepared = std::function<void(const MeshReplacement&)>;

    class Listener {
    public:
        virtual ~Listener() = default;

        virtual void layerGroupAdded(int layerGroup) {}
        virtual void layerGroupDeleted(int layerGroup) {}
        virtual void layerAdded(int layerGroup, int index) {}
        // Sent at the mutation boundary only when a slot is erased, with its original index.
        virtual void layerRemoved(int layerGroup, int index) {}
        virtual void layerAdded(int layerGroup, int index, ChangeCause cause) {
            layerAdded(layerGroup, index);
        }
        virtual void layerRemoved(int layerGroup, int index, ChangeCause cause) {
            layerRemoved(layerGroup, index);
        }
        virtual void layerChanged(int layerGroup, int index) {}
        virtual void effectiveMeshChanged(int layerGroup, Mesh* mesh) {}
        virtual void layerChanged(int layerGroup, int index, ChangeCause cause, int sourceGroup) {
            layerChanged(layerGroup, index);
        }
        virtual void effectiveMeshChanged(int layerGroup, Mesh* mesh, ChangeCause cause) {
            effectiveMeshChanged(layerGroup, mesh);
        }
        virtual void instantiateLayer(XmlElement* layerElem, int meshType) {}
    };

    // The listener owns its subscription and releases it during destruction.
    // The handle also tolerates library-first destruction. Registration,
    // notification and teardown retain the serialized control-thread lifecycle.
    class ListenerSubscription {
    public:
        ~ListenerSubscription();
        ListenerSubscription(const ListenerSubscription&) = delete;
        ListenerSubscription& operator=(const ListenerSubscription&) = delete;

    private:
        friend class MeshLibrary;
        ListenerSubscription(MeshLibrary& library, Listener& listener);

        juce::WeakReference<MeshLibrary> library;
        Listener* listener;
    };

    /* ----------------------------------------------------------------------------- */

    struct Properties : Savable {
        Properties();
        ~Properties() override = default;
        bool readXML(const XmlElement* element) override;
        void writeXML(XmlElement* element) const override;
        var writeJSON() const override;
        bool readJSON(const var& object) override;

        // this is the result of mod matrix value automation
        void setDimValue(int index, int dim, float value);
        virtual void updateSmoothedParameters(int sampleCount44k);
        void updateParameterSmoothing(bool smooth);
        void updateToTarget(int voiceIndex);

        bool active{};
        int  scratchChan{}, mode{};
        float gain{}, range{};

        MorphPosition pos[12];
        SmoothedParameter pan, fineTune;
        vector<SmoothedParameter*> smoothedParameters;
    };

    struct EnvProps : Properties {
        EnvProps();

        bool readXML(const XmlElement* element) override;
        void writeXML(XmlElement* element) const override;
        var writeJSON() const override;
        bool readJSON(const var& object) override;

        [[nodiscard]] float getEffectiveScale() const { return scale < 0 ? 1.f / -scale : scale; }
        [[nodiscard]] bool isOperating() const { return dynamic || global || scale != 1 || tempoSync || logarithmic; }

        bool  dynamic, tempoSync, global, logarithmic;
        int   scale;
        float tempoScale;
    };

    enum class Availability { Available, Quarantined };

    struct Layer {
        bool hasActiveCrossSection() const;

        Mesh* mesh {};
        Properties* props {};
        uint64_t mutationStamp {};
        Availability availability { Availability::Available };
        bool safeForGuidePreparation { true };
        // Quarantine retains encoded input, not a fabricated empty/default replacement.
        var rejectedJSON;
    };

    struct LayerGroup {
        explicit LayerGroup(int type)
            : meshType(type),
              current(0),
              previewMesh(nullptr) {
        }

        [[nodiscard]] int size() const { return layers.size(); }
        Layer& operator[](const int idx) { return layers[idx]; }

        [[nodiscard]] Mesh* getCurrentMesh() const {
            if (!isPositiveAndBelow(current, (int) layers.size())) {
                return nullptr;
            }

            return layers[current].mesh;
        }

        int current;
        int meshType;
        Mesh* previewMesh;

        Availability availability { Availability::Available };
        // Quarantined array payloads live in their slots; this retains the group header/shape.
        var rejectedJSON;

        map<int, Array<int>> sources;
        vector<Layer> layers;
        vector<Vertex*> selected;
    };

    struct ClipboardMesh {
        ClipboardMesh();
        ~ClipboardMesh();

        int type;
        std::unique_ptr<Mesh> mesh;
        std::unique_ptr<EnvelopeMesh> envMesh;
        std::uint64_t revision {};
        Mesh* source {};
    };

    struct ClipboardState {
        enum class Status { Empty, Incompatible, Ready };
        Status status { Status::Empty };
        std::uint64_t revision {};
    };

    struct GroupLayerPair {
        int groupId, layerIdx;
        GroupLayerPair(int id, int idx) : groupId(id), layerIdx(idx) {}
        [[nodiscard]] bool isNotNull() const { return groupId != CommonEnums::Null && layerIdx != CommonEnums::Null; }
    };

    struct GroupBindings {
        int scratch = CommonEnums::Null;
        int guideCurve = CommonEnums::Null;
        int wavePitch = CommonEnums::Null;
        Array<int> scratchSourceGroups;
        Array<int> guideCurveSourceGroups;

        [[nodiscard]] bool hasScratch() const { return scratch != CommonEnums::Null; }
        [[nodiscard]] bool hasGuideCurve() const { return guideCurve != CommonEnums::Null; }
        [[nodiscard]] bool hasWavePitch() const { return wavePitch != CommonEnums::Null; }
    };

    /* ----------------------------------------------------------------------------- */

    explicit MeshLibrary(SingletonRepo* repo);
    ~MeshLibrary() override;

    bool readXML(const XmlElement* element) override;
    void writeXML(XmlElement* element) const override;
    var writeJSON() const override;
    bool readJSON(const var& object) override;

    void addGroup(int meshType);
    void setGroupBindings(const GroupBindings& bindings);
    [[nodiscard]] const GroupBindings& getGroupBindings() const { return groupBindings; }
    // Changes on base-library replacement, even if the allocator reuses mesh addresses.
    [[nodiscard]] uint64_t getLoadGeneration() const { return loadGeneration; }
    // Mutations/notifications use one serialized control producer. Do not hold getLock()
    // across notifying calls: callbacks run outside this object's structural gate.
    // Refusal publishes no layer and sends no notifications.
    bool addLayer(int groupId);
    LayerMutation addLayer(const LayerTarget& context, const LayerPrepared& prepared);
    void destroy();
    void destroyLayer(Layer& layer, bool notifyEditWatcher = true);
    void moveLayer(int layerId, int fromIndex, int toIndex);
    // O(1) original move direction/boundary facts for callers that must establish
    // their cached destination before selection callbacks run. Invalid rejects;
    // the same source target identifies an accepted boundary attempt.
    LayerTarget moveDestination(const LayerTarget& source, bool up) const;
    // Original destination-selection then full-slot swap. Callbacks may replace
    // either slot; revalidate after selection and return an owning pre-publication
    // target that callers must validate before accessing the resulting selection.
    LayerMoveResult moveCurrentLayer(const LayerTarget& source, bool up);
    // Quarantined array slots remain editable; unrepresentable group shapes reject structural edits.
    bool canMutateLayers(int groupId) const;
    bool removeLayerKeepingOne(int group, int layer);
    LayerMutation removeLayerKeepingOne(const LayerTarget& context, const LayerPrepared& prepared);
    bool hasAnyValidLayers(int groupId, int* layerVisits = nullptr);
    int countActiveLayers(int groupId, int* layerVisits = nullptr);
    bool canPasteTo(int type) const;
    ClipboardState clipboardState(int type) const;
    void copyToClipboard(Mesh* mesh, int type);
    void pasteFromClipboardTo(Mesh* mesh, int type);
    void beginPreviewMesh(int groupId, Mesh* mesh);
    void endPreviewMesh(int groupId);
    bool beginPreviewMesh(const LayerTarget& target, Mesh* borrowedMesh);
    // Cleanup owns only the captured generation's matching preview, even when
    // selection or membership has since retired the original durable slot.
    bool endPreviewMesh(const LayerTarget& target, Mesh* expectedPreview);
    void setCurrentIndex(int groupId, int layerIndex);
    LayerTarget currentLayerTarget(int group) const;
    LayerTarget layerTarget(const LayerTarget& context, int index) const;
    bool isLayerTarget(const LayerTarget& target) const;
    bool isCurrentLayerTarget(const LayerTarget& target) const;
    // Live edits require the durable current mesh to remain the effective source.
    [[nodiscard]] bool isCurrentEditableMesh(const LayerTarget& target, const Mesh* expected) const;
    // Explicit selection intent, including a valid current menu row. Atomically
    // validate both slots and optionally clear the stored authored selection.
    bool setCurrentIndex(const LayerTarget& context, const LayerTarget& destination, bool clearSelected = false);
    static int guideReferenceAfterRemoval(int channel, int removedIndex);
    bool layerRemoved(int layerGroup, int index);
    bool layerChanged(int layerGroup, int index);
    // Original Scratch-route dependency rebuild and notification, after command
    // gates are released. Routing changes do not select or edit the Scratch mesh.
    void scratchRoutingChanged(int sourceGroup, int channel);
    // Derived route index only. Restoration and notifying layerChanged share this rebuild;
    // graphic movement reads the index and must never rebuild it or send notifications.
    void rebuildLayerDependencies(int layerGroup);
    uint64_t dependencyRebuildCount() const { return dependencyRebuilds; }

    Array<int> getMeshTypesAffectedByCurrent(int layerGroup);
    Array<int> getMeshTypesAffectedByLayer(int layerGroup, int index) const;
    Layer instantiateLayer(XmlElement* meshElem, int meshType);
    void setCurrentMesh(int groupId, Mesh* mesh);
    // Transfers the new durable mesh before publication and returns the detached
    // previous owner. Preview retires in the same mutation; callers destroy retired
    // only after publication returns. Rejection leaves incoming ownership untouched.
    MeshReplacement replaceCurrentMesh(const LayerTarget& target, Mesh* mesh);
    MeshReplacement replaceCurrentMesh(const LayerTarget& target, Mesh* mesh, const ReplacementPrepared& prepared);
    // In-place authored edits retain mesh ownership/availability but retire
    // scalar targets for its previous geometry. The command owns publication.
    LayerTarget stampCurrentMesh(const LayerTarget& target);
    // Publish one already-stamped in-place edit after command metadata is ready.
    // A synchronous earlier callback may have retired this target; refuse it.
    bool publishCurrentMeshContent(const LayerTarget& target, ChangeCause cause);

    [[nodiscard]] Layer&        getCurrentLayer(int layerGroup);
    [[nodiscard]] LayerGroup&   getLayerGroup(int layerGroup);

    [[nodiscard]] EnvProps*     getEnvProps(const GroupLayerPair& pair) { return getEnvProps(pair.groupId, pair.layerIdx); }
    [[nodiscard]] EnvelopeMesh* getEnvMesh(const GroupLayerPair& pair) { return getEnvMesh(pair.groupId, pair.layerIdx); }
    [[nodiscard]] EnvProps*     getEnvProps(int group, int index);
    [[nodiscard]] EnvelopeMesh* getEnvMesh(int group, int index);

    [[nodiscard]] int           getNumGroups() const            { return (int) layerGroups.size();      }
    [[nodiscard]] int           getCurrentIndex(int group)      { return getLayerGroup(group).current;  }
    [[nodiscard]] Mesh*         getMesh(int group, int index)   { return getLayer(group, index).mesh;   }
    [[nodiscard]] Mesh*         getCurrentMesh(int group)       { return getCurrentLayer(group).mesh;   }
    [[nodiscard]] Mesh*         getEffectiveMesh(int group);
    bool isScratchChannelActive(int channel) const;
    Vertex* resolveVertexTarget(const LayerTarget& target, int index, const Vertex* expected) const;
    [[nodiscard]] Layer&        getLayer(int group, int index)  { return getLayerGroup(group).layers[index]; }
    [[nodiscard]] Properties*   getProps(int group, int index)  { return getLayer(group, index).props;  }
    [[nodiscard]] Properties*   getCurrentProps(int group)      { return getCurrentLayer(group).props;  }
    [[nodiscard]] EnvProps*     getCurrentEnvProps(int group)   { return dynamic_cast<EnvProps*>(getCurrentLayer(group).props); }
    [[nodiscard]] EnvelopeMesh* getCurrentEnvMesh(int group);

    [[nodiscard]] CriticalSection& getLock()                    { return arrayLock;                     }
    [[nodiscard]] vector<Vertex*>& getSelectedByType(int type) {
        if (!isPositiveAndBelow(type, (int) layerGroups.size())) {
            return dummyGroup.selected;
        }

        return layerGroups[type].selected;
    }

    void addListener(Listener* listener) { listeners.add(listener); }
    std::unique_ptr<ListenerSubscription> subscribe(Listener& listener);
    void updateSmoothedParameters(int voiceIndex, int numSamples44k) const;
    void updateAllSmoothedParamsToTarget(int voiceIndex) const;

protected:
    void notifyEffectiveMeshChanged(int groupId, Mesh* mesh, ChangeCause cause = ChangeCause::Content);

    CriticalSection arrayLock;
    ClipboardMesh clipboardMesh;
    GroupBindings groupBindings;

    Layer dummyLayer;
    LayerGroup dummyGroup;
    vector<LayerGroup> layerGroups;
    ListenerList<Listener> listeners;

private:
    LayerMutation addLayer(int group, const LayerTarget* context, const LayerPrepared& prepared);
    LayerMutation removeLayerKeepingOne(int group, int layer, const LayerTarget* context, const LayerPrepared& prepared);
    bool isLayerMutationCurrent(const LayerMutation& mutation) const;
    void notifyLayerChanged(int group, int index, ChangeCause cause, int sourceGroup = -1);
    bool layerChanged(int group, int index, ChangeCause cause, int sourceGroup);
    LayerTarget layerTargetLocked(int group, int index) const;
    bool matchesLayerTarget(const LayerTarget& target, bool current) const;
    bool setCurrentIndex(int group, int index, const LayerTarget* context,
                         const LayerTarget* destination, bool clearSelected);
    bool swapLayersLocked(int group, int fromIndex, int toIndex);
    MeshReplacement replaceCurrentMesh(int group, Mesh* mesh, const LayerTarget* target,
                                       const ReplacementPrepared& prepared = {});
    bool changePreviewMesh(int group, Mesh* mesh, const LayerTarget* target, Mesh* expected, bool ending);
    void stampSlots(LayerGroup& group, int first, int end);

    uint64_t loadGeneration {};
    uint64_t slotMutationClock {};
    uint64_t dependencyRebuilds {};

    JUCE_DECLARE_WEAK_REFERENCEABLE(MeshLibrary)
};
