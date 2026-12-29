// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MapRenderer.h"

#include "AppConstants.h"
#include "LaserUtils.h"

#include <QtCore/QCoreApplication>
#include <QtGui/QFont>
#include <QtGui/QFontMetricsF>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPolygonF>

#include <algorithm>
#include <cmath>

namespace {

QRect inclusiveCellRect(const QPoint& a, const QPoint& b)
{
    return QRect(
        QPoint(std::min(a.x(), b.x()), std::min(a.y(), b.y())),
        QPoint(std::max(a.x(), b.x()), std::max(a.y(), b.y())));
}

// Rounds down for positions left of or above the bounds too.
int cellIndex(int pixels)
{
    return pixels >= 0 ? pixels / kCellSize : -((-pixels + kCellSize - 1) / kCellSize);
}

} // namespace

MapColors MapColors::dark()
{
    MapColors colors;
    colors.background = QColor("#15161b");
    colors.grid = QColor("#2b2d36");
    colors.rail = QColor("#8d909c");
    colors.railJoint = QColor("#43454f");
    colors.layerMarker = QColor("#a9c7f0");
    colors.cartOutline = QColor("#c9cbd6");
    colors.cartWheels = QColor("#c9cbd6");
    colors.selection = QColor("#8fb0ff");
    colors.guide = QColor("#50535f");
    colors.built = QColor("#81c784");
    colors.ruler = QColor("#2c2e38");
    colors.rulerText = QColor("#c5c7d2");
    return colors;
}

MapRenderer::MapRenderer(const GridModel* model)
    : m_model(model)
{
}

void MapRenderer::setModel(const GridModel* model)
{
    m_model = model;
}

QSize MapRenderer::canvasSize(int layer) const
{
    if (!m_model) {
        return {1, 1};
    }
    const QRect bounds = m_model->visibleBounds(layer);
    return {bounds.width() * kCellSize + 1, bounds.height() * kCellSize + 1};
}

QPoint MapRenderer::cellAt(const QPoint& position, int layer) const
{
    if (!m_model) {
        return {};
    }
    const QRect bounds = m_model->visibleBounds(layer);
    return {
        bounds.left() + (position.x() / kCellSize),
        bounds.top() + (position.y() / kCellSize),
    };
}

QRect MapRenderer::cellRect(const QPoint& cell, const QRect& bounds) const
{
    return {
        (cell.x() - bounds.left()) * kCellSize,
        (cell.y() - bounds.top()) * kCellSize,
        kCellSize,
        kCellSize,
    };
}

QRect MapRenderer::footprintRect(const Item& item, const QRect& bounds) const
{
    QRect result;
    bool first = true;
    for (const QPoint& cell : m_model->occupiedCells(item)) {
        if (first) {
            result = cellRect(cell, bounds);
            first = false;
        } else {
            result = result.united(cellRect(cell, bounds));
        }
    }
    return result;
}

QRect MapRenderer::cartDirtyRect(const QPoint& cell, const QRect& bounds) const
{
    return cellRect(cell, bounds).adjusted(-4, -4, 4, 4);
}

QImage MapRenderer::renderLayerToImage(int layer, const MapRenderState& state, const MapRenderOptions& options) const
{
    const QSize size = canvasSize(layer);
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(options.colors.background);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    paintMap(painter, layer, state, options);
    painter.end();
    return image;
}

void MapRenderer::paintMap(QPainter& painter,
                           int layer,
                           const MapRenderState& state,
                           const MapRenderOptions& options,
                           const QRect* clipPixels) const
{
    if (!m_model) {
        return;
    }

    const QRect bounds = m_model->visibleBounds(layer);
    const QSize size(bounds.width() * kCellSize + 1, bounds.height() * kCellSize + 1);
    if (clipPixels) {
        painter.fillRect(*clipPixels, options.colors.background);
    } else {
        painter.fillRect(QRect(QPoint(0, 0), size), options.colors.background);
    }

    const bool showBuild = options.showBuildProgress && state.build.has_value();
    drawGrid(painter, bounds, options, clipPixels,
             showBuild ? std::optional<QPoint>(state.build->bounds.topLeft()) : std::nullopt);

    if (options.showGhostLayer && layer > 0) {
        painter.save();
        painter.setOpacity(0.25);
        drawLayer(painter, bounds, layer - 1, false, false, state.initialDirection, options.colors, clipPixels);
        painter.restore();
    }

    if (options.showLaserHighlights) {
        drawLaserHighlights(painter, bounds, layer, state);
    }

    const bool hidePlacedHandcar = options.showSimulationCart
        && state.simulationCart.has_value()
        && state.simulationCart->layer == layer;
    drawLayer(painter, bounds, layer, hidePlacedHandcar, showBuild, state.initialDirection, options.colors, clipPixels);

    if (options.showSimulationCart && state.simulationCart.has_value() && state.simulationCart->layer == layer) {
        if (!clipPixels || cartDirtyRect(state.simulationCart->cell, bounds).intersects(*clipPixels)) {
            drawHandcar(painter, cellRect(state.simulationCart->cell, bounds), state.simulationCartDirection, options.colors);
        }
    }

    if (options.showWarnings) {
        drawWarnings(painter, bounds, layer, size, state, options.showWarningPanel);
    }
    if (options.showTriggerCounts && state.showTriggerCountOverlay) {
        drawTriggerCountOverlay(painter, bounds, layer, clipPixels);
    }
    if (options.showSelection) {
        drawSelection(painter, bounds, layer, state, options.colors.selection);
    }
    if (options.showSelectionRectangle) {
        drawSelectionRectangle(painter, bounds, state, options.colors.selection);
    }
    if (options.showMapNorth) {
        drawMapNorthIndicator(painter, size, state.mapNorth);
    }
}

QRect MapRenderer::cellsCoveredByPixels(const QRect& bounds, const QRect& clipPixels) const
{
    const int left = bounds.left() + clipPixels.left() / kCellSize;
    const int top = bounds.top() + clipPixels.top() / kCellSize;
    const int right = bounds.left() + (clipPixels.right() / kCellSize);
    const int bottom = bounds.top() + (clipPixels.bottom() / kCellSize);
    return QRect(QPoint(left, top), QPoint(right, bottom)).intersected(bounds);
}

bool MapRenderer::itemIntersectsClip(const Item& item, const QRect& bounds, const QRect* clipPixels) const
{
    if (!clipPixels) {
        return true;
    }
    return footprintRect(item, bounds).intersects(*clipPixels);
}

void MapRenderer::drawGrid(QPainter& painter, const QRect& bounds, const MapRenderOptions& options, const QRect* clipPixels, std::optional<QPoint> guidesFrom) const
{
    painter.setPen(QPen(options.colors.grid, 1));
    int yStart = 0;
    int yEnd = bounds.height();
    int xStart = 0;
    int xEnd = bounds.width();
    if (clipPixels && !options.boundedGrid) {
        xStart = cellIndex(clipPixels->left());
        xEnd = cellIndex(clipPixels->right()) + 1;
        yStart = cellIndex(clipPixels->top());
        yEnd = cellIndex(clipPixels->bottom()) + 1;
    } else if (clipPixels) {
        const QRect cells = cellsCoveredByPixels(bounds, *clipPixels);
        xStart = std::max(0, cells.left() - bounds.left());
        xEnd = std::min(bounds.width(), cells.right() - bounds.left() + 1);
        yStart = std::max(0, cells.top() - bounds.top());
        yEnd = std::min(bounds.height(), cells.bottom() - bounds.top() + 1);
    }
    const auto drawLines = [&](const auto& wanted) {
        for (int y = yStart; y <= yEnd; ++y) {
            if (wanted(y + bounds.top(), Qt::Vertical)) {
                painter.drawLine(xStart * kCellSize, y * kCellSize, xEnd * kCellSize, y * kCellSize);
            }
        }
        for (int x = xStart; x <= xEnd; ++x) {
            if (wanted(x + bounds.left(), Qt::Horizontal)) {
                painter.drawLine(x * kCellSize, yStart * kCellSize, x * kCellSize, yEnd * kCellSize);
            }
        }
    };
    drawLines([](int, Qt::Orientation) { return true; });
    if (guidesFrom.has_value()) {
        painter.setPen(QPen(options.colors.guide, 2));
        drawLines([&](int cell, Qt::Orientation axis) {
            return (cell - (axis == Qt::Horizontal ? guidesFrom->x() : guidesFrom->y())) % 5 == 0;
        });
    }
}

void MapRenderer::drawLayer(QPainter& painter, const QRect& bounds, int layer, bool hidePlacedHandcar, bool markBuilt, Direction handcarDirection, const MapColors& colors, const QRect* clipPixels) const
{
    // Marked one by one, so that a missing handcar stands out on a rail in place.
    const auto markIfBuilt = [&](const Item& item) {
        if (markBuilt && item.built) {
            drawBuiltMark(painter, item, bounds, colors);
        }
    };
    for (const Item& item : m_model->items()) {
        if (item.layer == layer && item.kind == ItemKind::Rail && itemIntersectsClip(item, bounds, clipPixels)) {
            drawRail(painter, item, bounds, colors);
            markIfBuilt(item);
        }
    }

    for (const Item& item : m_model->items()) {
        if (item.layer == layer && item.kind != ItemKind::Rail && item.kind != ItemKind::Handcar
            && itemIntersectsClip(item, bounds, clipPixels)) {
            drawItem(painter, item, bounds);
            markIfBuilt(item);
        }
    }

    for (const Item& item : m_model->items()) {
        if (item.layer == layer && item.kind == ItemKind::Handcar && !hidePlacedHandcar
            && itemIntersectsClip(item, bounds, clipPixels)) {
            drawHandcar(painter, cellRect(item.anchor, bounds), handcarDirection, colors);
            markIfBuilt(item);
        }
    }
}

void MapRenderer::drawBuiltMark(QPainter& painter, const Item& item, const QRect& bounds, const MapColors& colors) const
{
    const QRectF rect = QRectF(footprintRect(item, bounds)).adjusted(1, 1, 0, 0);
    painter.save();
    // Fades the item, and still tells it from an empty cell when zoomed out.
    QColor fade = colors.background;
    fade.setAlpha(150);
    painter.fillRect(rect, fade);
    QColor tint = colors.built;
    tint.setAlpha(60);
    painter.fillRect(rect, tint);

    const QPointF center = rect.bottomRight() - QPointF(10, 10);
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors.built);
    painter.drawEllipse(center, 8, 8);
    painter.setPen(QPen(colors.background, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPolyline(QPolygonF({center + QPointF(-3.8, 0.2), center + QPointF(-1.1, 3), center + QPointF(3.8, -2.8)}));
    painter.restore();
}

void MapRenderer::paintRuler(QPainter& painter, Qt::Orientation orientation, const QRectF& strip,
                             qreal firstCell, qreal cellSize, const BuildProgress& progress, const MapColors& colors)
{
    const bool horizontal = orientation == Qt::Horizontal;
    const QVector<BuildCount>& counts = horizontal ? progress.columns : progress.rows;
    const qreal start = horizontal ? strip.left() : strip.top();
    const qreal end = horizontal ? strip.right() : strip.bottom();

    painter.save();
    painter.setClipRect(strip, Qt::IntersectClip);
    painter.fillRect(strip, colors.ruler);
    if (cellSize <= 0.0) {
        painter.restore();
        return;
    }

    QFont font = painter.font();
    font.setPixelSize(12);
    font.setBold(true);
    painter.setFont(font);
    const QFontMetricsF metrics(font);

    // Numbers every 1, 2, 5, 10… cells, so that they never touch.
    const qreal needed = horizontal ? metrics.horizontalAdvance(QString::number(counts.size())) + 6 : metrics.height();
    int step = 1;
    for (int base = 1; step * cellSize < needed; base *= 10) {
        for (int factor : {1, 2, 5}) {
            step = base * factor;
            if (step * cellSize >= needed) {
                break;
            }
        }
    }

    // The label of a cell can be wider than the cell.
    const int first = std::max(0, static_cast<int>(std::floor((start - firstCell - needed) / cellSize)));
    const int last = std::min(static_cast<int>(counts.size()) - 1, static_cast<int>(std::ceil((end - firstCell + needed) / cellSize)));
    const auto cellStrip = [&](int index) {
        const qreal position = firstCell + index * cellSize;
        return horizontal ? QRectF(position, strip.top(), cellSize, strip.height())
                          : QRectF(strip.left(), position, strip.width(), cellSize);
    };
    for (int i = first; i <= last; ++i) {
        const BuildCount& count = counts.at(i);
        QRectF cell = cellStrip(i);
        if (count.isComplete()) {
            painter.fillRect(cell, colors.built);
        } else if (count.built > 0) {
            // A bar beside the map, as long as the share that is built.
            const qreal share = cellSize * count.built / count.total;
            cell = horizontal ? QRectF(cell.left(), strip.bottom() - 4, share, 4)
                              : QRectF(strip.right() - 4, cell.top(), 4, share);
            painter.fillRect(cell, colors.built);
        }
    }
    for (int i = first; i <= last; ++i) {
        const int number = i + 1;
        if (number % step != 0) {
            continue;
        }
        QRectF label = cellStrip(i);
        const qreal missing = std::max(0.0, needed - cellSize) / 2;
        label.adjust(horizontal ? -missing : 0, horizontal ? 0 : -missing, horizontal ? missing : 0, horizontal ? 0 : missing);
        painter.setPen(counts.at(i).isComplete() ? colors.background : colors.rulerText);
        painter.drawText(label, Qt::AlignCenter, QString::number(number));
    }
    painter.setPen(QPen(colors.guide, 1));
    if (horizontal) {
        painter.drawLine(QPointF(strip.left(), strip.bottom() - 0.5), QPointF(strip.right(), strip.bottom() - 0.5));
    } else {
        painter.drawLine(QPointF(strip.right() - 0.5, strip.top()), QPointF(strip.right() - 0.5, strip.bottom()));
    }
    painter.restore();
}

void MapRenderer::drawRail(QPainter& painter, const Item& item, const QRect& bounds, const MapColors& colors) const
{
    const QRect rect = cellRect(item.anchor, bounds).adjusted(3, 3, -3, -3);
    const QPointF center = rect.center();
    const QVector<LayerCell> neighbors = m_model->railNeighbors({item.anchor, item.layer});

    painter.save();
    painter.setPen(QPen(colors.rail, 8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (neighbors.isEmpty()) {
        painter.drawEllipse(center, 5, 5);
    } else {
        bool connectsUp = false;
        bool connectsDown = false;
        for (const LayerCell& neighbor : neighbors) {
            connectsUp = connectsUp || neighbor.layer > item.layer;
            connectsDown = connectsDown || neighbor.layer < item.layer;
            const QPoint delta = neighbor.cell - item.anchor;
            QPointF end = center;
            if (delta.x() < 0) {
                end.setX(rect.left());
            } else if (delta.x() > 0) {
                end.setX(rect.right());
            } else if (delta.y() < 0) {
                end.setY(rect.top());
            } else if (delta.y() > 0) {
                end.setY(rect.bottom());
            }
            painter.drawLine(center, end);
        }
        if (connectsUp || connectsDown) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(colors.layerMarker);
            QPolygonF marker;
            if (connectsUp) {
                marker << QPointF(rect.center().x(), rect.top() + 5) << QPointF(rect.left() + 7, rect.center().y()) << QPointF(rect.right() - 7, rect.center().y());
            } else {
                marker << QPointF(rect.center().x(), rect.bottom() - 5) << QPointF(rect.left() + 7, rect.center().y()) << QPointF(rect.right() - 7, rect.center().y());
            }
            painter.drawPolygon(marker);
        }
    }
    painter.setPen(QPen(colors.railJoint, 2, Qt::SolidLine, Qt::RoundCap));
    if (neighbors.size() >= 2) {
        painter.drawEllipse(center, 3, 3);
    }
    painter.restore();
}

void MapRenderer::drawItem(QPainter& painter, const Item& item, const QRect& bounds) const
{
    if (isMusicMat(item.kind)) {
        drawMusicMat(painter, item, cellRect(item.anchor, bounds));
        return;
    }
    switch (item.kind) {
    case ItemKind::BooBox:
        drawBooBox(painter, cellRect(item.anchor, bounds));
        break;
    case ItemKind::BigDrum:
        drawBigDrum(painter, item, footprintRect(item, bounds));
        break;
    case ItemKind::Laser:
        drawLaser(painter, item, cellRect(item.anchor, bounds));
        break;
    case ItemKind::Pinwheel:
        drawPinwheel(painter, item, cellRect(item.anchor, bounds));
        break;
    default:
        break;
    }
}

void MapRenderer::paintItemIcon(QPainter& painter, ItemKind kind, const QRectF& square, const MapColors& colors)
{
    const MapRenderer renderer(nullptr);
    // The drum is drawn for a footprint larger than one cell.
    const int size = kind == ItemKind::BigDrum ? kCellSize + 12 : kCellSize;
    const QRect cell(0, 0, size, size);

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(square.topLeft());
    painter.scale(square.width() / size, square.height() / size);
    if (kind == ItemKind::Rail) {
        const QPointF center = QRectF(cell).center();
        painter.setPen(QPen(colors.rail, 8, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(5, center.y()), QPointF(size - 5, center.y()));
        painter.setPen(QPen(colors.railJoint, 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(center, 3, 3);
    } else if (kind == ItemKind::Handcar) {
        renderer.drawHandcar(painter, cell, std::nullopt, colors);
    } else if (kind == ItemKind::BigDrum) {
        renderer.drawBigDrum(painter, Item{0, kind, {}, 0, 0}, cell);
    } else {
        renderer.drawItem(painter, Item{0, kind, {}, 0, 0}, QRect(0, 0, 1, 1));
    }
    painter.restore();
}

void MapRenderer::drawMusicMat(QPainter& painter, const Item& item, QRect rect) const
{
    rect.adjust(4, 4, -4, -4);
    painter.save();
    painter.setPen(QPen(QColor("#333333"), 2));
    painter.setBrush(musicMatColor(item.kind));
    painter.drawRoundedRect(rect, 4, 4);

    painter.translate(rect.center());
    painter.rotate(item.rotationQuarters * 90.0);
    QPainterPath note;
    note.addEllipse(QRectF(-8, 5, 10, 7));
    note.addRect(QRectF(1, -10, 3, 18));
    note.moveTo(3, -10);
    note.cubicTo(10, -11, 12, -6, 8, -3);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#222222"));
    painter.drawPath(note);
    painter.restore();
}

void MapRenderer::drawBooBox(QPainter& painter, QRect rect) const
{
    rect.adjust(5, 5, -5, -5);
    painter.save();
    painter.setPen(QPen(QColor("#333333"), 2));
    painter.setBrush(QColor("#f8f1d8"));
    painter.drawRect(rect);
    painter.setBrush(QColor("#be5a38"));
    painter.drawRect(rect.adjusted(3, rect.height() / 2, -3, -3));
    painter.setPen(QPen(QColor("#333333"), 2));
    painter.drawLine(rect.center().x(), rect.top() + 4, rect.center().x(), rect.bottom() - 4);
    painter.setFont(QFont("Arial", 7, QFont::Bold));
    painter.drawText(rect, Qt::AlignCenter, QCoreApplication::translate("MapRenderer", "BOO"));
    painter.restore();
}

void MapRenderer::drawBigDrum(QPainter& painter, const Item& item, QRect rect) const
{
    rect.adjust(4, 4, -4, -4);
    painter.save();
    painter.setPen(QPen(QColor("#333333"), 2, Qt::DashLine));
    painter.setBrush(QColor("#d9a441"));
    painter.drawRoundedRect(rect, 8, 8);

    painter.setPen(QPen(QColor("#333333"), 1, Qt::DotLine));
    if (item.rotationQuarters % 2 == 0) {
        painter.drawLine(rect.left(), rect.top() + rect.height() / 2, rect.right(), rect.top() + rect.height() / 2);
    } else {
        painter.drawLine(rect.left() + rect.width() / 2, rect.top(), rect.left() + rect.width() / 2, rect.bottom());
    }

    const QRect drum = QRect(rect.center().x() - 18, rect.center().y() - 13, 36, 26);
    painter.setPen(QPen(QColor("#4a2d1f"), 2));
    painter.setBrush(QColor("#f6d186"));
    painter.drawEllipse(drum);
    painter.setFont(QFont("Arial", 7, QFont::Bold));
    painter.drawText(drum, Qt::AlignCenter, QCoreApplication::translate("MapRenderer", "DRUM"));
    painter.restore();
}

void MapRenderer::drawLaser(QPainter& painter, const Item& item, QRect rect) const
{
    rect.adjust(5, 5, -5, -5);
    painter.save();
    painter.setPen(QPen(QColor("#333333"), 2));
    painter.setBrush(QColor("#b8a1ff"));
    painter.drawRoundedRect(rect, 5, 5);

    painter.translate(rect.center());
    painter.rotate(item.rotationQuarters * 90.0);
    QPolygonF arrow;
    arrow << QPointF(0, -12) << QPointF(8, 4) << QPointF(2, 3) << QPointF(2, 12) << QPointF(-2, 12) << QPointF(-2, 3) << QPointF(-8, 4);
    painter.setBrush(QColor("#382c74"));
    painter.setPen(Qt::NoPen);
    painter.drawPolygon(arrow);
    painter.restore();
}

void MapRenderer::drawPinwheel(QPainter& painter, const Item&, QRect rect) const
{
    rect.adjust(5, 5, -5, -5);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(QColor("#333333"), 2));
    painter.setBrush(QColor("#f4e8ff"));
    painter.drawEllipse(rect);

    painter.translate(rect.center());
    painter.setPen(Qt::NoPen);
    for (int i = 0; i < 4; ++i) {
        painter.save();
        painter.rotate(i * 90.0);
        QPainterPath blade;
        blade.moveTo(0, 0);
        blade.cubicTo(6, -14, 18, -13, 17, -2);
        blade.lineTo(3, 3);
        blade.closeSubpath();
        painter.setBrush(i % 2 == 0 ? QColor("#ffcf56") : QColor("#80d8ff"));
        painter.drawPath(blade);
        painter.restore();
    }
    painter.setBrush(QColor("#ffffff"));
    painter.setPen(QPen(QColor("#333333"), 2));
    painter.drawEllipse(QPointF(0, 0), 5, 5);
    painter.restore();
}

void MapRenderer::drawHandcar(QPainter& painter, QRect rect, std::optional<Direction> direction, const MapColors& colors) const
{
    rect.adjust(5, 8, -5, -7);
    painter.save();
    painter.setPen(QPen(colors.cartOutline, 2));
    painter.setBrush(QColor("#c65d3a"));
    painter.drawRoundedRect(rect.adjusted(2, 3, -2, -5), 4, 4);
    painter.setBrush(colors.cartWheels);
    painter.drawEllipse(QRect(rect.left() + 4, rect.bottom() - 7, 7, 7));
    painter.drawEllipse(QRect(rect.right() - 11, rect.bottom() - 7, 7, 7));
    painter.setPen(QPen(colors.cartOutline, 2));
    painter.drawLine(rect.center().x(), rect.top(), rect.center().x(), rect.top() + 8);
    if (direction.has_value()) {
        painter.translate(QRectF(rect).center() - QPointF(0, 1));
        painter.rotate(directionToRotation(*direction) * 90.0);
        QPolygonF arrow;
        arrow << QPointF(0, -8) << QPointF(6, 0) << QPointF(2, 0) << QPointF(2, 7) << QPointF(-2, 7) << QPointF(-2, 0) << QPointF(-6, 0);
        // The same on both themes: it is on the body of the cart, not on the map.
        painter.setPen(QPen(QColor("#333333"), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(QColor("#ffffff"));
        painter.drawPolygon(arrow);
    }
    painter.restore();
}

void MapRenderer::drawWarnings(QPainter& painter, const QRect& bounds, int layer, const QSize& canvasSize, const MapRenderState& state, bool showPanel) const
{
    for (const LayerCell& cell : m_model->tJunctionCells()) {
        if (cell.layer != layer) {
            continue;
        }
        const QRect rect = cellRect(cell.cell, bounds).adjusted(7, 7, -7, -7);
        QPolygonF triangle;
        triangle << QPointF(rect.center().x(), rect.top()) << QPointF(rect.right(), rect.bottom()) << QPointF(rect.left(), rect.bottom());
        painter.save();
        painter.setPen(QPen(QColor("#513c00"), 2));
        painter.setBrush(QColor("#ffd166"));
        painter.drawPolygon(triangle);
        painter.setPen(QColor("#513c00"));
        painter.setFont(QFont("Arial", 11, QFont::Bold));
        painter.drawText(rect, Qt::AlignCenter, "!");
        painter.restore();
    }

    if (state.headOnLaserIds.isEmpty()) {
        return;
    }

    painter.save();
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 120, 0, 60));
    for (const Item& item : m_model->items()) {
        if (item.kind != ItemKind::Laser || item.layer != layer) {
            continue;
        }
        if (!state.headOnLaserIds.contains(item.id)) {
            continue;
        }
        painter.drawRect(cellRect(item.anchor, bounds).adjusted(1, 1, -1, -1));
        for (const LayerCell& beamCell : laserBeamCells(item)) {
            if (beamCell.layer == layer) {
                painter.drawRect(cellRect(beamCell.cell, bounds).adjusted(1, 1, -1, -1));
            }
        }
    }
    painter.restore();

    if (!showPanel) {
        return;
    }

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);

    const int panelW = 290;
    const int panelH = 52;
    const int margin = 10;
    const QRect panelRect(
        canvasSize.width() - panelW - margin,
        canvasSize.height() - panelH - margin,
        panelW,
        panelH);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(60, 30, 0, 200));
    painter.drawRoundedRect(panelRect, 8, 8);

    painter.setPen(QPen(QColor("#ff8c00"), 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(panelRect.adjusted(1, 1, -1, -1), 7, 7);

    const int iconX = panelRect.left() + 12;
    const int iconY = panelRect.top() + (panelRect.height() - 22) / 2;
    QPolygonF warnTri;
    warnTri << QPointF(iconX + 11, iconY)
            << QPointF(iconX + 22, iconY + 19)
            << QPointF(iconX, iconY + 19);
    painter.setPen(QPen(QColor("#513c00"), 1.5));
    painter.setBrush(QColor("#ffd166"));
    painter.drawPolygon(warnTri);
    painter.setPen(QColor("#513c00"));
    painter.setFont(QFont("Arial", 8, QFont::Bold));
    painter.drawText(QRect(iconX, iconY + 4, 22, 15), Qt::AlignCenter, "!");

    painter.setPen(QColor("#ffe0a0"));
    painter.setFont(QFont("Arial", 8));
    const QRect textRect(panelRect.left() + 40, panelRect.top(), panelRect.width() - 48, panelRect.height());
    painter.drawText(textRect, Qt::AlignVCenter | Qt::TextWordWrap,
        QCoreApplication::translate("MapRenderer", "Beams hit head-on by the cart may fire before the others in game."));
    painter.restore();
}

void MapRenderer::drawSelection(QPainter& painter, const QRect& bounds, int layer, const MapRenderState& state, const QColor& color) const
{
    painter.save();
    painter.setPen(QPen(color, 3));
    painter.setBrush(Qt::NoBrush);
    for (int id : state.selectedItemIds) {
        const Item* selected = m_model->findItem(id);
        if (!selected || selected->layer != layer) {
            continue;
        }
        painter.drawRect(footprintRect(*selected, bounds).adjusted(2, 2, -2, -2));
    }
    painter.restore();
}

void MapRenderer::drawSelectionRectangle(QPainter& painter, const QRect& bounds, const MapRenderState& state, const QColor& color) const
{
    if (!state.rectSelectionActive) {
        return;
    }

    const QRect cellSelection = inclusiveCellRect(state.rectSelectionStart, state.rectSelectionEnd);
    QRect drawRect;
    bool first = true;
    for (int row = cellSelection.top(); row <= cellSelection.bottom(); ++row) {
        for (int col = cellSelection.left(); col <= cellSelection.right(); ++col) {
            const QRect cell = cellRect(QPoint(col, row), bounds);
            drawRect = first ? cell : drawRect.united(cell);
            first = false;
        }
    }

    painter.save();
    painter.setPen(QPen(color, 2, Qt::DashLine));
    QColor fill = color;
    fill.setAlpha(35);
    painter.setBrush(fill);
    painter.drawRect(drawRect.adjusted(1, 1, -1, -1));
    painter.restore();
}

void MapRenderer::drawTriggerCountOverlay(QPainter& painter, const QRect& bounds, int layer, const QRect* clipPixels) const
{
    painter.save();
    painter.setFont(QFont("Arial", 8, QFont::Bold));
    for (const Item& item : m_model->items()) {
        if (item.layer != layer || !isSoundItem(item.kind) || !itemIntersectsClip(item, bounds, clipPixels)) {
            continue;
        }

        const QRect itemRect = footprintRect(item, bounds).adjusted(3, 3, -3, -3);
        const int count = m_model->laserCountFor(item);
        const int badgeSize = 18;
        QRect badge(
            itemRect.right() - badgeSize + 1,
            itemRect.top(),
            badgeSize,
            badgeSize);

        painter.setPen(QPen(QColor("#111111"), 1));
        painter.setBrush(count > 0 ? QColor("#ffffff") : QColor("#e6e6e6"));
        painter.drawEllipse(badge);
        painter.setPen(count > 0 ? QColor("#111111") : QColor("#777777"));
        painter.drawText(badge, Qt::AlignCenter, QString::number(count));
    }
    painter.restore();
}

void MapRenderer::drawLaserHighlights(QPainter& painter, const QRect& bounds, int layer, const MapRenderState& state) const
{
    if (state.selectedItemIds.size() != 1) {
        return;
    }
    const Item* selected = m_model->findItem(state.selectedItemIds.first());
    if (!selected || selected->layer != layer) {
        return;
    }
    painter.save();
    painter.setPen(Qt::NoPen);
    if (selected->kind == ItemKind::Laser) {
        painter.setBrush(QColor(80, 130, 255, 55));
        for (const LayerCell& cell : laserSoundTargetCells(*selected)) {
            if (cell.layer == layer || cell.layer == layer - 1) {
                painter.drawRect(cellRect(cell.cell, bounds).adjusted(2, 2, -2, -2));
            }
        }
    } else if (selected->kind == ItemKind::Pinwheel) {
        const LayerCell pinwheelCell{selected->anchor, selected->layer};
        painter.setBrush(QColor(255, 180, 60, 65));
        for (const Item* laser : m_model->laserSensors()) {
            if (!laserBeamCells(*laser).contains(pinwheelCell)) {
                continue;
            }
            painter.drawRect(cellRect(laser->anchor, bounds).adjusted(2, 2, -2, -2));
            for (const LayerCell& beamCell : laserBeamCells(*laser)) {
                painter.drawRect(cellRect(beamCell.cell, bounds).adjusted(2, 2, -2, -2));
            }
        }
    }
    painter.restore();
}

void MapRenderer::drawMapNorthIndicator(QPainter& painter, const QSize& canvasSize, Direction mapNorth) const
{
    const QPoint center(canvasSize.width() - 28, 28);
    painter.save();
    painter.setPen(QPen(QColor("#555555"), 2));
    painter.setBrush(QColor(255, 255, 255, 210));
    painter.drawEllipse(center, 20, 20);

    painter.translate(center);
    painter.rotate(directionToRotation(mapNorth) * 90.0);
    painter.setPen(QPen(QColor("#c62828"), 2));
    painter.setBrush(QColor("#e53935"));
    QPolygonF arrow;
    arrow << QPointF(0, -12) << QPointF(-5, 2) << QPointF(0, -1) << QPointF(5, 2);
    painter.drawPolygon(arrow);

    painter.rotate(-directionToRotation(mapNorth) * 90.0);
    painter.setPen(QColor("#333333"));
    painter.setFont(QFont("Arial", 8, QFont::Bold));
    painter.drawText(QRect(-20, 6, 40, 14), Qt::AlignCenter, QCoreApplication::translate("MapRenderer", "N", "Compass: north"));
    painter.restore();
}
