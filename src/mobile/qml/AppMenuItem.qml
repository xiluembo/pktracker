// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import RailtuneUi

MenuItem {
    id: control

    property string glyph

    implicitHeight: Theme.touch
    contentItem: Row {
        spacing: 14
        opacity: control.enabled ? 1 : 0.4
        AppIcon {
            name: control.glyph
            size: 22
            color: Theme.textMuted
            anchors.verticalCenter: parent.verticalCenter
        }
        Label {
            text: control.text
            font.pixelSize: Theme.bodySize
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
