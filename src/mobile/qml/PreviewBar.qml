// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// Plays the song and switches between the original and the adapted version.
ColumnLayout {
    id: bar

    required property var preview

    function formatTime(ms) {
        const seconds = Math.floor(ms / 1000)
        return Math.floor(seconds / 60) + ":" + String(seconds % 60).padStart(2, "0")
    }

    spacing: 0

    SegmentedControl {
        objectName: "previewVersionControl"
        model: [qsTr("Original"), qsTr("Adapted")]
        currentIndex: bar.preview.adapted ? 1 : 0
        onActivated: (index) => bar.preview.adapted = index === 1
        Layout.fillWidth: true
    }
    RowLayout {
        spacing: 4

        IconButton {
            objectName: "previewPlayButton"
            text: bar.preview.playing ? qsTr("Pause") : qsTr("Listen")
            glyph: bar.preview.playing ? "pause" : "play"
            foreground: Theme.primary
            onClicked: bar.preview.playing ? bar.preview.stop() : bar.preview.play()
        }
        Slider {
            id: slider
            from: 0
            to: Math.max(1, bar.preview.durationMs)
            stepSize: 1
            onMoved: {
                if (!pressed) // keyboard
                    bar.preview.seek(value)
            }
            onPressedChanged: {
                if (!pressed)
                    bar.preview.seek(value)
            }
            Layout.fillWidth: true
            Accessible.name: qsTr("Position in the song")

            Binding {
                target: slider
                property: "value"
                value: bar.preview.positionMs
                when: !slider.pressed
                restoreMode: Binding.RestoreNone
            }
        }
        Label {
            text: bar.formatTime(slider.pressed ? slider.value : bar.preview.positionMs)
                  + " / " + bar.formatTime(bar.preview.durationMs)
            font.pixelSize: Theme.smallSize
            color: Theme.textMuted
            Layout.rightMargin: 4
        }
    }
}
