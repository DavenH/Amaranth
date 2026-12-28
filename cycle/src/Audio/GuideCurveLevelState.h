#pragma once

#include <array>
#include <optional>

#include <App/MeshLibrary.h>
#include <App/SingletonAccessor.h>

class GuideCurveRuntime;

// Original guide slider mapping and captured current-slot mutation, without history or UI.
class GuideCurveLevelState final : public SingletonAccessor {
public:
    enum class Parameter { Noise, VerticalOffset, PhaseOffset };
    using Target = MeshLibrary::LayerTarget;

    struct Snapshot {
        Target target;
        std::array<double, 3> values {};
        bool valid() const { return target.group >= 0; }
    };

    struct Selection {
        Target source;
        int count {};
    };

    struct Change {
        bool accepted {};
        bool targetChanged {};
    };

    GuideCurveLevelState(SingletonRepo* repo, juce::CriticalSection& audioGate);

    Snapshot snapshot() const;
    Selection selection() const;
    Target selectionTarget(const Target& context, int index) const;
    bool selectLayer(const Target& context, const Target& destination);
    // Captured current-slot edits: reject selection, replacement and load changes
    // under the mutation gate. The original guide controls do not create undo.
    std::optional<double> parameterValue(const Target& target, Parameter parameter) const;
    Change setParameter(const Target& target, Parameter parameter, double value);
    bool isCurrentTarget(const Target& target) const;

private:
    bool matches(const Target& target) const;
    static bool validParameter(Parameter parameter);

    MeshLibrary& library;
    GuideCurveRuntime& guides;
    juce::CriticalSection& audioGate;
};
