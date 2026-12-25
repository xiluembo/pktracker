// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

Page {
    id: page
    title: qsTr("Third-party software")

    signal closeRequested()
    signal licenseRequested(string title, string licenseFile)

    function goBack() {
        closeRequested()
        return true
    }

    background: Rectangle { color: Theme.background }
    header: PageHeader {
        title: page.title
        onBackRequested: page.closeRequested()
    }

    FormPage {
        anchors.fill: parent

        Label {
            text: qsTr("Railtune is built with the software below.")
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Repeater {
            objectName: "componentList"
            model: aboutInfo.components

            SectionCard {
                id: card
                required property var modelData
                title: modelData.version !== "" ? modelData.name + " " + modelData.version : modelData.name

                Label {
                    text: card.modelData.description
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Label {
                    text: card.modelData.copyright
                    font.pixelSize: Theme.smallSize
                    color: Theme.textMuted
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                LinkButton {
                    text: qsTr("License")
                    description: card.modelData.license
                    onClicked: page.licenseRequested(card.modelData.name, card.modelData.licenseFile)
                    Layout.fillWidth: true
                }
                LinkButton {
                    text: qsTr("Source code")
                    description: card.modelData.url
                    onClicked: Qt.openUrlExternally(card.modelData.url)
                    Layout.fillWidth: true
                }
            }
        }
    }
}
