// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import RailtuneUi

Page {
    id: page

    property string licenseFile
    signal closeRequested()

    function goBack() {
        closeRequested()
        return true
    }

    background: Rectangle { color: Theme.background }
    header: PageHeader {
        title: page.title
        onBackRequested: page.closeRequested()
    }

    // One item per paragraph: some texts are too long for a single one.
    ListView {
        objectName: "licenseView"
        anchors.fill: parent
        model: aboutInfo.licenseParagraphs(page.licenseFile)
        spacing: Theme.gap
        topMargin: Theme.margin
        bottomMargin: Theme.margin
        ScrollBar.vertical: ScrollBar {}

        delegate: Item {
            id: row
            required property string modelData
            width: ListView.view.width
            implicitHeight: paragraph.implicitHeight

            Label {
                id: paragraph
                width: Math.min(parent.width - 2 * Theme.margin, Theme.maxContentWidth)
                anchors.horizontalCenter: parent.horizontalCenter
                text: row.modelData
                textFormat: Text.PlainText
                font.pixelSize: Theme.smallSize
                wrapMode: Text.Wrap
            }
        }
    }
}
