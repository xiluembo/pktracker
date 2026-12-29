// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// A link and a QR code that open the map in the browser.
Page {
    id: page
    title: qsTr("Share map")

    signal closeRequested()

    property bool copied: false

    function goBack() {
        closeRequested()
        return true
    }

    function refresh() {
        copied = false
        mapShare.update(progressSwitch.checked)
    }

    Component.onCompleted: refresh()

    background: Rectangle { color: Theme.background }
    header: PageHeader {
        title: page.title
        onBackRequested: page.closeRequested()
    }

    FormPage {
        anchors.fill: parent

        SectionCard {
            title: qsTr("Link")
            Label {
                text: qsTr("Whoever has the link can open a copy of the map in the browser. Later changes are not included.")
                font.pixelSize: Theme.smallSize
                color: Theme.textMuted
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Label {
                objectName: "linkLabel"
                visible: text !== ""
                text: mapShare.link
                font.pixelSize: Theme.bodySize
                elide: Text.ElideRight
                maximumLineCount: 1
                Layout.fillWidth: true
            }
            Label {
                objectName: "linkNote"
                visible: text !== ""
                text: mapShare.note
                font.pixelSize: Theme.smallSize
                color: Theme.textMuted
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            SettingRow {
                visible: mapShare.hasProgress
                label: qsTr("Include my marks and inventory")
                Switch {
                    id: progressSwitch
                    objectName: "progressSwitch"
                    Accessible.name: qsTr("Include my marks and inventory")
                    onToggled: page.refresh()
                }
            }
            PrimaryButton {
                objectName: "copyLinkButton"
                text: page.copied ? qsTr("Copied") : qsTr("Copy link")
                enabled: mapShare.link !== ""
                Layout.fillWidth: true
                onClicked: {
                    mapShare.copyLink()
                    page.copied = true
                }
            }
        }

        SectionCard {
            visible: mapShare.link !== ""
            title: qsTr("QR code")
            Label {
                text: mapShare.hasQrCode
                    ? qsTr("Point the camera of a phone or tablet at the code to open the map there.")
                    : qsTr("This map is too large for a QR code.")
                font.pixelSize: Theme.smallSize
                color: Theme.textMuted
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            QrCodeItem {
                visible: mapShare.hasQrCode
                code: mapShare.qrCode
                Layout.fillWidth: true
                Layout.preferredHeight: width
                Accessible.role: Accessible.Graphic
                Accessible.name: qsTr("QR code of the link")
            }
        }
    }
}
