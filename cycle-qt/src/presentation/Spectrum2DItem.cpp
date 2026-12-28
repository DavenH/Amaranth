#include <algorithm>
#include <optional>
#include <type_traits>
#include <utility>

#include <QLinearGradient>
#include <QPainter>
#include <QPolygonF>
#include <QThread>
#include <QVariantMap>

#include <UI/Presentation/PointOverlayPresentation.h>

#include "Spectrum2DItem.h"
#include "ObservedPaintedItem.h"
#include "ColumnSurfaceItem.h"
#include "NativeControlText.h"

namespace CycleQt {
namespace {

namespace Presentation = Spectrum2DPresentation;
using Frame = Presentation::Frame;

bool sameBounds(const ViewportGeometry::Bounds& a, const ViewportGeometry::Bounds& b) {
    return a.width == b.width && a.height == b.height && a.paddingLeft == b.paddingLeft
            && a.paddingRight == b.paddingRight && a.verticalPadding == b.verticalPadding;
}

QColor nativeColour(const Color& colour) {
    return QColor::fromRgbF(colour.v[0], colour.v[1], colour.v[2], colour.alpha());
}

void drawLine(QPainter& painter, const Presentation::Line& line) {
    QLinearGradient gradient(line.x1, line.y1, line.x2, line.y2);
    gradient.setColorAt(0, nativeColour(line.first));
    gradient.setColorAt(1, nativeColour(line.second));
    painter.setPen(QPen(QBrush(gradient), 1));
    painter.drawLine(QLineF(line.x1, line.y1, line.x2, line.y2));
}

void draw(QPainter& painter, const Presentation::Drawing& drawing) {
    for (const auto& command : drawing) {
        std::visit([&painter](const auto& primitive) {
            using Primitive = std::decay_t<decltype(primitive)>;
            if constexpr (std::is_same_v<Primitive, Presentation::Fill>) {
                QLinearGradient gradient(primitive.x1, primitive.y1, primitive.x1, primitive.y2);
                gradient.setColorAt(0, nativeColour(primitive.first));
                gradient.setColorAt(1, nativeColour(primitive.second));
                const QRectF rect(QPointF(primitive.x1, primitive.y1), QPointF(primitive.x2, primitive.y2));
                painter.fillRect(rect.normalized(), gradient);
            } else if constexpr (std::is_same_v<Primitive, Presentation::Line>) {
                drawLine(painter, primitive);
            } else {
                QPolygonF points;
                points.reserve(qsizetype(primitive.points.size()));
                for (const auto& point : primitive.points) {
                    points.append(QPointF(point.x, point.y));
                }
                painter.setPen(QPen(nativeColour(primitive.colour), 1));
                painter.drawPolyline(points);
            }
        }, command);
    }
}

bool sameLine(const Presentation::Line& a, const Presentation::Line& b) {
    return a.x1 == b.x1 && a.y1 == b.y1 && a.x2 == b.x2 && a.y2 == b.y2
            && a.first == b.first && a.second == b.second;
}

class PaintLayer final : public ObservedPaintedItem {
public:
    enum class Pass { BeforeTail, AfterTail };

    PaintLayer(Pass pass, QQuickItem* parent) :
            ObservedPaintedItem (parent, "Spectrum2DPaintLayer")
        ,   pass                (pass) {
        setAcceptedMouseButtons(Qt::NoButton);
        setClip(true);
    }

    void publish(std::shared_ptr<const Frame> next) {
        const bool repaint = pass == Pass::BeforeTail || !samePaint(next);
        frame = std::move(next);
        if (repaint) {
            update();
        }
    }

    void paint(QPainter* painter) override {
        const auto retained = frame;
        if (!retained) {
            return;
        }
        painter->save();
        painter->setClipRect(boundingRect(), Qt::IntersectClip);
        painter->setRenderHint(QPainter::Antialiasing, false);
        if (pass == Pass::BeforeTail) {
            draw(*painter, retained->background);
            drawLine(*painter, retained->threshold);
            draw(*painter, retained->beforeTail);
        } else {
            for (const auto& line : retained->afterTail) {
                drawLine(*painter, line);
            }
        }
        painter->restore();
    }

private:
    [[nodiscard]] bool samePaint(const std::shared_ptr<const Frame>& next) const {
        if (frame == next) {
            return true;
        }
        if (!frame || !next) {
            return false;
        }
        return std::equal(frame->afterTail.begin(), frame->afterTail.end(),
                next->afterTail.begin(), next->afterTail.end(), sameLine);
    }

    Pass pass;
    std::shared_ptr<const Frame> frame;
};

// Stable representation adapter only: the authoritative renderer is
// ColumnSurfaceItem (straight RGBA interpolation and original quad submission).
// The shared presenter supplies every coordinate/colour; this translates the
// dense fill's top/base pairs to its existing owning strip format. No projection,
// resampling, palette, interaction or domain policy is duplicated here.
class TailSource final : public ColumnSurfaceSource {
public:
    explicit TailSource(QObject* parent) : ColumnSurfaceSource(parent) {}

    std::shared_ptr<const ColumnSurfacePresentation::Product> projectSurface(
            const ViewportGeometry::Bounds&, const ZoomRect&) override {
        return product;
    }

    void publish(const std::shared_ptr<const Frame>& frame) {
        product.reset();
        if (frame && frame->denseTail.positions.size() >= 2) {
            auto next = std::make_shared<ColumnSurfacePresentation::Product>();
            next->status = ColumnSurfacePresentation::Status::Ready;
            next->colourStride = 4;
            const auto& tail = frame->denseTail;
            next->strips.push_back({ 0, int(tail.positions.size()) - 1 });
            next->vertices.reserve(tail.positions.size() * 4);
            const int colourCount = int(tail.positions.size() * 8);
            next->colours.resize(colourCount);
            colours.ensureSize(colourCount);
            auto* destination = colours.get();
            for (const auto& point : tail.positions) {
                next->vertices.insert(next->vertices.end(), { point.x, point.y, point.x, tail.baseY });
                *destination++ = point.c.v[0];
                *destination++ = point.c.v[1];
                *destination++ = point.c.v[2];
                *destination++ = point.c.alpha();
                *destination++ = point.c.v[0];
                *destination++ = point.c.v[1];
                *destination++ = point.c.v[2];
                *destination++ = tail.baseAlpha;
            }
            // Nonnegative normalized RGBA: scale/add-half/truncate preserves qRound.
            auto rgba = colours.withSize(colourCount);
            rgba.mul(255.f).add(0.5f);
            VecOps::roundDown(rgba, Buffer<Int8u>(next->colours.data(), colourCount));
            product = std::move(next);
        }
        Q_EMIT columnsChanged();
    }

private:
    ScopedAlloc<float> colours;
    std::shared_ptr<const ColumnSurfacePresentation::Product> product;
};

struct AtlasKey {
    size_t currentHarmonics {};
    bool currentKeyAvailable {};
    int pointSizeScale {};
    float textHeight {};
    float amplitudeTension {};

    bool operator==(const AtlasKey& other) const {
        return currentHarmonics == other.currentHarmonics && currentKeyAvailable == other.currentKeyAvailable
                && pointSizeScale == other.pointSizeScale && textHeight == other.textHeight
                && amplitudeTension == other.amplitudeTension;
    }
};

}

struct Spectrum2DItem::Layers {
    explicit Layers(Spectrum2DItem* item) :
            before     (new PaintLayer(PaintLayer::Pass::BeforeTail, item))
        ,   tailSource (new TailSource(item))
        ,   tail       (new ColumnSurfaceItem(item))
        ,   after      (new PaintLayer(PaintLayer::Pass::AfterTail, item)) {
        tail->setSource(tailSource);
        tail->setObjectName(QStringLiteral("spectrumDenseTail"));
    }

    PaintLayer* before;
    TailSource* tailSource;
    ColumnSurfaceItem* tail;
    PaintLayer* after;
    Presentation::Builder builder;
    Presentation::ScaleAtlas atlas;
    std::optional<AtlasKey> atlasKey;
    std::shared_ptr<const Presentation::Prepared> projected;
    Presentation::State hover;
    ViewportGeometry::Bounds bounds { 0, 0 };
    ZoomRect zoom;
};

Spectrum2DItem::Spectrum2DItem(QQuickItem* parent) :
        QQuickItem (parent)
    ,   m_layers   (std::make_unique<Layers>(this)) {
    setAcceptedMouseButtons(Qt::NoButton);
    setClip(true);
}

Spectrum2DItem::~Spectrum2DItem() = default;

void Spectrum2DItem::setSource(Spectrum2DSource* source) {
    Q_ASSERT(!source || source->thread() == thread());
    if (m_source == source) {
        return;
    }
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    m_source = source;
    if (source) {
        connect(source, &Spectrum2DSource::spectrumChanged, this, &Spectrum2DItem::synchronizeSource);
        connect(source, &Spectrum2DSource::hoverChanged, this, &Spectrum2DItem::synchronizeHover);
        connect(source, &QObject::destroyed, this, [this] {
            m_source = nullptr;
            const QPointer<Spectrum2DItem> alive(this);
            synchronizeSource();
            if (alive) {
                Q_EMIT sourceChanged();
            }
        });
    }
    const QPointer<Spectrum2DItem> alive(this);
    synchronizeSource();
    if (alive) {
        Q_EMIT sourceChanged();
    }
}

void Spectrum2DItem::setViewport(WaveformViewportModel* viewport) {
    Q_ASSERT(!viewport || viewport->thread() == thread());
    if (m_viewport == viewport) {
        return;
    }
    if (m_viewport) {
        disconnect(m_viewport, nullptr, this, nullptr);
    }
    m_viewport = viewport;
    if (viewport) {
        connect(viewport, &WaveformViewportModel::viewportChanged, this, &Spectrum2DItem::projectFrame);
        connect(viewport, &QObject::destroyed, this, [this] {
            m_viewport = nullptr;
            const QPointer<Spectrum2DItem> alive(this);
            m_layers->tail->setViewport(nullptr);
            if (alive) {
                projectFrame();
            }
            if (alive) {
                Q_EMIT viewportChanged();
            }
        });
    }
    const QPointer<Spectrum2DItem> alive(this);
    m_layers->tail->setViewport(viewport);
    if (alive) {
        projectFrame();
    }
    if (alive) {
        Q_EMIT viewportChanged();
    }
}

void Spectrum2DItem::synchronizeSource() {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto serial = ++m_sourceSerial;
    const QPointer<Spectrum2DItem> alive(this);
    std::shared_ptr<const Presentation::Prepared> next;
    if (m_source) {
        ++m_sourceReads;
        next = m_source->preparedSpectrum();
    }
    if (!alive || serial != m_sourceSerial) {
        return;
    }
    const auto hover = m_source ? m_source->hoverState() : Presentation::State {};
    if (!alive || serial != m_sourceSerial) {
        return;
    }
    if (m_prepared == next && m_hover == hover) {
        Q_EMIT frameChanged();
        return;
    }
    m_prepared = std::move(next);
    m_hover = hover;
    projectFrame();
}

void Spectrum2DItem::synchronizeHover() {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto serial = ++m_sourceSerial;
    const QPointer<Spectrum2DItem> alive(this);
    const auto hover = m_source ? m_source->hoverState() : Presentation::State {};
    if (!alive || serial != m_sourceSerial || m_hover == hover) {
        return;
    }
    m_hover = hover;
    projectFrame();
}

void Spectrum2DItem::projectFrame() {
    Q_ASSERT(QThread::currentThread() == thread());
    const auto snapshot = m_viewport ? m_viewport->snapshot() : nullptr;
    if (!m_prepared || !snapshot || snapshot->bounds.width <= 0 || snapshot->bounds.height <= 0) {
        publishFrame(nullptr);
        return;
    }
    if (m_frame && m_layers->projected == m_prepared && sameBounds(m_layers->bounds, snapshot->bounds)
            && m_layers->zoom == snapshot->zoom && m_layers->hover == m_hover) {
        return;
    }
    const auto& prepared = *m_prepared;
    const auto fontStyle = PointOverlayPresentation::fontStyle(m_hover.pointSizeScale);
    const AtlasKey key { prepared.currentHarmonicRamp.size(), prepared.currentMidiKey >= 0,
                         m_hover.pointSizeScale, fontStyle.height, prepared.amplitudeTension };
    if (!m_layers->atlasKey || !(*m_layers->atlasKey == key)) {
        m_layers->atlas = Presentation::scaleAtlas(prepared, m_hover, [height = fontStyle.height](const juce::String& text) {
            const auto metrics = NativeControlText::layout(QString::fromUtf8(text.toRawUTF8()), height).metrics;
            return Presentation::TextExtent { float(metrics.advance), float(metrics.height) };
        });
        m_layers->atlasKey = key;
    }
    auto frame = std::make_shared<const Frame>(
            m_layers->builder.project(prepared, snapshot->bounds, snapshot->zoom, m_layers->atlas, m_hover));
    m_layers->projected = m_prepared;
    m_layers->hover = m_hover;
    m_layers->bounds = snapshot->bounds;
    m_layers->zoom = snapshot->zoom;
    ++m_projectionBuilds;
    publishFrame(std::move(frame));
}

void Spectrum2DItem::publishFrame(std::shared_ptr<const Frame> frame) {
    m_frame = std::move(frame);
    if (!m_frame) {
        m_layers->projected.reset();
    }
    m_layers->before->publish(m_frame);
    m_layers->after->publish(m_frame);
    QVariantList ticks;
    if (m_frame) {
        ticks.reserve(qsizetype(m_frame->labels.size()));
        for (const auto& label : m_frame->labels) {
            ticks.append(QVariantMap {
                { "text", QString::fromUtf8(label.text.toRawUTF8()) },
                { "x", label.bounds.getRight() + 2 },
                { "y", label.bounds.getY() },
                { "vertical", label.scaleIndex < Presentation::decibelScaleCount },
                { "rightAligned", true }
            });
        }
    }
    const bool scalesChanged = ticks != m_scaleTicks;
    m_scaleTicks = std::move(ticks);
    const QPointer<Spectrum2DItem> alive(this);
    m_layers->tailSource->publish(m_frame);
    if (alive && scalesChanged) {
        Q_EMIT scaleTicksChanged();
    }
    if (alive) {
        Q_EMIT frameChanged();
    }
}

void Spectrum2DItem::geometryChange(const QRectF& next, const QRectF& previous) {
    QQuickItem::geometryChange(next, previous);
    if (next.size() != previous.size()) {
        m_layers->before->setSize(next.size());
        m_layers->tail->setSize(next.size());
        m_layers->after->setSize(next.size());
    }
}

}
