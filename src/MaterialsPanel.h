// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ItemTypes.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QVector>
#include <QtWidgets/QWidget>

class PlannerSession;
class QLabel;
class QListWidget;
class QRadioButton;
class QTableWidget;

// Build mode: what the player has, and the materials for what is missing.
class MaterialsPanel : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(MaterialsPanel)

public:
    explicit MaterialsPanel(PlannerSession* session, QWidget* parent = nullptr);

private:
    void updateItems();
    void fitWidth(); // so that no name is cut
    void updateMaterials();

    PlannerSession* m_session;
    QTableWidget* m_items = nullptr;
    QVector<ItemKind> m_kinds; // one for each row
    QRadioButton* m_craftButton = nullptr;
    QRadioButton* m_printButton = nullptr;
    QListWidget* m_materials = nullptr;
    QLabel* m_note = nullptr;
};
