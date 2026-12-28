// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MaterialsPanel.h"

#include "PlannerSession.h"

#include <QtCore/QSignalBlocker>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QVBoxLayout>

namespace {

enum Column { NameColumn, ToPlaceColumn, InventoryColumn, MissingColumn, ColumnCount };

} // namespace

MaterialsPanel::MaterialsPanel(PlannerSession* session, QWidget* parent)
    : QWidget(parent)
    , m_session(session)
{
    m_items = new QTableWidget(0, ColumnCount, this);
    m_items->setObjectName(QStringLiteral("inventoryTable"));
    m_items->setHorizontalHeaderLabels({tr("Item"), tr("To place"), tr("I have"), tr("Missing")});
    m_items->horizontalHeaderItem(InventoryColumn)->setToolTip(
        tr("Not counting what is already placed. Goes down as you mark items as placed."));
    m_items->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_items->horizontalHeader()->setSectionResizeMode(NameColumn, QHeaderView::Stretch);
    m_items->verticalHeader()->hide();
    m_items->setWordWrap(false);
    m_items->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_items->setSelectionMode(QAbstractItemView::NoSelection);
    m_items->setFocusPolicy(Qt::NoFocus);

    m_craftButton = new QRadioButton(tr("Craft"), this);
    m_craftButton->setChecked(true);
    m_printButton = new QRadioButton(tr("3D print"), this);
    m_printButton->setObjectName(QStringLiteral("printButton"));
    connect(m_printButton, &QRadioButton::toggled, this, [this]() {
        updateMaterials();
    });

    m_materials = new QListWidget(this);
    m_materials->setObjectName(QStringLiteral("materialsList"));
    m_materials->setSelectionMode(QAbstractItemView::NoSelection);
    m_materials->setFocusPolicy(Qt::NoFocus);
    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("materialsNote"));
    m_note->setWordWrap(true);

    auto* choice = new QHBoxLayout;
    choice->addWidget(m_craftButton);
    choice->addWidget(m_printButton);
    choice->addStretch();
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_items, 3);
    layout->addWidget(new QLabel(tr("Materials for what is missing:"), this));
    layout->addLayout(choice);
    layout->addWidget(m_materials, 2);
    layout->addWidget(m_note);

    connect(m_session, &PlannerSession::inventoryChanged, this, [this]() {
        updateItems();
        updateMaterials();
    });
    updateItems();
    updateMaterials();
}

void MaterialsPanel::updateItems()
{
    const QVector<ItemNeed> needs = m_session->itemNeeds();
    QVector<ItemKind> kinds;
    for (const ItemNeed& need : needs) {
        kinds.push_back(need.kind);
    }
    // Only when needed: a number may be being typed.
    if (kinds != m_kinds) {
        m_kinds = kinds;
        m_items->setRowCount(0);
        m_items->setRowCount(static_cast<int>(kinds.size()));
        for (int row = 0; row < kinds.size(); ++row) {
            const ItemKind kind = kinds[row];
            m_items->setItem(row, NameColumn, new QTableWidgetItem(itemDisplayName(kind)));
            for (int column : {ToPlaceColumn, MissingColumn}) {
                auto* cell = new QTableWidgetItem;
                cell->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
                m_items->setItem(row, column, cell);
            }
            auto* spin = new QSpinBox;
            spin->setRange(0, kMaxInventoryCount);
            spin->setAccessibleName(tr("%1: how many I have").arg(itemDisplayName(kind)));
            connect(spin, &QSpinBox::valueChanged, this, [this, kind](int count) {
                m_session->setInventoryCount(static_cast<int>(kind), count);
            });
            m_items->setCellWidget(row, InventoryColumn, spin);
        }
        m_items->resizeRowsToContents();
        fitWidth();
    }
    for (int row = 0; row < needs.size(); ++row) {
        const ItemNeed& need = needs[row];
        m_items->item(row, ToPlaceColumn)->setText(QString::number(need.toPlace));
        m_items->item(row, MissingColumn)->setText(QString::number(need.missing()));
        auto* spin = static_cast<QSpinBox*>(m_items->cellWidget(row, InventoryColumn));
        const QSignalBlocker blocker(spin);
        spin->setValue(need.inInventory);
    }
}

void MaterialsPanel::fitWidth()
{
    QHeaderView* header = m_items->horizontalHeader();
    header->resizeSections(QHeaderView::ResizeToContents);
    m_items->setMinimumWidth(header->length() + m_items->verticalScrollBar()->sizeHint().width()
                             + 2 * m_items->frameWidth());
    header->setSectionResizeMode(NameColumn, QHeaderView::Stretch);
}

void MaterialsPanel::updateMaterials()
{
    const QVector<ItemNeed> needs = m_session->itemNeeds();
    const bool print = m_printButton->isChecked();

    m_materials->clear();
    for (const MaterialAmount& amount : print ? printingMaterials(needs) : craftingMaterials(needs)) {
        m_materials->addItem(tr("%1 × %2").arg(amount.quantity).arg(materialDisplayName(amount.material)));
    }

    QStringList notes;
    bool anyMissing = false;
    for (const ItemNeed& need : needs) {
        if (need.missing() == 0) {
            continue;
        }
        anyMissing = true;
        const auto recipe = craftingRecipe(need.kind);
        if (print) {
            continue;
        }
        if (!recipe.has_value()) {
            notes.push_back(tr("%1 cannot be crafted. Find or print %2.")
                                .arg(itemDisplayName(need.kind)).arg(need.missing()));
        } else if (recipe->makes > 1) {
            notes.push_back(tr("%1: each crafting makes %2.").arg(itemDisplayName(need.kind)).arg(recipe->makes));
        }
    }
    if (!anyMissing) {
        notes.push_back(tr("Nothing is missing."));
    }
    m_note->setText(notes.join(QLatin1Char('\n')));
    m_note->setVisible(!notes.isEmpty());
}
