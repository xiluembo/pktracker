// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtGui/QImage>
#include <QtQuick/QQuickPaintedItem>

// Shows a QR code given with one pixel per module.
class QrCodeItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QImage code READ code WRITE setCode NOTIFY codeChanged)

public:
    using QQuickPaintedItem::QQuickPaintedItem;

    QImage code() const;
    void setCode(const QImage& code);

    void paint(QPainter* painter) override;

signals:
    void codeChanged();

private:
    QImage m_code;
};
