// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "QrCodeItem.h"

#include "QrCodePainter.h"

#include <QtQuick/QQuickWindow>

QImage QrCodeItem::code() const
{
    return m_code;
}

void QrCodeItem::setCode(const QImage& code)
{
    if (m_code == code) {
        return;
    }
    m_code = code;
    emit codeChanged();
    update();
}

void QrCodeItem::paint(QPainter* painter)
{
    paintQrCode(*painter, boundingRect(), m_code, window() ? window()->effectiveDevicePixelRatio() : 1.0);
}
