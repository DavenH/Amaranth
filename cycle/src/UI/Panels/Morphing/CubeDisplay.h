#pragma once

#include <App/SingletonAccessor.h>
#include <Obj/MorphPosition.h>

#include "../../Presentation/CubeDisplayPresentation.h"

class VertCube;

class CubeDisplay :
        public Component
    ,   public AsyncUpdater
    ,   public SingletonAccessor {
public:
    explicit CubeDisplay(SingletonRepo* repo);
    void paint(Graphics& g) override;
    void update(VertCube* cube, int selectedIdx, int scratchChannel, bool isEnvelope);
    void resized() override;
    void handleAsyncUpdate() override;
    void linkingChanged();

private:
    MorphPosition pos;
    int lastScratchChannel;
    CubeDisplayPresentation::Input presentation;
    Image backImage;
};
