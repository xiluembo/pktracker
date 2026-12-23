import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs
import PokopiaMobile 1.0

ApplicationWindow {
    id: root
    visible: true
    title: qsTr("Pokopia Track Planner")
    width: 400
    height: 800
    Material.theme: Material.Light
    Material.accent: Material.Indigo

    property bool midiOpen: false
    property var pendingAction: null
    property bool closeConfirmed: false

    // Runs the action, asking first if it would lose unsaved changes.
    function confirmDiscard(action) {
        if (!plannerSession.dirty) {
            action()
            return
        }
        pendingAction = action
        discardDialog.open()
    }

    onClosing: (close) => {
        if (closeConfirmed || !plannerSession.dirty)
            return
        close.accepted = false
        confirmDiscard(() => {
            closeConfirmed = true
            root.close()
        })
    }

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 4
            anchors.rightMargin: 4

            ToolButton {
                text: "☰"
                onClicked: paletteDrawer.open()
            }

            Label {
                text: qsTr("Pokopia")
                font.bold: true
                elide: Label.ElideRight
                Layout.fillWidth: true
            }

            ToolButton {
                text: plannerSession.playing ? qsTr("❚❚") : qsTr("▶")
                enabled: plannerSession.canPlay || plannerSession.paused || plannerSession.playing
                onClicked: {
                    if (plannerSession.playing)
                        plannerSession.pause()
                    else
                        plannerSession.play()
                }
            }

            ToolButton {
                text: qsTr("■")
                enabled: plannerSession.playing || plannerSession.paused
                onClicked: plannerSession.stop()
            }

            ToolButton {
                text: "⋮"
                onClicked: overflowMenu.open()
                Menu {
                    id: overflowMenu
                    MenuItem {
                        text: qsTr("Import JSON…")
                        onTriggered: root.confirmDiscard(() => pktracksIsWeb ? webFiles.openLayout() : openLayoutDialog.open())
                    }
                    MenuItem {
                        text: qsTr("Export JSON…")
                        onTriggered: pktracksIsWeb ? webFiles.saveLayout() : saveLayoutDialog.open()
                    }
                    MenuItem {
                        text: qsTr("Import MIDI…")
                        onTriggered: {
                            root.midiOpen = true
                            stack.push(midiPage)
                        }
                    }
                    MenuItem {
                        text: qsTr("Trigger counts")
                        checkable: true
                        checked: plannerSession.triggerOverlayVisible
                        onTriggered: plannerSession.triggerOverlayVisible = checked
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: qsTr("Initial direction")
                        onTriggered: directionDialog.open()
                    }
                    MenuItem {
                        text: qsTr("Map north")
                        onTriggered: mapNorthDialog.open()
                    }
                    MenuItem {
                        text: qsTr("Speed…")
                        onTriggered: speedDialog.open()
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: qsTr("Previous layer")
                        enabled: plannerSession.currentLayer > 0
                        onTriggered: plannerSession.currentLayer = plannerSession.currentLayer - 1
                    }
                    MenuItem {
                        text: qsTr("Next layer")
                        enabled: plannerSession.currentLayer < plannerSession.maxLayer
                        onTriggered: plannerSession.currentLayer = plannerSession.currentLayer + 1
                    }
                    MenuItem {
                        text: qsTr("Add layer above")
                        onTriggered: plannerSession.addTopLayer()
                    }
                    MenuItem {
                        text: qsTr("Add layer below")
                        onTriggered: plannerSession.addBottomLayer()
                    }
                }
            }
        }
    }

    footer: ToolBar {
        // Two rows: editing + layers (avoids unreadable overflow on phones).
        height: layerBar.implicitHeight + editBar.implicitHeight + 12
        leftPadding: 6
        rightPadding: 6
        topPadding: 4
        bottomPadding: 6

        ColumnLayout {
            anchors.fill: parent
            spacing: 2

            RowLayout {
                id: editBar
                Layout.fillWidth: true
                spacing: 4

                ToolButton {
                    text: qsTr("Delete")
                    enabled: plannerSession.hasSelection
                    Layout.fillWidth: true
                    onClicked: plannerSession.deleteSelected()
                }
                ToolButton {
                    text: qsTr("Rotate")
                    enabled: plannerSession.hasSelection
                    Layout.fillWidth: true
                    onClicked: plannerSession.rotateSelected()
                }
            }

            RowLayout {
                id: layerBar
                Layout.fillWidth: true
                spacing: 2

                Label {
                    text: qsTr("Layer")
                    font.pixelSize: 13
                    font.bold: true
                    Layout.leftMargin: 4
                }

                ToolButton {
                    text: "‹"
                    font.pixelSize: 20
                    enabled: plannerSession.currentLayer > 0
                    onClicked: plannerSession.currentLayer = plannerSession.currentLayer - 1
                }

                Label {
                    text: qsTr("%1 / %2")
                        .arg(plannerSession.currentLayer)
                        .arg(plannerSession.maxLayer)
                    horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: 14
                    font.bold: true
                    Layout.preferredWidth: 56
                }

                ToolButton {
                    text: "›"
                    font.pixelSize: 20
                    enabled: plannerSession.currentLayer < plannerSession.maxLayer
                    onClicked: plannerSession.currentLayer = plannerSession.currentLayer + 1
                }

                Item { Layout.fillWidth: true }

                ToolButton {
                    text: qsTr("+ above")
                    onClicked: plannerSession.addTopLayer()
                }
                ToolButton {
                    text: qsTr("+ below")
                    onClicked: plannerSession.addBottomLayer()
                }
            }
        }
    }

    Drawer {
        id: paletteDrawer
        width: Math.min(root.width * 0.82, 320)
        height: root.height
        edge: Qt.LeftEdge

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Label {
                text: qsTr("Palette")
                font.bold: true
                padding: 16
                Layout.fillWidth: true
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: plannerSession.paletteEntries
                currentIndex: 0
                delegate: ItemDelegate {
                    width: ListView.view.width
                    height: 52
                    highlighted: ListView.isCurrentItem
                    text: {
                        if (modelData.kind < 0)
                            return modelData.name
                        return modelData.name + " (" + modelData.count + ")"
                    }
                    background: Rectangle {
                        color: modelData.color ? Qt.lighter(modelData.color, 1.35)
                                               : (parent.highlighted ? Material.accent : "transparent")
                        opacity: modelData.color ? 0.85 : 1
                    }
                    onClicked: {
                        ListView.view.currentIndex = index
                        plannerSession.selectedTool = modelData.kind
                        paletteDrawer.close()
                    }
                }
            }
        }
    }

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: editorPage
    }

    Component {
        id: editorPage
        Page {
            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                GridCanvasItem {
                    id: canvas
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    session: plannerSession
                    clip: true

                    PinchHandler {
                        id: pinch
                        target: null
                        property real startScale: 1
                        onActiveChanged: if (active) startScale = canvas.contentScale
                        onScaleChanged: if (active) canvas.contentScale = startScale * scale
                    }

                    DragHandler {
                        id: panHandler
                        target: null
                        acceptedDevices: PointerDevice.TouchScreen | PointerDevice.Mouse
                        acceptedButtons: Qt.LeftButton
                        property real lastX: 0
                        property real lastY: 0
                        property bool moving: false
                        property bool draggingItem: false

                        onActiveChanged: {
                            if (active) {
                                lastX = centroid.position.x
                                lastY = centroid.position.y
                                moving = false
                                draggingItem = plannerSession.selectedTool < 0
                                    && canvas.beginDragAt(centroid.position.x, centroid.position.y)
                            } else {
                                if (draggingItem)
                                    canvas.endDrag()
                                draggingItem = false
                                moving = false
                            }
                        }
                        onCentroidChanged: {
                            if (!active)
                                return
                            const dx = centroid.position.x - lastX
                            const dy = centroid.position.y - lastY
                            if (!moving && Math.abs(dx) + Math.abs(dy) < 8)
                                return
                            moving = true
                            if (draggingItem) {
                                canvas.dragTo(centroid.position.x, centroid.position.y)
                            } else {
                                canvas.contentX = canvas.contentX - dx
                                canvas.contentY = canvas.contentY - dy
                            }
                            lastX = centroid.position.x
                            lastY = centroid.position.y
                        }
                    }

                    TapHandler {
                        acceptedButtons: Qt.LeftButton
                        onTapped: (eventPoint) => canvas.tapAt(eventPoint.position.x, eventPoint.position.y)
                    }

                    TapHandler {
                        acceptedButtons: Qt.LeftButton
                        longPressThreshold: 0.5
                        onLongPressed: {
                            canvas.beginRectSelectionAt(point.position.x, point.position.y)
                            rectDrag.enabled = true
                        }
                    }

                    DragHandler {
                        id: rectDrag
                        target: null
                        enabled: false
                        acceptedButtons: Qt.LeftButton
                        onCentroidChanged: {
                            if (enabled)
                                canvas.updateRectSelectionTo(centroid.position.x, centroid.position.y)
                        }
                        onActiveChanged: {
                            if (!active && enabled) {
                                canvas.endRectSelection()
                                enabled = false
                            }
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    padding: 8
                    text: plannerSession.statusMessage
                    elide: Text.ElideRight
                    font.pixelSize: 12
                    color: Material.foreground
                    background: Rectangle { color: Material.background }
                }
            }
        }
    }

    Component {
        id: midiPage
        MidiImportPage {
            onCloseRequested: {
                root.midiOpen = false
                stack.pop()
            }
            onApplyRequested: root.confirmDiscard(() => {
                if (midiImport.applyToSession(plannerSession)) {
                    root.midiOpen = false
                    stack.pop()
                }
            })
        }
    }

    FileDialog {
        id: openLayoutDialog
        title: qsTr("Import layout")
        nameFilters: [qsTr("Pokopia track (*.pktrack.json *.json)")]
        fileMode: FileDialog.OpenFile
        options: FileDialog.ReadOnly
        onAccepted: plannerSession.loadLayoutFromUrl(selectedFile)
    }

    FileDialog {
        id: saveLayoutDialog
        title: qsTr("Export layout")
        nameFilters: [qsTr("Pokopia track (*.pktrack.json)")]
        fileMode: FileDialog.SaveFile
        defaultSuffix: "pktrack.json"
        onAccepted: plannerSession.saveLayoutToUrl(selectedFile)
    }

    Dialog {
        id: directionDialog
        title: qsTr("Initial direction")
        standardButtons: Dialog.Ok
        anchors.centerIn: parent
        ComboBox {
            id: directionCombo
            model: [qsTr("North"), qsTr("East"), qsTr("South"), qsTr("West")]
            currentIndex: plannerSession.initialDirection
            onActivated: plannerSession.initialDirection = currentIndex
        }
    }

    Dialog {
        id: mapNorthDialog
        title: qsTr("Map north")
        standardButtons: Dialog.Ok
        anchors.centerIn: parent
        ComboBox {
            model: [qsTr("North"), qsTr("East"), qsTr("South"), qsTr("West")]
            currentIndex: plannerSession.mapNorth
            onActivated: plannerSession.mapNorth = currentIndex
        }
    }

    Dialog {
        id: speedDialog
        title: qsTr("Speed (ms/tile)")
        standardButtons: Dialog.Ok
        anchors.centerIn: parent
        SpinBox {
            from: 1
            to: 5000
            stepSize: 50
            value: plannerSession.msPerTile
            onValueModified: plannerSession.msPerTile = value
        }
    }

    Connections {
        target: plannerSession
        function onPlayBlocked(message) {
            errorDialog.text = message
            errorDialog.open()
        }
        function onErrorOccurred(title, message) {
            errorDialog.title = title
            errorDialog.text = message
            errorDialog.open()
        }
    }

    Dialog {
        id: discardDialog
        title: qsTr("Discard unsaved changes?")
        modal: true
        standardButtons: Dialog.Yes | Dialog.No
        anchors.centerIn: parent
        onAccepted: {
            const action = root.pendingAction
            root.pendingAction = null
            if (action)
                action()
        }
        onRejected: root.pendingAction = null
        Label {
            text: qsTr("The current map has unsaved changes that will be lost.")
            wrapMode: Text.WordWrap
            width: 280
        }
    }

    Dialog {
        id: errorDialog
        property alias text: errorLabel.text
        title: qsTr("Warning")
        standardButtons: Dialog.Ok
        anchors.centerIn: parent
        Label {
            id: errorLabel
            wrapMode: Text.WordWrap
            width: 280
        }
    }
}
