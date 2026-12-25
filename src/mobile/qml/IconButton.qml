// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import RailtuneUi

// Icon-only button. `text` is not shown: it names the button for screen
// readers and in the tooltip.
AbstractButton {
    id: control

    property string glyph
    property color foreground: Theme.text
    property color fill: "transparent"
    property real iconSize: 24
    property real radius: height / 2
    property bool showToolTip: true

    implicitWidth: Theme.touch
    implicitHeight: Theme.touch
    focusPolicy: Qt.TabFocus
    Accessible.name: text

    contentItem: AppIcon {
        name: control.glyph
        size: control.iconSize
        color: control.foreground
        opacity: control.enabled ? 1 : 0.35
    }

    background: Rectangle {
        radius: control.radius
        color: control.fill
        border.width: control.visualFocus ? 2 : 0
        border.color: Theme.primary

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: control.foreground
            opacity: control.pressed ? 0.16 : control.hovered ? 0.07 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.quick } }
        }
    }

    ToolTip.visible: showToolTip && hovered && text !== ""
    ToolTip.delay: 600
    ToolTip.text: text
}
