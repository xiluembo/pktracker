// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtWidgets/QWidget>

class GridCanvas;

// Column or row numbers of build mode, beside the area where the canvas scrolls.
class MapRuler : public QWidget {
public:
    MapRuler(Qt::Orientation orientation, const GridCanvas* canvas, QWidget* parent = nullptr);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Qt::Orientation m_orientation;
    const GridCanvas* m_canvas = nullptr;
};
