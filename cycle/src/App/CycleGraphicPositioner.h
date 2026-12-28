#pragma once

#include <Inter/MorphPositioner.h>

class CycleMorphDocument;
class VisualDsp;

// Native graphic-host translation matching MorphPanel's positioner contract.
// Authored state and the prepared Scratch lookup remain with their own owners.
class CycleGraphicPositioner final : public MorphPositioner {
public:
    CycleGraphicPositioner(CycleMorphDocument& document, VisualDsp& visual);

    MorphPosition getMorphPosition() override;
    MorphPosition getOffsetPosition(bool withDepths) override;
    int getPrimaryDimension() override;
    bool usesLineDepthFor(int dimension) override;
    float getDepth(int dimension) override;
    float getValue(int dimension) override;
    float getYellow() override;
    float getRed() override;
    float getBlue() override;
    float getDistortedTime(int channel) override;

private:
    CycleMorphDocument& document;
    VisualDsp& visual;
};
