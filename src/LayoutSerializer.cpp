// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "LayoutSerializer.h"

#include "GridModel.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QFile>
#include <QtCore/QIODevice>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonParseError>
#include <QtCore/QJsonValue>
#include <QtCore/QSaveFile>
#include <QtCore/QUrl>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

// Far beyond the size of any real track.
constexpr int kMinCoordinate = -32768;
constexpr int kMaxCoordinate = 32767;
// Layers have no practical limit; this only leaves room for "layer + 1" in int.
constexpr int kMaxLayer = std::numeric_limits<int>::max() / 2;

// Leaves room for adding to it.
constexpr int kMaxOwnedCount = std::numeric_limits<int>::max() / 2;

// Reads a whole number within [minimum, maximum].
bool readBoundedInt(const QJsonValue& value, int minimum, int maximum, int* out)
{
    const double number = value.toDouble();
    if (!value.isDouble() || number != std::floor(number) || number < minimum || number > maximum) {
        return false;
    }
    *out = static_cast<int>(number);
    return true;
}

QString openableFileName(const QString& pathOrUrl)
{
    if (!pathOrUrl.contains(QLatin1String("://"))) {
        return pathOrUrl;
    }
    const QUrl url(pathOrUrl);
    if (url.scheme() == QLatin1String("file")) {
        return url.toLocalFile();
    }
    if (url.scheme() == QLatin1String("content") || url.scheme() == QLatin1String("assets")) {
        return url.toString(QUrl::FullyEncoded);
    }
    return pathOrUrl;
}

} // namespace

QJsonObject layoutToJson(const TrackLayout& layout)
{
    QJsonObject root;
    root["format"] = "pktracks-layout";
    root["formatVersion"] = 1;
    root["msPerTile"] = layout.msPerTile;
    root["initialDirection"] = directionName(layout.initialDirection);
    root["mapNorth"] = directionName(layout.mapNorth);

    QJsonArray items;
    for (const Item& item : layout.items) {
        QJsonObject object;
        object["kind"] = itemKindKey(item.kind);
        object["rotationQuarters"] = item.rotationQuarters;
        QJsonObject anchor;
        anchor["col"] = item.anchor.x();
        anchor["row"] = item.anchor.y();
        object["anchor"] = anchor;
        if (item.layer != 0) {
            object["layer"] = item.layer;
        }
        if (item.built) {
            object["built"] = true;
        }
        items.push_back(object);
    }
    root["items"] = items;

    QJsonObject ownedItems;
    for (auto it = layout.ownedItems.cbegin(); it != layout.ownedItems.cend(); ++it) {
        if (it.value() > 0) {
            ownedItems[itemKindKey(it.key())] = it.value();
        }
    }
    if (!ownedItems.isEmpty()) {
        root["ownedItems"] = ownedItems;
    }
    return root;
}

bool layoutFromJson(const QJsonObject& root, TrackLayout* layout, QString* error)
{
    if (root.value("format").toString() != "pktracks-layout") {
        if (error) {
            *error = QCoreApplication::translate("LayoutSerializer", "This file is not a valid track layout.");
        }
        return false;
    }
    if (root.value("formatVersion").toInt() != 1) {
        if (error) {
            *error = QCoreApplication::translate("LayoutSerializer", "Unsupported layout format version.");
        }
        return false;
    }
    if (!root.value("items").isArray()) {
        if (error) {
            *error = QCoreApplication::translate("LayoutSerializer", "The layout does not contain an item list.");
        }
        return false;
    }

    TrackLayout parsed;
    const QJsonArray items = root.value("items").toArray();
    for (const QJsonValue& value : items) {
        if (!value.isObject()) {
            if (error) {
                *error = QCoreApplication::translate("LayoutSerializer", "An item entry is not an object.");
            }
            return false;
        }
        const QJsonObject object = value.toObject();
        const auto kind = itemKindFromKey(object.value("kind").toString());
        if (!kind.has_value()) {
            if (error) {
                *error = QCoreApplication::translate("LayoutSerializer", "The layout contains an unknown item kind.");
            }
            return false;
        }
        const QJsonObject anchor = object.value("anchor").toObject();
        int col = 0;
        int row = 0;
        if (!readBoundedInt(anchor.value("col"), kMinCoordinate, kMaxCoordinate, &col)
            || !readBoundedInt(anchor.value("row"), kMinCoordinate, kMaxCoordinate, &row)) {
            if (error) {
                *error = QCoreApplication::translate("LayoutSerializer", "An item has a missing or out-of-range position.");
            }
            return false;
        }
        int layer = 0; // omitted for the ground layer
        if (object.contains("layer") && !readBoundedInt(object.value("layer"), 0, kMaxLayer, &layer)) {
            if (error) {
                *error = QCoreApplication::translate("LayoutSerializer", "An item has an out-of-range layer.");
            }
            return false;
        }
        parsed.items.push_back(Item{
            0,
            *kind,
            QPoint(col, row),
            normalizedRotationQuarters(object.value("rotationQuarters").toInt()),
            layer,
            object.value("built").toBool(),
        });
    }

    const QJsonObject ownedItems = root.value("ownedItems").toObject();
    for (auto it = ownedItems.constBegin(); it != ownedItems.constEnd(); ++it) {
        const auto kind = itemKindFromKey(it.key());
        int count = 0;
        if (!kind.has_value() || !readBoundedInt(it.value(), 0, kMaxOwnedCount, &count)) {
            if (error) {
                *error = QCoreApplication::translate("LayoutSerializer", "The inventory has an unknown item or an invalid quantity.");
            }
            return false;
        }
        parsed.ownedItems.insert(*kind, count);
    }

    parsed.msPerTile = std::clamp(root.value("msPerTile").toInt(kDefaultMsPerTile), kMinMsPerTile, kMaxMsPerTile);
    const auto direction = directionFromName(root.value("initialDirection").toString("North"));
    parsed.initialDirection = direction.value_or(Direction::North);
    const auto mapNorth = directionFromName(root.value("mapNorth").toString("North"));
    parsed.mapNorth = mapNorth.value_or(Direction::North);

    *layout = parsed;
    return true;
}

bool buildGridModelFromLayout(const TrackLayout& layout, GridModel* model, QString* error)
{
    GridModel nextModel;
    QVector<int> builtIds;
    auto addParsed = [&](bool handcars) {
        for (const Item& item : layout.items) {
            if ((item.kind == ItemKind::Handcar) != handcars) {
                continue;
            }
            int newId = 0;
            QString reason;
            if (!nextModel.addItem(item.kind, item.anchor, item.layer, item.rotationQuarters, &newId, &reason)) {
                if (error) {
                    *error = QCoreApplication::translate("LayoutSerializer", "Invalid item placement for %1: %2").arg(itemDisplayName(item.kind), reason);
                }
                return false;
            }
            if (item.built) {
                builtIds.push_back(newId);
            }
        }
        return true;
    };

    if (!addParsed(false) || !addParsed(true)) {
        return false;
    }
    nextModel.setBuilt(builtIds, true);

    nextModel.setDirty(false);
    *model = nextModel;
    return true;
}

bool saveLayoutFile(const TrackLayout& layout, const QString& path, QString* error)
{
    const QString openName = openableFileName(path);
    QSaveFile file(openName);
    if (!file.open(QIODevice::WriteOnly)) {
        // content:// does not always accept QSaveFile; try plain QFile.
        QFile fallback(openName);
        if (!fallback.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            if (error) {
                *error = QCoreApplication::translate("LayoutSerializer", "Could not open the file for writing.");
            }
            return false;
        }
        if (fallback.write(QJsonDocument(layoutToJson(layout)).toJson(QJsonDocument::Indented)) < 0) {
            if (error) {
                *error = QCoreApplication::translate("LayoutSerializer", "Could not save the file.");
            }
            return false;
        }
        return true;
    }
    file.write(QJsonDocument(layoutToJson(layout)).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error) {
            *error = QCoreApplication::translate("LayoutSerializer", "Could not save the file.");
        }
        return false;
    }
    return true;
}

bool loadLayoutFile(const QString& path, TrackLayout* layout, QString* error)
{
    QFile file(openableFileName(path));
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QCoreApplication::translate("LayoutSerializer", "Could not open the file.");
        }
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) {
            *error = QCoreApplication::translate("LayoutSerializer", "The file is not valid JSON.");
        }
        return false;
    }

    return layoutFromJson(document.object(), layout, error);
}
