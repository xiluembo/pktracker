#pragma once

#include "GridModel.h"

#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QVector>
#include <QtGui/QImage>

#include <optional>

class QPainter;

struct MapRenderOptions {
    bool showGhostLayer = true;
    bool showLaserHighlights = true;
    bool showSimulationCart = true;
    bool showWarnings = true;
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

private:
    QRect cellsCoveredByPixels(const QRect& bounds, const QRect& clipPixels) const;
    bool itemIntersectsClip(const Item& item, const QRect& bounds, const QRect* clipPixels) const;

    void drawGrid(QPainter& painter, const QRect& bounds, const QRect* clipPixels) const;
    void drawLayer(QPainter& painter, const QRect& bounds, int layer, bool hidePlacedHandcar, const QRect* clipPixels) const;
    void drawRail(QPainter& painter, const Item& item, const QRect& bounds) const;
    void drawItem(QPainter& painter, const Item& item, const QRect& bounds) const;
    void drawMusicMat(QPainter& painter, const Item& item, QRect rect) const;
    void drawBooBox(QPainter& painter, QRect rect) const;
    void drawBigDrum(QPainter& painter, const Item& item, const QRect& bounds) const;
    void drawLaser(QPainter& painter, const Item& item, QRect rect) const;
    void drawPinwheel(QPainter& painter, const Item& item, QRect rect) const;
    void drawHandcar(QPainter& painter, QRect rect) const;
    void drawWarnings(QPainter& painter, const QRect& bounds, int layer, const QSize& canvasSize, const MapRenderState& state) const;
    void drawSelection(QPainter& painter, const QRect& bounds, int layer, const MapRenderState& state) const;
    void drawSelectionRectangle(QPainter& painter, const QRect& bounds, const MapRenderState& state) const;
    void drawMapNorthIndicator(QPainter& painter, const QSize& canvasSize, Direction mapNorth) const;
    void drawTriggerCountOverlay(QPainter& painter, const QRect& bounds, int layer) const;
    void drawLaserHighlights(QPainter& painter, const QRect& bounds, int layer, const MapRenderState& state) const;
    int triggerCountForItem(const Item& item) const;

    const GridModel* m_model = nullptr;
};
