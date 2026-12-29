// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "GridModel.h"

#include <QtCore/QRect>
#include <QtCore/QVector>

// How much of the map has already been placed in the game.

struct BuildCount {
    int built = 0;
    int total = 0;

    void add(bool isBuilt);
    bool isComplete() const; // false when there is nothing to build
};

struct BuildProgress {
    QRect bounds; // the cells in use on any layer; rows and columns count from here
    BuildCount map;
    BuildCount layer;
    // Of the same layer, from the first column and row of the bounds.
    QVector<BuildCount> columns;
    QVector<BuildCount> rows;
};

BuildProgress buildProgress(const GridModel& model, int layer);

// The item to place next: the closest one to an area of this layer (e.g. the last
// one marked) or, without an area, one beside what is already built. Goes on to
// the other layers, from the bottom, when this one is complete. Null if nothing is
// missing.
const Item* nextMissingItem(const GridModel& model, int layer, const QRect& from = {});
