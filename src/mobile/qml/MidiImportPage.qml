import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs

Page {
    id: page
    title: qsTr("Import MIDI")

    signal closeRequested()
    signal applyRequested()

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            ToolButton {
                text: "←"
                onClicked: page.closeRequested()
            }
            Label {
                text: qsTr("Import MIDI")
                font.bold: true
                Layout.fillWidth: true
            }
        }
    }

    StackLayout {
        id: steps
        anchors.fill: parent
        currentIndex: 0

        // Step 0: file
        ScrollView {
            ColumnLayout {
                width: page.width
                spacing: 12
                anchors.margins: 16

                Label {
                    text: midiImport.songSummary
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                    Layout.leftMargin: 16
                    Layout.rightMargin: 16
                    Layout.topMargin: 16
                }
                Button {
                    text: qsTr("Choose MIDI file…")
                    Layout.alignment: Qt.AlignHCenter
                    onClicked: pktracksIsWeb ? webFiles.openMidi() : midiFileDialog.open()
                }
                BusyIndicator {
                    running: midiImport.busy
                    Layout.alignment: Qt.AlignHCenter
                }
            }
        }

        // Step 1: tracks
        ListView {
            clip: true
            model: midiImport.tracks
            delegate: ItemDelegate {
                width: ListView.view.width
                height: 72
                contentItem: RowLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    Switch {
                        checked: modelData.enabled
                        onToggled: midiImport.setTrackEnabled(modelData.index, checked)
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Label {
                            text: modelData.name
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: qsTr("%1 · %2 notes · %3").arg(modelData.instrument).arg(modelData.notes).arg(modelData.range)
                            font.pixelSize: 12
                            opacity: 0.7
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                    ComboBox {
                        model: [qsTr("Melody"), qsTr("Accomp."), qsTr("Bass"), qsTr("Perc.")]
                        currentIndex: modelData.role
                        Layout.preferredWidth: 110
                        onActivated: midiImport.setTrackRole(modelData.index, currentIndex)
                    }
                }
            }
        }

        // Step 2: settings
        ScrollView {
            ColumnLayout {
                width: page.width - 32
                x: 16
                spacing: 10

                Label { text: qsTr("ms/tile"); font.bold: true; Layout.topMargin: 16 }
                SpinBox {
                    from: 1; to: 5000; stepSize: 25
                    value: midiImport.msPerTile
                    onValueModified: midiImport.msPerTile = value
                    Layout.fillWidth: true
                }

                Label { text: qsTr("Grid divisor"); font.bold: true }
                ComboBox {
                    id: gridDivisorCombo
                    objectName: "gridDivisorCombo"
                    model: ["2", "3", "4", "8"]
                    // A binding: loading a MIDI file suggests a new divisor.
                    currentIndex: Math.max(0, [2, 3, 4, 8].indexOf(midiImport.gridDivisor))
                    onActivated: {
                        const values = [2, 3, 4, 8]
                        midiImport.gridDivisor = values[currentIndex]
                    }
                    Layout.fillWidth: true
                }

                Label { text: qsTr("Transposition"); font.bold: true }
                SpinBox {
                    from: -12; to: 12
                    value: midiImport.transpose
                    onValueModified: midiImport.transpose = value
                    Layout.fillWidth: true
                }

                Switch {
                    text: qsTr("Fold into playable range")
                    checked: midiImport.foldToRange
                    onToggled: midiImport.foldToRange = checked
                }
                Switch {
                    text: qsTr("Outer voices only")
                    checked: midiImport.outerVoicesOnly
                    onToggled: midiImport.outerVoicesOnly = checked
                }
                Label { text: qsTr("Max. notes per step"); font.bold: true }
                SpinBox {
                    from: 1; to: 12
                    value: midiImport.maxNotesPerStep
                    onValueModified: midiImport.maxNotesPerStep = value
                    Layout.fillWidth: true
                }
                Switch {
                    text: qsTr("Map kick → Big Drum")
                    checked: midiImport.mapKick
                    onToggled: midiImport.mapKick = checked
                }
                Switch {
                    text: qsTr("Map snare → Boo Box")
                    checked: midiImport.mapSnare
                    onToggled: midiImport.mapSnare = checked
                }

                Label { text: qsTr("Geometry"); font.bold: true }
                ComboBox {
                    model: [qsTr("Linear"), qsTr("Rectangular"), qsTr("Zigzag")]
                    currentIndex: midiImport.geometry
                    onActivated: midiImport.geometry = currentIndex
                    Layout.fillWidth: true
                }
                Label { text: qsTr("Pinwheel depth"); font.bold: true }
                SpinBox {
                    from: 0; to: 4
                    value: midiImport.maxPinwheelDepth
                    onValueModified: midiImport.maxPinwheelDepth = value
                    Layout.fillWidth: true
                }
                Item { Layout.preferredHeight: 24 }
            }
        }

        // Step 3: preview / generate
        ScrollView {
            ColumnLayout {
                width: page.width - 32
                x: 16
                spacing: 12

                Label {
                    text: qsTr("Quantization")
                    font.bold: true
                    Layout.topMargin: 16
                }
                Label {
                    text: midiImport.quantizationReport || qsTr("Not quantized yet.")
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Button {
                    text: qsTr("Quantize")
                    Layout.fillWidth: true
                    enabled: midiImport.hasSong && !midiImport.busy
                    onClicked: midiImport.quantize()
                }

                Label {
                    text: qsTr("Generation")
                    font.bold: true
                }
                Label {
                    text: midiImport.generationReport || qsTr("Not generated yet.")
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Button {
                    text: qsTr("Generate track")
                    Layout.fillWidth: true
                    enabled: midiImport.hasSong && !midiImport.busy
                    onClicked: midiImport.generate()
                }
                Button {
                    text: qsTr("Apply to planner")
                    Layout.fillWidth: true
                    enabled: midiImport.hasResult && !midiImport.busy
                    highlighted: true
                    onClicked: page.applyRequested()
                }
                BusyIndicator {
                    running: midiImport.busy
                    Layout.alignment: Qt.AlignHCenter
                }
                Item { Layout.preferredHeight: 24 }
            }
        }
    }

    footer: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.margins: 8
            Button {
                text: qsTr("Back")
                enabled: steps.currentIndex > 0
                onClicked: steps.currentIndex -= 1
            }
            Item { Layout.fillWidth: true }
            Label {
                text: qsTr("%1 / 4").arg(steps.currentIndex + 1)
            }
            Item { Layout.fillWidth: true }
            Button {
                text: steps.currentIndex >= steps.count - 1 ? qsTr("Close") : qsTr("Next")
                enabled: steps.currentIndex === 0 ? midiImport.hasSong : true
                highlighted: steps.currentIndex < steps.count - 1
                onClicked: {
                    if (steps.currentIndex >= steps.count - 1)
                        page.closeRequested()
                    else
                        steps.currentIndex += 1
                }
            }
        }
    }

    FileDialog {
        id: midiFileDialog
        title: qsTr("Open MIDI")
        nameFilters: [qsTr("MIDI (*.mid *.midi)")]
        fileMode: FileDialog.OpenFile
        options: FileDialog.ReadOnly
        onAccepted: {
            if (!midiImport.loadMidiUrl(selectedFile))
                return
            steps.currentIndex = 1
        }
    }

    Connections {
        target: pktracksIsWeb ? webFiles : null
        function onMidiLoaded() {
            steps.currentIndex = 1
        }
    }

    Connections {
        target: midiImport
        function onErrorOccurred(message) {
            midiError.text = message
            midiError.open()
        }
    }

    Dialog {
        id: midiError
        property alias text: midiErrorLabel.text
        title: qsTr("MIDI error")
        standardButtons: Dialog.Ok
        anchors.centerIn: parent
        Label {
            id: midiErrorLabel
            wrapMode: Text.WordWrap
            width: 280
        }
    }
}
