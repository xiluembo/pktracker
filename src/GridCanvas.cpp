// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "GridCanvas.h"

#include "AppConstants.h"

#include <QtGui/QMouseEvent>
#include <QtGui/QPaintEvent>
#include <QtGui/QPainter>

#include <algorithm>
#include <cmath>

namespace {

QRect inclusiveCellRect(const QPoint& a, const QPoint& b)
{
    return QRect(
        QPoint(std::min(a.x(), b.x()), std::min(a.y(), b.y())),
        QPoint(std::max(a.x(), b.x()), std::max(a.y(), b.y())));
}

} // namespace

GridCanvas::GridCanvas(GridModel* model, QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_renderer(model)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

MapRenderState GridCanvas::renderState() const
{
    return m_state;
}

QSize GridCanvas::sizeHint() const
{
    return scaled(QRect(QPoint(0, 0), m_renderer.canvasSize(m_currentLayer))).size();
}

QPoint GridCanvas::cellAt(const QPointF& position) const
{
    const QPointF map = position / m_zoom;
    return m_renderer.cellAt(QPoint(static_cast<int>(std::floor(map.x())), static_cast<int>(std::floor(map.y()))), m_currentLayer);
}

QRect GridCanvas::scaled(const QRect& mapPixels) const
{
    return QRectF(QPointF(mapPixels.topLeft()) * m_zoom, QSizeF(mapPixels.size()) * m_zoom).toAlignedRect();
}

void GridCanvas::setSelectedItem(int id)
{
    setSelectedItems(id == 0 ? QVector<int>{} : QVector<int>{id});
}

void GridCanvas::setSelectedItems(const QVector<int>& ids)
{
    m_state.selectedItemIds = ids;
    update();
}

void GridCanvas::setPlacementTool(std::optional<ItemKind> kind)
{
    m_placementTool = kind;
    setCursor(kind.has_value() ? Qt::CrossCursor : Qt::ArrowCursor);
}

void GridCanvas::setCurrentLayer(int layer)
{
    m_currentLayer = std::max(0, layer);
    updateGeometry();
    resize(sizeHint());
    update();
}

void GridCanvas::setInitialDirection(Direction direction)
{
    m_state.initialDirection = direction;
    update();
}

void GridCanvas::setSimulationCart(std::optional<LayerCell> cell, Direction direction)
{
    const std::optional<LayerCell> previous = m_state.simulationCart;
    m_state.simulationCart = cell;
    m_state.simulationCartDirection = direction;

    const bool canPartialUpdate = previous.has_value()
        && cell.has_value()
        && previous->layer == cell->layer
        && previous->layer == m_currentLayer
        && cell->layer == m_currentLayer;
    if (!canPartialUpdate) {
        update();
        return;
    }

    const QRect bounds = m_model->visibleBounds(m_currentLayer);
    update(scaled(m_renderer.cartDirtyRect(previous->cell, bounds)));
    update(scaled(m_renderer.cartDirtyRect(cell->cell, bounds)));
}

void GridCanvas::setTriggerCountOverlayVisible(bool visible)
{
    m_state.showTriggerCountOverlay = visible;
    update();
}

void GridCanvas::setHeadOnLaserIds(const QVector<int>& ids)
{
    m_state.headOnLaserIds = ids;
    update();
}

void GridCanvas::setMapNorth(Direction mapNorth)
{
    m_state.mapNorth = mapNorth;
    update();
}

void GridCanvas::setBuildProgress(const std::optional<BuildProgress>& progress)
{
    if (m_state.build.has_value() != progress.has_value()) {
        endDrag();
        m_state.rectSelectionActive = false;
    }
    m_state.build = progress;
    update();
}

const std::optional<BuildProgress>& GridCanvas::buildProgress() const
{
    return m_state.build;
}

void GridCanvas::setZoom(qreal zoom)
{
    zoom = std::clamp(zoom, kMinZoom, kMaxZoom);
    if (qFuzzyCompare(m_zoom, zoom)) {
        return;
    }
    m_zoom = zoom;
    refreshGeometry();
}

qreal GridCanvas::zoom() const
{
    return m_zoom;
}

qreal GridCanvas::cellSize() const
{
    return kCellSize * m_zoom;
}

QRectF GridCanvas::cellRect(const QPoint& cell) const
{
    const QRectF rect = m_renderer.cellRect(cell, m_model->visibleBounds(m_currentLayer));
    return {rect.topLeft() * m_zoom, rect.size() * m_zoom};
}

void GridCanvas::refreshGeometry()
{
    updateGeometry();
    resize(sizeHint());
    update();
}

QImage GridCanvas::renderToImage(const MapRenderOptions& options) const
{
    return renderLayerToImage(m_currentLayer, options);
}

QImage GridCanvas::renderLayerToImage(int layer, const MapRenderOptions& options) const
{
    return m_renderer.renderLayerToImage(layer, m_state, options);
}

void GridCanvas::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        return;
    }
    endDrag(); // in case the previous release never arrived
    const QPoint cell = cellAt(event->position());
    const Qt::KeyboardModifiers modifiers = event->modifiers();
    m_state.rectSelectionActive = false;

    // The mark waits for the release, when it is known whether this is a click or an area.
    if (m_state.build.has_value() && !(modifiers & Qt::ShiftModifier)) {
        m_state.rectSelectionActive = true;
        m_state.rectSelectionStart = cell;
        m_state.rectSelectionEnd = cell;
        update();
        return;
    }

    if (!m_placementTool.has_value()) {
        if (modifiers & (Qt::ControlModifier | Qt::ShiftModifier)) {
            if (onCellClicked) {
                onCellClicked(cell, m_placementTool, modifiers);
            }
            return;
        }

        const Item* item = m_model->topItemAt(cell, m_currentLayer);
        if (!item) {
            m_state.rectSelectionActive = true;
            m_state.rectSelectionStart = cell;
            m_state.rectSelectionEnd = cell;
            update();
            return;
        }

        if (item) {
            m_dragItemId = item->id;
            m_dragLastCell = cell;
            m_dragAnchorOffset = cell - item->anchor;
            m_model->setPinnedBounds(m_model->visibleBounds(m_currentLayer));
            if (onDragStarted) {
                onDragStarted();
            }
            if (m_state.selectedItemIds.contains(item->id)) {
                return;
            }
        }
    }

    if (onCellClicked) {
        onCellClicked(cell, m_placementTool, modifiers);
    }
}

void GridCanvas::mouseMoveEvent(QMouseEvent* event)
{
    if (m_state.rectSelectionActive) {
        const QPoint cell = cellAt(event->position());
        if (cell != m_state.rectSelectionEnd) {
            m_state.rectSelectionEnd = cell;
            update();
        }
        return;
    }

    if (!(event->buttons() & Qt::LeftButton) || m_dragItemId == 0 || !onItemDragged) {
        return;
    }

    // The map does not grow during a drag, so the item stops at its edge.
    const QRect bounds = m_model->visibleBounds(m_currentLayer);
    QPoint cell = cellAt(event->position());
    cell.setX(std::clamp(cell.x(), bounds.left(), bounds.right()));
    cell.setY(std::clamp(cell.y(), bounds.top(), bounds.bottom()));
    if (cell == m_dragLastCell) {
        return;
    }

    const QPoint targetAnchor = cell - m_dragAnchorOffset;
    if (onItemDragged(m_dragItemId, targetAnchor)) {
        m_dragLastCell = cell;
    }
}

void GridCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        return;
    }
    if (m_state.rectSelectionActive) {
        const QRect selectionRect = inclusiveCellRect(m_state.rectSelectionStart, m_state.rectSelectionEnd);
        m_state.rectSelectionActive = false;
        const bool single = m_state.rectSelectionStart == m_state.rectSelectionEnd;
        if (m_state.build.has_value() && single && onCellClicked) {
            onCellClicked(m_state.rectSelectionStart, std::nullopt, Qt::NoModifier);
        } else if (onRectSelectionFinished) {
            onRectSelectionFinished(selectionRect);
        }
        update();
    }
    endDrag();
}

void GridCanvas::endDrag()
{
    if (m_dragItemId == 0) {
        return;
    }
    m_dragItemId = 0;
    if (onDragFinished) {
        onDragFinished();
    }
    const QPoint pinnedOrigin = m_model->visibleBounds(m_currentLayer).topLeft();
    m_model->setPinnedBounds({});
    const QPoint shift = pinnedOrigin - m_model->visibleBounds(m_currentLayer).topLeft();
    refreshGeometry();
    if (!shift.isNull() && onContentShifted) {
        onContentShifted((QPointF(shift) * cellSize()).toPoint());
    }
}

void GridCanvas::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setClipRect(event->rect());
    MapRenderOptions options;
    options.showTriggerCounts = m_state.showTriggerCountOverlay;
    options.showWarnings = !m_state.build.has_value(); // about the design, not the building
    painter.scale(m_zoom, m_zoom);
    // One more pixel on each side, for the lines that straddle the edge.
    const QRect clip = QRectF(QPointF(event->rect().topLeft()) / m_zoom, QSizeF(event->rect().size()) / m_zoom)
                           .toAlignedRect().adjusted(-1, -1, 1, 1);
    m_renderer.paintMap(painter, m_currentLayer, m_state, options, &clip);
}
