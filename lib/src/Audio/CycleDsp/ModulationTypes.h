#pragma once

#include <array>

namespace CycleDsp {
    struct ModulationIds {
        enum Dimension { NullDim = -1, YellowDim, RedDim, BlueDim };
        enum InputId {
                VoiceTime = 1
            ,   Velocity
            ,   InvVelocity
            ,   KeyScale
            ,   Aftertouch
            ,   MidiController = 100
            ,   ModWheel
            ,   Utility = 200
        };
        enum OutputId {
                SetAllId = 50
            ,   TimeSurfId = 100
            ,   HarmMagId = 200
            ,   HarmPhsId = 300
            ,   VolEnvId = 400
            ,   PitchEnvId = 450
            ,   ScratchEnvId = 500
            ,   NextId = 1000
        };
        enum OldOutputId {
                OldSetAllId = 50
            ,   OldTimeSurfId = 100
            ,   OldHarmMagId = 200
            ,   OldHarmPhsId = 300
            ,   OldVolEnvId = 400
            ,   OldPitchEnvId = 401
            ,   OldScratchEnvId = 500
            ,   OldNextId = 1000
        };
        // These are persisted Cycle 1 group numbers, not presentation enum dependencies.
        enum TargetGroup {
                GroupVolume = 0
            ,   GroupPitch = 1
            ,   GroupScratch = 2
            ,   GroupTime = 4
            ,   GroupSpect = 5
            ,   GroupPhase = 6
        };
        static constexpr int utilityCount = 20;
    };

    struct ModulationMapping {
        int in { -1 };
        int out { -1 };
        int dim { -1 };

        ModulationMapping() = default;
        ModulationMapping(int input, int output, int dimension) :
                in(input)
            ,   out(output)
            ,   dim(dimension) {
        }

        bool operator==(const ModulationMapping& other) const {
            return in == other.in && out == other.out && dim == other.dim;
        }
    };

    struct ModulationTarget {
        int groupId { -1 };
        int layerIdx { -1 };

        bool isNotNull() const { return groupId >= 0 && layerIdx >= 0; }
    };

    struct ModulationLayout : ModulationIds {
        std::array<int, 7> layerCounts {};
        int envelopeDimensions { 2 };

        static ModulationLayout forProductVersion(double version);
        int stride(int groupId) const;
        int encode(int groupId, int layerIndex) const;
        ModulationTarget decode(int outputId) const;
        static bool isValidInputId(int inputId);
        bool isValidOutputId(int outputId) const;
        bool isValidMapping(const ModulationMapping& mapping) const;
        bool operator==(const ModulationLayout& other) const;
    };
}
