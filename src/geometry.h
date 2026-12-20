#pragma once

#include <QRect>

namespace DialGeometry {
constexpr QSize original{168, 188};
constexpr int minimumWidth = original.width() * 3 / 4;

QSize sizeForWidth(int width);
QPointF logicalPoint(QSize size, QPointF point);
Qt::Edges cornerAt(QSize size, QPointF point);
QRect resizeFrom(QRect initial, Qt::Edges corner, QPoint delta);
QRect restore(QRect area, QSize previousArea, QPoint offset, int width);
} // namespace DialGeometry
