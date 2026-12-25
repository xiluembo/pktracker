// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "GridCanvas.h"
#include "PlannerSession.h"

#include <QtCore/QCoreApplication>
#include <QtWidgets/QMainWindow>

class QAction;
class QCloseEvent;
class QComboBox;
class QListWidget;
class QScrollArea;
class QSpinBox;

class MainWindow : public QMainWindow {
    Q_DECLARE_TR_FUNCTIONS(MainWindow)

public:
    MainWindow();

    bool loadLayoutFromPath(const QString& path, QString* error = nullptr);
    bool loadTrackLayout(const TrackLayout& layout, QString* error = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void createPalette();
    void createMenus();
    void createTransportBar();
    void createShortcuts();
    void wireSession();
    void syncLayerControls();
    void syncDirectionControls();
    void syncPaletteSelection();
    void updateHistoryActions();
    void updatePaletteCounts();
    void scrollToCartIfOffscreen();
    void importMidi();
    bool exportLayout(); // false if cancelled or not saved
    void exportMapAsPng();
    void importLayout();

    PlannerSession m_session;
    GridCanvas* m_canvas = nullptr;
    QScrollArea* m_scrollArea = nullptr;
    QListWidget* m_palette = nullptr;

    QAction* m_deleteAction = nullptr;
    QAction* m_rotateAction = nullptr;
    QAction* m_undoAction = nullptr;
    QAction* m_redoAction = nullptr;
    QAction* m_cutAction = nullptr;
    QAction* m_copyAction = nullptr;
    QAction* m_pasteAction = nullptr;
    QAction* m_triggerCountOverlayAction = nullptr;
    QAction* m_addTopLayerAction = nullptr;
    QAction* m_addBottomLayerAction = nullptr;
    QAction* m_playAction = nullptr;
    QAction* m_pauseAction = nullptr;
    QAction* m_stopAction = nullptr;
    QComboBox* m_directionCombo = nullptr;
    QComboBox* m_mapNorthCombo = nullptr;
    QSpinBox* m_speedSpin = nullptr;
    QSpinBox* m_layerSpin = nullptr;
};
