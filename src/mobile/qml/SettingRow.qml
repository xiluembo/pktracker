// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// Name and explanation of a setting, with its control on the right or, when it
// needs the full width, below.
GridLayout {
    id: row

    property string label
    property string description
    property bool stacked: false
    default property alias control: slot.data

    Layout.fillWidth: true
    columns: stacked ? 1 : 2
    columnSpacing: Theme.gap
    rowSpacing: 6

    ColumnLayout {
        spacing: 2
        Layout.fillWidth: true

        Label {
            text: row.label
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Label {
            visible: row.description !== ""
            text: row.description
            font.pixelSize: Theme.smallSize
            color: Theme.textMuted
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }
    RowLayout {
        id: slot
        Layout.fillWidth: row.stacked
    }
}
