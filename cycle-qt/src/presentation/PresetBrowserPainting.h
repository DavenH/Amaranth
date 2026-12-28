#pragma once

#include <QQuickPaintedItem>
#include <QVariantList>

#include <UI/Presentation/PresetBrowserPresentation.h>

namespace CycleQt::PresetBrowserPainting {

QRectF nativeRect(juce::Rectangle<int> bounds);
int pixelExtent(qreal extent);
void initialize(QQuickPaintedItem& item);
QVariantList columnValues(const std::vector<PresetBrowserPresentation::ColumnPlacement>& columns);
std::vector<PresetBrowserPresentation::ColumnPlacement> columns(const QVariantList& values, int fallbackWidth);

void frame(QPainter& painter, const QRectF& bounds, const PresetBrowserPresentation::Frame& frame);
void header(QPainter& painter, const QRectF& bounds, const PresetBrowserPresentation::Header& header);
void row(QPainter& painter, const QRectF& bounds, const PresetBrowserPresentation::Row& row);

}
