import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Dialogs
import PokopiaMobile

ApplicationWindow {
    id: root
    visible: true
    title: qsTr("Pokopia Track Planner")
    width: 400
    height: 800
    color: Theme.surface
    Material.theme: Theme.dark ? Material.Dark : Material.Light
    Material.accent: Theme.primary
    Material.primary: Theme.primary
    Material.background: Theme.surface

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

    function openLayout() {
        confirmDiscard(() => pktracksIsWeb ? webFiles.openLayout() : openLayoutDialog.open())
    }

    onClosing: (close) => {
        // On Android this is the back button: leave what is open first.
        if (pktracksIsAndroid && stack.currentItem.goBack()) {
            close.accepted = false
            return
        }
        if (closeConfirmed || !plannerSession.dirty)
            return
        close.accepted = false
        confirmDiscard(() => {
            closeConfirmed = true
            root.close()
        })
    }

    StackView {
        id: stack
        anchors.fill: parent
        initialItem: editorPage
    }

    Component {
        id: editorPage
        EditorPage {
            onOpenRequested: root.openLayout()
            onSaveRequested: pktracksIsWeb ? webFiles.saveLayout() : saveLayoutDialog.open()
            onMidiRequested: stack.push(midiPage)
        }
    }

    Component {
        id: midiPage
        MidiImportPage {
            onCloseRequested: stack.pop()
            onApplyRequested: root.confirmDiscard(() => {
                if (midiImport.applyToSession(plannerSession))
                    stack.pop()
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

    Connections {
        target: plannerSession
        function onErrorOccurred(title, message) {
            errorDialog.show(title, message)
        }
    }
    Connections {
        target: midiImport
        function onErrorOccurred(message) {
            errorDialog.show(qsTr("MIDI error"), message)
        }
    }

    NoticeDialog {
        id: discardDialog
        title: qsTr("Discard unsaved changes?")
        message: qsTr("The current map has unsaved changes that will be lost.")
        acceptText: qsTr("Discard")
        rejectText: qsTr("Keep editing")
        destructive: true
        onAccepted: {
            const action = root.pendingAction
            root.pendingAction = null
            if (action)
                action()
        }
        onRejected: root.pendingAction = null
    }

    NoticeDialog {
        id: errorDialog
        acceptText: qsTr("OK")

        function show(heading, text) {
            title = heading
            message = text
            open()
        }
    }
}
