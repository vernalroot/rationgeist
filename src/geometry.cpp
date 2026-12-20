#include "geometry.h"
#include "weekly.h"

namespace DialGeometry {
namespace {
constexpr double ratio = double(original.height()) / original.width();
}

QSize sizeForWidth(int width) {
    width = qMax(minimumWidth, width);
    return {width, qRound(width * ratio)};
}

QPointF logicalPoint(QSize size, QPointF point) {
    return point * (double(original.width()) / size.width());
}

Qt::Edges cornerAt(QSize size, QPointF point) {
    // Leave the button row clear even at the smallest scale.
    const auto p = logicalPoint(size, point);
    constexpr int grip = 20;
    Qt::Edges result;
    if (p.x() < grip)
        result |= Qt::LeftEdge;
    else if (p.x() >= original.width() - grip)
        result |= Qt::RightEdge;
    else
        return {};
    if (p.y() < grip)
        return result | Qt::TopEdge;
    if (p.y() >= original.height() - grip)
        return result | Qt::BottomEdge;
    return {};
}

QRect resizeFrom(QRect initial, Qt::Edges corner, QPoint delta) {
    const bool left = corner.testFlag(Qt::LeftEdge);
    const bool top = corner.testFlag(Qt::TopEdge);
    const double dx = left ? -delta.x() : delta.x();
    const double dy = top ? -delta.y() : delta.y();
    // Project the entire gesture onto the diagonal. Measuring from the press
    // keeps the opposite corner fixed and avoids accumulating rounding errors.
    const int change = qRound((dx + dy * ratio) / (1 + ratio * ratio));
    const auto size = sizeForWidth(initial.width() + change);
    const int x = left ? initial.x() + initial.width() - size.width() : initial.x();
    const int y = top ? initial.y() + initial.height() - size.height() : initial.y();
    return {{x, y}, size};
}

QRect restore(QRect area, QSize previousArea, QPoint offset, int width) {
    // A smaller or replacement monitor should never strand the resize handles.
    // An unchanged workspace keeps the user's chosen size, including oversize.
    if (area.size() != previousArea)
        width = qMin(width, qMin(area.width(), int(area.height() / ratio)));
    const auto size = sizeForWidth(width);
    return {fitPosition(area.topLeft() + offset, size, area), size};
}
} // namespace DialGeometry
