// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// Tools and items, always one tap away.
RowLayout {
    id: bar

    property bool areaMode: false
    signal selectChosen()
    signal areaChosen()
    signal itemChosen(int kind)

    readonly property int currentKind: plannerSession.selectedTool
    // Kinds as numbered by ItemKind: what the track is made of comes first,
    // then the sounds.
    readonly property var kinds: [10, 11, 12, 13, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9]
    readonly property var shortNames: [
        qsTr("Low Do"), qsTr("Re"), qsTr("Mi"), qsTr("Fa"), qsTr("Sol"), qsTr("La"), qsTr("Ti"), qsTr("High Do"),
        qsTr("Boo box"), qsTr("Drum"), qsTr("Rail"), qsTr("Handcar"), qsTr("Laser"), qsTr("Pinwheel")
    ]

    spacing: 0
    opacity: enabled ? 1 : 0.4
    Behavior on opacity { NumberAnimation { duration: Theme.quick } }

    component Tile: AbstractButton {
        id: tile
        property bool current: false
        property int count: 0
        property string caption
        default property alias picture: holder.data

        implicitWidth: 64
        implicitHeight: 72
        focusPolicy: Qt.TabFocus
        Accessible.role: Accessible.RadioButton
        Accessible.name: count > 0 ? qsTr("%1, %2 on the map").arg(text).arg(count) : text
        Accessible.checkable: true
        Accessible.checked: current

        contentItem: Item {
            Item {
                id: holder
                width: 36
                height: 36
                anchors.horizontalCenter: parent.horizontalCenter
                y: 8
            }
            Rectangle {
                visible: tile.count > 0
                anchors.left: holder.right
                anchors.leftMargin: -8
                y: 4
                width: Math.max(16, badge.implicitWidth + 8)
                height: 16
                radius: 8
                color: Theme.surfaceVariant
                border.width: 1
                border.color: Theme.outline
                Label {
                    id: badge
                    anchors.centerIn: parent
                    text: tile.count > 999 ? "999+" : tile.count
                    font.pixelSize: 10
                    font.weight: Font.Medium
                    color: Theme.text
                }
            }
            Label {
                y: 49
                width: parent.width
                text: tile.caption
                font.pixelSize: Theme.captionSize
                font.weight: tile.current ? Font.DemiBold : Font.Normal
                color: tile.current ? Theme.primaryContainerText : Theme.textMuted
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
        }
        background: Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            radius: 14
            color: tile.current ? Theme.primaryContainer : tile.pressed || tile.hovered ? Theme.surfaceVariant : "transparent"
            border.width: tile.current || tile.visualFocus ? 2 : 0
            border.color: Theme.primary
        }
        ToolTip.visible: hovered && text !== caption
        ToolTip.delay: 600
        ToolTip.text: text
    }

    Tile {
        text: qsTr("Select and preview")
        caption: qsTr("Select")
        current: bar.currentKind < 0 && !bar.areaMode
        onClicked: bar.selectChosen()
        AppIcon { anchors.centerIn: parent; name: "select" }
    }
    Tile {
        text: qsTr("Select several items")
        caption: qsTr("Area")
        current: bar.areaMode
        onClicked: bar.areaChosen()
        AppIcon { anchors.centerIn: parent; name: "area" }
    }
    Rectangle {
        implicitWidth: 1
        implicitHeight: 48
        Layout.leftMargin: 4
        color: Theme.outline
    }

    ListView {
        id: list
        Layout.fillWidth: true
        implicitHeight: 72
        orientation: ListView.Horizontal
        clip: true
        leftMargin: 4
        rightMargin: 8
        boundsBehavior: Flickable.StopAtBounds
        // A count, not the entries: those are rebuilt on every edit, which
        // would scroll the list back to the start.
        model: bar.kinds.length

        delegate: Tile {
            id: itemTile
            required property int index
            readonly property int kind: bar.kinds[index]
            readonly property var entry: plannerSession.paletteEntries[kind + 1] // 0 is "select"

            text: entry.name
            caption: bar.shortNames[kind]
            count: entry.count
            current: bar.currentKind === kind
            onClicked: {
                bar.itemChosen(kind)
                list.positionViewAtIndex(index, ListView.Contain)
            }
            onActiveFocusChanged: if (activeFocus) list.positionViewAtIndex(index, ListView.Contain)
            ItemIcon {
                anchors.fill: parent
                kind: itemTile.kind
                darkMode: Theme.dark
            }
        }

        // A mouse wheel only scrolls vertically.
        WheelHandler {
            acceptedDevices: PointerDevice.Mouse
            onWheel: (event) => {
                const end = Math.max(-list.leftMargin, list.contentWidth + list.rightMargin - list.width)
                list.contentX = Math.max(-list.leftMargin, Math.min(end, list.contentX - event.angleDelta.y))
            }
        }

        // Fades at the ends that hide more items.
        component Fade: Rectangle {
            property bool atStart: false
            z: 1
            width: 20
            height: list.height
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: atStart ? 0 : 1; color: Theme.surface }
                GradientStop { position: atStart ? 1 : 0; color: Qt.alpha(Theme.surface, 0) }
            }
        }
        Fade { parent: list; atStart: true; visible: !list.atXBeginning }
        Fade { parent: list; anchors.right: parent.right; visible: !list.atXEnd }
    }
}
