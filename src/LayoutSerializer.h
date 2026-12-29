// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "AppConstants.h"
#include "ItemTypes.h"
#include "Materials.h"

#include <QtCore/QJsonObject>
#include <QtCore/QString>
#include <QtCore/QVector>

class GridModel;

struct TrackLayout {
    int msPerTile = kDefaultMsPerTile;
    Direction initialDirection = Direction::North;
    Direction mapNorth = Direction::North;
    QVector<Item> items;
    ItemCounts ownedItems; // by the player, placed or not
};

QJsonObject layoutToJson(const TrackLayout& layout);
bool layoutFromJson(const QJsonObject& root, TrackLayout* layout, QString* error);

// Rebuilds a GridModel, validating every item (handcars last).
bool buildGridModelFromLayout(const TrackLayout& layout, GridModel* model, QString* error);

bool saveLayoutFile(const TrackLayout& layout, const QString& path, QString* error);
bool loadLayoutFile(const QString& path, TrackLayout* layout, QString* error);
