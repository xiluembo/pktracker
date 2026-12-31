// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "GridModel.h"
#include "MapRenderer.h"

#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QRectF>
#include <QtCore/QSize>
#include <QtCore/QVector>
#include <QtCore/Qt>
#include <QtGui/QImage>
#include <QtWidgets/QWidget>

#include <functional>
#include <optional>

class QMouseEvent;
class QPaintEvent;

class GridCanvas : public QWidget {
public:
    explicit GridCanvas(GridModel* model, QWidget* parent = nullptr);

    QSize sizeHint() const override;
    void setSelectedItem(int id);
    void setSelectedItems(const QVector<int>& ids);
    void setPlacementTool(std::optional<ItemKind> kind);
    void setCurrentLayer(int layer);
    void setInitialDirection(Direction direction);
    void setSimulationCart(std::optional<LayerCell> cell, Direction direction);
    void setTriggerCountOverlayVisible(bool visible);
    void setHeadOnLaserIds(const QVector<int>& ids);
    void setMapNorth(Direction mapNorth);
    // Build mode, when set: a click or an area marks items instead of editing.
    void setBuildProgress(const std::optional<BuildProgress>& progress);
    const std::optional<BuildProgress>& buildProgress() const;
    // Kept within kMinZoom and kMaxZoom. Exported images do not depend on it.
    void setZoom(qreal zoom);
    qreal zoom() const;
    // Side of a cell, in pixels of the canvas.
    qreal cellSize() const;
    // Where a cell is, in pixels of the canvas.
    QRectF cellRect(const QPoint& cell) const;
    void refreshGeometry();
    // Drops the item being dragged, if any, where it is now.
    void endDrag();
    QImage renderToImage(const MapRenderOptions& options = {}) const;
    QImage renderLayerToImage(int layer, const MapRenderOptions& options = {}) const;

    std::function<void(QPoint, std::optional<ItemKind>, Qt::KeyboardModifiers)> onCellClicked;
    std::function<void()> onDragStarted;
    std::function<bool(int, QPoint)> onItemDragged;
    std::function<void()> onDragFinished;
    std::function<void(QRect)> onRectSelectionFinished;
    // The map origin moved after a drag: content shifted by this many pixels.
    std::function<void(QPoint)> onContentShifted;

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    MapRenderState renderState() const;
    QPoint cellAt(const QPointF& position) const;
    // From pixels of the unscaled map to those of the canvas, rounded outwards.
    QRect scaled(const QRect& mapPixels) const;

    GridModel* m_model = nullptr;
    MapRenderer m_renderer;
    MapRenderState m_state;
    std::optional<ItemKind> m_placementTool;
    int m_currentLayer = 0;
    qreal m_zoom = 1.0;
    int m_dragItemId = 0;
    QPoint m_dragLastCell;
    QPoint m_dragAnchorOffset;
};
