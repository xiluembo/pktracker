// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// Scrolling column of cards, not wider than is comfortable to read.
ScrollView {
    id: view

    default property alias content: column.data

    contentWidth: availableWidth
    contentHeight: column.implicitHeight + 2 * Theme.margin

    ColumnLayout {
        id: column
        x: (view.availableWidth - width) / 2
        y: Theme.margin
        width: Math.min(view.availableWidth - 2 * Theme.margin, Theme.maxContentWidth)
        spacing: Theme.gap
    }
}
