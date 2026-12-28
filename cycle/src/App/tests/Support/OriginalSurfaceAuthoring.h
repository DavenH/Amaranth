#pragma once

#include <array>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

#include <UI/Panels/GLPanelRenderer.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Texture.h>

#include "SurfaceAuthoringTrace.h"

namespace OriginalSurfaceAuthoring {

using SurfaceAuthoringTrace::Kind;
using SurfaceAuthoringTrace::Command;

// Leaf toolkit submissions only; all slicing, visibility, paths, projection,
// highlight and tag decisions remain in the original Panel/Interactor methods.
class Recorder final : public GLPanelRenderer {
public:
    Recorder() : GLPanelRenderer(nullptr) {}

    void beginPanelRender(const PanelRenderContext&) override {
        // Explicit unshown-toolkit setup corresponding to CommonGL::initLineParams.
        width = 1.f;
        smoothing = true;
        append(Kind::Begin);
    }
    void endPanelRender() override { append(Kind::End); }
    void checkErrors() override {}
    void drawBackground(const juce::Rectangle<int>&, bool) override {}
    void updateTexture(Texture* texture) override {
        if (texture != nullptr && !texture->image.isNull()) {
            // Literal TextureGL::bind toolkit sizing, without allocating/uploading GL.
            texture->rect.setWidth(texture->image.getWidth() / texture->imageScale);
            texture->rect.setHeight(texture->image.getHeight() / texture->imageScale);
        }
    }
    void drawSurfaceCache() override {}
    void finishSurfaceBake() override {}
    void beginSurfaceGrid() override {}
    void finishSurfaceGrid() override {}
    void drawSurfaceColumn(Buffer<Int8u>, Buffer<float>, int, int) override {}
    bool drawScalarSurface(const ScalarSurfaceRenderData&) override { return true; }
    void drawFinalSelection() override {}
    void setCurrentColour(const Color& value) override { ink = value; }
    void setCurrentColour(float r, float g, float b) override { ink = Color(r, g, b); }
    void setCurrentColour(float r, float g, float b, float a) override { ink = Color(r, g, b, a); }
    void setCurrentLineWidth(float value) override {
        width = value;
        append(Kind::Width);
    }
    void enableSmoothing() override {
        smoothing = true;
        append(Kind::Smoothing);
    }
    void disableSmoothing() override {
        smoothing = false;
        append(Kind::Smoothing);
    }
    void drawLine(float x1, float y1, float x2, float y2, bool scale) override {
        append(Kind::Line, scale).positions = { { x1, y1 }, { x2, y2 } };
    }
    void drawLine(float x1, float y1, float x2, float y2, const Color& first, const Color& last) override {
        auto& command = append(Kind::Gradient);
        command.first = first;
        command.last = last;
        command.positions = { { x1, y1 }, { x2, y2 } };
    }
    void drawPoint(float size, Vertex2 point, bool scale) override {
        auto& command = append(Kind::Points, scale);
        command.pointSize = size;
        command.positions = { point };
    }
    void drawLineStrip(BufferXY& positions, bool scale) override { copy(Kind::Strip, positions, scale); }
    void drawPoints(float size, BufferXY& positions, bool scale) override {
        copy(Kind::Points, positions, scale).pointSize = size;
    }
    void drawPoints(float size, BufferXY& positions, Buffer<float>, bool scale) override {
        copy(Kind::Points, positions, scale).pointSize = size;
    }
    void drawRect(float x1, float y1, float x2, float y2, bool scale) override {
        append(Kind::Rectangle, scale).positions = { { x1, y1 }, { x2, y2 } };
    }
    void fillRect(float x1, float y1, float x2, float y2, bool scale) override {
        append(Kind::Fill, scale).positions = { { x1, y1 }, { x2, y2 } };
    }
    void fillRect(float x1, float y1, float x2, float y2, const Color& first, const Color& last) override {
        auto& command = append(Kind::Fill);
        command.first = first;
        command.last = last;
        command.positions = { { x1, y1 }, { x2, y2 } };
    }
    void drawTexture(Texture* texture) override { textureCommand(texture, {}); }
    void drawCachedTexture(Texture* texture, const juce::Rectangle<float>& source) override {
        textureCommand(texture, source);
    }

    std::vector<Command> commands;
    std::unordered_map<Texture*, int> textureRoles;

private:
    Command& append(Kind kind, bool scale = false) {
        Command command;
        command.kind = kind;
        command.scale = scale;
        command.lineSmoothing = smoothing;
        command.width = width;
        command.first = ink;
        command.last = ink;
        commands.push_back(std::move(command));
        return commands.back();
    }
    Command& copy(Kind kind, BufferXY& positions, bool scale) {
        auto& command = append(kind, scale);
        for (int index = 0; index < positions.size(); ++index) {
            command.positions.emplace_back(positions.x[index], positions.y[index]);
        }
        return command;
    }
    void textureCommand(Texture* texture, const juce::Rectangle<float>& source) {
        auto& command = append(Kind::Texture);
        const auto found = textureRoles.find(texture);
        command.textureRole = found != textureRoles.end() ? found->second : 0;
        command.target = texture != nullptr ? texture->rect : juce::Rectangle<float>();
        command.source = source;
    }

    Color ink;
    float width { 1.f };
    bool smoothing { true };
};

struct PanelAccess : Panel {
    static auto slots() {
        return std::array<Texture* Panel::*, 6> { &PanelAccess::grabTex, &PanelAccess::nameTexA,
            &PanelAccess::nameTexB, &PanelAccess::scalesTex, &PanelAccess::guideCurveTex,
            &PanelAccess::contentImageTex };
    }
};

// Real JUCE image/Texture storage without a GL context; original pending artwork
// preparation still runs. Restore borrowed slots before repository teardown.
class Resources final {
public:
    Resources(Panel& panel, Recorder& recorder) : panel(panel) {
        const auto slots = PanelAccess::slots();
        for (std::size_t index = 0; index < slots.size(); ++index) {
            previous[index] = panel.*slots[index];
            if (previous[index] == nullptr) {
                panel.*slots[index] = &textures[index];
            }
            recorder.textureRoles[panel.*slots[index]] = int(index + 1);
        }
    }
    ~Resources() {
        const auto slots = PanelAccess::slots();
        for (std::size_t index = 0; index < slots.size(); ++index) {
            panel.*slots[index] = previous[index];
        }
    }

private:
    Panel& panel;
    std::array<Texture*, 6> previous {};
    std::array<Texture, 6> textures;
};

}
