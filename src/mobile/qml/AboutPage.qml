// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

Page {
    id: page
    title: qsTr("About Railtune")

    signal closeRequested()
    signal licenseRequested(string title, string licenseFile)
    signal thirdPartyRequested()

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

        SectionCard {
            Image {
                source: "qrc:/icons/railtune.png"
                sourceSize: Qt.size(192, 192)
                mipmap: true
                Layout.preferredWidth: 96
                Layout.preferredHeight: 96
                Layout.alignment: Qt.AlignHCenter
                Accessible.ignored: true
            }
            Label {
                text: aboutInfo.name + " " + aboutInfo.version
                font.pixelSize: Theme.titleSize
                font.weight: Font.DemiBold
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                text: aboutInfo.description
                font.pixelSize: Theme.bodySize
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Label {
                text: aboutInfo.copyright
                textFormat: Text.PlainText
                font.pixelSize: Theme.smallSize
                color: Theme.textMuted
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }
        SectionCard {
            title: qsTr("License")
            Label {
                text: aboutInfo.licenseNotice
                font.pixelSize: Theme.smallSize
                color: Theme.textMuted
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            LinkButton {
                text: qsTr("GNU General Public License")
                onClicked: page.licenseRequested(text, aboutInfo.licenseFile)
                Layout.fillWidth: true
            }
            LinkButton {
                text: qsTr("Third-party software")
                onClicked: page.thirdPartyRequested()
                Layout.fillWidth: true
            }
            LinkButton {
                text: qsTr("Source code")
                description: aboutInfo.sourceUrl
                onClicked: Qt.openUrlExternally(aboutInfo.sourceUrl)
                Layout.fillWidth: true
            }
        }
        Label {
            text: aboutInfo.disclaimer
            font.pixelSize: Theme.smallSize
            color: Theme.textMuted
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
            Layout.leftMargin: Theme.margin
            Layout.rightMargin: Theme.margin
        }
    }
}
