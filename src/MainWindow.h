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
class MapRuler;
class QDockWidget;
class QLabel;
class QListWidget;
class QProgressBar;
class QScrollArea;
class QSpinBox;
class QToolBar;

class MainWindow : public QMainWindow {
    Q_DECLARE_TR_FUNCTIONS(MainWindow)

public:
    MainWindow();

    bool loadLayoutFromPath(const QString& path, QString* error = nullptr);
    bool loadTrackLayout(const TrackLayout& layout, QString* error = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void createPalette();
    void createMenus();
    void createTransportBar();
    void createBuildBar();
    void createMaterialsDock();
    void createShortcuts();
    void createZoomControls();
    void wireSession();
    void syncLayerControls();
    void syncDirectionControls();
    void syncPaletteSelection();
    void updateHistoryActions();
    void updateBuildMode();
    void updateBuildProgress();
    void updateRulers();
    void scrollToCell(const QPoint& cell);
    // Keeps the map point under `anchor`, in the viewport, in place.
    void zoomAt(const QPointF& anchor, qreal zoom);
    // To the next level above (1) or below (-1), around the center of the view.
    void stepZoom(int direction);
    void zoomToFit();
    void updateZoomControls();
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
    QDockWidget* m_paletteDock = nullptr;
    bool m_paletteWasShown = false; // before build mode
    MapRuler* m_columnRuler = nullptr;
    MapRuler* m_rowRuler = nullptr;
    QToolBar* m_buildBar = nullptr;
    QDockWidget* m_materialsDock = nullptr;
    QLabel* m_layerProgressLabel = nullptr;
    QLabel* m_mapProgressLabel = nullptr;
    QProgressBar* m_layerProgressBar = nullptr;

    QAction* m_deleteAction = nullptr;
    QAction* m_rotateAction = nullptr;
    QAction* m_undoAction = nullptr;
    QAction* m_redoAction = nullptr;
    QAction* m_cutAction = nullptr;
    QAction* m_copyAction = nullptr;
    QAction* m_pasteAction = nullptr;
    QAction* m_buildModeAction = nullptr;
    QAction* m_materialsAction = nullptr;
    QAction* m_triggerCountOverlayAction = nullptr;
    QAction* m_zoomInAction = nullptr;
    QAction* m_zoomOutAction = nullptr;
    QAction* m_actualSizeAction = nullptr;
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
