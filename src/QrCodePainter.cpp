// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "QrCodePainter.h"

#include <QtGui/QPainter>

#include <algorithm>
#include <cmath>

void paintQrCode(QPainter& painter, const QRectF& area, const QImage& code, qreal devicePixelRatio)
{
    if (code.isNull()) {
        return;
    }
    const qreal available = std::min(area.width(), area.height()) * devicePixelRatio;
    const qreal module = std::max(1.0, std::floor(available / code.width())) / devicePixelRatio;
    const qreal side = module * code.width();
    // On a whole screen pixel, for sharp edges.
    const auto aligned = [devicePixelRatio](qreal position) {
        return std::floor(position * devicePixelRatio) / devicePixelRatio;
    };
    const QRectF target(aligned(area.x() + (area.width() - side) / 2),
                        aligned(area.y() + (area.height() - side) / 2), side, side);
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawImage(target, code);
    painter.restore();
}
