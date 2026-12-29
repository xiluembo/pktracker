// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import RailtuneUi

// Build mode: what the player has, and the materials for what is missing.
Page {
    id: page
    title: qsTr("Inventory and materials")

    signal closeRequested()

    property bool printing: false
    readonly property var items: plannerSession.inventoryEntries
    readonly property var missingItems: items.filter((item) => item.missing > 0)
    readonly property var materials: printing ? plannerSession.printingMaterials : plannerSession.craftingMaterials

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
            title: qsTr("What I have")
            Label {
                text: qsTr("Not counting what is already placed. Goes down as you mark items as placed.")
                font.pixelSize: Theme.smallSize
                color: Theme.textMuted
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Repeater {
                // A count, not the list: it is rebuilt on every change, which
                // would recreate the fields while typing.
                model: page.items.length
                RowLayout {
                    id: itemRow
                    required property int index
                    readonly property var entry: page.items[index] ?? ({})

                    spacing: Theme.gap
                    Layout.fillWidth: true

                    ItemIcon {
                        kind: itemRow.entry.kind ?? -1
                        darkMode: Theme.dark
                        implicitWidth: 36
                        implicitHeight: 36
                    }
                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        Label {
                            text: itemRow.entry.name ?? ""
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                        Label {
                            objectName: "itemNeedLabel"
                            readonly property int missing: itemRow.entry.missing ?? 0
                            text: itemRow.entry.toPlace === 0 ? qsTr("All placed")
                                : missing === 0 ? qsTr("%1 to place").arg(itemRow.entry.toPlace)
                                : qsTr("%1 of %2 missing").arg(missing).arg(itemRow.entry.toPlace)
                            font.pixelSize: Theme.smallSize
                            color: missing > 0 ? Theme.textMuted : Theme.success
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                    SpinBox {
                        objectName: "inventorySpinBox"
                        from: 0; to: 99999
                        editable: true
                        live: true // what is typed counts without leaving the field
                        value: itemRow.entry.inInventory ?? 0
                        // Not onValueModified, which leaves typing out.
                        onValueChanged: {
                            if (itemRow.entry.kind !== undefined && value !== itemRow.entry.inInventory)
                                plannerSession.setInventoryCount(itemRow.entry.kind, value)
                        }
                        Layout.preferredWidth: 144
                        Accessible.name: qsTr("%1: how many I have").arg(itemRow.entry.name)
                    }
                }
            }
        }

        SectionCard {
            title: qsTr("Materials for what is missing")
            SegmentedControl {
                objectName: "methodControl"
                model: [qsTr("Craft"), qsTr("3D print")]
                currentIndex: page.printing ? 1 : 0
                onActivated: (index) => page.printing = index === 1
                Layout.fillWidth: true
            }
            Repeater {
                model: page.materials
                RowLayout {
                    id: materialRow
                    required property var modelData
                    spacing: Theme.gap
                    Layout.fillWidth: true
                    Label {
                        objectName: "materialLabel"
                        text: materialRow.modelData.name
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    Label {
                        text: materialRow.modelData.quantity
                        font.pixelSize: Theme.bodySize
                        font.weight: Font.DemiBold
                    }
                }
            }
            Label {
                visible: page.missingItems.length === 0
                text: qsTr("Nothing is missing.")
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Repeater {
                // What the list above does not tell about crafting.
                model: page.printing ? [] : page.missingItems.filter((item) => item.madePerCrafting !== 1)
                Label {
                    required property var modelData
                    objectName: "craftingNote"
                    text: modelData.madePerCrafting === 0
                        ? qsTr("%1 cannot be crafted. Find or print %2.").arg(modelData.name).arg(modelData.missing)
                        : qsTr("%1: each crafting makes %2.").arg(modelData.name).arg(modelData.madePerCrafting)
                    font.pixelSize: Theme.smallSize
                    color: Theme.textMuted
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
    }
}
