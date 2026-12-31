// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "MainWindow.h"

#include "AboutDialogs.h"
#include "AppConstants.h"
#include "BusyProgress.h"
#include "MapRuler.h"
#include "MaterialsPanel.h"
#include "wizard/MidiImportWizard.h"
#ifdef Q_OS_WASM
#  include "web/WebFiles.h"
#endif

#include <QtCore/QCoreApplication>
#include <QtCore/QFileInfo>
#include <QtCore/QSignalBlocker>
#include <QtGui/QAction>
#include <QtGui/QCloseEvent>
#include <QtGui/QColor>
#include <QtGui/QKeySequence>
#include <QtGui/QNativeGestureEvent>
#include <QtGui/QShortcut>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QListWidgetItem>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QToolButton>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace {

constexpr qreal kZoomLevels[] = {kMinZoom, 0.25, 0.33, 0.5, 0.67, 0.8, 1.0, 1.25, 1.5, 2.0, 3.0, kMaxZoom};

} // namespace

MainWindow::MainWindow()
    : m_session(this)
    , m_canvas(new GridCanvas(&m_session.model(), this))
{
    setWindowTitle(tr("Railtune – Music Track Planner"));
    resize(1100, 760);

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setWidget(m_canvas);
    m_scrollArea->setWidgetResizable(false);
    m_scrollArea->viewport()->installEventFilter(this); // zoom, also beside a small map

    // Beside the scroll area, so that the numbers stay in sight.
    auto* central = new QWidget(this);
    m_columnRuler = new MapRuler(Qt::Horizontal, m_canvas, central);
    m_rowRuler = new MapRuler(Qt::Vertical, m_canvas, central);
    auto* layout = new QGridLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_columnRuler, 0, 1);
    layout->addWidget(m_rowRuler, 1, 0);
    layout->addWidget(m_scrollArea, 1, 1);
    layout->setColumnStretch(1, 1);
    layout->setRowStretch(1, 1);
    setCentralWidget(central);

    createPalette();
    createMenus();
    createTransportBar();
    createBuildBar();
    createMaterialsDock();
    createShortcuts();
    createZoomControls();
    wireSession();

    statusBar()->showMessage(m_session.statusMessage());
    m_canvas->setMapNorth(m_session.mapNorthEnum());
}

bool MainWindow::loadLayoutFromPath(const QString& path, QString* error)
{
    TrackLayout layout;
    QString localError;
    if (!loadLayoutFile(path, &layout, &localError)) {
        if (error) {
            *error = localError;
        }
        return false;
    }
    return loadTrackLayout(layout, error);
}

bool MainWindow::loadTrackLayout(const TrackLayout& layout, QString* error)
{
    return m_session.loadTrackLayout(layout, error);
}

void MainWindow::createPalette()
{
    m_paletteDock = new QDockWidget(tr("Palette"), this);
    m_paletteDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_palette = new QListWidget(m_paletteDock);
    m_paletteDock->setWidget(m_palette);
    addDockWidget(Qt::LeftDockWidgetArea, m_paletteDock);

    const QVariantList entries = m_session.paletteEntries();
    for (const QVariant& entryVariant : entries) {
        const QVariantMap entry = entryVariant.toMap();
        auto* item = new QListWidgetItem(entry.value(QStringLiteral("name")).toString());
        item->setData(Qt::UserRole, entry.value(QStringLiteral("kind")).toInt());
        item->setToolTip(entry.value(QStringLiteral("tooltip")).toString());
        const QString color = entry.value(QStringLiteral("color")).toString();
        if (!color.isEmpty()) {
            item->setBackground(QColor(color).lighter(135));
            // Note backgrounds are always light: the text cannot follow the
            // theme, which is white in dark mode.
            item->setForeground(QColor(QStringLiteral("#1a1a1a")));
        }
        m_palette->addItem(item);
    }

    m_palette->setCurrentRow(0);
    connect(m_palette, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (!item || item->data(Qt::UserRole).toInt() < 0) {
            m_session.setSelectedTool(std::nullopt);
        } else {
            m_session.setSelectedTool(static_cast<ItemKind>(item->data(Qt::UserRole).toInt()));
        }
        m_canvas->setPlacementTool(m_session.selectedTool());
    });
    updatePaletteCounts();
}

void MainWindow::updatePaletteCounts()
{
    if (!m_palette) {
        return;
    }
    const QVariantList entries = m_session.paletteEntries();
    for (int row = 0; row < m_palette->count() && row < entries.size(); ++row) {
        const QVariantMap entry = entries.at(row).toMap();
        const int kindValue = entry.value(QStringLiteral("kind")).toInt();
        if (kindValue < 0) {
            continue;
        }
        m_palette->item(row)->setText(
            QStringLiteral("%1 (%2)")
                .arg(entry.value(QStringLiteral("name")).toString())
                .arg(entry.value(QStringLiteral("count")).toInt()));
    }
    if (m_buildModeAction) {
        m_buildModeAction->setEnabled(m_session.isBuildMode() || !m_session.isEmpty());
    }
}

void MainWindow::createMenus()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("File"));
    QAction* openAction = fileMenu->addAction(tr("Open..."));
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, [this]() {
        importLayout();
    });

    QAction* saveAction = fileMenu->addAction(tr("Save..."));
    saveAction->setShortcut(QKeySequence::Save);
    connect(saveAction, &QAction::triggered, this, [this]() {
        exportLayout();
    });

    fileMenu->addSeparator();
    QAction* importMidiAction = fileMenu->addAction(tr("Import MIDI..."));
    importMidiAction->setShortcut(QKeySequence("Ctrl+Shift+I"));
    connect(importMidiAction, &QAction::triggered, this, [this]() {
        importMidi();
    });

    QAction* exportPngAction = fileMenu->addAction(tr("Export Map as PNG..."));
    exportPngAction->setShortcut(QKeySequence("Ctrl+Shift+E"));
    connect(exportPngAction, &QAction::triggered, this, [this]() {
        exportMapAsPng();
    });

    fileMenu->addSeparator();
    QAction* quitAction = fileMenu->addAction(tr("Quit"));
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    QMenu* editMenu = menuBar()->addMenu(tr("Edit"));
    m_undoAction = editMenu->addAction(tr("Undo"));
    m_undoAction->setObjectName(QStringLiteral("undoAction"));
    m_undoAction->setShortcuts(QKeySequence::Undo);
    connect(m_undoAction, &QAction::triggered, this, [this]() {
        m_canvas->endDrag(); // the shortcut also works with the mouse button down
        m_session.undo();
    });

    m_redoAction = editMenu->addAction(tr("Redo"));
    m_redoAction->setObjectName(QStringLiteral("redoAction"));
    m_redoAction->setShortcuts(QKeySequence::Redo);
    connect(m_redoAction, &QAction::triggered, this, [this]() {
        m_canvas->endDrag();
        m_session.redo();
    });

    editMenu->addSeparator();
    m_cutAction = editMenu->addAction(tr("Cut"));
    m_cutAction->setShortcut(QKeySequence::Cut);
    connect(m_cutAction, &QAction::triggered, this, [this]() {
        m_session.cutSelection();
    });

    m_copyAction = editMenu->addAction(tr("Copy"));
    m_copyAction->setShortcut(QKeySequence::Copy);
    connect(m_copyAction, &QAction::triggered, this, [this]() {
        m_session.copySelection();
    });

    m_pasteAction = editMenu->addAction(tr("Paste"));
    m_pasteAction->setShortcut(QKeySequence::Paste);
    connect(m_pasteAction, &QAction::triggered, this, [this]() {
        m_session.pasteClipboard();
    });

    editMenu->addSeparator();
    m_buildModeAction = editMenu->addAction(tr("Build Mode"));
    m_buildModeAction->setObjectName(QStringLiteral("buildModeAction"));
    m_buildModeAction->setCheckable(true);
    m_buildModeAction->setShortcut(QKeySequence("Ctrl+B"));
    connect(m_buildModeAction, &QAction::toggled, this, [this](bool checked) {
        m_canvas->endDrag();
        m_session.setBuildMode(checked);
    });

    QMenu* viewMenu = menuBar()->addMenu(tr("View"));
    m_triggerCountOverlayAction = viewMenu->addAction(tr("Show Trigger Counts"));
    m_triggerCountOverlayAction->setCheckable(true);
    connect(m_triggerCountOverlayAction, &QAction::toggled, this, [this](bool checked) {
        m_session.setTriggerOverlayVisible(checked);
    });

    viewMenu->addSeparator();
    m_zoomInAction = viewMenu->addAction(tr("Zoom In"));
    m_zoomInAction->setObjectName(QStringLiteral("zoomInAction"));
    // Also without Shift, on the keyboards where + needs it.
    m_zoomInAction->setShortcuts({QKeySequence("Ctrl++"), QKeySequence("Ctrl+=")});
    connect(m_zoomInAction, &QAction::triggered, this, [this]() {
        stepZoom(1);
    });
    m_zoomOutAction = viewMenu->addAction(tr("Zoom Out"));
    m_zoomOutAction->setObjectName(QStringLiteral("zoomOutAction"));
    m_zoomOutAction->setShortcut(QKeySequence("Ctrl+-"));
    connect(m_zoomOutAction, &QAction::triggered, this, [this]() {
        stepZoom(-1);
    });
    m_actualSizeAction = viewMenu->addAction(tr("Actual Size"));
    m_actualSizeAction->setObjectName(QStringLiteral("actualSizeAction"));
    m_actualSizeAction->setShortcut(QKeySequence("Ctrl+0"));
    connect(m_actualSizeAction, &QAction::triggered, this, [this]() {
        zoomAt(QRectF(m_scrollArea->viewport()->rect()).center(), 1.0);
    });
    QAction* fitAction = viewMenu->addAction(tr("Fit Track to Window"));
    fitAction->setObjectName(QStringLiteral("zoomToFitAction"));
    fitAction->setShortcut(QKeySequence("Ctrl+9"));
    connect(fitAction, &QAction::triggered, this, [this]() {
        zoomToFit();
    });

    QMenu* helpMenu = menuBar()->addMenu(tr("Help"));
    QAction* aboutAction = helpMenu->addAction(tr("About Railtune"));
    aboutAction->setObjectName(QStringLiteral("aboutAction"));
    aboutAction->setMenuRole(QAction::AboutRole);
    connect(aboutAction, &QAction::triggered, this, [this]() {
        showAboutDialog(this);
    });

    QAction* thirdPartyAction = helpMenu->addAction(tr("Third-Party Software"));
    thirdPartyAction->setObjectName(QStringLiteral("thirdPartyAction"));
    thirdPartyAction->setMenuRole(QAction::NoRole);
    connect(thirdPartyAction, &QAction::triggered, this, [this]() {
        showThirdPartyDialog(this);
    });
}

void MainWindow::createTransportBar()
{
    QToolBar* toolbar = addToolBar(tr("Transport"));
    toolbar->setMovable(false);

    m_deleteAction = toolbar->addAction(tr("Delete"));
    connect(m_deleteAction, &QAction::triggered, this, [this]() {
        m_session.deleteSelected();
    });

    m_rotateAction = toolbar->addAction(tr("Rotate"));
    connect(m_rotateAction, &QAction::triggered, this, [this]() {
        m_session.rotateSelected();
    });

    toolbar->addSeparator();
    toolbar->addWidget(new QLabel(tr("Layer:")));
    m_layerSpin = new QSpinBox(toolbar);
    m_layerSpin->setRange(0, 0);
    m_layerSpin->setValue(0);
    toolbar->addWidget(m_layerSpin);
    connect(m_layerSpin, &QSpinBox::valueChanged, this, [this](int layer) {
        m_session.setCurrentLayer(layer);
    });
    m_addTopLayerAction = toolbar->addAction(tr("Add Top Layer"));
    connect(m_addTopLayerAction, &QAction::triggered, this, [this]() {
        m_session.addTopLayer();
    });
    m_addBottomLayerAction = toolbar->addAction(tr("Add Bottom Layer"));
    connect(m_addBottomLayerAction, &QAction::triggered, this, [this]() {
        m_session.addBottomLayer();
    });

    toolbar->addSeparator();
    toolbar->addWidget(new QLabel(tr("Initial direction:")));
    m_directionCombo = new QComboBox(toolbar);
    for (Direction direction : {Direction::North, Direction::East, Direction::South, Direction::West}) {
        m_directionCombo->addItem(directionDisplayName(direction), directionToRotation(direction));
    }
    toolbar->addWidget(m_directionCombo);
    connect(m_directionCombo, &QComboBox::currentIndexChanged, this, [this]() {
        m_session.setInitialDirection(m_directionCombo->currentData().toInt());
    });

    toolbar->addSeparator();
    toolbar->addWidget(new QLabel(tr("Map north:")));
    m_mapNorthCombo = new QComboBox(toolbar);
    for (Direction direction : {Direction::North, Direction::East, Direction::South, Direction::West}) {
        m_mapNorthCombo->addItem(directionDisplayName(direction), directionToRotation(direction));
    }
    toolbar->addWidget(m_mapNorthCombo);
    connect(m_mapNorthCombo, &QComboBox::currentIndexChanged, this, [this]() {
        m_session.setMapNorth(directionFromRotation(m_mapNorthCombo->currentData().toInt()), true);
    });

    toolbar->addWidget(new QLabel(tr("Speed (ms/tile):")));
    m_speedSpin = new QSpinBox(toolbar);
    m_speedSpin->setRange(1, 5000);
    m_speedSpin->setSingleStep(50);
    m_speedSpin->setValue(kDefaultMsPerTile);
    toolbar->addWidget(m_speedSpin);
    connect(m_speedSpin, &QSpinBox::valueChanged, this, [this](int value) {
        m_session.setMsPerTile(value);
    });

    toolbar->addSeparator();
    m_playAction = toolbar->addAction(tr("Play"));
    connect(m_playAction, &QAction::triggered, this, [this]() {
        m_session.play();
    });
    m_pauseAction = toolbar->addAction(tr("Pause"));
    connect(m_pauseAction, &QAction::triggered, this, [this]() {
        m_session.pause();
    });
    m_stopAction = toolbar->addAction(tr("Stop"));
    connect(m_stopAction, &QAction::triggered, this, [this]() {
        m_session.stop();
    });
    m_pauseAction->setEnabled(false);
    m_stopAction->setEnabled(false);
}

void MainWindow::createBuildBar()
{
    addToolBarBreak();
    m_buildBar = addToolBar(tr("Build Mode"));
    m_buildBar->setObjectName(QStringLiteral("buildBar"));
    m_buildBar->setMovable(false);
    // Comes and goes with the mode, not from the menu that hides toolbars.
    m_buildBar->toggleViewAction()->setVisible(false);
    m_buildBar->hide();

    m_layerProgressLabel = new QLabel(m_buildBar);
    m_layerProgressLabel->setObjectName(QStringLiteral("layerProgressLabel"));
    m_layerProgressLabel->setContentsMargins(4, 0, 8, 0);
    m_buildBar->addWidget(m_layerProgressLabel);
    m_layerProgressBar = new QProgressBar(m_buildBar);
    m_layerProgressBar->setMaximumWidth(200);
    m_layerProgressBar->setTextVisible(false);
    m_buildBar->addWidget(m_layerProgressBar);
    m_mapProgressLabel = new QLabel(m_buildBar);
    m_mapProgressLabel->setContentsMargins(8, 0, 4, 0);
    m_buildBar->addWidget(m_mapProgressLabel);

    m_buildBar->addSeparator();
    QAction* nextAction = m_buildBar->addAction(tr("Next Missing Item"));
    nextAction->setObjectName(QStringLiteral("nextMissingAction"));
    nextAction->setShortcut(QKeySequence("N"));
    nextAction->setToolTip(tr("Next Missing Item (%1)").arg(nextAction->shortcut().toString(QKeySequence::NativeText)));
    connect(nextAction, &QAction::triggered, this, [this]() {
        m_session.showNextMissingItem();
    });
    m_materialsAction = m_buildBar->addAction(tr("Inventory and Materials"));
    m_materialsAction->setObjectName(QStringLiteral("materialsAction"));
    m_materialsAction->setCheckable(true);
    m_materialsAction->setChecked(true);
    connect(m_materialsAction, &QAction::toggled, this, [this](bool shown) {
        m_materialsDock->setVisible(shown);
    });
    QAction* leaveAction = m_buildBar->addAction(tr("Leave Build Mode"));
    connect(leaveAction, &QAction::triggered, this, [this]() {
        m_session.setBuildMode(false);
    });
}

void MainWindow::createMaterialsDock()
{
    m_materialsDock = new QDockWidget(tr("Inventory and Materials"), this);
    m_materialsDock->setObjectName(QStringLiteral("materialsDock"));
    m_materialsDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    // Shown and hidden from the build bar.
    m_materialsDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    m_materialsDock->toggleViewAction()->setVisible(false);
    m_materialsDock->setWidget(new MaterialsPanel(&m_session, m_materialsDock));
    addDockWidget(Qt::RightDockWidgetArea, m_materialsDock);
    m_materialsDock->hide();
}

void MainWindow::createShortcuts()
{
    auto* deleteShortcut = new QShortcut(QKeySequence::Delete, this);
    connect(deleteShortcut, &QShortcut::activated, this, [this]() {
        m_session.deleteSelected();
    });
    auto* rotateShortcut = new QShortcut(QKeySequence("R"), this);
    connect(rotateShortcut, &QShortcut::activated, this, [this]() {
        m_session.rotateSelected();
    });
}

void MainWindow::createZoomControls()
{
    // The buttons show the icon text, and the menu keeps the full one.
    m_zoomOutAction->setIconText(QStringLiteral("\u2212"));
    m_zoomInAction->setIconText(QStringLiteral("+"));
    for (QAction* action : {m_zoomOutAction, m_actualSizeAction, m_zoomInAction}) {
        action->setToolTip(QStringLiteral("%1 (%2)").arg(action->text(), action->shortcut().toString(QKeySequence::NativeText)));
        auto* button = new QToolButton(this);
        button->setDefaultAction(action);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::NoFocus);
        if (action == m_actualSizeAction) {
            button->setObjectName(QStringLiteral("zoomLevelButton"));
            // Wide enough for any level, so that the buttons stay in place.
            button->setMinimumWidth(button->fontMetrics().horizontalAdvance(QStringLiteral("400%")) + 16);
        }
        statusBar()->addPermanentWidget(button);
    }
    updateZoomControls();
}

void MainWindow::wireSession()
{
#ifdef Q_OS_WASM
    // Closing the tab does not send a close event.
    connect(&m_session, &PlannerSession::dirtyChanged, this, [this]() {
        WebFiles::setUnsavedChanges(m_session.isDirty());
    });
#endif

    m_canvas->onCellClicked = [this](const QPoint& cell, std::optional<ItemKind> tool, Qt::KeyboardModifiers modifiers) {
        m_session.handleCellClicked(cell, tool, modifiers);
    };
    m_canvas->onDragStarted = [this]() {
        m_session.beginEditGroup();
    };
    m_canvas->onDragFinished = [this]() {
        m_session.endEditGroup();
    };
    m_canvas->onItemDragged = [this](int itemId, const QPoint& targetAnchor) {
        return m_session.handleItemDragged(itemId, targetAnchor);
    };
    m_canvas->onContentShifted = [this](const QPoint& shift) {
        // Keep the dropped item where the pointer left it.
        QScrollBar* horizontal = m_scrollArea->horizontalScrollBar();
        QScrollBar* vertical = m_scrollArea->verticalScrollBar();
        horizontal->setValue(horizontal->value() + shift.x());
        vertical->setValue(vertical->value() + shift.y());
    };
    m_canvas->onRectSelectionFinished = [this](const QRect& rect) {
        m_session.handleRectSelectionFinished(rect);
    };

    connect(&m_session, &PlannerSession::buildModeChanged, this, [this]() {
        updateBuildMode();
    });
    connect(&m_session, &PlannerSession::buildProgressChanged, this, [this]() {
        updateBuildProgress();
    });
    connect(&m_session, &PlannerSession::cellRevealed, this, [this](const QPoint& cell) {
        scrollToCell(cell);
    });
    connect(&m_session, &PlannerSession::toolChanged, this, [this]() {
        syncPaletteSelection();
    });
    for (QScrollBar* bar : {m_scrollArea->horizontalScrollBar(), m_scrollArea->verticalScrollBar()}) {
        connect(bar, &QScrollBar::valueChanged, this, [this]() {
            updateRulers();
        });
    }
    connect(&m_session, &PlannerSession::statusMessageChanged, this, [this]() {
        statusBar()->showMessage(m_session.statusMessage());
    });
    connect(&m_session, &PlannerSession::modelChanged, this, [this]() {
        m_canvas->setSelectedItems(m_session.selectedItemIds());
        m_canvas->setSimulationCart(m_session.simulationCart(), m_session.simulationCartDirection());
        m_canvas->setHeadOnLaserIds(m_session.renderState().headOnLaserIds);
        m_canvas->setMapNorth(m_session.mapNorthEnum());
        m_canvas->setInitialDirection(m_session.initialDirectionEnum());
        m_canvas->setTriggerCountOverlayVisible(m_session.triggerOverlayVisible());
        m_canvas->update();
        updatePaletteCounts();
    });
    connect(&m_session, &PlannerSession::geometryChanged, this, [this]() {
        m_canvas->refreshGeometry();
        updateRulers();
    });
    connect(&m_session, &PlannerSession::layerChanged, this, [this]() {
        m_canvas->setCurrentLayer(m_session.currentLayer());
        updateRulers();
        syncLayerControls();
    });
    connect(&m_session, &PlannerSession::msPerTileChanged, this, [this]() {
        const QSignalBlocker blocker(m_speedSpin);
        m_speedSpin->setValue(m_session.msPerTile());
    });
    connect(&m_session, &PlannerSession::initialDirectionChanged, this, [this]() {
        syncDirectionControls();
    });
    connect(&m_session, &PlannerSession::mapNorthChanged, this, [this]() {
        syncDirectionControls();
        m_canvas->setMapNorth(m_session.mapNorthEnum());
    });
    connect(&m_session, &PlannerSession::historyChanged, this, [this]() {
        updateHistoryActions();
    });
    connect(&m_session, &PlannerSession::playbackStateChanged, this, [this]() {
        updateHistoryActions();
        m_playAction->setEnabled(m_session.canPlay() || m_session.isPaused());
        m_pauseAction->setEnabled(m_session.isPlaying());
        m_stopAction->setEnabled(m_session.isPlaying() || m_session.isPaused() || m_session.simulationCart().has_value());
        m_canvas->setSimulationCart(m_session.simulationCart(), m_session.simulationCartDirection());
    });
    connect(&m_session, &PlannerSession::playAvailabilityChanged, this, [this]() {
        m_playAction->setEnabled(m_session.canPlay() || m_session.isPaused());
    });
    connect(&m_session, &PlannerSession::paletteCountsChanged, this, [this]() {
        updatePaletteCounts();
    });
    connect(&m_session, &PlannerSession::cartMoved, this, [this](int, int, int) {
        // Playback emits cartMoved (not modelChanged) on every tile: update the canvas here.
        m_canvas->setCurrentLayer(m_session.currentLayer());
        m_canvas->setSimulationCart(m_session.simulationCart(), m_session.simulationCartDirection());
        scrollToCartIfOffscreen();
    });
    connect(&m_session, &PlannerSession::playBlocked, this, [this](const QString& message) {
        QMessageBox::warning(this, tr("Cannot Play"), message);
    });
    connect(&m_session, &PlannerSession::errorOccurred, this, [this](const QString& title, const QString& message) {
        QMessageBox::warning(this, title, message);
    });
    connect(&m_session, &PlannerSession::triggerOverlayChanged, this, [this]() {
        const QSignalBlocker blocker(m_triggerCountOverlayAction);
        m_triggerCountOverlayAction->setChecked(m_session.triggerOverlayVisible());
        m_canvas->setTriggerCountOverlayVisible(m_session.triggerOverlayVisible());
    });

    syncLayerControls();
    syncDirectionControls();
    updateHistoryActions();
    updateBuildMode();
}

void MainWindow::syncLayerControls()
{
    if (!m_layerSpin) {
        return;
    }
    const QSignalBlocker blocker(m_layerSpin);
    m_layerSpin->setRange(0, m_session.maxLayer());
    m_layerSpin->setValue(m_session.currentLayer());
}

void MainWindow::syncDirectionControls()
{
    if (m_directionCombo) {
        const QSignalBlocker blocker(m_directionCombo);
        m_directionCombo->setCurrentIndex(m_session.initialDirection());
    }
    if (m_mapNorthCombo) {
        const QSignalBlocker blocker(m_mapNorthCombo);
        m_mapNorthCombo->setCurrentIndex(m_session.mapNorthAsInt());
    }
}

void MainWindow::syncPaletteSelection()
{
    if (!m_palette) {
        return;
    }
    const int kind = m_session.selectedToolAsInt();
    for (int row = 0; row < m_palette->count(); ++row) {
        if (m_palette->item(row)->data(Qt::UserRole).toInt() == kind) {
            m_palette->setCurrentRow(row);
            return;
        }
    }
}

void MainWindow::updateHistoryActions()
{
    m_undoAction->setEnabled(m_session.canUndo() && !m_session.isPlaying());
    m_redoAction->setEnabled(m_session.canRedo() && !m_session.isPlaying());
}

void MainWindow::updateBuildMode()
{
    const bool building = m_session.isBuildMode();
    {
        const QSignalBlocker blocker(m_buildModeAction);
        m_buildModeAction->setChecked(building);
    }
    m_buildModeAction->setEnabled(building || !m_session.isEmpty());
    if (building && m_buildBar->isHidden()) {
        // Of no use now, and the map needs the room.
        m_paletteWasShown = !m_paletteDock->isHidden();
        m_paletteDock->hide();
    } else if (!building && m_paletteWasShown) {
        m_paletteWasShown = false;
        m_paletteDock->show();
    }
    m_paletteDock->toggleViewAction()->setEnabled(!building);
    m_buildBar->setVisible(building);
    m_materialsDock->setVisible(building && m_materialsAction->isChecked());
    m_columnRuler->setVisible(building);
    m_rowRuler->setVisible(building);
    m_mapNorthCombo->setEnabled(!building);
    for (QAction* action : {m_deleteAction, m_rotateAction, m_cutAction, m_copyAction, m_pasteAction,
                            m_addTopLayerAction, m_addBottomLayerAction}) {
        action->setEnabled(!building);
    }
}

void MainWindow::updateBuildProgress()
{
    m_canvas->setBuildProgress(m_session.renderState().build);
    updateRulers();
    m_layerProgressLabel->setText(tr("Layer %1: %2 of %3")
        .arg(m_session.currentLayer()).arg(m_session.builtInLayer()).arg(m_session.itemsInLayer()));
    m_layerProgressBar->setMaximum(std::max(1, m_session.itemsInLayer())); // 0 means "busy"
    m_layerProgressBar->setValue(m_session.builtInLayer());
    m_mapProgressLabel->setText(tr("Whole map: %1 of %2")
        .arg(m_session.builtInMap()).arg(m_session.itemsInMap()));
}

void MainWindow::updateRulers()
{
    m_columnRuler->update();
    m_rowRuler->update();
}

void MainWindow::scrollToCell(const QPoint& cell)
{
    const QPoint center = m_canvas->cellRect(cell).center().toPoint();
    // A margin beyond half of the view would push the cell out of it.
    const int margin = qRound(3 * m_canvas->cellSize());
    const QSize view = m_scrollArea->viewport()->size();
    m_scrollArea->ensureVisible(center.x(), center.y(), std::min(margin, view.width() / 2), std::min(margin, view.height() / 2));
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_scrollArea->viewport()) {
        if (event->type() == QEvent::Wheel) {
            auto* wheel = static_cast<QWheelEvent*>(event);
            if (wheel->modifiers() & Qt::ControlModifier) {
                zoomAt(wheel->position(), m_canvas->zoom() * std::pow(1.0015, wheel->angleDelta().y()));
                event->accept();
                return true;
            }
        } else if (event->type() == QEvent::NativeGesture) {
            // Pinch on a trackpad.
            auto* gesture = static_cast<QNativeGestureEvent*>(event);
            if (gesture->gestureType() == Qt::ZoomNativeGesture) {
                zoomAt(gesture->position(), m_canvas->zoom() * (1.0 + gesture->value()));
                event->accept();
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::zoomAt(const QPointF& anchor, qreal zoom)
{
    const QPointF mapPoint = m_canvas->mapFrom(m_scrollArea->viewport(), anchor) / m_canvas->zoom();
    m_canvas->setZoom(zoom);
    const QPointF scroll = mapPoint * m_canvas->zoom() - anchor;
    m_scrollArea->horizontalScrollBar()->setValue(qRound(scroll.x()));
    m_scrollArea->verticalScrollBar()->setValue(qRound(scroll.y()));
    updateRulers();
    updateZoomControls();
}

void MainWindow::stepZoom(int direction)
{
    const qreal zoom = m_canvas->zoom();
    // The tolerance skips the level the map is already at.
    qreal target = zoom;
    if (direction > 0) {
        const auto next = std::upper_bound(std::begin(kZoomLevels), std::end(kZoomLevels), zoom * 1.01);
        target = next == std::end(kZoomLevels) ? kMaxZoom : *next;
    } else {
        const auto next = std::lower_bound(std::begin(kZoomLevels), std::end(kZoomLevels), zoom * 0.99);
        target = next == std::begin(kZoomLevels) ? kMinZoom : *std::prev(next);
    }
    zoomAt(QRectF(m_scrollArea->viewport()->rect()).center(), target);
}

void MainWindow::zoomToFit()
{
    const int layer = m_session.currentLayer();
    // One cell of breathing room on each side.
    const QRect cells = m_session.model().contentBounds(layer).adjusted(-1, -1, 1, 1);
    // The map is larger than the track, so the scroll bars may show up.
    const QSize view = m_scrollArea->maximumViewportSize()
        - QSize(m_scrollArea->verticalScrollBar()->sizeHint().width(), m_scrollArea->horizontalScrollBar()->sizeHint().height());
    const qreal wanted = std::min(qreal(view.width()) / (cells.width() * kCellSize), qreal(view.height()) / (cells.height() * kCellSize));
    m_canvas->setZoom(m_session.isEmpty() ? 1.0 : std::clamp(wanted, kMinZoom, kMaxFitZoom));

    QPointF focus = m_canvas->cellRect(cells.topLeft()).united(m_canvas->cellRect(cells.bottomRight())).center();
    const auto start = m_session.model().firstHandcarCell();
    if (wanted < kMinZoom && start.has_value() && start->layer == layer) {
        // Too long to fit: better the start of the track than its middle.
        focus = m_canvas->cellRect(start->cell).center();
    }
    const QPointF scroll = focus - QRectF(m_scrollArea->viewport()->rect()).center();
    m_scrollArea->horizontalScrollBar()->setValue(qRound(scroll.x()));
    m_scrollArea->verticalScrollBar()->setValue(qRound(scroll.y()));
    updateRulers();
    updateZoomControls();
}

void MainWindow::updateZoomControls()
{
    const qreal zoom = m_canvas->zoom();
    m_actualSizeAction->setIconText(QStringLiteral("%1%").arg(qRound(zoom * 100)));
    m_zoomInAction->setEnabled(zoom < kMaxZoom);
    m_zoomOutAction->setEnabled(zoom > kMinZoom);
}

void MainWindow::scrollToCartIfOffscreen()
{
    const auto cart = m_session.simulationCart();
    if (!cart.has_value()) {
        return;
    }

    const QPoint cartPixel = m_canvas->cellRect(cart->cell).center().toPoint();
    const int cartPixelX = cartPixel.x();
    const int cartPixelY = cartPixel.y();

    QScrollBar* hBar = m_scrollArea->horizontalScrollBar();
    QScrollBar* vBar = m_scrollArea->verticalScrollBar();
    const int viewW = m_scrollArea->viewport()->width();
    const int viewH = m_scrollArea->viewport()->height();
    const int scrollX = hBar->value();
    const int scrollY = vBar->value();

    const bool offscreen = cartPixelX < scrollX || cartPixelX > scrollX + viewW
        || cartPixelY < scrollY || cartPixelY > scrollY + viewH;

    if (offscreen) {
        hBar->setValue(cartPixelX - viewW / 2);
        vBar->setValue(cartPixelY - viewH / 2);
    }
}

void MainWindow::importMidi()
{
    if (m_session.isPlaying()) {
        statusBar()->showMessage(tr("Stop playback before importing MIDI."));
        return;
    }
    if (!m_session.model().items().isEmpty()) {
        const auto answer = QMessageBox::question(
            this,
            tr("Import MIDI"),
            tr("The current map will be replaced by the generated track. Continue?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return;
        }
    }

    MidiImportWizard wizard(this);
    if (wizard.exec() != QDialog::Accepted || !wizard.result.ok) {
        return;
    }

    QProgressDialog progress(tr("Applying the track to the Planner…"), QString(), 0, 0, this);
    progress.setWindowTitle(tr("Apply to Planner"));
    progress.setWindowModality(Qt::ApplicationModal);
    progress.setCancelButton(nullptr);
    progress.setMinimumDuration(0);
    progress.show();
    QCoreApplication::processEvents();

    QString error;
    GridModel nextModel;
    if (!wizard.generatedModel.items().isEmpty()) {
        nextModel = std::move(wizard.generatedModel);
    } else {
        const TrackLayout layout = wizard.result.layout;
        struct Built {
            GridModel model;
            QString error;
            bool ok = false;
        };
        const Built built = runWithBusyProgress<Built>(
            this,
            tr("Apply to Planner"),
            tr("Building the map of the generated track…"),
            [layout]() {
                Built result;
                result.ok = buildGridModelFromLayout(layout, &result.model, &result.error);
                return result;
            });
        if (!built.ok) {
            progress.close();
            QMessageBox::warning(this, tr("MIDI import failed"), built.error);
            return;
        }
        nextModel = std::move(built.model);
    }

    m_session.installGridModel(std::move(nextModel), wizard.result.layout, true);
    statusBar()->showMessage(tr("Track imported from MIDI."));
}

bool MainWindow::exportLayout()
{
#ifdef Q_OS_WASM
    const QString path = WebFiles::temporaryPath(QStringLiteral("track.pktrack.json"));
    return m_session.saveLayoutToPath(path) && WebFiles::download(path);
#else
    const QString path = QFileDialog::getSaveFileName(this, tr("Save Layout"), QString(), tr("Music track layout (*.pktrack.json);;JSON (*.json)"));
    if (path.isEmpty()) {
        return false;
    }
    return m_session.saveLayoutToPath(path);
#endif
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (!m_session.isDirty()) {
        event->accept();
        return;
    }
    const auto answer = QMessageBox::warning(this, tr("Unsaved Changes"),
        tr("Save the layout before closing?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Discard || (answer == QMessageBox::Save && exportLayout())) {
        event->accept();
    } else {
        event->ignore();
    }
}

void MainWindow::exportMapAsPng()
{
#ifdef Q_OS_WASM
    const QString path = WebFiles::temporaryPath(QStringLiteral("map.png"));
#else
    const QString path = QFileDialog::getSaveFileName(this, tr("Export Map as PNG"), QString(), tr("PNG Image (*.png)"));
    if (path.isEmpty()) {
        return;
    }
#endif

    MapRenderOptions options;
    options.showGhostLayer = true;
    options.showLaserHighlights = false;
    options.showSimulationCart = false;
    options.showWarnings = false;
    options.showTriggerCounts = false;
    options.showSelection = false;
    options.showSelectionRectangle = false;
    options.showMapNorth = true;
    options.showBuildProgress = false;

    const int layerCount = m_session.maxLayer() + 1;
    if (layerCount == 1) {
        const QImage image = m_canvas->renderLayerToImage(0, options);
        if (image.isNull() || !image.save(path, "PNG")) {
            QMessageBox::warning(this, tr("Export Failed"), tr("Could not save the PNG image."));
            return;
        }
#ifdef Q_OS_WASM
        WebFiles::download(path);
#endif
        statusBar()->showMessage(tr("Map exported as PNG."));
        return;
    }

    QFileInfo info(path);
    const QString baseName = info.completeBaseName();
    const QString dir = info.absolutePath();
    const QString suffix = info.suffix().isEmpty() ? QStringLiteral("png") : info.suffix();

    int saved = 0;
    for (int layer = 0; layer <= m_session.maxLayer(); ++layer) {
        const QString layerPath = QStringLiteral("%1/%2_layer%3.%4").arg(dir, baseName).arg(layer).arg(suffix);
        const QImage image = m_canvas->renderLayerToImage(layer, options);
        if (image.isNull() || !image.save(layerPath, "PNG")) {
            QMessageBox::warning(this, tr("Export Failed"), tr("Could not save layer %1.").arg(layer));
            return;
        }
#ifdef Q_OS_WASM
        WebFiles::download(layerPath);
#endif
        ++saved;
    }
    statusBar()->showMessage(tr("Exported %n map layer(s) as PNG.", nullptr, saved));
}

void MainWindow::importLayout()
{
    if (m_session.isDirty()) {
        const auto answer = QMessageBox::question(this, tr("Discard Unsaved Changes?"), tr("Discard unsaved changes and open another layout?"));
        if (answer != QMessageBox::Yes) {
            return;
        }
    }

#ifdef Q_OS_WASM
    WebFiles::open(tr("Music track layout (*.pktrack.json);;JSON (*.json)"), [this](const QString& path) {
        m_session.loadLayoutFromPath(path);
    });
#else
    const QString path = QFileDialog::getOpenFileName(this, tr("Open Layout"), QString(), tr("Music track layout (*.pktrack.json);;JSON (*.json)"));
    if (path.isEmpty()) {
        return;
    }
    m_session.loadLayoutFromPath(path);
#endif
}
