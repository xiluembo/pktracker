// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ItemIcon.h"

#include "MapRenderer.h"

#include <algorithm>

ItemIcon::ItemIcon(QQuickItem* parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
}

int ItemIcon::kind() const
{
    return m_kind;
}

void ItemIcon::setKind(int kind)
{
    if (m_kind == kind) {
        return;
    }
    m_kind = kind;
    emit kindChanged();
    update();
}

bool ItemIcon::darkMode() const
{
    return m_darkMode;
}

void ItemIcon::setDarkMode(bool dark)
{
    if (m_darkMode == dark) {
        return;
    }
    m_darkMode = dark;
    emit darkModeChanged();
    update();
}

void ItemIcon::paint(QPainter* painter)
{
    if (m_kind < 0 || m_kind > static_cast<int>(ItemKind::Pinwheel)) {
        return;
    }
    const qreal side = std::min(width(), height());
    const QRectF square((width() - side) / 2.0, (height() - side) / 2.0, side, side);
    MapRenderer::paintItemIcon(*painter, static_cast<ItemKind>(m_kind), square,
                               m_darkMode ? MapColors::dark() : MapColors());
}
