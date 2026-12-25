// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "GridModel.h"

#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QVector>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <optional>

class QPainter;

// Colors that depend on the theme. The defaults are the light map used on the
// desktop and in exported images.
struct MapColors {
    QColor background{"#f7f7f2"};
    QColor grid{"#d6d6d6"};
    QColor rail{"#666666"};
    QColor railJoint{"#bdbdbd"};
    QColor layerMarker{"#3d5a80"};
    QColor cartOutline{"#333333"};
    QColor cartWheels{"#222222"};
    QColor selection{"#246bfe"};

    static MapColors dark();
};

struct MapRenderOptions {
    MapColors colors;
    // Off: the grid covers the whole clip area instead of ending at the bounds.
    bool boundedGrid = true;
    bool showGhostLayer = true;
    bool showLaserHighlights = true;
    bool showSimulationCart = true;
    bool showWarnings = true;
    bool showWarningPanel = true; // the text panel in the corner of the map
    bool showTriggerCounts = true;
    bool showSelection = true;
    bool showSelectionRectangle = true;
    bool showMapNorth = true;
};

struct MapRenderState {
    QVector<int> selectedItemIds;
    std::optional<LayerCell> simulationCart;
    bool showTriggerCountOverlay = false;
    QVector<int> headOnLaserIds;
    Direction mapNorth = Direction::North;
    bool rectSelectionActive = false;
    QPoint rectSelectionStart;
    QPoint rectSelectionEnd;
};

class MapRenderer {
public:
    explicit MapRenderer(const GridModel* model);

    void setModel(const GridModel* model);

    QSize canvasSize(int layer) const;
    QPoint cellAt(const QPoint& position, int layer) const;
    QRect cellRect(const QPoint& cell, const QRect& bounds) const;
    QRect footprintRect(const Item& item, const QRect& bounds) const;
    QRect cartDirtyRect(const QPoint& cell, const QRect& bounds) const;

    void paintMap(QPainter& painter,
                  int layer,
                  const MapRenderState& state,
                  const MapRenderOptions& options,
                  const QRect* clipPixels = nullptr) const;

    QImage renderLayerToImage(int layer,
                              const MapRenderState& state,
                              const MapRenderOptions& options) const;

    // The item as drawn on the map, fitted to a square, e.g. for a palette.
    static void paintItemIcon(QPainter& painter, ItemKind kind, const QRectF& square, const MapColors& colors = {});

private:
    QRect cellsCoveredByPixels(const QRect& bounds, const QRect& clipPixels) const;
    bool itemIntersectsClip(const Item& item, const QRect& bounds, const QRect* clipPixels) const;

    void drawGrid(QPainter& painter, const QRect& bounds, const MapRenderOptions& options, const QRect* clipPixels) const;
    void drawLayer(QPainter& painter, const QRect& bounds, int layer, bool hidePlacedHandcar, const MapColors& colors, const QRect* clipPixels) const;
    void drawRail(QPainter& painter, const Item& item, const QRect& bounds, const MapColors& colors) const;
    void drawItem(QPainter& painter, const Item& item, const QRect& bounds) const;
    void drawMusicMat(QPainter& painter, const Item& item, QRect rect) const;
    void drawBooBox(QPainter& painter, QRect rect) const;
    void drawBigDrum(QPainter& painter, const Item& item, QRect rect) const;
    void drawLaser(QPainter& painter, const Item& item, QRect rect) const;
    void drawPinwheel(QPainter& painter, const Item& item, QRect rect) const;
    void drawHandcar(QPainter& painter, QRect rect, const MapColors& colors) const;
    void drawWarnings(QPainter& painter, const QRect& bounds, int layer, const QSize& canvasSize, const MapRenderState& state, bool showPanel) const;
    void drawSelection(QPainter& painter, const QRect& bounds, int layer, const MapRenderState& state, const QColor& color) const;
    void drawSelectionRectangle(QPainter& painter, const QRect& bounds, const MapRenderState& state, const QColor& color) const;
    void drawMapNorthIndicator(QPainter& painter, const QSize& canvasSize, Direction mapNorth) const;
    void drawTriggerCountOverlay(QPainter& painter, const QRect& bounds, int layer) const;
    void drawLaserHighlights(QPainter& painter, const QRect& bounds, int layer, const MapRenderState& state) const;
    int triggerCountForItem(const Item& item) const;

    const GridModel* m_model = nullptr;
};
