#include <array>
#include <cmath>
#include <cstring>
#include <limits>

#include <Audio/CycleDsp/IrModel.h>
#include <UI/Panels/ScalarSurfaceProgram.h>

#include "UI/NodePreviewRenderer.h"
#include "UI/ReferenceWaveformPreview.h"
#include "Graph/MeshDimensionality.h"


#include "Graph/GraphRenderSemanticResolver.h"
#include "Graph/NodeParameterMap.h"
#include "Nodes/Delay/DelayPreviewPainter.h"
#include "Nodes/Compressor/CompressorPreviewPainter.h"
#include "Nodes/Equalizer/EqualizerPreviewPainter.h"
#include "Nodes/Reverb/ReverbPreviewPainter.h"
#include "Nodes/Trimesh/Rendering/TrimeshSurfaceRenderer.h"
#include "Nodes/Unison/UnisonPreviewPainter.h"
#include "UI/CanvasChromeMetrics.h"
#include "UI/CanvasChromePalette.h"
#include "UI/OutputMeterPresentation.h"
#include "UI/NodeIconRenderer.h"
#include "UI/Preview/EffectPlotPalette.h"

namespace CycleV2 {

namespace {

float fastSin(float value) {
    return (float) dsp::FastMathApproximations::sin((double) value);
}

Rectangle<float> previewContentArea(Rectangle<float> area) {
    return area.reduced(jmin(area.getWidth(), area.getHeight()) * 0.12f);
}

Colour previewColourForRole(PreviewModuleRole role, const Node& node) {
    switch (role) {
        case PreviewModuleRole::SpectrumMagnitude:
            return colourForDomain(PortDomain::SpectralMagnitudeSignal);
        case PreviewModuleRole::SpectrumPhase:
            return colourForDomain(PortDomain::SpectralPhaseSignal);
        case PreviewModuleRole::Envelope:
            return colourForDomain(PortDomain::EnvelopeSignal);
        case PreviewModuleRole::OutputMeters:
        case PreviewModuleRole::Waveform:
        case PreviewModuleRole::Waveshaper:
        case PreviewModuleRole::ReverbSpectrogram:
        case PreviewModuleRole::EqualizerResponse:
            return role == PreviewModuleRole::EqualizerResponse
                    ? EffectPlotPalette::forEnabledState(
                            colourForDomain(PortDomain::TimeSignal),
                            NodeParameterMap(node).boolValue("enabled", true))
                    : colourForDomain(PortDomain::TimeSignal);
        case PreviewModuleRole::SignalSpy:
            return Colour(0xffd2d9e2);
        case PreviewModuleRole::MeshSurface:
            return colourForDomain(PortDomain::MeshField);
        default:
            break;
    }

    return node.outputs.empty()
            ? Colour(0xff9aa5b2)
            : colourForDomain(node.outputs.front().domain);
}

String nodeSignature(const Node& node, PortDomain domain) {
    String signature = String((int) node.kind) + ":" + String((int) domain);

    for (const auto& parameter : node.parameters) {
        signature += "|" + parameter.id + "=" + parameter.value;
    }

    for (const auto& output : node.outputs) {
        signature += "|out:" + output.id + ":" + String((int) output.domain);
    }

    return signature;
}

String runtimeSignature(const NodePreviewResult& preview) {
    if (preview.contentRevision != 0) {
        return "revision:" + String((int64) preview.contentRevision);
    }
    return String::toHexString((int64) nodePreviewResultFingerprint(preview));
}

void drawTrace(
        Graphics& graphics,
        Rectangle<float> area,
        const std::vector<float>& values,
        Colour colour,
        float zoom,
        bool fillBackground = true) {
    if (values.empty()) {
        return;
    }

    Path trace;
    for (size_t index = 0; index < values.size(); ++index) {
        const float unit = values.size() > 1
                ? (float) index / (float) (values.size() - 1)
                : 0.f;
        const float value = jlimit(0.f, 1.f, values[index]);
        const Point<float> point(
                area.getX() + unit * area.getWidth(),
                area.getBottom() - value * area.getHeight());

        if (index == 0) {
            trace.startNewSubPath(point);
        } else {
            trace.lineTo(point);
        }
    }

    if (fillBackground) {
        graphics.setColour(colour.withAlpha(0.12f));
        graphics.fillRect(area);
    }

    graphics.setColour(colour.withAlpha(0.92f));
    graphics.strokePath(
            trace,
            PathStrokeType(2.f * zoom, PathStrokeType::curved, PathStrokeType::rounded));
}


void drawMeters(
        Graphics& graphics,
        Rectangle<float> area,
        const NodePreviewResult& preview,
        Colour colour,
        std::optional<OutputMeterLevels> liveLevels,
        float gainUnitValue,
        float zoom) {
    const float previewLeft = preview.primary.empty()
            ? 0.f
            : jlimit(0.f, 1.f, preview.primary.front());
    const float previewRight = preview.secondary.empty()
            ? previewLeft
            : jlimit(0.f, 1.f, preview.secondary.front());
    const float left = liveLevels.has_value() ? liveLevels->left : previewLeft;
    const float right = liveLevels.has_value() ? liveLevels->right : previewRight;
    OutputMeterPresentation::paint(
            graphics,
            area,
            left,
            right,
            colour,
            gainUnitValue,
            zoom);
}

bool usesHarmonicLanes(const NodePreviewResult& preview) {
    return preview.role == PreviewModuleRole::SignalSpy
            && preview.domain == PortDomain::SpectralMagnitudeSignal
            && preview.frequencySampling == TraversalGridFrequencySampling::LinearBins
            && preview.gridRows > 2;
}

std::vector<float> mappedSurface(
        const NodePreviewResult& preview,
        const std::vector<float>& values,
        const TrimeshRenderProfile& profile) {
    std::vector<float> surface = values;
    if (surface.empty()) {
        return surface;
    }

    const bool meshSurface = preview.role == PreviewModuleRole::MeshSurface;
    const bool signalSpy = preview.role == PreviewModuleRole::SignalSpy;
    if (signalSpy && preview.domain == PortDomain::SpectralMagnitudeSignal) {
        // Display-only +12 dB before logarithmic colour mapping.
        Buffer<float>(surface.data(), (int) surface.size()).mul(3.9810717f);
    } else if (signalSpy && preview.domain == PortDomain::TimeSignal) {
        // Cyclogram contrast; continuous waveform samples bypass this mapping.
        Buffer<float>(surface.data(), (int) surface.size()).mul(2.f);
    }
    const bool spectral = preview.domain == PortDomain::SpectralMagnitudeSignal
            || preview.domain == PortDomain::SpectralPhaseSignal;
    if (usesHarmonicLanes(preview)) {
        return profile.mapSpectrumValuesToDisplay(surface, preview.gridColumns, preview.gridRows);
    }
    if (meshSurface && spectral) {
        return profile.mapGridToDisplay(
                surface,
                preview.gridColumns,
                preview.gridRows,
                preview.frequencyMidiNote);
    }
    if (preview.domain == PortDomain::SpectralMagnitudeSignal) {
        return profile.mapSpectrum2DGridToDisplay(
                surface,
                preview.gridColumns,
                preview.gridRows,
                preview.frequencyMidiNote);
    } else if (preview.domain == PortDomain::SpectralPhaseSignal) {
        return profile.mapSpectrum2DGridToDisplay(
                surface,
                preview.gridColumns,
                preview.gridRows,
                preview.frequencyMidiNote);
    }

    Buffer<float> buffer(surface.data(), (int) surface.size());
    if (meshSurface) {
        profile.mapValuesToDisplay(buffer);
    } else if (signalSpy && preview.domain == PortDomain::TimeSignal) {
        const auto material = profile.getSurfaceStyle().surfaceMaterial();
        if (ScalarSurfaceProgram::isProgram(material)
                || material.palette == ScalarSurfacePalette::Greyscale) {
            buffer.clip(-1.f, 1.f).mul(0.5f).add(0.5f);
            return surface;
        }
        buffer.mul(3.f);
        std::vector<float> magnitude = surface;
        Buffer<float> magnitudeBuffer(magnitude.data(), (int) magnitude.size());
        magnitudeBuffer.abs().add(1.f);
        buffer.div(magnitudeBuffer).mul(0.5f).add(0.5f);
    } else if (preview.domain == PortDomain::TimeSignal) {
        float minimum {};
        float maximum {};
        int minimumIndex {};
        int maximumIndex {};
        buffer.getMin(minimum, minimumIndex);
        buffer.getMax(maximum, maximumIndex);
        const float peak = jmax(-minimum, maximum);
        if (peak > 0.f) {
            buffer.mul(0.48f / peak).add(0.5f).clip(0.f, 1.f);
        } else {
            buffer.set(0.5f);
        }
    } else {
        buffer.clip(0.f, 1.f);
    }

    return surface;
}

bool drawHeatmapImage(
        Graphics& graphics,
        Rectangle<float> area,
        const Image& image,
        bool highQuality = false,
        bool harmonicLanes = false) {
    if (!image.isValid()) {
        return false;
    }

    const Rectangle<float> content = NodePreviewRenderer::heatmapBounds(area);
    graphics.setImageResamplingQuality(
            harmonicLanes ? Graphics::lowResamplingQuality
                    : highQuality ? Graphics::highResamplingQuality
                    : Graphics::mediumResamplingQuality);
    graphics.setColour(EffectPlotPalette::insetBackground);
    graphics.fillRect(content);
    graphics.drawImage(image, content);
    return true;
}

bool drawHeatmap(
        Graphics& graphics,
        Rectangle<float> area,
        const NodePreviewResult& preview,
        const TrimeshRenderProfile& profile,
        bool highQuality = false) {
    return drawHeatmapImage(
            graphics,
            area,
            NodePreviewRenderer::createRuntimeHeatmapImage(preview, profile, false, 0.f,
                    roundToInt(NodePreviewRenderer::heatmapBounds(area).getHeight())),
            highQuality,
            usesHarmonicLanes(preview));
}

void drawCurveFallback(
        Graphics& graphics,
        Rectangle<float> area,
        NodeKind kind,
        const std::vector<CurvePreviewVertex>& vertices,
        float zoom) {
    const Colour line = CanvasChromePalette::text;
    const Colour dim = CanvasChromePalette::mutedText;
    Rectangle<float> graph = area.reduced(8.f, 7.f);

    if (kind == NodeKind::Waveshaper) {
        const float size = jmin(graph.getWidth(), graph.getHeight());
        graph = Rectangle<float>(size, size).withCentre(graph.getCentre());
    }

    graphics.setColour(CanvasChromePalette::canvasBackground.withAlpha(0.34f));
    graphics.fillRect(graph);

    float maximumX = 1.f;
    if (kind == NodeKind::Envelope) {
        for (const auto& vertex : vertices) {
            maximumX = jmax(maximumX, vertex.x);
        }
    }

    Path curve;
    for (size_t index = 0; index < vertices.size(); ++index) {
        const auto& vertex = vertices[index];
        const Point<float> point(
                graph.getX() + graph.getWidth() * vertex.x / maximumX,
                graph.getBottom() - graph.getHeight() * vertex.y);
        if (index == 0) {
            curve.startNewSubPath(point);
        } else {
            curve.lineTo(point);
        }
    }

    Rectangle<float> frame = graph;
    if (kind == NodeKind::Waveshaper) {
        frame = graph.reduced(graph.getWidth() * 0.125f, graph.getHeight() * 0.125f);
    } else if (kind == NodeKind::ImpulseResponse) {
        frame = graph.withTrimmedLeft(
                graph.getWidth() * CycleDsp::irDomainPadding);
    }

    graphics.setColour(dim.withAlpha(0.44f));
    graphics.drawRect(frame, jmax(1.f, zoom));
    graphics.setColour(line.withAlpha(0.88f));
    graphics.strokePath(
            curve,
            PathStrokeType(jmax(1.4f, 2.f * zoom), PathStrokeType::curved, PathStrokeType::rounded));
}

Rectangle<float> fitAspect(Rectangle<float> area, float aspectRatio) {
    if (area.getWidth() <= 0.f || area.getHeight() <= 0.f || aspectRatio <= 0.f) {
        return area;
    }

    if (area.getWidth() / area.getHeight() > aspectRatio) {
        return area.withSizeKeepingCentre(area.getHeight() * aspectRatio, area.getHeight());
    }

    return area.withSizeKeepingCentre(area.getWidth(), area.getWidth() / aspectRatio);
}

void drawMathOperationPreview(
        Graphics& graphics,
        Rectangle<float> area,
        bool multiply,
        float zoom) {
    const Colour colour = colourForDomain(PortDomain::ControlSignal);
    const Rectangle<float> icon = fitAspect(
            area.reduced(area.getWidth() * 0.20f, area.getHeight() * 0.12f),
            1.f);
    const Point<float> centre = icon.getCentre();
    const float radius = jmin(icon.getWidth(), icon.getHeight()) * 0.32f;
    const float stroke = jmax(2.3f * zoom, radius * 0.18f);
    Path mark;

    if (multiply) {
        mark.startNewSubPath(centre.x - radius, centre.y - radius);
        mark.lineTo(centre.x + radius, centre.y + radius);
        mark.startNewSubPath(centre.x + radius, centre.y - radius);
        mark.lineTo(centre.x - radius, centre.y + radius);
    } else {
        mark.startNewSubPath(centre.x - radius, centre.y);
        mark.lineTo(centre.x + radius, centre.y);
        mark.startNewSubPath(centre.x, centre.y - radius);
        mark.lineTo(centre.x, centre.y + radius);
    }

    graphics.setColour(Colour(0xff071015).withAlpha(0.46f));
    graphics.strokePath(
            mark,
            PathStrokeType(
                    stroke + 2.f * zoom,
                    PathStrokeType::mitered,
                    PathStrokeType::rounded));
    graphics.setColour(colour.withAlpha(0.94f));
    graphics.strokePath(
            mark,
            PathStrokeType(stroke, PathStrokeType::mitered, PathStrokeType::rounded));
}

void drawSpectralLayerPreview(
        Graphics& graphics,
        Rectangle<float> area,
        const Node& node,
        PortDomain domain) {
    const float pan = jlimit(0.f, 1.f, NodeParameterMap(node).floatValue("pan", 0.5f));
    const float size = jmin(area.getWidth(), area.getHeight());
    const Rectangle<float> bounds(size, size);
    const Rectangle<float> icon = bounds.withCentre(area.getCentre()).reduced(size * 0.08f);
    const float stroke = jmax(1.2f, size * 0.047f);
    const float padWidth = icon.getWidth() * 0.18f;
    const float padHeight = icon.getHeight() * 0.34f;
    const Rectangle<float> padBounds(padWidth, padHeight);
    const Rectangle<float> leftPad = padBounds.withCentre({
            icon.getX() + icon.getWidth() * 0.22f,
            icon.getY() + icon.getHeight() * 0.80f });
    const Rectangle<float> rightPad = padBounds.withCentre({
            icon.getX() + icon.getWidth() * 0.78f,
            icon.getY() + icon.getHeight() * 0.80f });
    const float leftAffinity = 1.f - pan;
    const float rightAffinity = pan;
    const Colour colour = colourForDomain(domain);

    constexpr float startAngle = MathConstants<float>::pi * 13.f / 9.f;
    constexpr float endAngle = MathConstants<float>::pi * 23.f / 9.f;
    const float radius = icon.getWidth() * 0.42f;
    const float innerRadius = icon.getWidth() * 0.34f;
    const float centreY = icon.getY() + icon.getHeight() * 0.50f;
    const float arcEndY = centreY + radius * 0.17364818f;
    Path headband;
    headband.startNewSubPath(
            leftPad.getCentreX(), leftPad.getY() + padHeight * 0.12f);
    headband.lineTo(icon.getCentreX() - radius * 0.98480775f, arcEndY);
    headband.addCentredArc(
            icon.getCentreX(), centreY, radius, radius, 0.f,
            startAngle, endAngle);
    headband.lineTo(
            rightPad.getCentreX(), rightPad.getY() + padHeight * 0.12f);
    Path innerBand;
    innerBand.addCentredArc(
            icon.getCentreX(), centreY, innerRadius, innerRadius, 0.f,
            startAngle, endAngle, true);
    graphics.setColour(CanvasChromePalette::canvasBackground.withAlpha(0.94f));
    graphics.strokePath(
            headband,
            PathStrokeType(stroke + 1.4f, PathStrokeType::curved, PathStrokeType::rounded));
    graphics.strokePath(
            innerBand,
            PathStrokeType(stroke + 1.1f, PathStrokeType::curved, PathStrokeType::rounded));
    graphics.setColour(CanvasChromePalette::strongBorder.withAlpha(0.96f));
    graphics.strokePath(
            headband,
            PathStrokeType(stroke * 0.72f, PathStrokeType::curved, PathStrokeType::rounded));
    graphics.strokePath(
            innerBand,
            PathStrokeType(stroke * 0.58f, PathStrokeType::curved, PathStrokeType::rounded));

    const auto paintPad = [&](Rectangle<float> pad, float angle, float affinity) {
        const float corner = padWidth * 0.44f;
        const auto rotation = AffineTransform::rotation(
                angle, pad.getCentreX(), pad.getCentreY());
        Path outline;
        outline.addRoundedRectangle(pad, corner);
        outline.applyTransform(rotation);
        Path inset;
        inset.addRoundedRectangle(pad.reduced(stroke * 0.88f), corner * 0.62f);
        inset.applyTransform(rotation);
        graphics.setColour(CanvasChromePalette::canvasBackground.withAlpha(0.96f));
        graphics.fillPath(outline);
        graphics.setColour(colour.withAlpha(0.10f + affinity * 0.66f));
        graphics.fillPath(inset);
        graphics.setColour(colour.withAlpha(0.38f + affinity * 0.62f));
        graphics.strokePath(outline, PathStrokeType(stroke + affinity * stroke * 0.25f));
    };
    paintPad(leftPad, -MathConstants<float>::pi / 7.f, leftAffinity);
    paintPad(rightPad, MathConstants<float>::pi / 7.f, rightAffinity);
}

}

NodePreviewRenderer::NodePreviewRenderer(NodePreviewResources& resourcesToUse) :
        resources(resourcesToUse) {
}

bool NodePreviewRenderer::requiresCurveModel(NodeKind kind) {
    return kind == NodeKind::Envelope
            || kind == NodeKind::ImpulseResponse
            || kind == NodeKind::Waveshaper;
}

Image NodePreviewRenderer::createRuntimeHeatmapImage(
        const NodePreviewResult& preview,
        bool desaturated,
        float surfaceAspectRatio,
        int displayHeight) {
    return createRuntimeHeatmapImage(
            preview,
            TrimeshRenderProfile::fromDomain(preview.domain),
            desaturated,
            surfaceAspectRatio,
            displayHeight);
}

Image NodePreviewRenderer::createRuntimeHeatmapImage(
        const NodePreviewResult& preview,
        const TrimeshRenderProfile& profile,
        bool desaturated,
        float surfaceAspectRatio,
        int displayHeight) {
    const auto createImage = [&preview, &profile, surfaceAspectRatio, displayHeight](
                                     const std::vector<float>& values) {
        TrimeshRenderData data;
        data.midiNote = preview.frequencyMidiNote;
        data.surface = mappedSurface(preview, values, profile);
        if (usesHarmonicLanes(preview)) {
            data.firstHarmonicRow = 1; // FFT bins include DC; Trimesh lanes start at harmonic one.
        }
        data.domain = preview.domain;
        data.columns = (int) preview.gridColumns;
        data.rows = (int) preview.gridRows;
        data.cyclic = preview.domain == PortDomain::TimeSignal;
        if (usesHarmonicLanes(preview)) {
            return TrimeshSurfaceRenderer::createTrimeshImage(
                    data, profile, surfaceAspectRatio, displayHeight);
        }
        return TrimeshSurfaceRenderer::createHeatmapImage(
                data,
                profile,
                false,
                surfaceAspectRatio);
    };

    Image image = createImage(preview.primary);
    if (desaturated) {
        image.desaturate();
    }
    return image;
}

Rectangle<float> NodePreviewRenderer::heatmapBounds(Rectangle<float> area) {
    return area.reduced(jmin(area.getWidth(), area.getHeight()) * 0.024f);
}

Rectangle<float> NodePreviewRenderer::boundsFor(
        const Node& node,
        Rectangle<float> nodeBounds,
        float zoom) {
    Rectangle<float> preview = nodeBounds.withTrimmedTop(42.f * zoom).reduced(8.f * zoom);

    if (node.kind == NodeKind::Fft || node.kind == NodeKind::Ifft) {
        const Rectangle<float> content = nodeBounds.withTrimmedTop(40.f * zoom)
                .reduced(8.f * zoom);
        const float size = jmin(56.f * zoom,
                jmin(content.getWidth(), content.getHeight()));
        return Rectangle<float>(size, size).withCentre(content.getCentre());
    }

    if (node.kind == NodeKind::Unison) {
        return nodeBounds.withTrimmedTop(42.f * zoom).reduced(3.f * zoom);
    }

    if (node.kind == NodeKind::Waveshaper) {
        const float size = jmin(preview.getWidth(), preview.getHeight());
        return Rectangle<float>(size, size).withCentre(preview.getCentre());
    }

    return preview;
}

void NodePreviewRenderer::paint(Graphics& graphics, const NodePreviewRenderRequest& request) {
    const bool compactSymbol = request.node.kind == NodeKind::SpectralLayer
            || request.node.kind == NodeKind::Add || request.node.kind == NodeKind::Multiply;
    const float minimumDimension = compactSymbol ? 6.f : 20.f;
    if (request.area.getWidth() < minimumDimension || request.area.getHeight() < minimumDimension) {
        return;
    }

    if (request.runtimeResult != nullptr && request.runtimeResult->waveform != nullptr
            && paintWaveform(graphics, request)) {
        return;
    }

    if (request.node.kind == NodeKind::TrilinearMesh
            && paintAuthoritativeModel(graphics, request)) {
        return;
    }

    if (request.runtimeResult != nullptr
            && (request.runtimeResult->role == PreviewModuleRole::SignalSpy
                    || request.runtimeResult->role == PreviewModuleRole::MeshSurface)
            && request.cache
            && paintCachedHeatmap(graphics, request)) {
        return;
    }

    if (paintAuthoritativeModel(graphics, request)) {
        return;
    }

    if (request.runtimeResult != nullptr
            && request.runtimeResult->role == PreviewModuleRole::EqualizerResponse) {
        paintUncached(graphics, request);
        return;
    }

    if (!request.cache) {
        paintUncached(graphics, request);
        return;
    }

    if (request.liveOutputLevels.has_value()) {
        paintUncached(graphics, request);
        return;
    }

    const int width = roundToInt(request.area.getWidth());
    const int height = roundToInt(request.area.getHeight());
    CachedNodePreviewSprite& cached = resources.cachedSprite(request.node.id);
    String signature = nodeSignature(request.node, request.profile.getDomain())
            + "|surfaceStyle:"
            + String(request.profile.getSurfaceStyle().materialStyleSignature());
    if (request.node.kind == NodeKind::TrilinearMesh) {
        signature += "|guide:"
                + resources.trimeshWidget(request.node, request.graph).guideContextKey();
    }
    if (request.node.kind == NodeKind::Unison) {
        signature += "|previewNote:" + String(request.unisonContext.midiNote)
                + "|voiceDuration:" + String(request.unisonContext.voiceDurationSeconds, 6);
    }
    if (request.runtimeResult != nullptr) {
        signature += "|runtime:" + runtimeSignature(*request.runtimeResult);
    }

    if (!cached.image.isValid()
            || cached.width != width
            || cached.height != height
            || cached.domain != request.profile.getDomain()
            || cached.scalePolicy != request.profile.getScalePolicy()
            || cached.signature != signature) {
        cached.image = Image(Image::ARGB, width, height, true);
        cached.width = width;
        cached.height = height;
        cached.domain = request.profile.getDomain();
        cached.scalePolicy = request.profile.getScalePolicy();
        cached.signature = signature;
        Graphics sprite(cached.image);
        NodePreviewRenderRequest localRequest = request;
        localRequest.area = { 0.f, 0.f, (float) width, (float) height };
        localRequest.cache = false;
        paintUncached(sprite, localRequest);
    }

    graphics.setImageResamplingQuality(Graphics::mediumResamplingQuality);
    graphics.drawImage(cached.image, request.area);
}

bool NodePreviewRenderer::renderOpenGL(
        const Node& node,
        Rectangle<float> area,
        float scaleFactor) {
    if (node.kind == NodeKind::TrilinearMesh && MeshDimensionality::dimensions(node).axisCount() == 0) {
        return resources.trimeshWidget(node).renderCompactPreviewOpenGL(node, area, scaleFactor);
    }
    if (!requiresCurveModel(node.kind)) {
        return false;
    }

    resources.syncCurveEditorWidget(node);
    CurveEditorWidget& widget = resources.curveEditorWidget(node);
    widget.renderPreviewSnapshotOpenGL(node, area, scaleFactor);
    return true;
}

uint64_t NodePreviewRenderer::nodePresentationFingerprint(const String& nodeId) const {
    return resources.nodePresentationFingerprint(nodeId);
}

bool NodePreviewRenderer::paintAuthoritativeModel(
        Graphics& graphics,
        const NodePreviewRenderRequest& request) {
    if (request.node.kind == NodeKind::TrilinearMesh) {
        resources.trimeshWidget(request.node, request.graph).paintCompact(
                graphics,
                request.node,
                request.area,
                request.zoom,
                request.profile);
        return true;
    }

    if (!requiresCurveModel(request.node.kind)) {
        return false;
    }

    resources.syncCurveEditorWidget(request.node);
    CurveEditorWidget& widget = resources.curveEditorWidget(request.node);
    if (!widget.paintPreviewSnapshot(graphics, request.area)) {
        drawCurveFallback(
                graphics,
                request.area,
                request.node.kind,
                widget.previewVertices(),
                request.zoom);
    }

    return true;
}

bool NodePreviewRenderer::paintWaveform(Graphics& graphics, const NodePreviewRenderRequest& request) {
    const auto content = heatmapBounds(request.area);
    const float scale = graphics.getInternalContext().getPhysicalPixelScaleFactor();
    const int width = jmax(1, roundToInt(content.getWidth() * scale));
    const int height = jmax(2, roundToInt(content.getHeight() * scale));
    auto& cached = resources.cachedSprite(request.node.id);
    if (cached.waveformIdentity != request.runtimeResult->waveform) {
        cached.waveformIdentity = request.runtimeResult->waveform;
        cached.waveformSource = std::make_shared<WaveformPreviewSource>(Buffer<float>(
                const_cast<float*>(cached.waveformIdentity->data()), (int) cached.waveformIdentity->size()));
        cached.waveformGeometry = {};
    }
    const String signature = "waveform:" + String(WaveformColourStyles::id(WaveformColourStyles::current()))
            + ":" + runtimeSignature(*request.runtimeResult)
            + ":" + String(width) + ":" + String(height);
    if (!cached.runtimeHeatmap.isValid() || cached.runtimeHeatmapSignature != signature) {
        if (cached.waveformGeometry.getWidth() != width || cached.waveformGeometry.getHeight() != height) {
            cached.waveformGeometry = signalWaveformCoverage(*cached.waveformSource, width, height);
        }
        cached.runtimeHeatmap = cached.waveformSource->silent ? cached.waveformGeometry
                : recolourSignalWaveform(cached.waveformGeometry,
                        cached.waveformSource->coloursFor(WaveformColourStyles::current()), ZoomRect());
        cached.runtimeHeatmapSignature = signature;
    }
    return drawHeatmapImage(graphics, request.area, cached.runtimeHeatmap);
}

bool NodePreviewRenderer::paintRuntimeResult(
        Graphics& graphics,
        const NodePreviewRenderRequest& request) {
    if (request.runtimeResult == nullptr) {
        return false;
    }

    const NodePreviewResult& result = *request.runtimeResult;
    const Colour colour = previewColourForRole(result.role, request.node);
    if (result.role == PreviewModuleRole::OutputMeters) {
        drawMeters(
                graphics,
                request.area,
                result,
                colour,
                request.liveOutputLevels,
                NodeParameterMap(request.node).floatValue("gain", 0.5f),
                request.zoom);
        return true;
    }

    if (result.role == PreviewModuleRole::SignalSpy
            || result.role == PreviewModuleRole::MeshSurface) {
        return drawHeatmap(
                graphics,
                request.area,
                result,
                request.profile,
                request.highQuality);
    }

    if (result.role == PreviewModuleRole::ReverbSpectrogram) {
        return paintRuntimeHeatmap(graphics, request);
    }

    if (result.role == PreviewModuleRole::EqualizerResponse) {
        const Rectangle<float> background = request.area.reduced(
                jmin(request.area.getWidth(), request.area.getHeight()) * 0.04f);
        graphics.setColour(EffectPlotPalette::forEnabledState(
                EffectPlotPalette::insetBackground,
                NodeParameterMap(request.node).boolValue("enabled", true)));
        graphics.fillRoundedRectangle(background, CanvasChromeMetrics::insetCornerRadius);
        EqualizerPreviewPainter().paintResponse(
                graphics,
                background.reduced(8.f, 6.f),
                request.node,
                result.primary,
                true);
        return true;
    }

    if (result.primary.empty()) {
        return false;
    }

    const Rectangle<float> content = previewContentArea(request.area);
    drawTrace(graphics, content, result.primary, colour, request.zoom);
    if (!result.secondary.empty()) {
        drawTrace(
                graphics,
                content,
                result.secondary,
                colour.withAlpha(0.58f),
                request.zoom);
    }

    return true;
}

bool NodePreviewRenderer::paintRuntimeHeatmap(
        Graphics& graphics,
        const NodePreviewRenderRequest& request) {
    if (request.runtimeResult == nullptr) {
        return false;
    }

    const NodePreviewResult& result = *request.runtimeResult;
    const TrimeshRenderProfile heatmapProfile = TrimeshRenderProfile::fromDomain(
            result.domain);
    const bool desaturated = result.role == PreviewModuleRole::ReverbSpectrogram
            && !NodeParameterMap(request.node).boolValue("enabled", true);
    const float surfaceAspectRatio = request.area.getWidth()
            / jmax(1.f, request.area.getHeight());
    const String signature = runtimeSignature(result)
            + "|desaturated:" + String(desaturated ? 1 : 0)
            + "|domain:" + String((int) result.domain)
            + "|scale:" + String((int) heatmapProfile.getScalePolicy())
            + "|surfaceStyle:"
            + String(heatmapProfile.getSurfaceStyle().materialStyleSignature())
            + "|aspect:" + String(surfaceAspectRatio, 4)
            + "|height:" + String(roundToInt(heatmapBounds(request.area).getHeight()));
    CachedNodePreviewSprite& cached = resources.cachedSprite(request.node.id);
    if (!cached.runtimeHeatmap.isValid()
            || cached.runtimeHeatmapSignature != signature) {
        cached.runtimeHeatmap = createRuntimeHeatmapImage(
                result,
                heatmapProfile,
                desaturated,
                surfaceAspectRatio,
                roundToInt(heatmapBounds(request.area).getHeight()));
        cached.runtimeHeatmapSignature = signature;
    }

    return drawHeatmapImage(
            graphics,
            request.area,
            cached.runtimeHeatmap,
            request.highQuality,
            usesHarmonicLanes(result));
}

void NodePreviewRenderer::paintUncached(
        Graphics& graphics,
        const NodePreviewRenderRequest& request) {
    if (paintRuntimeResult(graphics, request)) {
        return;
    }

    paintQualitative(graphics, request);
}

bool NodePreviewRenderer::paintCachedHeatmap(
        Graphics& graphics,
        const NodePreviewRenderRequest& request) {
    const NodePreviewResult& result = *request.runtimeResult;
    const int width = roundToInt(request.area.getWidth());
    const int height = roundToInt(request.area.getHeight());
    CachedNodePreviewSprite& cached = resources.cachedSprite(request.node.id);
    const String signature = runtimeSignature(result)
            + "|surfaceStyle:"
            + String(request.profile.getSurfaceStyle().materialStyleSignature());

    if (!cached.image.isValid()
            || cached.width != width
            || cached.height != height
            || cached.domain != result.domain
            || cached.scalePolicy != request.profile.getScalePolicy()
            || cached.signature != signature) {
        cached.image = Image(Image::ARGB, width, height, true);
        cached.width = width;
        cached.height = height;
        cached.domain = result.domain;
        cached.scalePolicy = request.profile.getScalePolicy();
        cached.signature = signature;
        Graphics sprite(cached.image);
        if (!drawHeatmap(
                sprite,
                { 0.f, 0.f, (float) width, (float) height },
                result,
                request.profile,
                request.highQuality)) {
            cached.image = {};
            return false;
        }
    }

    graphics.setImageResamplingQuality(usesHarmonicLanes(result)
            ? Graphics::lowResamplingQuality : Graphics::mediumResamplingQuality);
    graphics.drawImage(cached.image, request.area);
    return true;
}

void NodePreviewRenderer::paintQualitative(
        Graphics& graphics,
        const NodePreviewRenderRequest& request) {
    const NodeKind kind = request.node.kind;
    if (kind == NodeKind::Unison) {
        Node displayNode = request.node;
        if (displayNode.id.isEmpty()) {
            for (NodeParameter& parameter : displayNode.parameters) {
                if (parameter.id == "order") {
                    parameter.value = "5";
                }
            }
        }
        UnisonPreviewPainter().paint(
                graphics,
                request.area,
                displayNode,
                request.zoom,
                request.unisonContext);
        return;
    }
    if (kind == NodeKind::Reverb) {
        const CachedNodePreviewSprite& cached = resources.cachedSprite(request.node.id);
        if (cached.runtimeHeatmap.isValid()) {
            drawHeatmapImage(
                    graphics,
                    request.area,
                    cached.runtimeHeatmap,
                    request.highQuality);
            return;
        }
        ReverbPreviewPainter().paint(graphics, request.area, request.node, request.zoom);
        return;
    }
    if (kind == NodeKind::Compressor) {
        paintCompressorTransfer(graphics, request.area, request.node);
        return;
    }
    if (kind == NodeKind::Delay) {
        DelayPreviewPainter().paint(graphics, request.area, request.node, request.zoom);
        return;
    }
    if (kind == NodeKind::Equalizer) {
        Node displayNode = request.node;
        if (displayNode.id.isEmpty()) {
            for (NodeParameter& parameter : displayNode.parameters) {
                if (parameter.id == "band1Gain" || parameter.id == "band5Gain") {
                    parameter.value = "0.68";
                } else if (parameter.id == "band3Gain") {
                    parameter.value = "0.32";
                }
            }
        }
        EqualizerPreviewPainter().paint(
                graphics,
                request.area.reduced(2.f),
                displayNode,
                false);
        return;
    }

    if (kind == NodeKind::Fft || kind == NodeKind::Ifft) {
        NodeIconRenderer::paint(graphics, kind, request.area, 0.88f, NodeIconColour::Monochrome);
        return;
    }

    if (kind == NodeKind::Add || kind == NodeKind::Multiply) {
        drawMathOperationPreview(graphics, request.area, kind == NodeKind::Multiply, request.zoom);
        return;
    }

    if (kind == NodeKind::SpectralLayer) {
        drawSpectralLayerPreview(
                graphics,
                request.area,
                request.node,
                request.profile.getDomain());
        return;
    }

    if (kind == NodeKind::Gain) {
        const NodePreviewResult meters {
                request.node.id,
                PreviewModuleRole::OutputMeters
        };
        drawMeters(
                graphics,
                request.area,
                meters,
                colourForDomain(PortDomain::TimeSignal),
                request.liveOutputLevels,
                NodeParameterMap(request.node).floatValue("gain", 0.5f),
                request.zoom);
        return;
    }

    if (kind == NodeKind::StereoSplit || kind == NodeKind::StereoJoin) {
        const bool split = kind == NodeKind::StereoSplit;
        const float y = request.area.getCentreY();
        const float left = request.area.getX() + request.area.getWidth() * 0.28f;
        const float right = request.area.getRight() - request.area.getWidth() * 0.28f;
        graphics.setColour(colourForDomain(PortDomain::TimeSignal).withAlpha(0.85f));
        graphics.drawLine(Line<float>({ left, y }, { right, y - request.area.getHeight() * 0.18f }), 2.f);
        graphics.drawLine(Line<float>({ left, y }, { right, y + request.area.getHeight() * 0.18f }), 2.f);
        graphics.setColour(CanvasChromePalette::mutedText.withAlpha(0.72f));
        graphics.drawText(split ? "SPLIT" : "JOIN", request.area, Justification::centredBottom);
        return;
    }

    if (kind == NodeKind::ImageSource) {
        auto imageArea = request.area.reduced(
                request.area.getWidth() * 0.12f,
                request.area.getHeight() * 0.16f);
        graphics.setColour(colourForDomain(PortDomain::ControlSignal).withAlpha(0.12f));
        graphics.fillRect(imageArea);
        graphics.setColour(colourForDomain(PortDomain::TimeSignal).withAlpha(0.42f));
        graphics.fillRect(imageArea.removeFromLeft(imageArea.getWidth() * 0.46f).reduced(1.f));
        graphics.setColour(colourForDomain(PortDomain::SpectralMagnitudeSignal).withAlpha(0.36f));
        graphics.fillRect(imageArea.removeFromTop(imageArea.getHeight() * 0.48f).reduced(1.f));
        graphics.setColour(colourForDomain(PortDomain::SpectralPhaseSignal).withAlpha(0.34f));
        graphics.fillRect(imageArea.reduced(1.f));
        return;
    }

    Path curve;
    constexpr int steps = 42;
    for (int index = 0; index < steps; ++index) {
        const float unit = (float) index / (float) (steps - 1);
        const float phase = kind == NodeKind::WaveSource
                ? unit * MathConstants<float>::twoPi * 1.25f
                : unit * MathConstants<float>::twoPi * 1.35f
                        + request.node.id.hashCode() * 0.001f;
        const float value = kind == NodeKind::WaveSource
                ? 0.5f + fastSin(phase) * 0.34f
                : 0.5f + fastSin(phase) * 0.28f;
        const Point<float> point(
                request.area.getX() + unit * request.area.getWidth(),
                request.area.getY() + value * request.area.getHeight());

        if (index == 0) {
            curve.startNewSubPath(point);
        } else {
            curve.lineTo(point);
        }
    }

    const Colour colour = request.node.outputs.empty()
            ? Colour(0xff9aa5b2)
            : colourForDomain(request.node.outputs.front().domain);
    graphics.setColour(colour.withAlpha(kind == NodeKind::WaveSource ? 0.12f : 0.20f));
    graphics.fillRect(request.area);
    graphics.setColour(colour.withAlpha(0.95f));
    graphics.strokePath(
            curve,
            PathStrokeType(2.f * request.zoom, PathStrokeType::curved, PathStrokeType::rounded));
}

}
