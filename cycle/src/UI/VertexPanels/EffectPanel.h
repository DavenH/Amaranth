#pragma once

#include <memory>

#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <UI/Panels/OpenGLPanel.h>
#include <UI/Panels/Panel2D.h>
#include <Inter/Interactor2D.h>

class EffectPanel :
        public Panel2D
    ,	public Interactor2D
{
public:
    EffectPanel(SingletonRepo* repo, const String& name, bool haveVertZoom,
                FXRasterizer* suppliedRasterizer = nullptr);
    ~EffectPanel() override = default;

    void init() override;
    void performUpdate(UpdateType updateType) override;
    bool isMeshEnabled() const;
    bool doCreateVertex() override;
    bool addNewCube(float startTime, float x, float y, float curve) override;

    float getDragMovementScale();
    FXRasterizer* getEffectRasterizer() { return &localRasterizer; }

    /* Effect callbacks */
    virtual bool isEffectEnabled() const = 0;

protected:
    std::unique_ptr<FXRasterizer> ownedRasterizer;
    FXRasterizer& localRasterizer;

private:
};
