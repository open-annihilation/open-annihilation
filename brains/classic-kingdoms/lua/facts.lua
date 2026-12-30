-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- What the computer player asks of a type or a weapon. Neither changes in a
-- match, so each is read once and kept.

local facts = {}

local type_calls = kingdoms.type
local weapon_calls = kingdoms.weapon

local kept_types = {}
local kept_weapons = {}

-- One type, by its number.
function facts.type(index)
    local kept = kept_types[index]
    if kept then
        return kept
    end
    local x, z = type_calls.footprint(index)
    kept = {
        index = index,
        name = type_calls.name(index),
        side = type_calls.side(index),
        traits = type_calls.traits(index),
        capabilities = type_calls.capabilities(index),
        specials = type_calls.specials(index),
        footprint_x = x,
        footprint_z = z,
        max_damage = type_calls.max_damage(index),
        sight = type_calls.sight(index),
        cost = type_calls.cost(index),
        build_distance = type_calls.build_distance(index),
        shallowest = type_calls.shallowest(index),
        structure = type_calls.structure(index),
        choices = type_calls.choices(index),
        has_menu = type_calls.has_menu(index),
        turn_rate = type_calls.turn_rate(index),
        road_scale = type_calls.road_scale(index),
        water_scale = type_calls.water_scale(index),
        on_sacred_site = type_calls.on_sacred_site(index),
    }
    kept_types[index] = kept
    return kept
end

-- The entries of a type's build menu, in the menu's order.
function facts.menu(type_row)
    local menu = type_row.menu
    if not menu then
        menu = type_calls.menu(type_row.index)
        type_row.menu = menu
    end
    return menu
end

-- The weapon a type carries in a slot, 0 to 2, or nil.
function facts.type_weapon(type_row, slot)
    local weapons = type_row.weapons
    if not weapons then
        weapons = {}
        for at = 0, 2 do
            weapons[at] = type_calls.weapon(type_row.index, at)
        end
        type_row.weapons = weapons
    end
    local index = weapons[slot]
    return index and facts.weapon(index)
end

-- One weapon, by its number.
function facts.weapon(index)
    local kept = kept_weapons[index]
    if kept then
        return kept
    end
    kept = {
        index = index,
        flags = weapon_calls.flags(index),
        range = weapon_calls.range(index),
        area = weapon_calls.area(index),
        damage = weapon_calls.damage(index),
        reload = weapon_calls.reload(index),
        melee = weapon_calls.melee(index),
        stones = weapon_calls.stones(index),
        freezes = weapon_calls.freezes(index),
        captures = weapon_calls.captures(index),
    }
    kept_weapons[index] = kept
    return kept
end

return facts
