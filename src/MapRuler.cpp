// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MapRuler.h"

#include "AppConstants.h"
#include "GridCanvas.h"

#include <QtGui/QPainter>

MapRuler::MapRuler(Qt::Orientation orientation, const GridCanvas* canvas, QWidget* parent)
    : QWidget(parent)
    , m_orientation(orientation)
    , m_canvas(canvas)
{
    if (orientation == Qt::Horizontal) {
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    } else {
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Ignored);
    }
}

QSize MapRuler::sizeHint() const
{
    return {MapRenderer::kRulerWidth, MapRenderer::kRulerHeight};
}

void MapRuler::paintEvent(QPaintEvent*)
{
    const std::optional<BuildProgress>& progress = m_canvas->buildProgress();
    if (!progress.has_value()) {
        return;
    }
    // Through the screen, as the canvas scrolls inside another widget.
    const QPoint firstCell = mapFromGlobal(m_canvas->mapToGlobal(m_canvas->cellPosition(progress->bounds.topLeft())));
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    MapRenderer::paintRuler(painter, m_orientation, rect(),
                            m_orientation == Qt::Horizontal ? firstCell.x() : firstCell.y(),
                            kCellSize, *progress);
}
