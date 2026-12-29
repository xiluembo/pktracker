// Copyright (C) 2026 Push X! <pushx.br@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "Materials.h"

#include "GridModel.h"

#include <QtCore/QCoreApplication>

#include <algorithm>

namespace {

QVector<MaterialAmount> toAmounts(const QMap<Material, int>& totals)
{
    QVector<MaterialAmount> amounts;
    for (auto it = totals.cbegin(); it != totals.cend(); ++it) {
        amounts.push_back({it.key(), it.value()});
    }
    return amounts;
}

} // namespace

QString materialDisplayName(Material material)
{
    switch (material) {
    case Material::IronIngot:
        return QCoreApplication::translate("Materials", "Iron ingot");
    case Material::CopperIngot:
        return QCoreApplication::translate("Materials", "Copper ingot");
    case Material::Stone:
        return QCoreApplication::translate("Materials", "Stone");
    case Material::Pokemetal:
        return QCoreApplication::translate("Materials", "Pokémetal");
    case Material::RarePokemetal:
        return QCoreApplication::translate("Materials", "Rare Pokémetal");
    case Material::GlowingStone:
        return QCoreApplication::translate("Materials", "Glowing stone");
    case Material::SturdyStick:
        return QCoreApplication::translate("Materials", "Sturdy stick");
    case Material::VineRope:
        return QCoreApplication::translate("Materials", "Vine rope");
    case Material::Wastepaper:
        return QCoreApplication::translate("Materials", "Wastepaper");
    }
    return {};
}

std::optional<CraftingRecipe> craftingRecipe(ItemKind kind)
{
    switch (kind) {
    case ItemKind::MusicLowDo:
    case ItemKind::MusicRe:
    case ItemKind::MusicMi:
    case ItemKind::MusicFa:
    case ItemKind::MusicSol:
    case ItemKind::MusicLa:
    case ItemKind::MusicTi:
    case ItemKind::MusicHighDo:
        return CraftingRecipe{1, {{Material::Pokemetal, 1}, {Material::GlowingStone, 1}}};
    case ItemKind::BooBox:
        return std::nullopt;
    case ItemKind::BigDrum:
        return CraftingRecipe{1, {{Material::Pokemetal, 1}, {Material::IronIngot, 1}}};
    case ItemKind::Rail:
        return CraftingRecipe{10, {{Material::IronIngot, 1}, {Material::Stone, 1}}};
    case ItemKind::Handcar:
        return CraftingRecipe{1, {{Material::CopperIngot, 2}}};
    case ItemKind::Laser:
        return CraftingRecipe{1, {{Material::Pokemetal, 1}, {Material::IronIngot, 1}}};
    case ItemKind::Pinwheel:
        return CraftingRecipe{1, {{Material::SturdyStick, 1}, {Material::VineRope, 1}, {Material::Wastepaper, 1}}};
    }
    return std::nullopt;
}

MaterialAmount printingCost(ItemKind kind)
{
    switch (kind) {
    case ItemKind::MusicLowDo:
    case ItemKind::MusicRe:
    case ItemKind::MusicMi:
    case ItemKind::MusicFa:
    case ItemKind::MusicSol:
    case ItemKind::MusicLa:
    case ItemKind::MusicTi:
    case ItemKind::MusicHighDo:
    case ItemKind::BigDrum:
        return {Material::Pokemetal, 10};
    case ItemKind::BooBox:
        return {Material::RarePokemetal, 5};
    case ItemKind::Rail:
        return {Material::Pokemetal, 1};
    case ItemKind::Handcar:
        return {Material::Pokemetal, 2};
    case ItemKind::Laser:
        return {Material::RarePokemetal, 2};
    case ItemKind::Pinwheel:
        return {Material::Pokemetal, 4};
    }
    return {Material::Pokemetal, 0};
}

ItemCounts builtCounts(const GridModel& model)
{
    ItemCounts counts;
    for (const Item& item : model.items()) {
        if (item.built) {
            ++counts[item.kind];
        }
    }
    return counts;
}

int ItemNeed::missing() const
{
    return std::max(0, toPlace - inInventory);
}

QVector<ItemNeed> itemNeeds(const GridModel& model, const ItemCounts& owned)
{
    ItemCounts toPlace;
    for (const Item& item : model.items()) {
        toPlace[item.kind] += item.built ? 0 : 1; // also lists the kinds that are complete
    }
    const ItemCounts built = builtCounts(model);

    QVector<ItemNeed> needs;
    for (auto it = toPlace.cbegin(); it != toPlace.cend(); ++it) {
        needs.push_back({it.key(), it.value(), std::max(0, owned.value(it.key()) - built.value(it.key()))});
    }
    return needs;
}

QVector<MaterialAmount> craftingMaterials(const QVector<ItemNeed>& needs)
{
    QMap<Material, int> totals;
    for (const ItemNeed& need : needs) {
        const auto recipe = craftingRecipe(need.kind);
        if (need.missing() == 0 || !recipe.has_value()) {
            continue;
        }
        const int craftings = (need.missing() + recipe->makes - 1) / recipe->makes;
        for (const MaterialAmount& amount : recipe->materials) {
            totals[amount.material] += amount.quantity * craftings;
        }
    }
    return toAmounts(totals);
}

QVector<MaterialAmount> printingMaterials(const QVector<ItemNeed>& needs)
{
    QMap<Material, int> totals;
    for (const ItemNeed& need : needs) {
        if (need.missing() > 0) {
            const MaterialAmount cost = printingCost(need.kind);
            totals[cost.material] += cost.quantity * need.missing();
        }
    }
    return toAmounts(totals);
}
