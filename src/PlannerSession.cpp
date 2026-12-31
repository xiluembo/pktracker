// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "PlannerSession.h"

#include "AppConstants.h"
#include "KeepScreenOn.h"
#include "LayoutSimulator.h"

#include <QtCore/QFile>
#include <QtCore/QIODevice>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonParseError>
#include <QtCore/QSaveFile>
#include <QtCore/QVariantMap>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <algorithm>
#include <limits>
#include <utility>

namespace {

constexpr int kMaxUndoSteps = 50;

QRect inclusiveCellRect(const QPoint& a, const QPoint& b)
{
    return QRect(
        QPoint(std::min(a.x(), b.x()), std::min(a.y(), b.y())),
        QPoint(std::max(a.x(), b.x()), std::max(a.y(), b.y())));
}

QVariantList materialEntries(const QVector<MaterialAmount>& amounts)
{
    QVariantList entries;
    for (const MaterialAmount& amount : amounts) {
        entries.push_back(QVariantMap{
            {QStringLiteral("name"), materialDisplayName(amount.material)},
            {QStringLiteral("quantity"), amount.quantity},
        });
    }
    return entries;
}

} // namespace

PlannerSession::PlannerSession(QObject* parent)
    : QObject(parent)
    , m_renderer(&m_model)
    , m_audio(this)
{
    m_stepTimer.setTimerType(Qt::PreciseTimer);
    m_stepTimer.setSingleShot(true);
    connect(&m_stepTimer, &QTimer::timeout, this, [this]() {
        stepSimulation();
    });
    updatePlayAvailability();
}

PlannerSession::~PlannerSession()
{
    KeepScreenOn::setEnabled(false);
}

GridModel& PlannerSession::model()
{
    return m_model;
}

const GridModel& PlannerSession::model() const
{
    return m_model;
}

AudioEngine& PlannerSession::audio()
{
    return m_audio;
}

MapRenderState PlannerSession::renderState() const
{
    MapRenderState state = m_renderState;
    state.selectedItemIds = m_selectedItemIds;
    state.initialDirection = m_initialDirection;
    state.simulationCart = m_simulationCart;
    state.simulationCartDirection = simulationCartDirection();
    state.mapNorth = m_mapNorth;
    return state;
}

int PlannerSession::currentLayer() const
{
    return m_currentLayer;
}

int PlannerSession::maxLayer() const
{
    return m_maxLayer;
}

int PlannerSession::msPerTile() const
{
    return m_msPerTile;
}

void PlannerSession::setMsPerTile(int ms)
{
    ms = std::clamp(ms, kMinMsPerTile, kMaxMsPerTile);
    if (m_msPerTile == ms) {
        return;
    }
    m_msPerTile = ms;
    emit msPerTileChanged();
    m_model.setDirty(true);
    markHistoryModified();
    emit dirtyChanged();
}

Direction PlannerSession::initialDirectionEnum() const
{
    return m_initialDirection;
}

int PlannerSession::initialDirection() const
{
    return directionToRotation(m_initialDirection);
}

void PlannerSession::setInitialDirection(int rotationQuarters)
{
    const Direction direction = directionFromRotation(rotationQuarters);
    if (m_initialDirection == direction) {
        return;
    }
    m_initialDirection = direction;
    emit initialDirectionChanged();
    m_model.setDirty(true);
    markHistoryModified();
    emit dirtyChanged();
    updatePlayAvailability();
}

Direction PlannerSession::mapNorthEnum() const
{
    return m_mapNorth;
}

int PlannerSession::mapNorthAsInt() const
{
    return directionToRotation(m_mapNorth);
}

void PlannerSession::setMapNorthFromInt(int rotationQuarters)
{
    setMapNorth(directionFromRotation(rotationQuarters), true);
}

void PlannerSession::setMapNorth(Direction mapNorth, bool remapMusicMats)
{
    if (mapNorth == m_mapNorth) {
        return;
    }
    if (m_stepTimer.isActive()) {
        setStatus(tr("Stop playback before changing map north."));
        emit mapNorthChanged();
        return;
    }
    if (editingBlocked()) {
        emit mapNorthChanged(); // the control goes back to the current value
        return;
    }
    const EditState before = captureState();
    if (remapMusicMats) {
        m_model.remapMusicMatRotationsForMapNorth(m_mapNorth, mapNorth);
    }
    m_mapNorth = mapNorth;
    m_renderState.mapNorth = mapNorth;
    emit mapNorthChanged();
    emit modelChanged();
    m_model.setDirty(true);
    recordEdit(before);
    emit dirtyChanged();
    updatePlayAvailability();
    setStatus(tr("Map north set to %1. Music mat rotations updated.").arg(directionDisplayName(m_mapNorth)));
}

bool PlannerSession::isPlaying() const
{
    return m_stepTimer.isActive();
}

bool PlannerSession::isPaused() const
{
    return m_simulationCart.has_value() && !m_stepTimer.isActive() && m_pausedRemainingMs >= 0;
}

bool PlannerSession::canPlay() const
{
    return m_canPlay;
}

bool PlannerSession::hasSelection() const
{
    return !m_selectedItemIds.isEmpty();
}

bool PlannerSession::hasClipboard() const
{
    return m_hasClipboard;
}

bool PlannerSession::canUndo() const
{
    return !m_undoStack.isEmpty();
}

bool PlannerSession::canRedo() const
{
    return !m_redoStack.isEmpty();
}

bool PlannerSession::isEmpty() const
{
    return m_model.items().isEmpty();
}

bool PlannerSession::hasHeadOnLasers() const
{
    return !m_renderState.headOnLaserIds.isEmpty();
}

bool PlannerSession::isDirty() const
{
    return m_model.isDirty();
}

bool PlannerSession::triggerOverlayVisible() const
{
    return m_renderState.showTriggerCountOverlay;
}

void PlannerSession::setTriggerOverlayVisible(bool visible)
{
    if (m_renderState.showTriggerCountOverlay == visible) {
        return;
    }
    m_renderState.showTriggerCountOverlay = visible;
    emit triggerOverlayChanged();
    emit modelChanged();
    setStatus(visible ? tr("Trigger count overlay enabled.")
                      : tr("Trigger count overlay disabled."));
}

bool PlannerSession::isBuildMode() const
{
    return m_renderState.build.has_value();
}

void PlannerSession::setBuildMode(bool enabled)
{
    if (isBuildMode() == enabled) {
        return;
    }
    if (enabled) {
        stop();
        setSelectedTool(std::nullopt);
        m_renderState.build = buildProgress(m_model, m_currentLayer);
    } else {
        m_renderState.build.reset();
    }
    // Whoever is building looks at the screen for long without touching it.
    KeepScreenOn::setEnabled(enabled || isPlaying() || isPaused());
    m_selectionAnchorCell.reset();
    setSelectedItems({});
    emit buildModeChanged();
    emit buildProgressChanged();
    emit inventoryChanged();
    setStatus(enabled ? tr("Mark the items as you place them in the game.")
                      : tr("Build mode closed. The map can be edited again."));
}

BuildProgress PlannerSession::progressOrEmpty() const
{
    return m_renderState.build.value_or(BuildProgress{});
}

int PlannerSession::builtInLayer() const
{
    return progressOrEmpty().layer.built;
}

int PlannerSession::itemsInLayer() const
{
    return progressOrEmpty().layer.total;
}

int PlannerSession::builtInMap() const
{
    return progressOrEmpty().map.built;
}

int PlannerSession::itemsInMap() const
{
    return progressOrEmpty().map.total;
}

void PlannerSession::updateBuildProgress()
{
    if (!isBuildMode()) {
        return;
    }
    m_renderState.build = buildProgress(m_model, m_currentLayer);
    emit buildProgressChanged();
    emit inventoryChanged();
}

QVector<ItemNeed> PlannerSession::itemNeeds() const
{
    return ::itemNeeds(m_model, m_ownedItems);
}

QVariantList PlannerSession::inventoryEntries() const
{
    QVariantList entries;
    for (const ItemNeed& need : itemNeeds()) {
        const auto recipe = craftingRecipe(need.kind);
        entries.push_back(QVariantMap{
            {QStringLiteral("kind"), static_cast<int>(need.kind)},
            {QStringLiteral("name"), itemDisplayName(need.kind)},
            {QStringLiteral("toPlace"), need.toPlace},
            {QStringLiteral("inInventory"), need.inInventory},
            {QStringLiteral("missing"), need.missing()},
            {QStringLiteral("madePerCrafting"), recipe.has_value() ? recipe->makes : 0}, // 0: cannot be crafted
        });
    }
    return entries;
}

QVariantList PlannerSession::craftingMaterialEntries() const
{
    return materialEntries(craftingMaterials(itemNeeds()));
}

QVariantList PlannerSession::printingMaterialEntries() const
{
    return materialEntries(printingMaterials(itemNeeds()));
}

void PlannerSession::setInventoryCount(int kind, int count)
{
    if (kind < 0 || kind > static_cast<int>(ItemKind::Pinwheel)) {
        return;
    }
    const auto itemKind = static_cast<ItemKind>(kind);
    const int owned = builtCounts(m_model).value(itemKind) + std::clamp(count, 0, kMaxInventoryCount);
    if (m_ownedItems.value(itemKind) == owned) {
        return;
    }
    m_ownedItems.insert(itemKind, owned);
    m_model.setDirty(true);
    markHistoryModified();
    emit inventoryChanged();
    emit dirtyChanged();
}

QPoint PlannerSession::rulerPosition(const QPoint& cell) const
{
    return cell - progressOrEmpty().bounds.topLeft() + QPoint(1, 1);
}

bool PlannerSession::editingBlocked()
{
    if (m_stepTimer.isActive()) {
        setStatus(tr("Stop playback before editing."));
        return true;
    }
    if (isBuildMode()) {
        setStatus(tr("Leave build mode to edit the map."));
        return true;
    }
    return false;
}

void PlannerSession::toggleBuilt(const QRect& cells)
{
    const QVector<int> ids = m_model.itemIdsInRect(cells, m_currentLayer);
    if (ids.isEmpty()) {
        setStatus(tr("There is nothing to mark here."));
        return;
    }
    // Only when all of them are marked does this take the marks away.
    const bool built = std::any_of(ids.begin(), ids.end(), [this](int id) {
        return !std::as_const(m_model).findItem(id)->built;
    });
    const EditState before = captureState();
    const int changed = m_model.setBuilt(ids, built);
    recordEdit(before);
    m_lastBuiltCells = cells;
    updateBuildProgress();
    setSelectedItems({});
    emit dirtyChanged();

    const BuildProgress& progress = *m_renderState.build;
    if (progress.map.isComplete()) {
        setStatus(tr("Everything is in place!"));
    } else if (built && progress.layer.isComplete()) {
        setStatus(tr("Layer %1 is complete.").arg(m_currentLayer));
    } else if (ids.size() == 1) {
        const Item& item = *std::as_const(m_model).findItem(ids.first());
        const QPoint position = rulerPosition(item.anchor);
        setStatus((built ? tr("%1 placed at column %2, row %3.") : tr("%1 at column %2, row %3 is no longer marked."))
                      .arg(itemDisplayName(item.kind)).arg(position.x()).arg(position.y()));
    } else {
        setStatus(built ? tr("%n item(s) marked as placed.", nullptr, changed)
                        : tr("%n item(s) no longer marked.", nullptr, changed));
    }
}

void PlannerSession::showNextMissingItem()
{
    if (!isBuildMode()) {
        return;
    }
    if (m_stepTimer.isActive()) {
        setStatus(tr("Stop playback before editing."));
        return;
    }
    const Item* found = nextMissingItem(m_model, m_currentLayer, m_lastBuiltCells);
    if (!found) {
        setStatus(tr("Everything is in place!"));
        return;
    }
    const Item next = *found;
    setCurrentLayer(next.layer);
    m_lastBuiltCells = QRect(next.anchor, next.anchor);
    setSelectedItems({next.id});
    const QPoint position = rulerPosition(next.anchor);
    if (isMusicMat(next.kind) || next.kind == ItemKind::Laser) {
        const Direction facing = musicalDirectionFromScreen(next.rotationQuarters, m_mapNorth);
        setStatus(tr("Next: %1 facing %2, at column %3, row %4.")
                      .arg(itemDisplayName(next.kind), directionDisplayName(facing)).arg(position.x()).arg(position.y()));
    } else {
        setStatus(tr("Next: %1 at column %2, row %3.")
                      .arg(itemDisplayName(next.kind)).arg(position.x()).arg(position.y()));
    }
    emit cellRevealed(next.anchor);
}

QString PlannerSession::statusMessage() const
{
    return m_statusMessage;
}

int PlannerSession::selectedToolAsInt() const
{
    return m_currentTool.has_value() ? static_cast<int>(*m_currentTool) : -1;
}

void PlannerSession::setSelectedToolFromInt(int kindOrMinusOne)
{
    if (kindOrMinusOne < 0) {
        setSelectedTool(std::nullopt);
    } else {
        setSelectedTool(static_cast<ItemKind>(kindOrMinusOne));
    }
}

std::optional<ItemKind> PlannerSession::selectedTool() const
{
    return m_currentTool;
}

void PlannerSession::setSelectedTool(std::optional<ItemKind> kind)
{
    if (m_currentTool == kind) {
        return;
    }
    m_currentTool = kind;
    emit toolChanged();
}

QVariantList PlannerSession::paletteEntries() const
{
    int counts[static_cast<int>(ItemKind::Pinwheel) + 1] = {};
    for (const Item& item : m_model.items()) {
        ++counts[static_cast<int>(item.kind)];
    }

    QVariantList entries;
    auto addEntry = [&](const QString& name, int kindValue, const QString& tooltip, const QString& colorHex = {}) {
        QVariantMap entry;
        entry.insert(QStringLiteral("name"), name);
        entry.insert(QStringLiteral("kind"), kindValue);
        entry.insert(QStringLiteral("tooltip"), tooltip);
        entry.insert(QStringLiteral("count"), kindValue < 0 ? 0 : counts[kindValue]);
        entry.insert(QStringLiteral("color"), colorHex);
        entries.push_back(entry);
    };

    addEntry(tr("Select / Preview"), -1, tr("Select items. Tap sound items to preview them."));
    for (ItemKind kind : {
             ItemKind::MusicLowDo,
             ItemKind::MusicRe,
             ItemKind::MusicMi,
             ItemKind::MusicFa,
             ItemKind::MusicSol,
             ItemKind::MusicLa,
             ItemKind::MusicTi,
             ItemKind::MusicHighDo,
             ItemKind::BooBox,
             ItemKind::BigDrum,
             ItemKind::Rail,
             ItemKind::Handcar,
             ItemKind::Laser,
             ItemKind::Pinwheel,
         }) {
        QString tooltip = itemDisplayName(kind);
        if (isMusicMat(kind)) {
            tooltip = tr("%1. North: %2, West: %3, South: %4, East: %5.")
                          .arg(itemDisplayName(kind))
                          .arg(pitchName(playedMidi(kind, Direction::North)))
                          .arg(pitchName(playedMidi(kind, Direction::West)))
                          .arg(pitchName(playedMidi(kind, Direction::South)))
                          .arg(pitchName(playedMidi(kind, Direction::East)));
        }
        const QString color = isMusicMat(kind) ? musicMatColor(kind).name() : QString();
        addEntry(itemDisplayName(kind), static_cast<int>(kind), tooltip, color);
    }
    return entries;
}

QVector<int> PlannerSession::selectedItemIds() const
{
    return m_selectedItemIds;
}

std::optional<LayerCell> PlannerSession::simulationCart() const
{
    return m_simulationCart;
}

Direction PlannerSession::simulationCartDirection() const
{
    if (!m_simulationCart.has_value()) {
        return m_initialDirection;
    }
    return LayoutSimulation::cartDirection(m_model, *m_simulationCart, m_previousCartCell, m_initialDirection);
}

void PlannerSession::setStatus(const QString& message)
{
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    emit statusMessageChanged();
}

void PlannerSession::setCurrentLayer(int layer)
{
    const int boundedLayer = std::max(0, std::min(layer, m_maxLayer));
    if (m_currentLayer == boundedLayer) {
        return;
    }
    m_currentLayer = boundedLayer;
    updateBuildProgress();
    setSelectedItems({});
    m_selectionAnchorCell.reset();
    emit layerChanged();
    emit geometryChanged();
    emit modelChanged();
    setStatus(tr("Layer %1 selected.").arg(m_currentLayer));
}

void PlannerSession::addTopLayer()
{
    if (m_stepTimer.isActive()) {
        setStatus(tr("Stop playback before adding a layer."));
        return;
    }
    if (editingBlocked()) {
        return;
    }
    recordEdit(captureState());
    ++m_maxLayer;
    emit layerChanged();
    setCurrentLayer(m_maxLayer);
    setStatus(tr("Top layer %1 added.").arg(m_currentLayer));
}

void PlannerSession::addBottomLayer()
{
    if (m_stepTimer.isActive()) {
        setStatus(tr("Stop playback before adding a layer."));
        return;
    }
    if (editingBlocked()) {
        return;
    }
    recordEdit(captureState());
    m_model.shiftLayersUp(0);
    ++m_maxLayer;
    // A paused cart must move up with the track it is on.
    for (std::optional<LayerCell>* cell : {&m_simulationStart, &m_simulationCart, &m_previousCartCell}) {
        if (cell->has_value()) {
            ++(*cell)->layer;
        }
    }
    emit layerChanged();
    emit geometryChanged();
    emit modelChanged();
    emit dirtyChanged(); // shiftLayersUp() marked the model as modified
    setCurrentLayer(0);
    updatePlayAvailability();
    setStatus(tr("Bottom layer 0 added."));
}

void PlannerSession::handleCellClicked(int cellX, int cellY, int modifiers)
{
    handleCellClicked(QPoint(cellX, cellY), m_currentTool, static_cast<Qt::KeyboardModifiers>(modifiers));
}

void PlannerSession::handleCellClicked(const QPoint& cell, std::optional<ItemKind> tool, Qt::KeyboardModifiers modifiers)
{
    if (m_stepTimer.isActive()) {
        setStatus(tr("Stop playback before editing."));
        return;
    }
    if (isBuildMode()) {
        // With Shift, everything from the last cell marked up to this one.
        if (!(modifiers & Qt::ShiftModifier) || !m_selectionAnchorCell.has_value()) {
            m_selectionAnchorCell = cell;
        }
        toggleBuilt(inclusiveCellRect(*m_selectionAnchorCell, cell));
        return;
    }

    m_pasteTargetCell = cell;

    if (tool.has_value()) {
        int newId = 0;
        QString reason;
        const int placementRotation = isMusicMat(*tool) ? directionToRotation(m_mapNorth) : 0;
        const EditState before = captureState();
        if (m_model.addItem(*tool, cell, m_currentLayer, placementRotation, &newId, &reason)) {
            recordEdit(before);
            setSelectedItem(newId);
            emit geometryChanged();
            emit modelChanged();
            emit dirtyChanged();
            setStatus(tr("%1 placed.").arg(itemDisplayName(*tool)));
            previewItemById(newId);
        } else {
            setStatus(reason);
        }
        updatePlayAvailability();
        return;
    }

    if (modifiers & Qt::ShiftModifier) {
        const QPoint anchor = m_selectionAnchorCell.value_or(cell);
        handleRectSelectionFinished(inclusiveCellRect(anchor, cell));
        return;
    }

    const Item* item = m_model.topItemAt(cell, m_currentLayer);
    if (modifiers & Qt::ControlModifier) {
        if (!item) {
            if (m_hasClipboard) {
                setStatus(tr("Paste target set to (%1, %2).").arg(cell.x()).arg(cell.y()));
            }
            return;
        }

        QVector<int> ids = m_selectedItemIds;
        if (ids.contains(item->id)) {
            ids.removeAll(item->id);
        } else {
            ids.push_back(item->id);
        }
        m_selectionAnchorCell = cell;
        setSelectedItems(ids);
        setStatus(tr("%n item(s) selected.", nullptr, m_selectedItemIds.size()));
        previewSoundAt(cell);
        return;
    }

    m_selectionAnchorCell = cell;
    setSelectedItem(item ? item->id : 0);
    if (!item && m_hasClipboard) {
        setStatus(tr("Paste target set to (%1, %2).").arg(cell.x()).arg(cell.y()));
        return;
    }
    previewSoundAt(cell);
}

bool PlannerSession::handleItemDragged(int itemId, int targetX, int targetY)
{
    return handleItemDragged(itemId, QPoint(targetX, targetY));
}

bool PlannerSession::handleItemDragged(int itemId, const QPoint& targetAnchor)
{
    if (editingBlocked()) {
        return false;
    }

    const Item* draggedItem = m_model.findItem(itemId);
    if (!draggedItem) {
        return false;
    }

    m_pasteTargetCell = targetAnchor;
    QVector<int> movingIds = m_selectedItemIds.contains(itemId) ? m_selectedItemIds : QVector<int>{itemId};
    const QPoint delta = targetAnchor - draggedItem->anchor;
    QString reason;
    const EditState before = captureState();
    if (!m_model.moveItems(movingIds, delta, &reason)) {
        if (!reason.isEmpty()) {
            setStatus(reason);
        }
        return false;
    }
    if (!delta.isNull()) {
        recordEdit(before);
    }

    setSelectedItems(movingIds);
    emit geometryChanged();
    emit modelChanged();
    emit dirtyChanged();
    updatePlayAvailability();
    setStatus(movingIds.size() == 1 ? tr("Item moved.") : tr("Selection moved."));
    return true;
}

void PlannerSession::handleRectSelection(int left, int top, int right, int bottom)
{
    handleRectSelectionFinished(QRect(QPoint(left, top), QPoint(right, bottom)));
}

void PlannerSession::handleRectSelectionFinished(const QRect& rect)
{
    if (m_stepTimer.isActive()) {
        setStatus(tr("Stop playback before editing."));
        return;
    }
    if (isBuildMode()) {
        m_selectionAnchorCell = rect.normalized().topLeft();
        toggleBuilt(rect.normalized());
        return;
    }

    m_pasteTargetCell = rect.normalized().topLeft();
    m_selectionAnchorCell = rect.normalized().topLeft();
    const QVector<int> ids = m_model.itemIdsInRect(rect, m_currentLayer);
    setSelectedItems(ids);
    if (ids.isEmpty()) {
        setStatus(tr("No items selected."));
    } else {
        setStatus(tr("%n item(s) selected.", nullptr, ids.size()));
    }
}

void PlannerSession::setSelectedItem(int id)
{
    setSelectedItems(id == 0 ? QVector<int>{} : QVector<int>{id});
    const Item* item = m_model.findItem(id);
    if (!item) {
        setStatus(tr("No item selected."));
        return;
    }
    QString message = tr("%1 selected.").arg(itemDisplayName(item->kind));
    if (isMusicMat(item->kind)) {
        const Direction musical = musicalDirectionFromScreen(item->rotationQuarters, m_mapNorth);
        message += tr(" Sounds: %1.").arg(pitchName(playedMidiForItem(item->kind, item->rotationQuarters, m_mapNorth)));
        const QString hint = enharmonicHint(item->kind, musical);
        if (!hint.isEmpty()) {
            message += QStringLiteral(" ") + hint;
        }
    }
    setStatus(message);
}

void PlannerSession::setSelectedItems(const QVector<int>& ids)
{
    m_selectedItemIds.clear();
    for (int id : ids) {
        if (id != 0 && m_model.findItem(id) && !m_selectedItemIds.contains(id)) {
            m_selectedItemIds.push_back(id);
        }
    }
    m_selectedItemId = m_selectedItemIds.isEmpty() ? 0 : m_selectedItemIds.first();
    emit selectionChanged();
    emit modelChanged();
}

void PlannerSession::previewItemById(int id)
{
    const Item* item = m_model.findItem(id);
    if (!item) {
        return;
    }
    playSoundForItem(*item);
}

void PlannerSession::previewSoundAt(const QPoint& cell)
{
    const Item* soundItem = m_model.firstSoundItemAt(cell, m_currentLayer);
    if (!soundItem) {
        return;
    }
    playSoundForItem(*soundItem);
}

void PlannerSession::playSoundForItem(const Item& item)
{
    if (isMusicMat(item.kind)) {
        m_audio.playMatPitch(item.kind, musicalDirectionFromScreen(item.rotationQuarters, m_mapNorth));
    } else if (item.kind == ItemKind::BooBox) {
        m_audio.playPercussion(PercussionKind::BooBox);
    } else if (item.kind == ItemKind::BigDrum) {
        m_audio.playPercussion(PercussionKind::BigDrum);
    }
}

void PlannerSession::deleteSelected()
{
    if (editingBlocked()) {
        return;
    }
    if (m_selectedItemIds.isEmpty()) {
        setStatus(tr("No item is selected."));
        return;
    }
    const int deletedCount = m_selectedItemIds.size();
    const EditState before = captureState();
    if (m_model.removeItems(m_selectedItemIds)) {
        recordEdit(before);
        setSelectedItems({});
        m_selectionAnchorCell.reset();
        emit geometryChanged();
        emit modelChanged();
        emit dirtyChanged();
        setStatus(deletedCount == 1 ? tr("Item deleted.")
                                    : tr("%n items deleted.", nullptr, deletedCount));
        updatePlayAvailability();
    }
}

void PlannerSession::rotateSelected()
{
    if (editingBlocked()) {
        return;
    }
    if (m_selectedItemIds.size() > 1) {
        setStatus(tr("Rotate supports one selected item at a time."));
        return;
    }
    const Item* item = m_model.findItem(m_selectedItemId);
    if (item && item->kind == ItemKind::Handcar) {
        const Direction direction = directionFromRotation(initialDirection() + 1);
        // First, as the change may tell that no track leads there.
        setStatus(tr("Initial direction set to %1.").arg(directionDisplayName(direction)));
        setInitialDirection(directionToRotation(direction));
        return;
    }
    QString reason;
    const EditState before = captureState();
    if (!m_model.rotateItem(m_selectedItemId, &reason)) {
        setStatus(reason);
        return;
    }
    recordEdit(before);
    emit geometryChanged();
    emit modelChanged();
    emit dirtyChanged();
    previewItemById(m_selectedItemId);
    setStatus(tr("Item rotated."));
    updatePlayAvailability();
}

void PlannerSession::cutSelection()
{
    if (editingBlocked()) {
        return;
    }
    if (m_selectedItemIds.isEmpty()) {
        setStatus(tr("No item is selected."));
        return;
    }
    copySelection();
    deleteSelected();
    setStatus(tr("Selection cut."));
}

void PlannerSession::copySelection()
{
    if (m_selectedItemIds.isEmpty()) {
        setStatus(tr("No item is selected."));
        return;
    }

    m_clipboardItems.clear();
    for (int id : m_selectedItemIds) {
        if (const Item* item = m_model.findItem(id)) {
            m_clipboardItems.push_back(*item);
        }
    }

    if (m_clipboardItems.isEmpty()) {
        m_hasClipboard = false;
        emit clipboardChanged();
        setStatus(tr("No item is selected."));
        return;
    }

    const QRect bounds = selectedItemsBounds();
    m_clipboardOrigin = bounds.topLeft();
    m_nextPasteOrigin = m_clipboardOrigin + QPoint(1, 1);
    m_pasteTargetCell.reset();
    m_hasClipboard = true;
    emit clipboardChanged();
    setStatus(tr("%n item(s) copied. Click a grid cell to set the paste target.", nullptr, m_clipboardItems.size()));
}

void PlannerSession::pasteClipboard()
{
    if (editingBlocked()) {
        return;
    }
    if (!m_hasClipboard || m_clipboardItems.isEmpty()) {
        setStatus(tr("Clipboard is empty."));
        return;
    }

    const QPoint pasteOrigin = m_pasteTargetCell.value_or(m_nextPasteOrigin);
    QVector<Item> pastedItems;
    pastedItems.reserve(m_clipboardItems.size());
    for (const Item& item : m_clipboardItems) {
        Item pasted = item;
        pasted.id = 0;
        pasted.anchor = pasteOrigin + (item.anchor - m_clipboardOrigin);
        pasted.layer = m_currentLayer;
        pastedItems.push_back(pasted);
    }

    GridModel nextModel = m_model;
    QVector<int> newIds;
    auto addPasted = [&](bool handcars, QString* reason) {
        for (const Item& item : pastedItems) {
            if ((item.kind == ItemKind::Handcar) != handcars) {
                continue;
            }
            int newId = 0;
            if (!nextModel.addItem(item.kind, item.anchor, item.layer, item.rotationQuarters, &newId, reason)) {
                return false;
            }
            newIds.push_back(newId);
        }
        return true;
    };

    QString reason;
    if (!addPasted(false, &reason) || !addPasted(true, &reason)) {
        setStatus(tr("Cannot paste: %1").arg(reason));
        return;
    }

    recordEdit(captureState());
    m_model = nextModel;
    m_renderer.setModel(&m_model);
    setSelectedItems(newIds);
    m_nextPasteOrigin = pasteOrigin + QPoint(1, 1);
    m_pasteTargetCell = m_nextPasteOrigin;
    emit geometryChanged();
    emit modelChanged();
    emit dirtyChanged();
    updatePlayAvailability();
    setStatus(tr("%n item(s) pasted.", nullptr, newIds.size()));
}

PlannerSession::EditState PlannerSession::captureState() const
{
    return {m_model, m_currentLayer, m_maxLayer, m_mapNorth};
}

void PlannerSession::recordEdit(const EditState& before)
{
    if (m_editGroupOpen) {
        if (m_editGroupRecorded) {
            return;
        }
        m_editGroupRecorded = true;
    }
    if (m_undoStack.size() >= kMaxUndoSteps) {
        m_undoStack.removeFirst();
    }
    m_undoStack.push_back(before);
    m_redoStack.clear();
    emit historyChanged();
}

void PlannerSession::clearHistory()
{
    m_undoStack.clear();
    m_redoStack.clear();
    m_editGroupOpen = false;
    m_editGroupRecorded = false;
    emit historyChanged();
}

void PlannerSession::markHistoryModified()
{
    for (QVector<EditState>* stack : {&m_undoStack, &m_redoStack}) {
        for (EditState& state : *stack) {
            state.model.setDirty(true);
        }
    }
}

void PlannerSession::beginEditGroup()
{
    m_editGroupOpen = true;
    m_editGroupRecorded = false;
}

void PlannerSession::endEditGroup()
{
    m_editGroupOpen = false;
    m_editGroupRecorded = false;
}

void PlannerSession::restoreState(const EditState& state)
{
    if (isPaused()) {
        stop(); // the track under the cart may no longer exist
    }
    m_model = state.model;
    m_maxLayer = state.maxLayer;
    m_currentLayer = std::min(state.currentLayer, m_maxLayer);
    m_mapNorth = state.mapNorth;
    m_renderState.mapNorth = m_mapNorth;
    m_selectionAnchorCell.reset();
    updateBuildProgress();
    setSelectedItems({});
    emit mapNorthChanged();
    emit layerChanged();
    emit geometryChanged();
    emit modelChanged();
    emit dirtyChanged();
    emit historyChanged();
    updatePlayAvailability();
}

void PlannerSession::undo()
{
    if (m_stepTimer.isActive()) {
        setStatus(tr("Stop playback before editing."));
        return;
    }
    if (m_undoStack.isEmpty()) {
        return;
    }
    endEditGroup();
    m_redoStack.push_back(captureState());
    restoreState(m_undoStack.takeLast());
    setStatus(tr("Edit undone."));
}

void PlannerSession::redo()
{
    if (m_stepTimer.isActive()) {
        setStatus(tr("Stop playback before editing."));
        return;
    }
    if (m_redoStack.isEmpty()) {
        return;
    }
    endEditGroup();
    m_undoStack.push_back(captureState());
    restoreState(m_redoStack.takeLast());
    setStatus(tr("Edit redone."));
}

QRect PlannerSession::selectedItemsBounds() const
{
    QRect bounds;
    bool first = true;
    for (int id : m_selectedItemIds) {
        const Item* item = m_model.findItem(id);
        if (!item) {
            continue;
        }
        for (const QPoint& cell : m_model.occupiedCells(*item)) {
            if (first) {
                bounds = QRect(cell, cell);
                first = false;
            } else {
                bounds = bounds.united(QRect(cell, cell));
            }
        }
    }
    return bounds;
}

void PlannerSession::updatePlayAvailability()
{
    const QString message = m_model.playValidationMessage(m_initialDirection);
    const bool nextCanPlay = message.isEmpty() && !m_stepTimer.isActive();
    if (m_canPlay != nextCanPlay) {
        m_canPlay = nextCanPlay;
        emit playAvailabilityChanged();
    }
    if (!message.isEmpty()) {
        setStatus(message);
    }
    updateHeadOnLaserWarnings();
    updatePaletteCounts();
}

void PlannerSession::updateHeadOnLaserWarnings()
{
    m_renderState.headOnLaserIds = m_model.headOnLaserIds(m_initialDirection);
    emit headOnLasersChanged();
    emit modelChanged();
}

void PlannerSession::updatePaletteCounts()
{
    emit paletteCountsChanged();
}

QString PlannerSession::playValidationMessage() const
{
    return m_model.playValidationMessage(m_initialDirection);
}

void PlannerSession::play()
{
    if (m_stepTimer.isActive()) {
        return;
    }

    const QString message = m_model.playValidationMessage(m_initialDirection);
    if (!message.isEmpty()) {
        emit playBlocked(message);
        updatePlayAvailability();
        return;
    }

    const bool resuming = m_simulationCart.has_value();
    if (!resuming) {
        m_simulationStart = m_model.firstHandcarCell();
        m_simulationCart = m_simulationStart;
        m_previousCartCell.reset();
        m_activeLaserIds.clear();
        m_pausedRemainingMs = -1;
        setCurrentLayer(m_simulationCart->layer);
    }

    m_audio.prewarm();
    emit modelChanged();

    m_playbackClock.start();
    if (resuming && m_pausedRemainingMs >= 0) {
        m_nextStepDueMs = m_pausedRemainingMs;
        m_pausedRemainingMs = -1;
    } else {
        m_nextStepDueMs = m_msPerTile;
    }

    KeepScreenOn::setEnabled(true);
    if (!resuming) {
        triggerLasersForCart(*m_simulationCart);
    }
    // Start the timer before notifying: isPlaying() reads it, and the UI
    // queries that state from inside the signal handlers.
    scheduleNextStep();
    emit playbackStateChanged();
    updatePlayAvailability();
    setStatus(tr("Playing."));
}

void PlannerSession::pause()
{
    if (!m_stepTimer.isActive()) {
        return;
    }
    m_pausedRemainingMs = std::max<qint64>(0, m_nextStepDueMs - playbackNowMs());
    m_stepTimer.stop();
    emit playbackStateChanged();
    updatePlayAvailability();
    setStatus(tr("Paused."));
    // Keep the screen on while playback can be resumed (until Stop).
}

void PlannerSession::stop()
{
    m_stepTimer.stop();
    m_playbackClock.invalidate();
    m_nextStepDueMs = 0;
    m_pausedRemainingMs = -1;
    m_simulationCart.reset();
    m_simulationStart.reset();
    m_previousCartCell.reset();
    m_activeLaserIds.clear();
    KeepScreenOn::setEnabled(isBuildMode());
    emit modelChanged();
    emit playbackStateChanged();
    updatePlayAvailability();
    setStatus(tr("Stopped."));
}

qint64 PlannerSession::playbackNowMs() const
{
    return m_playbackClock.isValid() ? m_playbackClock.elapsed() : 0;
}

void PlannerSession::scheduleNextStep()
{
    if (!m_simulationCart.has_value()) {
        return;
    }
    const qint64 delayMs = std::max<qint64>(0, m_nextStepDueMs - playbackNowMs());
    m_stepTimer.start(static_cast<int>(std::min<qint64>(delayMs, std::numeric_limits<int>::max())));
}

bool PlannerSession::advanceSimulationStep(bool playAudio)
{
    if (!m_simulationCart.has_value()) {
        stop();
        return false;
    }

    const std::optional<LayerCell> next = nextRailCell(*m_simulationCart);
    if (!next.has_value()) {
        stop();
        setStatus(tr("Playback stopped at the end of the railway track."));
        return false;
    }

    m_previousCartCell = m_simulationCart;
    m_simulationCart = next;
    if (m_simulationCart->layer != m_currentLayer) {
        setCurrentLayer(m_simulationCart->layer);
    }
    if (playAudio) {
        triggerLasersForCart(*m_simulationCart);
    } else {
        LayoutSimulation::triggerLasersForCart(m_model, *m_simulationCart, m_activeLaserIds, [](const Item&) {});
    }
    return true;
}

void PlannerSession::stepSimulation()
{
    if (!m_simulationCart.has_value()) {
        stop();
        return;
    }

    // Short catch-up: on mobile, delays turn into an avalanche of redraws/audio.
    constexpr int kMaxCatchUpSteps = 3;
    int stepsTaken = 0;

    while (playbackNowMs() >= m_nextStepDueMs && stepsTaken < kMaxCatchUpSteps) {
        const bool anotherPending = (playbackNowMs() >= m_nextStepDueMs + m_msPerTile)
            && (stepsTaken + 1 < kMaxCatchUpSteps);
        if (!advanceSimulationStep(!anotherPending)) {
            return;
        }
        m_nextStepDueMs += m_msPerTile;
        ++stepsTaken;
    }

    // The timer can fire slightly early (seen on Windows): then nothing moved yet.
    if (stepsTaken > 0) {
        // Only cartMoved: modelChanged on every tile forced a full redraw + follow.
        emit cartMoved(m_simulationCart->cell.x(), m_simulationCart->cell.y(), m_simulationCart->layer);
    }
    scheduleNextStep();
}

std::optional<LayerCell> PlannerSession::nextRailCell(const LayerCell& current) const
{
    return LayoutSimulation::nextRailCell(m_model, current, m_previousCartCell, m_initialDirection);
}

void PlannerSession::triggerLasersForCart(const LayerCell& cartCell)
{
    LayoutSimulation::triggerLasersForCart(m_model, cartCell, m_activeLaserIds, [this](const Item& item) {
        playSoundForItem(item);
    });
}

TrackLayout PlannerSession::currentLayout() const
{
    TrackLayout layout;
    layout.msPerTile = m_msPerTile;
    layout.initialDirection = m_initialDirection;
    layout.mapNorth = m_mapNorth;
    layout.items = m_model.items();
    layout.ownedItems = m_ownedItems;
    return layout;
}

QJsonObject PlannerSession::layoutJson() const
{
    return layoutToJson(currentLayout());
}

QString PlannerSession::layoutJsonText() const
{
    return QString::fromUtf8(QJsonDocument(layoutJson()).toJson(QJsonDocument::Indented));
}

bool PlannerSession::loadLayoutJson(const QJsonObject& root, QString* error)
{
    TrackLayout layout;
    if (!layoutFromJson(root, &layout, error)) {
        return false;
    }
    return loadTrackLayout(layout, error);
}

bool PlannerSession::loadLayoutJsonText(const QString& jsonText)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(jsonText.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        emit errorOccurred(tr("Open Failed"), tr("The file is not valid JSON."));
        return false;
    }
    QString error;
    if (!loadLayoutJson(document.object(), &error)) {
        emit errorOccurred(tr("Open Failed"), error);
        return false;
    }
    setStatus(tr("Layout opened."));
    return true;
}

bool PlannerSession::loadTrackLayout(const TrackLayout& layout, QString* error)
{
    GridModel nextModel;
    if (!buildGridModelFromLayout(layout, &nextModel, error)) {
        return false;
    }
    return installGridModel(std::move(nextModel), layout, false);
}

bool PlannerSession::installGridModel(GridModel model, const TrackLayout& layout, bool markDirty)
{
    setBuildMode(false);
    m_lastBuiltCells = {};
    stop();
    clearHistory();
    if (markDirty) {
        // A new map made here: the player still has what was not placed.
        const ItemCounts built = builtCounts(m_model);
        for (auto it = m_ownedItems.begin(); it != m_ownedItems.end(); ++it) {
            it.value() = std::max(0, it.value() - built.value(it.key()));
        }
    } else {
        m_ownedItems = layout.ownedItems;
    }
    m_model = std::move(model);
    m_renderer.setModel(&m_model);
    m_model.setDirty(markDirty);
    m_maxLayer = m_model.maxLayer();
    m_currentLayer = std::min(m_currentLayer, m_maxLayer);
    m_msPerTile = layout.msPerTile;
    m_initialDirection = layout.initialDirection;
    m_mapNorth = layout.mapNorth;
    m_renderState.mapNorth = m_mapNorth;
    setSelectedItem(0);
    emit msPerTileChanged();
    emit initialDirectionChanged();
    emit mapNorthChanged();
    emit layerChanged();
    emit geometryChanged();
    emit modelChanged();
    emit dirtyChanged();
    emit inventoryChanged();
    updatePlayAvailability();
    emit layoutReplaced();
    return true;
}

bool PlannerSession::loadLayoutFromPath(const QString& path)
{
    TrackLayout layout;
    QString error;
    if (!loadLayoutFile(path, &layout, &error)) {
        emit errorOccurred(tr("Open Failed"), error);
        return false;
    }
    if (!loadTrackLayout(layout, &error)) {
        emit errorOccurred(tr("Open Failed"), error);
        return false;
    }
    setStatus(tr("Layout opened."));
    return true;
}

bool PlannerSession::loadLayoutFromUrl(const QUrl& url)
{
    if (url.scheme() == QLatin1String("content") || url.scheme() == QLatin1String("assets")) {
        return loadLayoutFromPath(url.toString(QUrl::FullyEncoded));
    }
    if (url.isLocalFile()) {
        return loadLayoutFromPath(url.toLocalFile());
    }
    return loadLayoutFromPath(url.toString());
}

bool PlannerSession::saveLayoutToPath(const QString& path)
{
    QString error;
    if (!saveLayoutFile(currentLayout(), path, &error)) {
        emit errorOccurred(tr("Save Failed"), error.isEmpty() ? tr("Could not save the file.") : error);
        return false;
    }
    m_model.setDirty(false);
    markHistoryModified();
    emit dirtyChanged();
    setStatus(tr("Layout saved."));
    return true;
}

bool PlannerSession::saveLayoutToUrl(const QUrl& url)
{
    if (url.scheme() == QLatin1String("content") || url.scheme() == QLatin1String("assets")) {
        return saveLayoutToPath(url.toString(QUrl::FullyEncoded));
    }
    if (url.isLocalFile()) {
        return saveLayoutToPath(url.toLocalFile());
    }
    return saveLayoutToPath(url.toString());
}

QImage PlannerSession::renderLayerImage(int layer) const
{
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
    return m_renderer.renderLayerToImage(layer, renderState(), options);
}

QSize PlannerSession::canvasSize() const
{
    return m_renderer.canvasSize(m_currentLayer);
}

QPoint PlannerSession::cellAtPixel(int x, int y) const
{
    return m_renderer.cellAt(QPoint(x, y), m_currentLayer);
}

QRect PlannerSession::visibleBounds() const
{
    return m_model.visibleBounds(m_currentLayer);
}
