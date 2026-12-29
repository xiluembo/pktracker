// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "TrackGenerator.h"

#include "GridModel.h"
#include "LaserUtils.h"
#include "LayoutSimulator.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QHash>
#include <QtCore/QSet>

#include <algorithm>
#include <climits>
#include <cmath>

namespace {

quint64 packCell(const QPoint& cell)
{
    return (static_cast<quint64>(static_cast<quint32>(cell.x())) << 32)
        | static_cast<quint64>(static_cast<quint32>(cell.y()));
}

quint64 packLayerCell(const QPoint& cell, int layer)
{
    return packCell(cell) ^ (static_cast<quint64>(static_cast<quint32>(layer)) * 0x9E3779B97F4A7C15ULL);
}

int rotationForDelta(const QPoint& delta)
{
    if (delta == QPoint(0, -1)) {
        return 0;
    }
    if (delta == QPoint(1, 0)) {
        return 1;
    }
    if (delta == QPoint(0, 1)) {
        return 2;
    }
    return 3;
}

Direction directionForDelta(const QPoint& delta)
{
    return directionFromRotation(rotationForDelta(delta));
}

struct PlannedItem {
    ItemKind kind = ItemKind::Rail;
    int rotationQuarters = 0;
    QPoint cell;
    int layer = 0;
};

// Replica of GridModel::occupiedLayerCells for items not inserted yet.
QVector<LayerCell> plannedOccupiedCells(const PlannedItem& item)
{
    QVector<QPoint> cells{item.cell};
    if (item.kind == ItemKind::BigDrum) {
        cells.push_back(item.cell + (item.rotationQuarters % 2 == 0 ? QPoint(0, 1) : QPoint(1, 0)));
    }
    QVector<LayerCell> layerCells;
    for (const QPoint& cell : cells) {
        layerCells.push_back({cell, item.layer});
        if (isPercussion(item.kind)) {
            layerCells.push_back({cell, item.layer + 1});
        }
    }
    return layerCells;
}

Item toItem(const PlannedItem& planned)
{
    return Item{0, planned.kind, planned.cell, planned.rotationQuarters, planned.layer};
}

struct SidePlan {
    bool ok = false;
    DropReason failReason = DropReason::SideConflict;
    QVector<PlannedItem> lasers;
    QVector<PlannedItem> pinwheels;
    QVector<QPair<PlannedItem, StepNote>> soundItems;
};

// One side of a rail while the notes of its step are being placed.
struct SideAllocation {
    QPoint outward;
    QVector<StepNote> notes;
    SidePlan plan;
};

struct PendingNote {
    StepNote note;
    int preferredSide = 0;
    DropReason failReason = DropReason::SideCapacity;
};

struct Slot {
    QPoint cell;
    int layer = 0;
    bool fitsBigDrum = false; // there is room outwards for the drum's second cell
};

// Which cells around a laser may take notes, from the tidiest to the fullest.
enum class SlotUse {
    Behind,         // the two levels behind the laser
    BehindAndAbove, // ... and the one on top of it
    All,            // ... and the cells on both sides of it
};

// Distributes notes over the slots of one link. Percussion prefers the L1 slots
// (it also occupies the layer above); Big drum doesn't fit on top of the laser,
// because its extension points outwards. Whatever doesn't fit stays in `queue`.
QVector<QPair<PlannedItem, StepNote>> assignNotesToSlots(
    QVector<Slot> slotList, QVector<StepNote>& queue, const QPoint& outward)
{
    QVector<QPair<PlannedItem, StepNote>> assigned;
    while (!slotList.isEmpty() && !queue.isEmpty()) {
        const Slot slot = slotList.takeFirst();

        int pick = -1;
        if (slot.layer == 0) {
            for (int i = 0; i < queue.size(); ++i) {
                if (!queue[i].percussion) {
                    pick = i;
                    break;
                }
            }
        } else {
            for (int i = 0; i < queue.size(); ++i) {
                if (queue[i].percussion && (queue[i].kind != ItemKind::BigDrum || slot.fitsBigDrum)) {
                    pick = i;
                    break;
                }
            }
        }
        if (pick < 0) {
            for (int i = 0; i < queue.size(); ++i) {
                if (queue[i].kind == ItemKind::BigDrum && !slot.fitsBigDrum) {
                    continue;
                }
                pick = i;
                break;
            }
        }
        if (pick < 0) {
            continue; // slot with no compatible note (only Big drum for the anchor)
        }

        const StepNote note = queue.takeAt(pick);
        PlannedItem item;
        item.layer = slot.layer;
        if (note.percussion) {
            item.kind = note.kind;
            if (note.kind == ItemKind::BigDrum) {
                if (outward.y() != 0) {
                    item.rotationQuarters = 0;
                    item.cell = outward.y() > 0 ? slot.cell : slot.cell + QPoint(0, -1);
                } else {
                    item.rotationQuarters = 1;
                    item.cell = outward.x() > 0 ? slot.cell : slot.cell + QPoint(-1, 0);
                }
            } else {
                item.rotationQuarters = 0;
                item.cell = slot.cell;
            }
            if (slot.layer == 0) {
                // percussion on L0 also occupies L1: invalidate the slot above
                slotList.erase(std::remove_if(slotList.begin(), slotList.end(), [&](const Slot& other) {
                                return other.cell == slot.cell && other.layer == 1;
                            }),
                    slotList.end());
            }
        } else {
            item.kind = note.kind;
            item.rotationQuarters = note.rotationQuarters;
            item.cell = slot.cell;
        }
        assigned.push_back({item, note});
    }
    return assigned;
}

struct PlacementContext {
    QSet<quint64> rails;                          // rail cells (L0)
    QHash<quint64, int> railPathIndex;            // packCell -> index in the path
    QSet<quint64> occupied;                       // packLayerCell
    QSet<quint64> soundCells;                     // packLayerCell
    QHash<quint64, int> pinwheelCellStep;         // packLayerCell (L0) -> simStep
    QHash<quint64, QPair<Item, int>> laserByCell; // packCell (L0) -> laser + simStep
};

// Placed lasers close enough to `cell` to play it or to reach it with their beam.
QVector<QPair<Item, int>> lasersAround(const PlacementContext& context, const QPoint& cell)
{
    QVector<QPair<Item, int>> lasers;
    for (const QPoint& delta : {QPoint(0, 0), QPoint(0, -1), QPoint(1, 0), QPoint(0, 1), QPoint(-1, 0),
             QPoint(0, -2), QPoint(2, 0), QPoint(0, 2), QPoint(-2, 0)}) {
        const auto it = context.laserByCell.constFind(packCell(cell + delta));
        if (it != context.laserByCell.constEnd()) {
            lasers.push_back(*it);
        }
    }
    return lasers;
}

bool isPlayedByPlacedLaser(const PlacementContext& context, const LayerCell& cell)
{
    for (const auto& laser : lasersAround(context, cell.cell)) {
        if (laserSoundTargetCells(laser.first).contains(cell)) {
            return true;
        }
    }
    return false;
}

bool slotIsFree(const PlacementContext& context, const QPoint& cell, int layer)
{
    return !context.occupied.contains(packLayerCell(cell, layer))
        && !(layer == 0 && context.rails.contains(packCell(cell)))
        && !isPlayedByPlacedLaser(context, {cell, layer});
}

// Allocates `notes` (order = priority) into the slots of one side of the rail.
// Preference: behind L0, behind L1, above the laser, beside the laser; a pinwheel
// only when the slots of the link are used up and chain depth is still available.
SidePlan planSide(
    const PlacementContext& context,
    const QPoint& rail,
    const QPoint& outward,
    const QVector<StepNote>& notes,
    SlotUse slotUse,
    int maxPinwheelDepth)
{
    SidePlan plan;
    QVector<StepNote> queue = notes;
    const int laserRotation = rotationForDelta(-outward);
    const QPoint tangent(outward.y(), outward.x());

    int link = 0;
    while (!queue.isEmpty()) {
        const QPoint laserCell = rail + outward * (3 * link + 1);
        const QPoint behindCell = rail + outward * (3 * link + 2);
        plan.lasers.push_back({ItemKind::Laser, laserRotation, laserCell, 0});

        QVector<Slot> slotList;
        slotList.push_back({behindCell, 0, true});
        slotList.push_back({behindCell, 1, true});
        if (slotUse != SlotUse::Behind && slotIsFree(context, laserCell, 1)) {
            slotList.push_back({laserCell, 1, false});
        }
        if (slotUse == SlotUse::All) {
            for (const QPoint& besideCell : {laserCell - tangent, laserCell + tangent}) {
                if (!slotIsFree(context, besideCell, 0)) {
                    continue; // nothing to stack on either
                }
                slotList.push_back({besideCell, 0, true});
                if (slotIsFree(context, besideCell, 1)) {
                    slotList.push_back({besideCell, 1, true});
                }
            }
        }

        // First try to empty the queue with this link's slots only. If a note is left
        // over, the "behind L0" slot must become a pinwheel, otherwise the next laser
        // in the chain never fires.
        QVector<StepNote> noChainQueue = queue;
        const auto noChainAssigned = assignNotesToSlots(slotList, noChainQueue, outward);
        if (noChainQueue.isEmpty()) {
            plan.soundItems += noChainAssigned;
            queue.clear();
            break;
        }
        if (link >= maxPinwheelDepth) {
            plan.failReason = DropReason::SideCapacity;
            return plan;
        }
        plan.pinwheels.push_back({ItemKind::Pinwheel, 0, behindCell, 0});
        slotList.removeFirst();
        plan.soundItems += assignNotesToSlots(slotList, queue, outward);
        ++link;
    }

    plan.ok = true;
    return plan;
}

// Checks whether a side plan fits the current state without collisions, early
// triggers or cross-step sound range.
bool planFits(const SidePlan& plan, const PlacementContext& context, int pathIdx, int simStep)
{
    QSet<quint64> planCells;
    auto cellsFree = [&](const QVector<LayerCell>& cells) {
        for (const LayerCell& cell : cells) {
            const quint64 key = packLayerCell(cell.cell, cell.layer);
            if (context.occupied.contains(key) || planCells.contains(key)) {
                return false;
            }
            if (cell.layer == 0 && context.rails.contains(packCell(cell.cell))) {
                return false;
            }
            planCells.insert(key);
        }
        return true;
    };

    for (const PlannedItem& laser : plan.lasers) {
        if (!cellsFree(plannedOccupiedCells(laser))) {
            return false;
        }
    }
    for (const PlannedItem& pin : plan.pinwheels) {
        if (!cellsFree(plannedOccupiedCells(pin))) {
            return false;
        }
    }
    for (const auto& pair : plan.soundItems) {
        if (!cellsFree(plannedOccupiedCells(pair.first))) {
            return false;
        }
    }

    // Beams: link 0 covers its own rail + the cell beyond; later links must not
    // cross any rail.
    for (int i = 0; i < plan.lasers.size(); ++i) {
        const QVector<LayerCell> beam = laserBeamCells(toItem(plan.lasers[i]));
        for (int beamIdx = 0; beamIdx < beam.size(); ++beamIdx) {
            const quint64 key = packCell(beam[beamIdx].cell);
            if (!context.rails.contains(key)) {
                continue;
            }
            const int railIdx = context.railPathIndex.value(key, -1);
            if (i == 0 && beamIdx == 0 && railIdx == pathIdx) {
                continue; // the step's own rail
            }
            if (i == 0 && beamIdx == 1 && railIdx == pathIdx + 1) {
                continue; // next cell of the path: the laser stays active
            }
            return false;
        }
    }

    // Sound range crossing between steps.
    for (const PlannedItem& planned : plan.lasers) {
        const Item laser = toItem(planned);
        for (const LayerCell& target : laserSoundTargetCells(laser)) {
            const quint64 key = packLayerCell(target.cell, target.layer);
            if (context.soundCells.contains(key)) {
                return false; // would play a mat of another step/side
            }
            const auto pinIt = context.pinwheelCellStep.constFind(key);
            if (pinIt != context.pinwheelCellStep.constEnd() && *pinIt != simStep) {
                return false; // would trigger another step's chain
            }
        }
        // A pinwheel fires every laser whose beam reaches it.
        for (const LayerCell& target : laserBeamCells(laser)) {
            const auto pinIt = context.pinwheelCellStep.constFind(packLayerCell(target.cell, target.layer));
            if (pinIt != context.pinwheelCellStep.constEnd() && *pinIt != simStep) {
                return false; // would be fired by another step's chain
            }
        }
    }
    for (const auto& pair : plan.soundItems) {
        for (const LayerCell& cell : plannedOccupiedCells(pair.first)) {
            if (isPlayedByPlacedLaser(context, cell)) {
                return false;
            }
        }
    }
    for (const PlannedItem& pin : plan.pinwheels) {
        const LayerCell pinCell{pin.cell, pin.layer};
        for (const auto& laser : lasersAround(context, pin.cell)) {
            if (laser.second != simStep
                && (laserSoundTargetCells(laser.first).contains(pinCell)
                    || laserBeamCells(laser.first).contains(pinCell))) {
                return false;
            }
        }
    }
    return true;
}

// A step with notes, and the sides of its rail that can take lasers.
struct StepTask {
    int pathIdx = 0;
    int stepKey = 0;
    QPoint rail;
    QVector<QPoint> freeSides;
    QVector<StepNote> notes;
    bool fillFirstSide = false; // otherwise the notes are split between two sides
    bool nextToNotes = false;   // the step before or after also has notes

    int simStep() const { return pathIdx - 1; }
};

// Where the notes of a step went.
struct StepPlacement {
    QVector<SideAllocation> sides;
    QVector<PendingNote> pending; // notes that did not fit

    int placedNotes() const
    {
        int count = 0;
        for (const SideAllocation& side : sides) {
            count += side.notes.size();
        }
        return count;
    }
    int pinwheels() const
    {
        int count = 0;
        for (const SideAllocation& side : sides) {
            count += side.plan.pinwheels.size();
        }
        return count;
    }
    bool canImprove() const { return !pending.isEmpty() || pinwheels() > 0; }
};

void addPlacement(const StepPlacement& placement, PlacementContext& context, int simStep)
{
    auto occupy = [&](const PlannedItem& planned) {
        for (const LayerCell& cell : plannedOccupiedCells(planned)) {
            context.occupied.insert(packLayerCell(cell.cell, cell.layer));
            if (isSoundItem(planned.kind)) {
                context.soundCells.insert(packLayerCell(cell.cell, cell.layer));
            }
        }
    };
    for (const SideAllocation& side : placement.sides) {
        for (const PlannedItem& laser : side.plan.lasers) {
            occupy(laser);
            context.laserByCell.insert(packCell(laser.cell), {toItem(laser), simStep});
        }
        for (const PlannedItem& pin : side.plan.pinwheels) {
            occupy(pin);
            context.pinwheelCellStep.insert(packLayerCell(pin.cell, pin.layer), simStep);
        }
        for (const auto& pair : side.plan.soundItems) {
            occupy(pair.first);
        }
    }
}

void removePlacement(const StepPlacement& placement, PlacementContext& context)
{
    auto release = [&](const PlannedItem& planned) {
        for (const LayerCell& cell : plannedOccupiedCells(planned)) {
            context.occupied.remove(packLayerCell(cell.cell, cell.layer));
            context.soundCells.remove(packLayerCell(cell.cell, cell.layer));
        }
    };
    for (const SideAllocation& side : placement.sides) {
        for (const PlannedItem& laser : side.plan.lasers) {
            release(laser);
            context.laserByCell.remove(packCell(laser.cell));
        }
        for (const PlannedItem& pin : side.plan.pinwheels) {
            release(pin);
            context.pinwheelCellStep.remove(packLayerCell(pin.cell, pin.layer));
        }
        for (const auto& pair : side.plan.soundItems) {
            release(pair.first);
        }
    }
}

// Finds a place for the notes in the given order, without adding them to the context.
StepPlacement placeNotesInOrder(
    const StepTask& task,
    const QVector<StepNote>& notes,
    const QVector<QPoint>& allowedSides,
    const PlacementContext& context,
    SlotUse slotUse,
    int maxPinwheelDepth)
{
    StepPlacement placement;
    for (const QPoint& outward : allowedSides) {
        placement.sides.push_back({outward, {}, {}});
    }
    QVector<SideAllocation>& sides = placement.sides;

    const bool oneSide = task.fillFirstSide || sides.size() == 1;
    const int firstCount = oneSide ? notes.size() : (notes.size() + 1) / 2;
    for (int i = 0; i < notes.size(); ++i) {
        placement.pending.push_back({notes[i], i < firstCount ? 0 : 1, DropReason::SideCapacity});
    }

    auto planWithNote = [&](PendingNote& pendingNote, const SideAllocation& side) {
        QVector<StepNote> sideNotes = side.notes;
        sideNotes.push_back(pendingNote.note);
        SidePlan plan = planSide(context, task.rail, side.outward, sideNotes, slotUse, maxPinwheelDepth);
        if (plan.ok && !planFits(plan, context, task.pathIdx, task.simStep())) {
            plan.ok = false;
            pendingNote.failReason = DropReason::SideConflict;
        }
        return plan;
    };
    // The preferred side goes first, but not when it takes more pinwheels than another.
    auto placeOnBestSide = [&](PendingNote& pendingNote) {
        int bestSide = -1;
        int bestCost = 0;
        SidePlan bestPlan;
        for (int i = 0; i < sides.size() && (bestSide < 0 || bestCost > 0); ++i) {
            const int sideIdx = (pendingNote.preferredSide + i) % sides.size();
            const SidePlan plan = planWithNote(pendingNote, sides[sideIdx]);
            const int cost = plan.pinwheels.size() - sides[sideIdx].plan.pinwheels.size();
            if (plan.ok && (bestSide < 0 || cost < bestCost)) {
                bestSide = sideIdx;
                bestCost = cost;
                bestPlan = plan;
            }
        }
        if (bestSide < 0) {
            return false;
        }
        sides[bestSide].notes.push_back(pendingNote.note);
        sides[bestSide].plan = bestPlan;
        return true;
    };

    // Each note changes the slots of the others (a Big drum fits above a mat where
    // it would not fit on the ground), so retry the rest while something fits.
    bool progress = true;
    while (progress && !placement.pending.isEmpty()) {
        progress = false;
        QVector<PendingNote> rest;
        for (PendingNote& pendingNote : placement.pending) {
            if (placeOnBestSide(pendingNote)) {
                progress = true;
            } else {
                rest.push_back(pendingNote);
            }
        }
        placement.pending = rest;
    }
    return placement;
}

StepPlacement placeNotes(
    const StepTask& task,
    const QVector<QPoint>& allowedSides,
    const PlacementContext& context,
    SlotUse slotUse,
    int maxPinwheelDepth)
{
    const StepPlacement placement
        = placeNotesInOrder(task, task.notes, allowedSides, context, slotUse, maxPinwheelDepth);
    if (!placement.canImprove()) {
        return placement;
    }

    // Percussion takes two levels, so it may only fit if it is spread out first.
    QVector<StepNote> percussionFirst = task.notes;
    std::stable_partition(percussionFirst.begin(), percussionFirst.end(),
        [](const StepNote& note) { return note.percussion; });
    const StepPlacement alternative
        = placeNotesInOrder(task, percussionFirst, allowedSides, context, slotUse, maxPinwheelDepth);
    const bool better = alternative.placedNotes() > placement.placedNotes()
        || (alternative.pending.isEmpty() && alternative.pinwheels() < placement.pinwheels());
    return better ? alternative : placement;
}

// Places every step, then revisits the ones that needed pinwheels or lost notes.
// Only then it is known which cells the steps around them left free.
class StepPlacer {
public:
    StepPlacer(const QVector<StepTask>& tasks, PlacementContext& context, int maxPinwheelDepth, int cyclicPathSize)
        : m_tasks(tasks)
        , m_context(context)
        , m_maxPinwheelDepth(maxPinwheelDepth)
        , m_cyclicPathSize(cyclicPathSize)
    {
        for (int i = 0; i < tasks.size(); ++i) {
            m_taskByPathIdx.insert(tasks[i].pathIdx, i);
        }
    }

    QVector<StepPlacement> run()
    {
        for (const StepTask& task : m_tasks) {
            const SlotUse slotUse = task.nextToNotes ? SlotUse::Behind : SlotUse::BehindAndAbove;
            const StepPlacement placement
                = placeNotes(task, task.freeSides, m_context, slotUse, m_maxPinwheelDepth);
            addPlacement(placement, m_context, task.simStep());
            m_placements.push_back(placement);
        }

        // A pinwheel that goes away can make room for another step.
        constexpr int kMaxRounds = 3;
        bool improved = true;
        for (int round = 0; round < kMaxRounds && improved; ++round) {
            improved = false;
            for (int i = 0; i < m_tasks.size(); ++i) {
                if (m_placements[i].canImprove() && tryReplacing(i, {}, QPoint())) {
                    improved = true;
                }
                if (m_placements[i].canImprove() && tryMovingNeighbors(i)) {
                    improved = true;
                }
            }
        }
        return m_placements;
    }

private:
    // Places a step again after moving the `neighbors` away from one side of the
    // track. Keeps the result only if it places more notes or takes fewer pinwheels.
    bool tryReplacing(int taskIdx, const QVector<int>& neighbors, const QPoint& sideToClear)
    {
        const QVector<int> changed = QVector<int>{taskIdx} + neighbors;
        QHash<int, StepPlacement> before;
        for (int i : changed) {
            before.insert(i, m_placements[i]);
            removePlacement(m_placements[i], m_context);
        }

        auto place = [&](int i, const QVector<QPoint>& allowedSides, SlotUse slotUse, int maxPinwheelDepth) {
            m_placements[i] = placeNotes(m_tasks[i], allowedSides, m_context, slotUse, maxPinwheelDepth);
            addPlacement(m_placements[i], m_context, m_tasks[i].simStep());
        };
        for (int i : neighbors) {
            QVector<QPoint> allowedSides = m_tasks[i].freeSides;
            allowedSides.removeAll(sideToClear);
            place(i, allowedSides, SlotUse::Behind, 0);
        }
        place(taskIdx, m_tasks[taskIdx].freeSides, SlotUse::All, m_maxPinwheelDepth);

        int notesGained = 0;
        int pinwheelsSaved = 0;
        bool neighborsKeepNotes = true;
        for (int i : changed) {
            notesGained += m_placements[i].placedNotes() - before[i].placedNotes();
            pinwheelsSaved += before[i].pinwheels() - m_placements[i].pinwheels();
            if (i != taskIdx && !m_placements[i].pending.isEmpty()) {
                neighborsKeepNotes = false;
            }
        }
        if (neighborsKeepNotes && (notesGained > 0 || (notesGained == 0 && pinwheelsSaved > 0))) {
            return true;
        }

        for (int i : changed) {
            removePlacement(m_placements[i], m_context);
        }
        for (int i : changed) {
            m_placements[i] = before[i];
            addPlacement(m_placements[i], m_context, m_tasks[i].simStep());
        }
        return false;
    }

    // The slots above and beside a laser are only free if the closest steps have no
    // laser on that side. Steps with few notes can do with the other side alone.
    bool tryMovingNeighbors(int taskIdx)
    {
        for (const QPoint& side : m_tasks[taskIdx].freeSides) {
            QVector<int> neighbors;
            for (int distance : {1, 2}) {
                const int countBefore = neighbors.size();
                for (int offset : {-distance, distance}) {
                    const int neighbor = taskAt(m_tasks[taskIdx].pathIdx + offset);
                    if (neighbor >= 0 && neighbor != taskIdx && canLeaveSide(neighbor, side)) {
                        neighbors.push_back(neighbor);
                    }
                }
                if (neighbors.size() > countBefore && tryReplacing(taskIdx, neighbors, side)) {
                    return true;
                }
            }
        }
        return false;
    }

    int taskAt(int pathIdx) const
    {
        if (m_cyclicPathSize > 0) {
            pathIdx = (pathIdx + m_cyclicPathSize) % m_cyclicPathSize;
        }
        return m_taskByPathIdx.value(pathIdx, -1);
    }

    bool canLeaveSide(int taskIdx, const QPoint& side) const
    {
        constexpr int kNotesBehindLaser = 2;
        const StepTask& task = m_tasks[taskIdx];
        if (task.notes.size() > kNotesBehindLaser || task.freeSides.size() < 2) {
            return false;
        }
        for (const SideAllocation& allocation : m_placements[taskIdx].sides) {
            if (allocation.outward == side) {
                return !allocation.notes.isEmpty();
            }
        }
        return false;
    }

    const QVector<StepTask>& m_tasks;
    PlacementContext& m_context;
    int m_maxPinwheelDepth = 0;
    int m_cyclicPathSize = 0; // 0 when the track is not a circuit
    QHash<int, int> m_taskByPathIdx;
    QVector<StepPlacement> m_placements;
};

QPoint travelDirection(const QVector<QPoint>& path, int idx)
{
    QPoint outgoing;
    if (idx < path.size() - 1) {
        outgoing = path[idx + 1] - path[idx];
    } else {
        outgoing = path[idx] - path[idx - 1];
    }
    if (idx == 0) {
        return outgoing;
    }
    const QPoint incoming = path[idx] - path[idx - 1];
    if (incoming != outgoing) {
        // corner: prefer the horizontal segment
        if (std::abs(incoming.x()) >= std::abs(incoming.y())) {
            return incoming;
        }
        if (std::abs(outgoing.x()) >= std::abs(outgoing.y())) {
            return outgoing;
        }
        return incoming;
    }
    return outgoing;
}

struct GeometryPlan {
    QVector<QPoint> path;
    bool cyclic = false;
    int period = 0;       // musical steps in the cycle (rectangle)
    int musicOffset = 0;  // musicStep(idx) = (idx + offset) % period
    int width = 0;
    int height = 0;
    int rows = 0;
    QString error;
    QVector<int> connectorCols;
    QSet<int> rowYs;
};

GeometryPlan buildLinearPath(const QuantizedSong& song)
{
    GeometryPlan plan;
    for (int x = -1; x <= song.lastStep; ++x) {
        plan.path.push_back(QPoint(x, 0));
    }
    plan.width = plan.path.size();
    plan.height = 1;
    plan.rows = 1;
    return plan;
}

GeometryPlan buildZigzagPath(const QuantizedSong& song, const ImportProfile& profile)
{
    GeometryPlan plan;
    const int nTiles = song.lastStep + 2;
    const int gap = std::max(3, profile.zigzagRowGap);
    const int conn = gap - 1;
    const double aspect = std::max(0.2, profile.zigzagAspect);

    double bestScore = -1.0;
    int bestW = 0;
    int bestRows = 0;
    for (int rows = 2; rows <= std::max(2, nTiles / 4); ++rows) {
        const int height = (rows - 1) * gap + 1;
        const int numer = nTiles - (rows - 1) * conn;
        if (numer <= 0) {
            continue;
        }
        const int wMin = (numer + rows - 1) / rows;
        const int wTarget = std::max(wMin, static_cast<int>(std::lround(aspect * height)));
        for (int w = std::max(wMin, wTarget - 15); w <= wTarget + 15; ++w) {
            const int total = rows * w + (rows - 1) * conn;
            if (total < nTiles) {
                continue;
            }
            const double score = std::abs(w - aspect * height) + 0.01 * (total - nTiles);
            if (bestScore < 0 || score < bestScore) {
                bestScore = score;
                bestW = w;
                bestRows = rows;
            }
        }
    }
    if (bestScore < 0) {
        // song too short to snake: linear path
        return buildLinearPath(song);
    }

    for (int r = 0; r < bestRows; ++r) {
        const int y = r * gap;
        if (r % 2 == 0) {
            for (int x = 0; x < bestW; ++x) {
                plan.path.push_back(QPoint(x, y));
            }
        } else {
            for (int x = bestW - 1; x >= 0; --x) {
                plan.path.push_back(QPoint(x, y));
            }
        }
        if (r < bestRows - 1) {
            const int xEnd = plan.path.last().x();
            for (int dy = 1; dy < gap; ++dy) {
                plan.path.push_back(QPoint(xEnd, y + dy));
            }
        }
    }
    plan.path = plan.path.mid(0, nTiles);
    plan.width = bestW;
    plan.height = (bestRows - 1) * gap + 1;
    plan.rows = bestRows;
    plan.connectorCols = {0, bestW - 1};
    for (int r = 0; r < bestRows; ++r) {
        plan.rowYs.insert(r * gap);
    }
    return plan;
}

GeometryPlan buildRectanglePath(const QuantizedSong& song, const ImportProfile& profile, QVector<DroppedNote>* dropped)
{
    GeometryPlan plan;
    int period = song.lastStep + 1;
    if (period % 2 != 0) {
        ++period; // the perimeter must be even
    }
    if (period < 12) {
        plan.error = QCoreApplication::translate("TrackGenerator", "The song is too short for a rectangular circuit (at least 12 steps).");
        return plan;
    }

    const int halfPerimeter = period / 2 + 2; // W + H
    const int wMin = 4;
    const int wMax = halfPerimeter - 4;
    if (wMax < wMin) {
        plan.error = QCoreApplication::translate("TrackGenerator", "The song is too short for a rectangular circuit.");
        return plan;
    }
    const double squareness = std::clamp(profile.rectSquareness, 0.0, 1.0);
    const int wSquare = halfPerimeter / 2;
    const int wTarget = std::clamp(
        static_cast<int>(std::lround(wSquare + (1.0 - squareness) * (wMax - wSquare))), wMin, wMax);

    auto cornerIndices = [&](int w) {
        const int h = halfPerimeter - w;
        return QVector<int>{0, w - 1, w + h - 2, 2 * w + h - 3};
    };
    auto cornerNoteCount = [&](int w, int offset) {
        int count = 0;
        for (int corner : cornerIndices(w)) {
            if (song.steps.contains((corner + offset) % period)) {
                ++count;
            }
        }
        return count;
    };

    int chosenW = -1;
    int chosenOffset = -1;
    for (int distance = 0; distance <= wMax - wMin && chosenW < 0; ++distance) {
        for (int w : {wTarget - distance, wTarget + distance}) {
            if (w < wMin || w > wMax) {
                continue;
            }
            for (int offset = 0; offset < period; ++offset) {
                if (cornerNoteCount(w, offset) == 0) {
                    chosenW = w;
                    chosenOffset = offset;
                    break;
                }
            }
            if (chosenW >= 0) {
                break;
            }
        }
    }
    if (chosenW < 0) {
        // fallback: minimize the notes on the corners and drop them
        int bestCount = INT_MAX;
        for (int offset = 0; offset < period; ++offset) {
            const int count = cornerNoteCount(wTarget, offset);
            if (count < bestCount) {
                bestCount = count;
                chosenOffset = offset;
            }
        }
        chosenW = wTarget;
        if (dropped) {
            for (int corner : cornerIndices(chosenW)) {
                const int step = (corner + chosenOffset) % period;
                for (const StepNote& note : song.steps.value(step)) {
                    dropped->push_back({step, note.midi, DropReason::RectangleCorner});
                }
            }
        }
    }

    const int w = chosenW;
    const int h = halfPerimeter - w;
    for (int x = 0; x < w; ++x) {
        plan.path.push_back(QPoint(x, 0));
    }
    for (int y = 1; y < h; ++y) {
        plan.path.push_back(QPoint(w - 1, y));
    }
    for (int x = w - 2; x >= 0; --x) {
        plan.path.push_back(QPoint(x, h - 1));
    }
    for (int y = h - 2; y >= 1; --y) {
        plan.path.push_back(QPoint(0, y));
    }

    plan.cyclic = true;
    plan.period = period;
    plan.musicOffset = chosenOffset;
    plan.width = w;
    plan.height = h;
    plan.rows = 2;
    return plan;
}

} // namespace

GenerationResult generateTrack(const QuantizedSong& song, const ImportProfile& profile)
{
    GenerationResult result;
    result.dropped = song.dropped;
    result.stats.totalNotes = song.totalNotes;

    if (song.steps.isEmpty()) {
        result.error = QCoreApplication::translate("TrackGenerator", "No notes selected to generate the track.");
        return result;
    }

    GeometryPlan geometry;
    switch (profile.geometry) {
    case TrackGeometry::Linear:
        geometry = buildLinearPath(song);
        break;
    case TrackGeometry::Zigzag:
        geometry = buildZigzagPath(song, profile);
        break;
    case TrackGeometry::Rectangular:
        geometry = buildRectanglePath(song, profile, &result.dropped);
        break;
    }
    if (!geometry.error.isEmpty()) {
        result.error = geometry.error;
        return result;
    }

    QSet<int> cornerDropSteps;
    if (geometry.cyclic) {
        for (const DroppedNote& note : result.dropped) {
            if (note.reason == DropReason::RectangleCorner) {
                cornerDropSteps.insert(note.step);
            }
        }
    }

    const QVector<QPoint>& path = geometry.path;
    PlacementContext context;
    QVector<Item> layoutItems;
    for (int i = 0; i < path.size(); ++i) {
        context.rails.insert(packCell(path[i]));
        context.railPathIndex.insert(packCell(path[i]), i);
        layoutItems.push_back(Item{0, ItemKind::Rail, path[i], 0, 0});
    }

    const int maxPinwheelDepth = std::max(0, profile.maxPinwheelDepth);

    auto stepKeyForPathIdx = [&](int pathIdx) {
        if (geometry.cyclic) {
            return (pathIdx + geometry.musicOffset) % geometry.period;
        }
        return pathIdx - 1;
    };
    auto stepHasNotes = [&](int stepKey) {
        if (geometry.cyclic) {
            stepKey = ((stepKey % geometry.period) + geometry.period) % geometry.period;
        }
        return song.steps.contains(stepKey);
    };

    QVector<StepTask> tasks;
    for (int pathIdx = 1; pathIdx < path.size(); ++pathIdx) {
        const int stepKey = stepKeyForPathIdx(pathIdx);
        if (!song.steps.contains(stepKey) || cornerDropSteps.contains(stepKey)) {
            continue;
        }

        const QPoint rail = path[pathIdx];
        const QPoint entry = rail - path[pathIdx - 1];
        const QPoint direction = travelDirection(path, pathIdx);
        const QVector<QPoint> normals = {
            QPoint(direction.y(), -direction.x()),
            QPoint(-direction.y(), direction.x()),
        };

        QVector<QPoint> candidates;
        switch (profile.geometry) {
        case TrackGeometry::Linear:
            candidates = {QPoint(0, 1), QPoint(0, -1)};
            break;
        case TrackGeometry::Rectangular: {
            // outer side of the perimeter; the inner one takes what doesn't fit there
            QPoint outward;
            if (rail.y() == 0) {
                outward = QPoint(0, -1);
            } else if (rail.x() == geometry.width - 1) {
                outward = QPoint(1, 0);
            } else if (rail.y() == geometry.height - 1) {
                outward = QPoint(0, 1);
            } else {
                outward = QPoint(-1, 0);
            }
            candidates = {outward, -outward};
            break;
        }
        case TrackGeometry::Zigzag: {
            candidates = normals;
            for (const QPoint& extra : {QPoint(0, -1), QPoint(0, 1), QPoint(1, 0), QPoint(-1, 0)}) {
                if (!candidates.contains(extra)) {
                    candidates.push_back(extra);
                }
            }
            break;
        }
        }

        auto sideOk = [&](const QPoint& outward) {
            if (outward == entry) {
                return false; // guaranteed head-on
            }
            if (context.rails.contains(packCell(rail + outward))) {
                return false; // the track itself takes the laser's cell (corners)
            }
            const QPoint beyond = rail - outward;
            const auto beyondIdx = context.railPathIndex.constFind(packCell(beyond));
            if (beyondIdx != context.railPathIndex.constEnd() && *beyondIdx != pathIdx + 1) {
                return false; // early trigger or re-trigger on another pass
            }
            return true;
        };

        QVector<QPoint> freeSides;
        for (const QPoint& candidate : candidates) {
            if (sideOk(candidate) && !freeSides.contains(candidate)) {
                freeSides.push_back(candidate);
            }
        }

        const QVector<StepNote> notes = song.steps.value(stepKey);
        if (freeSides.isEmpty()) {
            for (const StepNote& note : notes) {
                result.dropped.push_back({stepKey, note.midi, DropReason::NoFreeSide});
            }
            continue;
        }

        if (profile.geometry == TrackGeometry::Zigzag) {
            const bool onConnector = !geometry.rowYs.contains(rail.y());
            auto rank = [&](const QPoint& outward) {
                int score = 0;
                if (normals.contains(outward)) {
                    score += 10;
                }
                if (onConnector || geometry.connectorCols.contains(rail.x())) {
                    if (rail.x() == geometry.width - 1 && outward == QPoint(1, 0)) {
                        score += 5;
                    }
                    if (rail.x() == 0 && outward == QPoint(-1, 0)) {
                        score += 5;
                    }
                }
                return -score;
            };
            std::stable_sort(freeSides.begin(), freeSides.end(), [&](const QPoint& a, const QPoint& b) {
                return rank(a) < rank(b);
            });
        }

        StepTask task;
        task.pathIdx = pathIdx;
        task.stepKey = stepKey;
        task.rail = rail;
        task.freeSides = freeSides;
        task.notes = notes;
        task.fillFirstSide = profile.geometry == TrackGeometry::Rectangular;
        task.nextToNotes = stepHasNotes(stepKey - 1) || stepHasNotes(stepKey + 1);
        tasks.push_back(task);
    }

    // The sides of a rail never share cells or sound range, so side plans that fit
    // one by one also fit together.
    const QVector<StepPlacement> placements
        = StepPlacer(tasks, context, maxPinwheelDepth, geometry.cyclic ? path.size() : 0).run();

    QHash<quint64, int> expected; // packLayerCell of the anchor -> simStep
    for (int i = 0; i < tasks.size(); ++i) {
        for (const SideAllocation& side : placements[i].sides) {
            for (const PlannedItem& laser : side.plan.lasers) {
                layoutItems.push_back(toItem(laser));
            }
            for (const PlannedItem& pin : side.plan.pinwheels) {
                layoutItems.push_back(toItem(pin));
            }
            for (const auto& pair : side.plan.soundItems) {
                layoutItems.push_back(toItem(pair.first));
                expected.insert(packLayerCell(pair.first.cell, pair.first.layer), tasks[i].simStep());
            }
        }
        result.stats.placedNotes += placements[i].placedNotes();
        for (const PendingNote& pendingNote : placements[i].pending) {
            result.dropped.push_back({tasks[i].stepKey, pendingNote.note.midi, pendingNote.failReason});
        }
    }

    // Handcar at the start of the path.
    const QPoint cartCell = path.first();
    const QPoint firstDelta = path[1] - path[0];
    layoutItems.push_back(Item{0, ItemKind::Handcar, cartCell, 0, 0});

    result.layout.msPerTile = profile.msPerTile;
    result.layout.initialDirection = directionForDelta(firstDelta);
    result.layout.mapNorth = Direction::North;
    result.layout.items = layoutItems;

    // ---- structural validation + simulation faithful to the app ----
    GridModel model;
    QString buildError;
    if (!buildGridModelFromLayout(result.layout, &model, &buildError)) {
        result.error = QCoreApplication::translate("TrackGenerator", "Could not build the layout: %1").arg(buildError);
        return result;
    }

    const QVector<int> headOn = model.headOnLaserIds(result.layout.initialDirection);
    if (!headOn.isEmpty()) {
        result.warnings.push_back(
            QCoreApplication::translate("TrackGenerator", "%n laser(s) would be triggered head-on by the cart.", nullptr, headOn.size()));
    }

    QHash<quint64, int> hits;
    const LayoutSimulation::Result sim = LayoutSimulation::run(model, result.layout.initialDirection);
    if (!sim.error.isEmpty()) {
        result.error = QCoreApplication::translate("TrackGenerator", "Simulation failed: %1").arg(sim.error);
        return result;
    }
    int mismatches = 0;
    QStringList mismatchDetails;
    QHash<quint64, QPoint> anchorByKey;
    for (const Item& item : model.items()) {
        if (isSoundItem(item.kind)) {
            anchorByKey.insert(packLayerCell(item.anchor, item.layer), item.anchor);
        }
    }
    auto describeMismatch = [&](const QString& what, const QPoint& anchor, int layer, int step) {
        if (mismatchDetails.size() < 8) {
            mismatchDetails << QCoreApplication::translate("TrackGenerator", "%1 at (%2,%3) L%4 step %5")
                                   .arg(what)
                                   .arg(anchor.x())
                                   .arg(anchor.y())
                                   .arg(layer)
                                   .arg(step);
        }
    };
    for (const LayoutSimulation::Event& event : sim.events) {
        const Item* item = model.findItem(event.itemId);
        if (!item || !isSoundItem(item->kind)) {
            continue;
        }
        const quint64 key = packLayerCell(item->anchor, item->layer);
        const auto expectedIt = expected.constFind(key);
        if (expectedIt == expected.constEnd()) {
            ++mismatches;
            describeMismatch(QCoreApplication::translate("TrackGenerator", "unexpected trigger"), item->anchor, item->layer, event.step);
        } else if (*expectedIt != event.step) {
            ++mismatches;
            describeMismatch(QCoreApplication::translate("TrackGenerator", "wrong step (expected %1)").arg(*expectedIt),
                item->anchor, item->layer, event.step);
        } else if (hits.value(key, 0) > 0) {
            ++mismatches;
            describeMismatch(QCoreApplication::translate("TrackGenerator", "duplicate trigger"), item->anchor, item->layer, event.step);
        }
        hits[key] = hits.value(key, 0) + 1;
    }
    for (auto it = expected.constBegin(); it != expected.constEnd(); ++it) {
        if (!hits.contains(it.key())) {
            ++mismatches;
            describeMismatch(QCoreApplication::translate("TrackGenerator", "silent mat"), anchorByKey.value(it.key()), -1, it.value());
        }
    }
    result.stats.simulatedEvents = sim.events.size();
    if (mismatches > 0) {
        result.warnings.push_back(
            QCoreApplication::translate("TrackGenerator", "Simulation diverged on %1 trigger(s); review the track before using it. [%2]")
                .arg(mismatches)
                .arg(mismatchDetails.join("; ")));
    }
    if (geometry.cyclic && !sim.loopClosed) {
        result.warnings.push_back(QCoreApplication::translate("TrackGenerator", "The circuit did not close in the simulation."));
    }

    // ---- statistics ----
    result.stats.pathTiles = path.size();
    result.stats.width = geometry.width;
    result.stats.height = geometry.height;
    result.stats.rows = geometry.rows;
    result.stats.rails = path.size();
    for (const Item& item : result.layout.items) {
        if (item.kind == ItemKind::Laser) {
            ++result.stats.lasers;
        } else if (isMusicMat(item.kind)) {
            ++result.stats.mats;
        } else if (isPercussion(item.kind)) {
            ++result.stats.percussion;
        } else if (item.kind == ItemKind::Pinwheel) {
            ++result.stats.pinwheels;
        }
    }
    result.stats.durationSeconds = path.size() * profile.msPerTile / 1000.0;

    result.ok = true;
    return result;
}
