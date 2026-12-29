// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "BuildProgress.h"

#include <QtCore/QSet>

#include <algorithm>
#include <tuple>

namespace {

QRect footprint(const GridModel& model, const Item& item)
{
    QRect rect;
    for (const QPoint& cell : model.occupiedCells(item)) {
        rect |= QRect(cell, cell);
    }
    return rect;
}

} // namespace

void BuildCount::add(bool isBuilt)
{
    ++total;
    built += isBuilt ? 1 : 0;
}

bool BuildCount::isComplete() const
{
    return total > 0 && built == total;
}

BuildProgress buildProgress(const GridModel& model, int layer)
{
    BuildProgress progress;
    for (const Item& item : model.items()) {
        progress.bounds |= footprint(model, item);
    }
    progress.columns.resize(progress.bounds.width());
    progress.rows.resize(progress.bounds.height());

    for (const Item& item : model.items()) {
        progress.map.add(item.built);
        if (item.layer != layer) {
            continue;
        }
        progress.layer.add(item.built);
        // An item longer than a cell counts in every column and row it touches.
        const QRect cells = footprint(model, item).translated(-progress.bounds.topLeft());
        for (int column = cells.left(); column <= cells.right(); ++column) {
            progress.columns[column].add(item.built);
        }
        for (int row = cells.top(); row <= cells.bottom(); ++row) {
            progress.rows[row].add(item.built);
        }
    }
    return progress;
}

const Item* nextMissingItem(const GridModel& model, int layer, const QRect& from)
{
    QSet<LayerCell> besideBuilt;
    if (!from.isValid()) {
        for (const Item& item : model.items()) {
            if (!item.built) {
                continue;
            }
            for (const QPoint& cell : model.occupiedCells(item)) {
                for (int dx = -1; dx <= 1; ++dx) {
                    for (int dy = -1; dy <= 1; ++dy) {
                        besideBuilt.insert({cell + QPoint(dx, dy), item.layer});
                    }
                }
            }
        }
    }

    // Smaller is better.
    const auto rank = [&](const Item& item) {
        int distance = 0;
        if (from.isValid()) {
            distance = std::max({0, from.left() - item.anchor.x(), item.anchor.x() - from.right()})
                + std::max({0, from.top() - item.anchor.y(), item.anchor.y() - from.bottom()});
        } else {
            distance = besideBuilt.contains({item.anchor, item.layer}) ? 0 : 1;
        }
        return std::make_tuple(item.layer != layer, item.layer, distance, item.anchor.y(), item.anchor.x(),
                               item.kind == ItemKind::Handcar); // goes on top of its rail
    };

    const Item* next = nullptr;
    for (const Item& item : model.items()) {
        if (!item.built && (!next || rank(item) < rank(*next))) {
            next = &item;
        }
    }
    return next;
}
