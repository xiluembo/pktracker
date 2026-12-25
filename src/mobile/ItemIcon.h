// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtQuick/QQuickPaintedItem>

// A map item drawn on its own, so the palette matches the map.
class ItemIcon : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(int kind READ kind WRITE setKind NOTIFY kindChanged)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY darkModeChanged)

public:
    explicit ItemIcon(QQuickItem* parent = nullptr);

    int kind() const;
    void setKind(int kind);
    bool darkMode() const;
    void setDarkMode(bool dark);

    void paint(QPainter* painter) override;

signals:
    void kindChanged();
    void darkModeChanged();

private:
    int m_kind = -1;
    bool m_darkMode = false;
};
