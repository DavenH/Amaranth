#include <array>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "ScalarSurfaceShaderSource.h"

#include "GLScalarSurfaceRenderer.h"
#include "GLScalarSurfaceUniforms.h"
#include "ScalarSurfaceProgram.h"
#include "../Presentation/ScalarSurfacePresentation.h"

namespace gl = juce::gl;

namespace {

constexpr const char* vertexShaderSource = R"glsl(
#version 120
varying vec2 surfaceTextureCoordinate;

void main() {
    gl_Position = ftransform();
    surfaceTextureCoordinate = gl_MultiTexCoord0.xy;
}
)glsl";

const std::string fragmentShaderSource = std::string(R"glsl(
#version 120
uniform sampler2D scalarTexture;
uniform sampler2D scalarPaletteTexture;
uniform vec3 negativeAnchor;
uniform vec3 neutralAnchor;
uniform vec3 positiveAnchor;
uniform vec3 signedPalette[9];
uniform float signedPalettePositions[9];
uniform vec3 negativePearlTint;
uniform vec3 neutralPearlTint;
uniform vec3 positivePearlTint;
uniform vec3 negativeEdgeTint;
uniform vec3 positiveEdgeTint;
uniform vec3 directionalDetailColours[3];
uniform vec2 textureStep;
uniform vec2 textureToDomainScale;
uniform vec2 detailBoundaryStart;
uniform vec2 detailBoundaryEnd;
uniform vec4 hillshadeWeights;
uniform vec3 obscuranceBiases;
uniform vec3 lightDirection;
uniform float surfaceAspectRatio;
uniform float opacity;
uniform float opacityValueScale;
uniform float reliefScale;
uniform float ambientStrength;
uniform float diffuseStrength;
uniform float specularStrength;
uniform float pearlTintStrength;
uniform float obscuranceStrength;
uniform float obscuranceScale;
uniform float exposureStrength;
uniform float exposureScale;
uniform float exposureBias;
uniform float detailReliefScale;
uniform float embossLimit;
uniform float embossStrength;
uniform float detailGradientKnee;
uniform float detailEnergyKnee;
uniform float edgeTintStrength;
uniform float neutralAccentWidth;
uniform float shadedSlopeScale;
uniform float shadedHighlightStrength;
uniform float shadedShadowStrength;
uniform int paletteKind;
uniform int reliefKind;
uniform int detailColourKind;
uniform int opacityPower;
uniform int specularPower;

varying vec2 surfaceTextureCoordinate;

)glsl") + ScalarSurfaceShader::body + R"glsl(
void main() {
    gl_FragColor = scalarSurfaceColour(surfaceTextureCoordinate);
}
)glsl";

void clearGlErrors() {
    while (gl::glGetError() != gl::GL_NO_ERROR) {
    }
}

int channelError(juce::uint8 actual, juce::uint8 expected) {
    const int difference = (int) actual - (int) expected;
    return difference < 0 ? -difference : difference;
}

void restoreCapability(unsigned int capability, bool enabled) {
    if (enabled) {
        gl::glEnable(capability);
    } else {
        gl::glDisable(capability);
    }
}

class ScalarSurfaceValidationGlState {
public:
    ScalarSurfaceValidationGlState() {
        framebuffer = juce::OpenGLFrameBuffer::getCurrentFrameBufferTarget();
        gl::glGetIntegerv(gl::GL_VIEWPORT, viewport);
        gl::glGetIntegerv(gl::GL_ACTIVE_TEXTURE, &activeTexture);
        gl::glGetIntegerv(gl::GL_CURRENT_PROGRAM, &program);
        gl::glGetIntegerv(gl::GL_MATRIX_MODE, &matrixMode);
        gl::glGetFloatv(gl::GL_COLOR_CLEAR_VALUE, clearColour);
        gl::glActiveTexture(gl::GL_TEXTURE0);
        gl::glGetIntegerv(gl::GL_TEXTURE_BINDING_2D, &texture0);
        gl::glActiveTexture(gl::GL_TEXTURE1);
        gl::glGetIntegerv(gl::GL_TEXTURE_BINDING_2D, &texture1);
        gl::glActiveTexture((unsigned int) activeTexture);
        blendEnabled = gl::glIsEnabled(gl::GL_BLEND) != 0;
        depthEnabled = gl::glIsEnabled(gl::GL_DEPTH_TEST) != 0;
        scissorEnabled = gl::glIsEnabled(gl::GL_SCISSOR_TEST) != 0;
        textureEnabled = gl::glIsEnabled(gl::GL_TEXTURE_2D) != 0;
    }

    ~ScalarSurfaceValidationGlState() {
        gl::glUseProgram((unsigned int) program);
        if (matricesPushed) {
            gl::glMatrixMode(gl::GL_MODELVIEW);
            gl::glPopMatrix();
            gl::glMatrixMode(gl::GL_PROJECTION);
            gl::glPopMatrix();
        }
        gl::glMatrixMode((unsigned int) matrixMode);
        gl::glBindFramebuffer(gl::GL_FRAMEBUFFER, framebuffer);
        gl::glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        gl::glClearColor(clearColour[0], clearColour[1], clearColour[2], clearColour[3]);
        restoreCapability(gl::GL_BLEND, blendEnabled);
        restoreCapability(gl::GL_DEPTH_TEST, depthEnabled);
        restoreCapability(gl::GL_SCISSOR_TEST, scissorEnabled);
        restoreCapability(gl::GL_TEXTURE_2D, textureEnabled);
        gl::glActiveTexture(gl::GL_TEXTURE0);
        gl::glBindTexture(gl::GL_TEXTURE_2D, (unsigned int) texture0);
        gl::glActiveTexture(gl::GL_TEXTURE1);
        gl::glBindTexture(gl::GL_TEXTURE_2D, (unsigned int) texture1);
        gl::glActiveTexture((unsigned int) activeTexture);
    }

    void prepare(int width, int height, unsigned int shaderProgram) {
        gl::glDisable(gl::GL_BLEND);
        gl::glDisable(gl::GL_DEPTH_TEST);
        gl::glDisable(gl::GL_SCISSOR_TEST);
        gl::glEnable(gl::GL_TEXTURE_2D);
        gl::glViewport(0, 0, width, height);
        gl::glMatrixMode(gl::GL_PROJECTION);
        gl::glPushMatrix();
        gl::glLoadIdentity();
        gl::glMatrixMode(gl::GL_MODELVIEW);
        gl::glPushMatrix();
        gl::glLoadIdentity();
        gl::glUseProgram(shaderProgram);
        matricesPushed = true;
    }

private:
    int viewport[4] {};
    int activeTexture {};
    int texture0 {};
    int texture1 {};
    int program {};
    int matrixMode {};
    float clearColour[4] {};
    unsigned int framebuffer {};
    bool blendEnabled {};
    bool depthEnabled {};
    bool scissorEnabled {};
    bool textureEnabled {};
    bool matricesPushed {};
};

void drawValidationQuad() {
    gl::glBegin(gl::GL_QUADS);
    gl::glTexCoord2f(0.f, 0.f);
    gl::glVertex2f(-1.f, -1.f);
    gl::glTexCoord2f(0.f, 1.f);
    gl::glVertex2f(1.f, -1.f);
    gl::glTexCoord2f(1.f, 1.f);
    gl::glVertex2f(1.f, 1.f);
    gl::glTexCoord2f(1.f, 0.f);
    gl::glVertex2f(-1.f, 1.f);
    gl::glEnd();
}

int maximumValidationError(
        const juce::PixelARGB* pixels,
        const ScalarSurfaceHeightScales& scales,
        const ScalarSurfaceMaterial& material,
        float surfaceAspectRatio) {
    int maximumError = 0;
    for (int column = 0; column < scales.columns; ++column) {
        for (int row = 0; row < scales.rows; ++row) {
            const int index = column * scales.rows + row;
            const juce::Colour expected = ScalarSurfaceProgram::isProgram(material)
                    ? ScalarSurfaceProgram::colourAt(scales, index)
                    : ScalarSurfaceMaterialEvaluator::colourFor(
                    scales.packedValues[(size_t) index * 4],
                    ScalarSurfaceMaterialEvaluator::derivativesAt(
                            scales,
                            column,
                            row,
                            material,
                            surfaceAspectRatio),
                    material);
            const juce::PixelARGB& actual = pixels[row * scales.columns + column];
            maximumError = juce::jmax(
                    maximumError,
                    channelError(actual.getRed(), expected.getRed()));
            maximumError = juce::jmax(
                    maximumError,
                    channelError(actual.getGreen(), expected.getGreen()));
            maximumError = juce::jmax(
                    maximumError,
                    channelError(actual.getBlue(), expected.getBlue()));
            maximumError = juce::jmax(
                    maximumError,
                    channelError(actual.getAlpha(), expected.getAlpha()));
        }
    }
    return maximumError;
}

}

bool ScalarSurfaceUploadState::needsUpload(const ScalarSurfaceRenderData& data) const {
    return !data.hasStableRevision
            || source != data.values
            || revision != data.revision
            || columns != data.columns
            || rows != data.rows
            || valueScale != data.valueScale
            || valueOffset != data.valueOffset
            || relief != data.material.relief
            || blurRadii != data.material.blurRadii;
}

void ScalarSurfaceUploadState::markUploaded(const ScalarSurfaceRenderData& data) {
    source = data.values;
    revision = data.revision;
    columns = data.columns;
    rows = data.rows;
    valueScale = data.valueScale;
    valueOffset = data.valueOffset;
    relief = data.material.relief;
    blurRadii = data.material.blurRadii;
}

void ScalarSurfaceUploadState::clear() {
    source = nullptr;
    revision = 0;
    columns = 0;
    rows = 0;
    valueScale = 0.f;
    valueOffset = 0.f;
}

bool GLScalarSurfaceRenderer::draw(const ScalarSurfaceRenderData& data) {
    if (!data.isValid()) {
        return false;
    }
    const bool useShader = std::getenv("CYCLE_DISABLE_SCALAR_SURFACE_SHADER") == nullptr
            && compileProgram();
    if ((!useShader && !ScalarSurfaceProgram::isProgram(data.material))
            || (useShader && !ensureScalarPaletteTexture()) || !ensureTexture(data)) {
        return false;
    }

    gl::glActiveTexture(gl::GL_TEXTURE1);
    gl::glBindTexture(gl::GL_TEXTURE_2D, scalarPaletteTexture);
    gl::glActiveTexture(gl::GL_TEXTURE0);
    if (useShader) {
        validateGpuParity();
    }

    gl::glUseProgram(useShader ? program : 0);
    gl::glEnable(gl::GL_TEXTURE_2D);
    gl::glBindTexture(gl::GL_TEXTURE_2D, texture);
    int previousTextureMode {};
    gl::glGetTexEnviv(gl::GL_TEXTURE_ENV, gl::GL_TEXTURE_ENV_MODE, &previousTextureMode);
    if (useShader) {
        setMaterialUniforms(data);
    } else {
        gl::glTexEnvi(gl::GL_TEXTURE_ENV, gl::GL_TEXTURE_ENV_MODE, gl::GL_REPLACE);
    }

    gl::glBegin(gl::GL_QUADS);
    const int spans = data.columnPositions != nullptr ? data.columns - 1 : 1;
    for (int index = 0; index < spans; ++index) {
        auto bounds = data.bounds;
        if (data.columnPositions != nullptr) {
            bounds = juce::Rectangle<float>::leftTopRightBottom(data.columnPositions[index], bounds.getY(),
                    data.columnPositions[index + 1], bounds.getBottom());
        }
        const auto vertices = ScalarSurfacePresentation::quad(bounds, (float) index / spans, (float) (index + 1) / spans);
        for (const auto& vertex : vertices) {
            gl::glTexCoord2f(vertex.u, vertex.v);
            gl::glVertex2f(vertex.x, vertex.y);
        }
    }
    gl::glEnd();

    gl::glTexEnvi(gl::GL_TEXTURE_ENV, gl::GL_TEXTURE_ENV_MODE, previousTextureMode);
    gl::glUseProgram(0);
    gl::glDisable(gl::GL_TEXTURE_2D);
    ++diagnostics.drawCount;
    return true;
}

void GLScalarSurfaceRenderer::clearResources() {
    if (texture != 0) {
        gl::glDeleteTextures(1, &texture);
    }
    if (scalarPaletteTexture != 0) {
        gl::glDeleteTextures(1, &scalarPaletteTexture);
    }
    if (program != 0) {
        gl::glDeleteProgram(program);
    }

    uploadState.clear();
    packedHeightScales.clear();
    program = 0;
    texture = 0;
    scalarPaletteTexture = 0;
    compileAttempted = false;
    usingFloatTexture = false;
    textureCapabilityFailed = false;
    diagnostics.capabilityAvailable = false;
    diagnostics.gpuValidationAttempted = false;
    diagnostics.gpuValidationPassed = false;
    diagnostics.gpuValidationMaximumError = 0;
}

bool GLScalarSurfaceRenderer::compileProgram() {
    if (program != 0) {
        return true;
    }
    if (compileAttempted) {
        return false;
    }

    compileAttempted = true;
    const unsigned int vertexShader = compileShader(gl::GL_VERTEX_SHADER, vertexShaderSource);
    const unsigned int fragmentShader = compileShader(gl::GL_FRAGMENT_SHADER, fragmentShaderSource.c_str());
    if (vertexShader == 0 || fragmentShader == 0) {
        if (vertexShader != 0) {
            gl::glDeleteShader(vertexShader);
        }
        if (fragmentShader != 0) {
            gl::glDeleteShader(fragmentShader);
        }
        return false;
    }

    program = gl::glCreateProgram();
    gl::glAttachShader(program, vertexShader);
    gl::glAttachShader(program, fragmentShader);
    gl::glLinkProgram(program);
    gl::glDeleteShader(vertexShader);
    gl::glDeleteShader(fragmentShader);

    int linked = 0;
    gl::glGetProgramiv(program, gl::GL_LINK_STATUS, &linked);
    if (linked == 0) {
        gl::glDeleteProgram(program);
        program = 0;
        return false;
    }

    diagnostics.capabilityAvailable = true;
    return true;
}

bool GLScalarSurfaceRenderer::ensureScalarPaletteTexture() {
    if (scalarPaletteTexture != 0) {
        return true;
    }

    const auto& pixels = ScalarSurfacePresentation::palettePixels();
    if (pixels.rgba.empty()) {
        return false;
    }

    gl::glGenTextures(1, &scalarPaletteTexture);
    gl::glActiveTexture(gl::GL_TEXTURE1);
    gl::glBindTexture(gl::GL_TEXTURE_2D, scalarPaletteTexture);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_MIN_FILTER, gl::GL_NEAREST);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_MAG_FILTER, gl::GL_NEAREST);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_WRAP_S, gl::GL_CLAMP_TO_EDGE);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_WRAP_T, gl::GL_CLAMP_TO_EDGE);
    gl::glPixelStorei(gl::GL_UNPACK_ALIGNMENT, 1);
    clearGlErrors();
    gl::glTexImage2D(
            gl::GL_TEXTURE_2D,
            0,
            gl::GL_RGBA,
            pixels.width,
            pixels.height,
            0,
            gl::GL_RGBA,
            gl::GL_UNSIGNED_BYTE,
            pixels.rgba.data());
    const bool succeeded = gl::glGetError() == gl::GL_NO_ERROR;
    gl::glActiveTexture(gl::GL_TEXTURE0);
    if (!succeeded) {
        gl::glDeleteTextures(1, &scalarPaletteTexture);
        scalarPaletteTexture = 0;
    }
    return succeeded;
}

bool GLScalarSurfaceRenderer::ensureTexture(const ScalarSurfaceRenderData& data) {
    if (textureCapabilityFailed) {
        return false;
    }

    if (texture == 0) {
        gl::glGenTextures(1, &texture);
        ++diagnostics.allocationCount;
    }

    if (textureMatches(data)) {
        return true;
    }

    return uploadTexture(data);
}

bool GLScalarSurfaceRenderer::uploadTexture(const ScalarSurfaceRenderData& data) {
    ScalarSurfaceHeightScales scales = ScalarSurfaceMaterialEvaluator::createHeightScales(
            data.values,
            data.valueCount,
            data.columns,
            data.rows,
            data.material,
            data.valueScale,
            data.valueOffset);
    if (!scales.isValid()) {
        return false;
    }
    packedHeightScales = std::move(scales.packedValues);

    gl::glBindTexture(gl::GL_TEXTURE_2D, texture);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_MIN_FILTER, gl::GL_LINEAR);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_MAG_FILTER, gl::GL_LINEAR);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_WRAP_S, gl::GL_CLAMP_TO_EDGE);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_WRAP_T, gl::GL_CLAMP_TO_EDGE);
    gl::glPixelStorei(gl::GL_UNPACK_ALIGNMENT, 1);

    clearGlErrors();
    gl::glTexImage2D(
            gl::GL_TEXTURE_2D,
            0,
            gl::GL_RGBA32F,
            data.rows,
            data.columns,
            0,
            gl::GL_RGBA,
            gl::GL_FLOAT,
            packedHeightScales.data());
    usingFloatTexture = gl::glGetError() == gl::GL_NO_ERROR;

    if (!usingFloatTexture) {
        clearGlErrors();
        gl::glTexImage2D(
                gl::GL_TEXTURE_2D,
                0,
                gl::GL_RGBA,
                data.rows,
                data.columns,
                0,
                gl::GL_RGBA,
                gl::GL_FLOAT,
                packedHeightScales.data());
        usingFloatTexture = gl::glGetError() == gl::GL_NO_ERROR;
    }

    if (!usingFloatTexture) {
        textureCapabilityFailed = true;
        return false;
    }

    uploadState.markUploaded(data);
    ++diagnostics.uploadCount;
    return true;
}

bool GLScalarSurfaceRenderer::textureMatches(const ScalarSurfaceRenderData& data) const {
    return !uploadState.needsUpload(data);
}

void GLScalarSurfaceRenderer::validateGpuParity() {
    if (diagnostics.gpuValidationAttempted
            || std::getenv("CYCLE_VALIDATE_SCALAR_SURFACE_SHADER") == nullptr) {
        return;
    }

    diagnostics.gpuValidationAttempted = true;
    juce::OpenGLContext* context = juce::OpenGLContext::getCurrentContext();
    constexpr int columns = 17;
    constexpr int rows = 17;
    // Driver texture sampling differs slightly from the CPU edge clamps after
    // the wider smoothed derivative stencil and stronger signed relief.
    constexpr int tolerance = 8;
    const std::array<float, 25> tile {
            0.08f, 0.14f, 0.22f, 0.14f, 0.08f,
            0.18f, 0.30f, 0.42f, 0.30f, 0.18f,
            0.34f, 0.48f, 0.72f, 0.48f, 0.34f,
            0.58f, 0.70f, 0.86f, 0.70f, 0.58f,
            0.78f, 0.88f, 0.96f, 0.88f, 0.78f
    };
    std::array<float, columns * rows> values;
    for (int column = 0; column < columns; ++column) {
        for (int row = 0; row < rows; ++row) {
            values[(size_t) column * rows + row] = tile[(size_t) (column % 5) * 5 + row % 5];
        }
    }
    const std::array<ScalarSurfaceMaterial, 18> materials {
            ScalarSurfaceMaterial::greyscale(),
            ScalarSurfaceMaterial::savedProgram(15),
            ScalarSurfaceMaterial::savedProgram(16),
            ScalarSurfaceMaterial::savedProgram(17),
            ScalarSurfaceMaterial::savedProgram(18),
            ScalarSurfaceMaterial::savedProgram(19),
            ScalarSurfaceMaterial::savedProgram(20),
            ScalarSurfaceMaterial::savedProgram(21),
            ScalarSurfaceMaterial::icyHotProgram(false),
            ScalarSurfaceMaterial::icyHotProgram(true),
            ScalarSurfaceMaterial::signedAmplitude(),
            ScalarSurfaceMaterial::signedAmplitudeFlat(),
            ScalarSurfaceMaterial::bipolarShaded(),
            ScalarSurfaceMaterial::blueDepth(),
            ScalarSurfaceMaterial::blueDepthDirectionalDetail(),
            ScalarSurfaceMaterial::unipolarMagnitude(),
            ScalarSurfaceMaterial::bipolarMagnitude(),
            ScalarSurfaceMaterial::bipolarPhase()
    };
    if (context == nullptr) {
        DBG("ScalarSurfaceGpuValidation failed: no current OpenGL context");
        return;
    }

    ScalarSurfaceValidationGlState savedState;
    juce::OpenGLFrameBuffer framebuffer;
    if (!framebuffer.initialise(*context, columns, rows)) {
        DBG("ScalarSurfaceGpuValidation failed: framebuffer unavailable");
        return;
    }

    unsigned int validationTexture = 0;
    gl::glGenTextures(1, &validationTexture);
    gl::glActiveTexture(gl::GL_TEXTURE0);
    gl::glBindTexture(gl::GL_TEXTURE_2D, validationTexture);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_MIN_FILTER, gl::GL_LINEAR);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_MAG_FILTER, gl::GL_LINEAR);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_WRAP_S, gl::GL_CLAMP_TO_EDGE);
    gl::glTexParameteri(gl::GL_TEXTURE_2D, gl::GL_TEXTURE_WRAP_T, gl::GL_CLAMP_TO_EDGE);
    savedState.prepare(columns, rows, program);

    int maximumError = 0;
    bool readSucceeded = true;
    std::array<juce::PixelARGB, columns * rows> pixels;
    for (const ScalarSurfaceMaterial& material: materials) {
        const ScalarSurfaceHeightScales scales =
                ScalarSurfaceMaterialEvaluator::createHeightScales(
                        values.data(), (int) values.size(), columns, rows, material);
        gl::glBindTexture(gl::GL_TEXTURE_2D, validationTexture);
        gl::glTexImage2D(
                gl::GL_TEXTURE_2D,
                0,
                gl::GL_RGBA32F,
                rows,
                columns,
                0,
                gl::GL_RGBA,
                gl::GL_FLOAT,
                scales.packedValues.data());
        framebuffer.makeCurrentAndClear();
        gl::glBindTexture(gl::GL_TEXTURE_2D, validationTexture);

        ScalarSurfaceRenderData data;
        data.values = values.data();
        data.valueCount = (int) values.size();
        data.material = material;
        data.columns = columns;
        data.rows = rows;
        data.bounds = { 0.f, 0.f, (float) columns, (float) rows };
        setMaterialUniforms(data);

        drawValidationQuad();
        gl::glFinish();

        readSucceeded = framebuffer.readPixels(
                pixels.data(), { 0, 0, columns, rows }) && readSucceeded;
        maximumError = juce::jmax(
                maximumError,
                maximumValidationError(
                        pixels.data(), scales, material, 1.f));
    }

    gl::glDeleteTextures(1, &validationTexture);

    diagnostics.gpuValidationMaximumError = maximumError;
    diagnostics.gpuValidationPassed = readSucceeded && maximumError <= tolerance;
    DBG(juce::String("ScalarSurfaceGpuValidation ")
            + juce::String(diagnostics.gpuValidationPassed ? "passed" : "failed")
            + " maximumChannelError=" + juce::String(maximumError));
}

void GLScalarSurfaceRenderer::setMaterialUniforms(const ScalarSurfaceRenderData& data) const {
    const ScalarSurfaceMaterial& material = data.material;
    gl::glUniform1i(gl::glGetUniformLocation(program, "scalarTexture"), 0);
    gl::glUniform1i(gl::glGetUniformLocation(program, "scalarPaletteTexture"), 1);
    const auto sampling = ScalarSurfacePresentation::sampling(data.columns, data.rows, material, data.bounds);
    ScalarSurfaceUniforms::setPalette(program, material);
    ScalarSurfaceUniforms::setSampling(program, sampling);
    ScalarSurfaceUniforms::setLighting(program, material, sampling.surfaceAspectRatio);
    ScalarSurfaceUniforms::setFloat(program, "opacity", material.opacity);
    ScalarSurfaceUniforms::setFloat(program, "opacityValueScale", material.opacityValueScale);
    gl::glUniform1i(
            gl::glGetUniformLocation(program, "paletteKind"),
            (int) material.palette);
    gl::glUniform1i(
            gl::glGetUniformLocation(program, "reliefKind"),
            (int) material.relief);
    gl::glUniform1i(
            gl::glGetUniformLocation(program, "detailColourKind"),
            (int) material.detailColour);
    gl::glUniform1i(gl::glGetUniformLocation(program, "opacityPower"), material.opacityPower);
    gl::glUniform1i(gl::glGetUniformLocation(program, "specularPower"), material.specularPower);
}

unsigned int GLScalarSurfaceRenderer::compileShader(unsigned int type, const char* source) {
    const unsigned int shader = gl::glCreateShader(type);
    if (shader == 0) {
        return 0;
    }

    gl::glShaderSource(shader, 1, &source, nullptr);
    gl::glCompileShader(shader);

    int compiled = 0;
    gl::glGetShaderiv(shader, gl::GL_COMPILE_STATUS, &compiled);
    if (compiled == 0) {
        gl::glDeleteShader(shader);
        return 0;
    }

    return shader;
}
