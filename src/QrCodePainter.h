// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtCore/QRectF>
#include <QtGui/QImage>

class QPainter;

// Draws a QR code, given with one pixel per module, as large as it fits in the area
// with every module the same number of screen pixels wide: uneven ones are harder
// to read. The background is white in the dark theme too, as cameras expect.
void paintQrCode(QPainter& painter, const QRectF& area, const QImage& code, qreal devicePixelRatio);
