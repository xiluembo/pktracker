// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "GridModel.h"

#include <QtCore/QString>
#include <QtCore/QVector>

#include <functional>
#include <optional>

namespace LayoutSimulation {

// Next rail cell, following the same rules as the planner's playback
// (preference: initial direction, straight ahead, N/E/S/W order, same layer first).
std::optional<LayerCell> nextRailCell(
    const GridModel& model,
    const LayerCell& current,
    const std::optional<LayerCell>& previous,
    Direction initialDirection);

// The way the cart faces: towards its next cell, so that it already points around
// a curve, or straight ahead when the track ends. Without a next cell at the start,
// it is the initial direction.
Direction cartDirection(
    const GridModel& model,
    const LayerCell& current,
    const std::optional<LayerCell>& previous,
    Direction initialDirection);

// Fires the lasers activated by the cart's cell, remembering which lasers are
// already active (rising edge) and chaining through pinwheels. Every sound item
// played is passed to the callback.
void triggerLasersForCart(
    const GridModel& model,
    const LayerCell& cartCell,
    QVector<int>& activeLaserIds,
    const std::function<void(const Item&)>& onSoundItem);

struct Event {
    int step = 0; // -1 = fired on the starting cell, before the first move
    int itemId = 0;
};

struct Result {
    QVector<Event> events;
    QVector<LayerCell> cartCells; // visited cells, including the starting one
    int stepsTaken = 0;
    bool endedAtDeadEnd = false;
    bool loopClosed = false;
    QString error;
};

// Full simulation starting at the handcar. Stops at a dead end, when a loop
// closes (same cell + same previous cell) or at maxSteps.
Result run(const GridModel& model, Direction initialDirection, int maxSteps = 200000);

} // namespace LayoutSimulation
