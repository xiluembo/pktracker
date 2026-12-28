// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "ItemTypes.h"

#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtCore/QVector>

#include <optional>

class GridModel;

// What the player has and what it takes to get the rest, by crafting or with
// the 3D printer of the game.

using ItemCounts = QMap<ItemKind, int>;

constexpr int kMaxInventoryCount = 99999;

enum class Material {
    IronIngot,
    CopperIngot,
    Stone,
    Pokemetal,
    RarePokemetal,
    GlowingStone,
    SturdyStick,
    VineRope,
    Wastepaper,
};

struct MaterialAmount {
    Material material;
    int quantity = 0;
};

struct CraftingRecipe {
    int makes = 1; // items out of one crafting
    QVector<MaterialAmount> materials;
};

QString materialDisplayName(Material material);
std::optional<CraftingRecipe> craftingRecipe(ItemKind kind); // none if it can only be found or printed
MaterialAmount printingCost(ItemKind kind); // of a single item

ItemCounts builtCounts(const GridModel& model);

struct ItemNeed {
    ItemKind kind;
    int toPlace = 0;
    int inInventory = 0;

    int missing() const;
};

// One entry for each kind on the map. "owned" also counts the items already
// placed, so that marks can come and go without the inventory losing count.
QVector<ItemNeed> itemNeeds(const GridModel& model, const ItemCounts& owned);

// Materials for everything missing, without repeats.
QVector<MaterialAmount> craftingMaterials(const QVector<ItemNeed>& needs); // leaves out what has no recipe
QVector<MaterialAmount> printingMaterials(const QVector<ItemNeed>& needs);
