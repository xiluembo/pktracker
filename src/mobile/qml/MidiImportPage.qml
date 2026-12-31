// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs
import RailtuneUi

Page {
    id: page
    title: qsTr("Import MIDI")

    signal closeRequested()
    signal applyRequested()

    readonly property int lastStep: 3
    readonly property bool anyTrackEnabled: midiImport.tracks.some((track) => track.enabled)
    property bool generating: false

    function chooseFile() {
        if (pktracksIsWeb)
            webFiles.openMidi()
        else
            midiFileDialog.open()
    }

    function goBack() {
        if (pager.currentIndex > 0)
            pager.currentIndex -= 1
        else
            closeRequested()
        return true
    }

    function primaryAction() {
        if (pager.currentIndex === 0 && !midiImport.hasSong) {
            chooseFile()
        } else if (pager.currentIndex < lastStep) {
            pager.currentIndex += 1
        } else if (midiImport.hasResult) {
            applyRequested()
        } else {
            generating = true
            generateTimer.start()
        }
    }

    // Generating blocks the interface: let it show the progress first.
    Timer {
        id: generateTimer
        interval: 80
        onTriggered: {
            midiImport.generate()
            page.generating = false
        }
    }

    Component.onDestruction: midiImport.preview.stop()

    background: Rectangle { color: Theme.background }

    header: ToolBar {
        Material.background: Theme.surface
        Material.elevation: 0

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            RowLayout {
                spacing: 4
                Layout.leftMargin: 4
                Layout.preferredHeight: 56
                IconButton {
                    text: qsTr("Close")
                    glyph: "close"
                    onClicked: page.closeRequested()
                }
                Label {
                    text: page.title
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.DemiBold
                    color: Theme.text
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
            StepIndicator {
                steps: [qsTr("File"), qsTr("Tracks"), qsTr("Adjust"), qsTr("Generate")]
                currentIndex: pager.currentIndex
                enabled: !page.generating
                onChosen: (index) => pager.currentIndex = index
                Layout.fillWidth: true
                Layout.maximumWidth: Theme.maxContentWidth
                Layout.alignment: Qt.AlignHCenter
                Layout.leftMargin: Theme.margin
                Layout.rightMargin: Theme.margin
            }
            Rectangle {
                implicitHeight: 1
                color: Theme.outline
                Layout.fillWidth: true
            }
        }
    }

    StackLayout {
        id: pager
        anchors.fill: parent
        currentIndex: 0
        onCurrentIndexChanged: midiImport.preview.stop()

        // Step 0: file
        FormPage {
            SectionCard {
                AppIcon {
                    name: "music"
                    size: 56
                    color: Theme.primary
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 8
                }
                Label {
                    text: midiImport.hasSong ? qsTr("Song loaded") : qsTr("Turn a song into a track")
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Label {
                    text: midiImport.hasSong
                          ? midiImport.songSummary
                          : qsTr("Choose a MIDI file. The planner lays out the rails, the lasers and the music mats that play it.")
                    color: Theme.textMuted
                    font.pixelSize: Theme.bodySize
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Button {
                    visible: midiImport.hasSong
                    flat: true
                    highlighted: true
                    text: qsTr("Choose another file")
                    Layout.alignment: Qt.AlignHCenter
                    onClicked: page.chooseFile()
                }
            }
        }

        // Step 1: tracks
        FormPage {
            Label {
                text: qsTr("Choose which tracks to use and the part each one plays. Listen to them to find the melody.")
                color: Theme.textMuted
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Repeater {
                // A count, not the list: it is rebuilt on every change, which
                // would recreate the cards and lose the scroll position.
                model: midiImport.tracks.length
                SectionCard {
                    id: trackCard
                    required property int index
                    readonly property var track: midiImport.tracks[index] ?? ({})

                    SettingRow {
                        label: trackCard.track.name ?? ""
                        description: [trackCard.track.instrument, qsTr("%1 notes").arg(trackCard.track.notes)].filter(Boolean).join(" · ")
                        IconButton {
                            objectName: "trackPreviewButton"
                            readonly property bool playing: midiImport.preview.playingTrack === trackCard.track.index
                            text: playing ? qsTr("Stop") : qsTr("Listen")
                            glyph: playing ? "stop" : "play"
                            foreground: Theme.primary
                            onClicked: playing ? midiImport.preview.stop() : midiImport.preview.playTrack(trackCard.track.index)
                        }
                        Switch {
                            checked: trackCard.track.enabled ?? false
                            onToggled: midiImport.setTrackEnabled(trackCard.track.index, checked)
                            Accessible.name: trackCard.track.name ?? ""
                        }
                    }
                    SegmentedControl {
                        visible: trackCard.track.enabled ?? false
                        model: [qsTr("Melody"), qsTr("Accomp."), qsTr("Bass"), qsTr("Perc.")]
                        currentIndex: trackCard.track.role ?? 0
                        onActivated: (index) => midiImport.setTrackRole(trackCard.track.index, index)
                        Layout.fillWidth: true
                    }
                }
            }
        }

        // Step 2: settings
        FormPage {
            Label {
                text: qsTr("The suggested values suit most songs.")
                color: Theme.textMuted
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            SectionCard {
                title: qsTr("Rhythm")
                SettingRow {
                    label: qsTr("Grid divisor")
                    description: qsTr("Steps per beat. More steps follow fast notes better, but make a longer track.")
                    stacked: true
                    SegmentedControl {
                        objectName: "gridDivisorControl"
                        readonly property var values: [2, 3, 4, 8]
                        model: values.map(String)
                        currentIndex: values.indexOf(midiImport.gridDivisor)
                        onActivated: (index) => midiImport.gridDivisor = values[index]
                        Layout.fillWidth: true
                    }
                }
                SettingRow {
                    label: qsTr("Speed (ms/tile)")
                    description: qsTr("Follows the tempo of the song.")
                    SpinBox {
                        from: 1; to: 5000; stepSize: 5
                        editable: true
                        value: midiImport.msPerTile
                        onValueModified: midiImport.msPerTile = value
                        Layout.preferredWidth: 150
                        Accessible.name: qsTr("Speed (ms/tile)")
                    }
                }
            }
            SectionCard {
                title: qsTr("Notes")
                SettingRow {
                    label: qsTr("Transposition")
                    description: qsTr("In semitones.")
                    SpinBox {
                        from: -12; to: 12
                        value: midiImport.transpose
                        onValueModified: midiImport.transpose = value
                        Layout.preferredWidth: 150
                        Accessible.name: qsTr("Transposition")
                    }
                }
                SettingRow {
                    label: qsTr("Max. notes per step")
                    description: qsTr("Notes beyond this are dropped.")
                    SpinBox {
                        from: 1; to: 12
                        value: midiImport.maxNotesPerStep
                        onValueModified: midiImport.maxNotesPerStep = value
                        Layout.preferredWidth: 150
                        Accessible.name: qsTr("Max. notes per step")
                    }
                }
                SettingRow {
                    label: qsTr("Fold into playable range")
                    description: qsTr("Moves notes the mats cannot play by octaves.")
                    Switch {
                        checked: midiImport.foldToRange
                        onToggled: midiImport.foldToRange = checked
                        Accessible.name: qsTr("Fold into playable range")
                    }
                }
                SettingRow {
                    label: qsTr("Outer voices only")
                    description: qsTr("Keeps the melody and the bass of dense chords.")
                    Switch {
                        checked: midiImport.outerVoicesOnly
                        onToggled: midiImport.outerVoicesOnly = checked
                        Accessible.name: qsTr("Outer voices only")
                    }
                }
            }
            SectionCard {
                title: qsTr("Percussion")
                SettingRow {
                    label: qsTr("Map kick → Big Drum")
                    Switch {
                        checked: midiImport.mapKick
                        onToggled: midiImport.mapKick = checked
                        Accessible.name: qsTr("Map kick → Big Drum")
                    }
                }
                SettingRow {
                    label: qsTr("Map snare → Boo Box")
                    Switch {
                        checked: midiImport.mapSnare
                        onToggled: midiImport.mapSnare = checked
                        Accessible.name: qsTr("Map snare → Boo Box")
                    }
                }
            }
            SectionCard {
                title: qsTr("Track shape")
                SettingRow {
                    label: qsTr("Geometry")
                    stacked: true
                    SegmentedControl {
                        model: [qsTr("Linear"), qsTr("Rectangular"), qsTr("Zigzag")]
                        currentIndex: midiImport.geometry
                        onActivated: (index) => midiImport.geometry = index
                        Layout.fillWidth: true
                    }
                }
                SettingRow {
                    label: qsTr("Pinwheel depth")
                    description: qsTr("Only added when a laser runs out of room. 0 forbids pinwheels.")
                    SpinBox {
                        from: 0; to: 4
                        value: midiImport.maxPinwheelDepth
                        onValueModified: midiImport.maxPinwheelDepth = value
                        Layout.preferredWidth: 150
                        Accessible.name: qsTr("Pinwheel depth")
                    }
                }
            }
        }

        // Step 3: generate
        FormPage {
            SectionCard {
                BusyIndicator {
                    visible: page.generating
                    running: visible
                    Layout.alignment: Qt.AlignHCenter
                }
                AppIcon {
                    visible: !page.generating
                    name: midiImport.hasResult ? "check" : "music"
                    size: 56
                    color: Theme.primary
                    Layout.alignment: Qt.AlignHCenter
                    Layout.topMargin: 8
                }
                Label {
                    text: page.generating ? qsTr("Generating…")
                          : midiImport.hasResult ? qsTr("Your track is ready")
                          : qsTr("Ready to generate")
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Label {
                    text: midiImport.hasResult
                          ? qsTr("Apply it to replace the current map. You can still go back and change the settings.")
                          : qsTr("The current map only changes when you apply the result.")
                    color: Theme.textMuted
                    font.pixelSize: Theme.bodySize
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
            SectionCard {
                visible: midiImport.hasResult
                title: qsTr("Generated track")
                Label {
                    text: midiImport.generationReport
                    font.pixelSize: 14
                    lineHeight: 1.25
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
            SectionCard {
                visible: midiImport.hasResult
                title: qsTr("Quantization")
                Label {
                    text: midiImport.quantizationReport
                    font.pixelSize: 14
                    lineHeight: 1.25
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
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
            // Always at hand, to hear the effect of each setting.
            PreviewBar {
                visible: pager.currentIndex === 2
                preview: midiImport.preview
                Layout.fillWidth: true
                Layout.maximumWidth: Theme.maxContentWidth
                Layout.alignment: Qt.AlignHCenter
                Layout.margins: Theme.gap
                Layout.bottomMargin: 0
            }
            RowLayout {
                spacing: Theme.gap
                Layout.fillWidth: true
                Layout.maximumWidth: Theme.maxContentWidth
                Layout.alignment: Qt.AlignHCenter
                Layout.margins: Theme.gap

                Button {
                    visible: pager.currentIndex > 0
                    flat: true
                    text: qsTr("Back")
                    enabled: !page.generating
                    onClicked: pager.currentIndex -= 1
                }
                PrimaryButton {
                    text: pager.currentIndex === 0 && !midiImport.hasSong ? qsTr("Choose MIDI file…")
                          : pager.currentIndex < page.lastStep ? qsTr("Next")
                          : midiImport.hasResult ? qsTr("Apply to map")
                          : qsTr("Generate track")
                    enabled: !page.generating && (pager.currentIndex !== 1 || page.anyTrackEnabled)
                    onClicked: page.primaryAction()
                    Layout.fillWidth: true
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
            if (midiImport.loadMidiUrl(selectedFile))
                pager.currentIndex = 1
        }
    }

    Connections {
        target: pktracksIsWeb ? webFiles : null
        function onMidiLoaded() {
            pager.currentIndex = 1
        }
    }
}
