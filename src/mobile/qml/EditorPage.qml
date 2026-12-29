// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import RailtuneUi

Page {
    id: page

    signal openRequested()
    signal saveRequested()
    signal shareRequested()
    signal midiRequested()
    signal materialsRequested()
    signal aboutRequested()
    signal thirdPartyRequested()

    // Dragging selects an area instead of moving the map or an item.
    property bool areaMode: false
    // Explains the area mode until there is something newer to say.
    property bool showAreaHint: false

    // Closes what is open on top of the map. False if there was nothing.
    function goBack() {
        if (settings.opened) {
            settings.close()
            return true
        }
        if (areaMode) {
            areaMode = false
            return true
        }
        if (plannerSession.buildMode) {
            plannerSession.buildMode = false
            return true
        }
        return false
    }

    background: Rectangle { color: Theme.background }

    header: ToolBar {
        Material.background: Theme.surface
        Material.elevation: 0

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.margin
            anchors.rightMargin: 4
            spacing: 0

            Label {
                text: plannerSession.buildMode ? qsTr("Build mode") : qsTr("Railtune")
                font.pixelSize: Theme.titleSize
                font.weight: Font.DemiBold
                color: Theme.text
            }
            Rectangle {
                visible: plannerSession.dirty
                implicitWidth: 8
                implicitHeight: 8
                radius: 4
                color: Theme.primary
                Layout.leftMargin: 8
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Unsaved changes")
                HoverHandler { id: dirtyHover }
                ToolTip.visible: dirtyHover.hovered
                ToolTip.text: qsTr("Unsaved changes")
            }
            Item { Layout.fillWidth: true }
            IconButton {
                text: qsTr("Undo")
                glyph: "undo"
                enabled: plannerSession.canUndo && !plannerSession.playing
                onClicked: plannerSession.undo()
            }
            IconButton {
                text: qsTr("Redo")
                glyph: "redo"
                enabled: plannerSession.canRedo && !plannerSession.playing
                onClicked: plannerSession.redo()
            }
            IconButton {
                id: menuButton
                text: qsTr("Menu")
                glyph: "more"
                showToolTip: !menu.visible
                onClicked: menu.open()

                Menu {
                    id: menu
                    y: parent.height
                    x: parent.width - width
                    width: 240 // items do not widen the menu
                    AppMenuItem {
                        text: qsTr("Open…")
                        glyph: "open"
                        onTriggered: page.openRequested()
                    }
                    AppMenuItem {
                        text: qsTr("Save…")
                        glyph: "save"
                        onTriggered: page.saveRequested()
                    }
                    AppMenuItem {
                        text: qsTr("Share…")
                        glyph: "share"
                        visible: pktracksIsWeb
                        height: visible ? implicitHeight : 0
                        enabled: !plannerSession.empty
                        onTriggered: page.shareRequested()
                    }
                    AppMenuItem {
                        text: qsTr("Import MIDI…")
                        glyph: "music"
                        onTriggered: page.midiRequested()
                    }
                    MenuSeparator {}
                    AppMenuItem {
                        objectName: "buildModeItem"
                        text: plannerSession.buildMode ? qsTr("Leave build mode") : qsTr("Build mode")
                        glyph: "build"
                        enabled: plannerSession.buildMode || !plannerSession.empty
                        onTriggered: plannerSession.buildMode = !plannerSession.buildMode
                    }
                    AppMenuItem {
                        text: qsTr("Settings")
                        glyph: "settings"
                        onTriggered: settings.open()
                    }
                    MenuSeparator {}
                    AppMenuItem {
                        text: qsTr("About Railtune")
                        glyph: "info"
                        onTriggered: page.aboutRequested()
                    }
                    AppMenuItem {
                        text: qsTr("Third-party software")
                        glyph: "code"
                        onTriggered: page.thirdPartyRequested()
                    }
                }
            }
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: Theme.outline
        }
    }

    footer: ToolBar {
        Material.background: Theme.surface
        Material.elevation: 0

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Rectangle {
                implicitHeight: 1
                color: Theme.outline
                Layout.fillWidth: true
            }
            // Fixed height, so that messages do not resize the map.
            Label {
                text: page.areaMode && page.showAreaHint
                      ? (plannerSession.buildMode ? qsTr("Drag over the items you have placed, or tap them one by one.")
                                                  : qsTr("Drag to select an area, or tap items one by one."))
                      : plannerSession.statusMessage
                font.pixelSize: Theme.smallSize
                color: Theme.textMuted
                wrapMode: Text.WordWrap
                elide: Text.ElideRight
                maximumLineCount: 2
                verticalAlignment: Text.AlignVCenter
                Layout.fillWidth: true
                Layout.preferredHeight: 40
                Layout.leftMargin: Theme.margin
                Layout.rightMargin: Theme.margin
            }
            BuildBar {
                visible: plannerSession.buildMode
                areaMode: page.areaMode
                Layout.fillWidth: true
                Layout.preferredHeight: 72 // as the palette, so that the map stays still
                Layout.leftMargin: 4
                Layout.bottomMargin: 4
                onAreaToggled: {
                    page.areaMode = !page.areaMode
                    page.showAreaHint = page.areaMode
                }
                onMaterialsRequested: page.materialsRequested()
            }
            PaletteBar {
                visible: !plannerSession.buildMode
                enabled: !plannerSession.playing
                areaMode: page.areaMode
                Layout.fillWidth: true
                Layout.leftMargin: 4
                Layout.bottomMargin: 4
                onSelectChosen: {
                    page.areaMode = false
                    plannerSession.selectedTool = -1
                }
                onAreaChosen: {
                    plannerSession.selectedTool = -1
                    page.areaMode = true
                    page.showAreaHint = true
                }
                onItemChosen: (kind) => {
                    page.areaMode = false
                    plannerSession.selectedTool = kind
                }
            }
        }
    }

    GridCanvasItem {
        id: canvas
        anchors.fill: parent
        session: plannerSession
        darkMode: Theme.dark
        rightInset: Theme.touch + 2 * Theme.gap
        bottomInset: 60 + 2 * Theme.gap
        clip: true
        Accessible.role: Accessible.Canvas
        Accessible.name: qsTr("Track map, layer %1").arg(plannerSession.currentLayer)

        PinchHandler {
            target: null
            onScaleChanged: (delta) => canvas.zoomAt(centroid.position.x, centroid.position.y, canvas.contentScale * delta)

            // Not translationChanged: when the fingers land one after the
            // other, its first delta is measured from the scene origin.
            property bool tracking: false
            property point last
            onActiveChanged: {
                last = centroid.position
                tracking = active
            }
            onCentroidChanged: {
                if (!tracking)
                    return
                canvas.panBy(centroid.position.x - last.x, centroid.position.y - last.y)
                last = centroid.position
            }
        }

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: (event) => canvas.zoomAt(event.x, event.y, canvas.contentScale * Math.pow(1.0015, event.angleDelta.y))
        }

        DragHandler {
            id: drag
            target: null
            acceptedDevices: PointerDevice.TouchScreen | PointerDevice.Mouse | PointerDevice.Stylus
            acceptedButtons: Qt.LeftButton
            property string mode
            property point last

            onActiveChanged: {
                if (active) {
                    // Where the finger went down, not where the drag was noticed.
                    const start = centroid.pressPosition
                    last = start
                    if (plannerSession.playing) {
                        mode = "pan"
                    } else if (page.areaMode || press.held) {
                        mode = "area"
                        canvas.beginRectSelectionAt(start.x, start.y)
                    } else if (plannerSession.selectedTool < 0 && canvas.beginDragAt(start.x, start.y)) {
                        mode = "item"
                    } else {
                        mode = "pan"
                    }
                    follow()
                } else {
                    if (mode === "item")
                        canvas.endDrag()
                    else if (mode === "area")
                        canvas.endRectSelection()
                    mode = ""
                    press.held = false
                }
            }
            onCentroidChanged: if (active && mode !== "") follow()

            function follow() {
                const at = centroid.position
                if (mode === "item")
                    canvas.dragTo(at.x, at.y)
                else if (mode === "area")
                    canvas.updateRectSelectionTo(at.x, at.y)
                else
                    canvas.panBy(at.x - last.x, at.y - last.y)
                last = Qt.point(at.x, at.y)
            }
        }

        TapHandler {
            id: press
            // A long press starts an area without switching modes.
            property bool held: false

            acceptedButtons: Qt.LeftButton
            longPressThreshold: 0.5
            onTapped: (point) => canvas.tapAt(point.position.x, point.position.y, page.areaMode ? Qt.ControlModifier : Qt.NoModifier)
            onLongPressed: {
                if (plannerSession.playing || plannerSession.selectedTool >= 0)
                    return
                held = true
                canvas.beginRectSelectionAt(point.position.x, point.position.y)
            }
            onPressedChanged: {
                if (!pressed && held)
                    Qt.callLater(finishHold)
            }
            function finishHold() {
                if (held && !drag.active) {
                    held = false
                    canvas.endRectSelection()
                }
            }
        }
    }

    Column {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: Theme.gap
        anchors.topMargin: Theme.gap + canvas.topInset
        spacing: Theme.gap

        FloatingPanel {
            implicitWidth: Theme.touch
            implicitHeight: Theme.touch
            radius: width / 2

            AbstractButton {
                id: compass
                anchors.fill: parent
                text: qsTr("Map north: %1").arg(settings.directions[plannerSession.mapNorth])
                Accessible.name: text
                focusPolicy: Qt.TabFocus
                onClicked: settings.open()
                contentItem: Item {
                    Item {
                        anchors.fill: parent
                        rotation: plannerSession.mapNorth * 90
                        Behavior on rotation { RotationAnimation { duration: 200; direction: RotationAnimation.Shortest } }

                        AppIcon {
                            name: "north"
                            size: 14
                            color: Theme.danger
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 5
                        }
                        Label {
                            text: qsTr("N", "Compass: north")
                            font.pixelSize: Theme.smallSize
                            font.weight: Font.Bold
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 20
                            rotation: -parent.rotation
                        }
                    }
                }
                background: Rectangle {
                    radius: width / 2
                    color: "transparent"
                    border.width: compass.visualFocus ? 2 : 0
                    border.color: Theme.primary
                }
                ToolTip.visible: hovered
                ToolTip.delay: 600
                ToolTip.text: text
            }
        }
        LayerControl {}
        FloatingPanel {
            implicitWidth: Theme.touch
            implicitHeight: Theme.touch
            IconButton {
                text: qsTr("Fit to screen")
                glyph: "fit"
                radius: parent.radius
                onClicked: canvas.fitToView()
            }
        }
    }

    // Beams hit head-on: a short label that explains itself on tap.
    FloatingPanel {
        id: laserWarning
        readonly property bool wanted: plannerSession.hasHeadOnLasers && !plannerSession.playing && !plannerSession.buildMode
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: Theme.gap
        visible: wanted
        implicitWidth: warningButton.implicitWidth
        implicitHeight: Theme.touch
        radius: height / 2
        color: Theme.warningContainer

        AbstractButton {
            id: warningButton
            height: Theme.touch
            leftPadding: 14
            rightPadding: 18
            text: qsTr("Laser order may differ")
            Accessible.name: text
            onClicked: snackbar.show(qsTr("Beams hit head-on by the cart may fire before the others in game."))
            contentItem: Row {
                spacing: 8
                AppIcon {
                    name: "warning"
                    size: 20
                    color: Theme.warningText
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label {
                    text: warningButton.text
                    font.pixelSize: Theme.smallSize
                    font.weight: Font.Medium
                    color: Theme.warningText
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }

    EmptyState {
        visible: plannerSession.empty && plannerSession.selectedTool < 0 && !page.areaMode
        width: Math.min(300, parent.width - 2 * (Theme.touch + 2 * Theme.gap) + 40)
        anchors.verticalCenter: parent.verticalCenter
        x: Math.max(Theme.gap, Math.min((parent.width - width) / 2, parent.width - width - Theme.touch - 2 * Theme.gap))
        onMidiRequested: page.midiRequested()
        onOpenRequested: page.openRequested()
    }

    PlaybackControls {
        id: playback
        visible: !plannerSession.buildMode
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.gap
    }

    SelectionBar {
        id: selectionBar
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.gap
        anchors.bottomMargin: Theme.gap + 4
    }

    Snackbar {
        id: snackbar
        anchors.left: parent.left
        anchors.leftMargin: Theme.gap
        anchors.bottom: selectionBar.visible ? selectionBar.top : parent.bottom
        anchors.bottomMargin: selectionBar.visible ? Theme.gap : Theme.gap + 4
        width: Math.min(420, playback.x - 2 * Theme.gap)
    }

    SettingsSheet { id: settings }

    Connections {
        target: plannerSession
        function onPlayBlocked(message) {
            snackbar.show(message)
        }
        function onBuildModeChanged() {
            page.areaMode = false
        }
        function onStatusMessageChanged() {
            page.showAreaHint = false
        }
    }
}
