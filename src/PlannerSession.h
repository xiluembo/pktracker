// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "AudioEngine.h"
#include "GridModel.h"
#include "LayoutSerializer.h"
#include "MapRenderer.h"
#include "Materials.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtCore/QVariantList>
#include <QtCore/QVector>
#include <QtCore/Qt>

#include <optional>

class PlannerSession : public QObject {
    Q_OBJECT
    Q_PROPERTY(int currentLayer READ currentLayer WRITE setCurrentLayer NOTIFY layerChanged)
    Q_PROPERTY(int maxLayer READ maxLayer NOTIFY layerChanged)
    Q_PROPERTY(int msPerTile READ msPerTile WRITE setMsPerTile NOTIFY msPerTileChanged)
    Q_PROPERTY(int initialDirection READ initialDirection WRITE setInitialDirection NOTIFY initialDirectionChanged)
    Q_PROPERTY(int mapNorth READ mapNorthAsInt WRITE setMapNorthFromInt NOTIFY mapNorthChanged)
    Q_PROPERTY(bool playing READ isPlaying NOTIFY playbackStateChanged)
    Q_PROPERTY(bool paused READ isPaused NOTIFY playbackStateChanged)
    Q_PROPERTY(bool canPlay READ canPlay NOTIFY playAvailabilityChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(bool hasClipboard READ hasClipboard NOTIFY clipboardChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(bool empty READ isEmpty NOTIFY paletteCountsChanged)
    Q_PROPERTY(bool hasHeadOnLasers READ hasHeadOnLasers NOTIFY headOnLasersChanged)
    Q_PROPERTY(bool dirty READ isDirty NOTIFY dirtyChanged)
    Q_PROPERTY(bool triggerOverlayVisible READ triggerOverlayVisible WRITE setTriggerOverlayVisible NOTIFY triggerOverlayChanged)
    // Build mode: a tap marks items as placed in the game instead of editing the map.
    Q_PROPERTY(bool buildMode READ isBuildMode WRITE setBuildMode NOTIFY buildModeChanged)
    Q_PROPERTY(int builtInLayer READ builtInLayer NOTIFY buildProgressChanged)
    Q_PROPERTY(int itemsInLayer READ itemsInLayer NOTIFY buildProgressChanged)
    Q_PROPERTY(int builtInMap READ builtInMap NOTIFY buildProgressChanged)
    Q_PROPERTY(int itemsInMap READ itemsInMap NOTIFY buildProgressChanged)
    // What the player has, and the materials for what is missing on the map.
    Q_PROPERTY(QVariantList inventoryEntries READ inventoryEntries NOTIFY inventoryChanged)
    Q_PROPERTY(QVariantList craftingMaterials READ craftingMaterialEntries NOTIFY inventoryChanged)
    Q_PROPERTY(QVariantList printingMaterials READ printingMaterialEntries NOTIFY inventoryChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(int selectedTool READ selectedToolAsInt WRITE setSelectedToolFromInt NOTIFY toolChanged)
    Q_PROPERTY(QVariantList paletteEntries READ paletteEntries NOTIFY paletteCountsChanged)

public:
    explicit PlannerSession(QObject* parent = nullptr);
    ~PlannerSession() override;

    GridModel& model();
    const GridModel& model() const;
    AudioEngine& audio();
    MapRenderState renderState() const;

    int currentLayer() const;
    int maxLayer() const;
    int msPerTile() const;
    void setMsPerTile(int ms);
    Direction initialDirectionEnum() const;
    int initialDirection() const;
    void setInitialDirection(int rotationQuarters);
    Direction mapNorthEnum() const;
    int mapNorthAsInt() const;
    void setMapNorthFromInt(int rotationQuarters);
    void setMapNorth(Direction mapNorth, bool remapMusicMats = true);

    bool isPlaying() const;
    bool isPaused() const;
    bool canPlay() const;
    bool hasSelection() const;
    bool hasClipboard() const;
    bool canUndo() const;
    bool canRedo() const;
    bool isEmpty() const;
    bool hasHeadOnLasers() const;
    bool isDirty() const;
    bool triggerOverlayVisible() const;
    void setTriggerOverlayVisible(bool visible);
    bool isBuildMode() const;
    void setBuildMode(bool enabled);
    // Zero outside build mode.
    int builtInLayer() const;
    int itemsInLayer() const;
    int builtInMap() const;
    int itemsInMap() const;
    // Selects the item to place next and asks the views to show it.
    Q_INVOKABLE void showNextMissingItem();
    QVector<ItemNeed> itemNeeds() const;
    QVariantList inventoryEntries() const;
    QVariantList craftingMaterialEntries() const;
    QVariantList printingMaterialEntries() const;
    // Not counting the items already placed. Marking one as placed takes it from
    // here, and taking the mark away returns it.
    Q_INVOKABLE void setInventoryCount(int kind, int count);
    QString statusMessage() const;
    int selectedToolAsInt() const;
    void setSelectedToolFromInt(int kindOrMinusOne);
    std::optional<ItemKind> selectedTool() const;
    void setSelectedTool(std::optional<ItemKind> kind);
    QVariantList paletteEntries() const;
    QVector<int> selectedItemIds() const;
    std::optional<LayerCell> simulationCart() const;
    Direction simulationCartDirection() const;

    Q_INVOKABLE bool loadLayoutFromPath(const QString& path);
    Q_INVOKABLE bool saveLayoutToPath(const QString& path);
    Q_INVOKABLE bool loadLayoutFromUrl(const QUrl& url);
    Q_INVOKABLE bool saveLayoutToUrl(const QUrl& url);
    Q_INVOKABLE bool loadLayoutJsonText(const QString& jsonText);
    Q_INVOKABLE QString layoutJsonText() const;
    bool loadTrackLayout(const TrackLayout& layout, QString* error = nullptr);
    bool installGridModel(GridModel model, const TrackLayout& layout, bool markDirty);

    Q_INVOKABLE void setCurrentLayer(int layer);
    Q_INVOKABLE void addTopLayer();
    Q_INVOKABLE void addBottomLayer();
    Q_INVOKABLE void handleCellClicked(int cellX, int cellY, int modifiers);
    Q_INVOKABLE bool handleItemDragged(int itemId, int targetX, int targetY);
    Q_INVOKABLE void handleRectSelection(int left, int top, int right, int bottom);
    Q_INVOKABLE void deleteSelected();
    // Rotating the handcar changes the initial direction, which is a setting: it is
    // not an edit to undo, and the handcar stays marked as placed.
    Q_INVOKABLE void rotateSelected();
    Q_INVOKABLE void cutSelection();
    Q_INVOKABLE void copySelection();
    Q_INVOKABLE void pasteClipboard();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    // Edits made between these two calls (e.g. one drag) undo as a single step.
    void beginEditGroup();
    void endEditGroup();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE QString playValidationMessage() const;
    Q_INVOKABLE QImage renderLayerImage(int layer) const;
    Q_INVOKABLE QSize canvasSize() const;
    Q_INVOKABLE QPoint cellAtPixel(int x, int y) const;
    Q_INVOKABLE QRect visibleBounds() const;

    void handleCellClicked(const QPoint& cell, std::optional<ItemKind> tool, Qt::KeyboardModifiers modifiers);
    bool handleItemDragged(int itemId, const QPoint& targetAnchor);
    void handleRectSelectionFinished(const QRect& rect);
    void setSelectedItem(int id);
    void setSelectedItems(const QVector<int>& ids);

signals:
    void modelChanged();
    void geometryChanged();
    void layerChanged();
    void msPerTileChanged();
    void initialDirectionChanged();
    void mapNorthChanged();
    void playbackStateChanged();
    void playAvailabilityChanged();
    void selectionChanged();
    void clipboardChanged();
    void layoutReplaced(); // a whole new map was installed
    void historyChanged();
    void headOnLasersChanged();
    void dirtyChanged();
    void triggerOverlayChanged();
    void buildModeChanged();
    void buildProgressChanged();
    void inventoryChanged();
    void cellRevealed(const QPoint& cell); // the views should bring it into sight
    void statusMessageChanged();
    void toolChanged();
    void paletteCountsChanged();
    void cartMoved(int cellX, int cellY, int layer);
    void playBlocked(const QString& message);
    void errorOccurred(const QString& title, const QString& message);

private:
    // What undo and redo bring back. Speed and initial direction are settings,
    // not edits, and stay as they are.
    struct EditState {
        GridModel model;
        int currentLayer = 0;
        int maxLayer = 0;
        Direction mapNorth = Direction::North;
    };
    EditState captureState() const;
    void restoreState(const EditState& state);
    void recordEdit(const EditState& before);
    void clearHistory();
    // The states kept for undo no longer match the saved file.
    void markHistoryModified();
    void setStatus(const QString& message);
    // Tells why, when the map cannot be edited now.
    bool editingBlocked();
    void toggleBuilt(const QRect& cells);
    void updateBuildProgress();
    TrackLayout currentLayout() const;
    BuildProgress progressOrEmpty() const;
    // Column and row as shown on the rulers.
    QPoint rulerPosition(const QPoint& cell) const;
    void updatePlayAvailability();
    void updateHeadOnLaserWarnings();
    void updatePaletteCounts();
    void previewItemById(int id);
    void previewSoundAt(const QPoint& cell);
    void playSoundForItem(const Item& item);
    QRect selectedItemsBounds() const;
    void stepSimulation();
    bool advanceSimulationStep(bool playAudio = true);
    qint64 playbackNowMs() const;
    void scheduleNextStep();
    std::optional<LayerCell> nextRailCell(const LayerCell& current) const;
    void triggerLasersForCart(const LayerCell& cartCell);
    QJsonObject layoutJson() const;
    bool loadLayoutJson(const QJsonObject& root, QString* error);

    GridModel m_model;
    MapRenderer m_renderer;
    AudioEngine m_audio;
    MapRenderState m_renderState;

    QVector<EditState> m_undoStack;
    QVector<EditState> m_redoStack;
    bool m_editGroupOpen = false;
    bool m_editGroupRecorded = false;

    std::optional<ItemKind> m_currentTool;
    int m_currentLayer = 0;
    int m_maxLayer = 0;
    int m_selectedItemId = 0;
    QVector<int> m_selectedItemIds;
    std::optional<QPoint> m_selectionAnchorCell;
    QRect m_lastBuiltCells; // where showNextMissingItem() goes on from
    ItemCounts m_ownedItems; // placed or not; undo leaves it alone
    QVector<Item> m_clipboardItems;
    QPoint m_clipboardOrigin;
    QPoint m_nextPasteOrigin;
    std::optional<QPoint> m_pasteTargetCell;
    bool m_hasClipboard = false;
    int m_msPerTile = kDefaultMsPerTile;
    Direction m_initialDirection = Direction::North;
    Direction m_mapNorth = Direction::North;
    QString m_statusMessage = tr("Ready.");
    bool m_canPlay = false;

    QTimer m_stepTimer;
    QElapsedTimer m_playbackClock;
    qint64 m_nextStepDueMs = 0;
    qint64 m_pausedRemainingMs = -1;
    std::optional<LayerCell> m_simulationStart;
    std::optional<LayerCell> m_simulationCart;
    std::optional<LayerCell> m_previousCartCell;
    QVector<int> m_activeLaserIds;
};
