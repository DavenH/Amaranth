#include <array>
#include <vector>

#include <QDebug>
#include <QMatrix4x4>
#include <QOpenGLBuffer>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions_3_2_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QQuickOpenGLUtils>

#include "SurfaceViewport.h"

namespace {

constexpr int gridSamples = 64;
constexpr int triangleIndexCount = (gridSamples - 1) * (gridSamples - 1) * 6;
constexpr int lineIndexCount = 4 * gridSamples * (gridSamples - 1);

constexpr char vertexShader[] = R"GLSL(#version 150
in vec2 gridPosition;
uniform mat4 matrix;
uniform float heightScale;
uniform float phase;
out float height;
out vec3 normal;
void main() {
    float x = gridPosition.x;
    float z = gridPosition.y;
    float a = 2.4 * x + phase;
    float b = 2.1 * z - phase;
    height = sin(a) * cos(b);
    float dx = heightScale * 2.4 * cos(a) * cos(b);
    float dz = -heightScale * 2.1 * sin(a) * sin(b);
    normal = normalize(vec3(-dx, 1.0, -dz));
    gl_Position = matrix * vec4(x, heightScale * height, z, 1.0);
}
)GLSL";

constexpr char fragmentShader[] = R"GLSL(#version 150
in float height;
in vec3 normal;
uniform bool drawLines;
out vec4 fragmentColor;
void main() {
    vec3 low = vec3(0.08, 0.27, 0.52);
    vec3 high = vec3(0.16, 0.78, 0.69);
    vec3 color = mix(low, high, clamp(0.5 + 0.5 * height, 0.0, 1.0));
    float light = 0.30 + 0.70 * max(dot(normalize(normal),
                                      normalize(vec3(-0.4, 1.0, 0.6))), 0.0);
    fragmentColor = vec4(drawLines ? vec3(0.07, 0.16, 0.20) : color * light, 1.0);
}
)GLSL";

struct OpenGLStateReset {
    ~OpenGLStateReset() { QQuickOpenGLUtils::resetOpenGLState(); }
};

class SurfaceRenderer final : public QQuickFramebufferObject::Renderer,
                              protected QOpenGLFunctions_3_2_Core {
public:
    void synchronize(QQuickFramebufferObject* item) override;
    QOpenGLFramebufferObject* createFramebufferObject(const QSize& size) override;
    void render() override;

private:
    bool initialize();
    void uploadGeometry();
    void drawSurface(const QSize& size);

    bool m_initializationAttempted = false;
    bool m_ready = false;
    bool m_wireframe = false;
    float m_yaw = -25.0f;
    float m_pitch = 35.0f;
    float m_distance = 5.2f;
    float m_heightScale = 0.65f;
    float m_phase = 0.0f;

    // Qt destroys its renderer on the render thread with the context current.
    QOpenGLShaderProgram m_program;
    QOpenGLBuffer m_vertices { QOpenGLBuffer::VertexBuffer };
    QOpenGLBuffer m_indices { QOpenGLBuffer::IndexBuffer };
    QOpenGLVertexArrayObject m_vertexArray;
};

void SurfaceRenderer::synchronize(QQuickFramebufferObject* item) {
    const auto* viewport = static_cast<SurfaceViewport*>(item);
    m_yaw = static_cast<float>(viewport->yaw());
    m_pitch = static_cast<float>(viewport->pitch());
    m_distance = static_cast<float>(viewport->distance());
    m_heightScale = static_cast<float>(viewport->heightScale());
    m_phase = static_cast<float>(viewport->phase());
    m_wireframe = viewport->wireframe();
}

QOpenGLFramebufferObject* SurfaceRenderer::createFramebufferObject(const QSize& size) {
    QOpenGLFramebufferObjectFormat format;
    format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
    format.setSamples(0);
    return new QOpenGLFramebufferObject(size, format);
}

bool SurfaceRenderer::initialize() {
    m_initializationAttempted = true;
    if (!initializeOpenGLFunctions()) {
        qCritical() << "SurfaceViewport requires desktop OpenGL 3.2 core or newer";
        return false;
    }

    if (!m_program.addShaderFromSourceCode(QOpenGLShader::Vertex, vertexShader)
            || !m_program.addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShader)) {
        qCritical() << "SurfaceViewport shader compilation failed:" << m_program.log();
        return false;
    }
    m_program.bindAttributeLocation("gridPosition", 0);
    if (!m_program.link()) {
        qCritical() << "SurfaceViewport shader link failed:" << m_program.log();
        return false;
    }

    if (!m_vertexArray.create() || !m_vertices.create() || !m_indices.create()) {
        qCritical() << "SurfaceViewport could not create OpenGL geometry resources";
        return false;
    }
    uploadGeometry();
    return true;
}

void SurfaceRenderer::uploadGeometry() {
    std::array<float, gridSamples * gridSamples * 2> vertices {};
    for (int z = 0; z < gridSamples; ++z) {
        for (int x = 0; x < gridSamples; ++x) {
            const int offset = 2 * (z * gridSamples + x);
            vertices[offset] = 3.0f * x / (gridSamples - 1) - 1.5f;
            vertices[offset + 1] = 3.0f * z / (gridSamples - 1) - 1.5f;
        }
    }

    std::vector<GLuint> indices;
    indices.reserve(triangleIndexCount + lineIndexCount);
    for (int z = 0; z < gridSamples - 1; ++z) {
        for (int x = 0; x < gridSamples - 1; ++x) {
            const GLuint a = z * gridSamples + x;
            const GLuint b = a + 1;
            const GLuint c = a + gridSamples;
            const GLuint d = c + 1;
            indices.insert(indices.end(), { a, c, b, b, c, d });
        }
    }
    for (int z = 0; z < gridSamples; ++z) {
        for (int x = 0; x < gridSamples; ++x) {
            const GLuint a = z * gridSamples + x;
            if (x + 1 < gridSamples) {
                indices.insert(indices.end(), { a, a + 1 });
            }
            if (z + 1 < gridSamples) {
                indices.insert(indices.end(), { a, a + gridSamples });
            }
        }
    }

    QOpenGLVertexArrayObject::Binder vertexArrayBinding(&m_vertexArray);
    m_vertices.bind();
    m_vertices.setUsagePattern(QOpenGLBuffer::StaticDraw);
    m_vertices.allocate(vertices.data(), static_cast<int>(sizeof(vertices)));
    m_indices.bind();
    m_indices.setUsagePattern(QOpenGLBuffer::StaticDraw);
    m_indices.allocate(indices.data(), static_cast<int>(indices.size() * sizeof(GLuint)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    m_vertices.release();
}

void SurfaceRenderer::drawSurface(const QSize& size) {
    QMatrix4x4 projection;
    projection.perspective(45.0f, float(size.width()) / size.height(), 0.05f, 100.0f);
    QMatrix4x4 view;
    view.translate(0.0f, 0.0f, -qBound(0.5f, m_distance, 50.0f));
    view.rotate(m_pitch, 1.0f, 0.0f, 0.0f);
    view.rotate(m_yaw, 0.0f, 1.0f, 0.0f);

    m_program.bind();
    m_program.setUniformValue("matrix", projection * view);
    m_program.setUniformValue("heightScale", m_heightScale);
    m_program.setUniformValue("phase", m_phase);
    m_program.setUniformValue("drawLines", false);
    QOpenGLVertexArrayObject::Binder vertexArrayBinding(&m_vertexArray);
    if (m_wireframe) {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0f, 1.0f);
    }
    glDrawElements(GL_TRIANGLES, triangleIndexCount, GL_UNSIGNED_INT, nullptr);
    glDisable(GL_POLYGON_OFFSET_FILL);
    if (m_wireframe) {
        m_program.setUniformValue("drawLines", true);
        glLineWidth(1.0f);
        const auto* offset = reinterpret_cast<const void*>(triangleIndexCount * sizeof(GLuint));
        glDrawElements(GL_LINES, lineIndexCount, GL_UNSIGNED_INT, offset);
    }
    m_program.release();
}

void SurfaceRenderer::render() {
    const OpenGLStateReset resetState;
    if (!m_initializationAttempted) {
        m_ready = initialize();
    }
    if (!isInitialized()) {
        return;
    }

    const QSize size = framebufferObject()->size();
    glViewport(0, 0, size.width(), size.height());
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glDepthRange(0.0, 1.0);
    glClearDepth(1.0);
    glClearColor(17.0f / 255.0f, 24.0f / 255.0f, 32.0f / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    if (m_ready && size.width() > 0 && size.height() > 0) {
        drawSurface(size);
    }
}

} // namespace

SurfaceViewport::SurfaceViewport(QQuickItem* parent) :
        QQuickFramebufferObject(parent) {
    setMirrorVertically(true);
}

QQuickFramebufferObject::Renderer* SurfaceViewport::createRenderer() const {
    return new SurfaceRenderer;
}

void SurfaceViewport::setYaw(double value) {
    if (m_yaw == value) {
        return;
    }
    m_yaw = value;
    emit yawChanged();
    update();
}

void SurfaceViewport::setPitch(double value) {
    if (m_pitch == value) {
        return;
    }
    m_pitch = value;
    emit pitchChanged();
    update();
}

void SurfaceViewport::setDistance(double value) {
    if (m_distance == value) {
        return;
    }
    m_distance = value;
    emit distanceChanged();
    update();
}

void SurfaceViewport::setHeightScale(double value) {
    if (m_heightScale == value) {
        return;
    }
    m_heightScale = value;
    emit heightScaleChanged();
    update();
}

void SurfaceViewport::setPhase(double value) {
    if (m_phase == value) {
        return;
    }
    m_phase = value;
    emit phaseChanged();
    update();
}

void SurfaceViewport::setWireframe(bool value) {
    if (m_wireframe == value) {
        return;
    }
    m_wireframe = value;
    emit wireframeChanged();
    update();
}
