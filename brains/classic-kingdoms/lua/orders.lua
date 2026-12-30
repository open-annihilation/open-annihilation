-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The orders of a builder squad's members: patrols around the squad, a walk
-- away from danger, and a builder's next building.

local facts = require("facts")
local knowledge = require("knowledge")
local numbers = require("numbers")
local picture = require("picture")
local place = require("place")
local rules = require("rules")
local squads = require("squads")
local units = require("units")

local orders = {}

local unit = kingdoms.unit
local seat = kingdoms.seat
local map = kingdoms.map
local order = kingdoms.order
local squad = kingdoms.squad
local weapon_calls = kingdoms.weapon
local draw = numbers.draw
local i32 = numbers.i32
local divide = numbers.divide
local apart = numbers.apart

local command_move = 2
local command_patrol = 9
local command_build = 14

local full_turn = 0x10000
local scatter_attempts = 20
local scatter_goal = 16
-- For a squad that stands nowhere. Only a squad's own live members ask, so a
-- squad that asks stands somewhere, and no match comes to this.
local far_radius = 320
local least_radius = 160
local rarely = 50
local apart_enough = 10000
local good_pace = 0.7
local slow_pace = 0.7 * 0.3333333333333333
local dear = 500.0
local dear_scale = f32.from_bits(0x3B5A740E):tonumber()

-- A point a drawn distance from another one, in a drawn direction.
local function offset(x, z, distance, heading)
    local reach = fixed.raw(i32(distance << 16))
    return i32(x - geometry.sine_scaled(heading, reach):raw()),
        i32(z - geometry.cosine_scaled(heading, reach):raw())
end

-- The whole world units between two points, by their differences.
local function length(dx, dy, dz)
    dx, dy, dz = i32(dx), i32(dy), i32(dz)
    local squares = dz * 1.0 * dz + dy * 1.0 * dy + dx * 1.0 * dx
    return numbers.i16(numbers.truncate(math.sqrt(squares)) >> 16)
end

-- The cell of a unit's own footprint around a point.
local function own_cell(point, footprint)
    return i32(point - (footprint << 19) + 0x80000) // 0x100000
end

local function stands_free(slot, x, z)
    local across, down = unit.footprint(slot)
    return map.fits(
        unit.type(slot), slot, numbers.i16(own_cell(x, across)), numbers.i16(own_cell(z, down)), true
    )
end

-- Where the squad stands, or the middle of the seat's units.
local function origin_of(number)
    local x, _, z = squads.position(number)
    if x then
        return x, z
    end
    local at_x, _, at_z = picture.middle()
    return at_x, at_z
end

local function drop_if_busy(slot)
    local _, marks = unit.order(slot)
    if marks and marks & rules.order_busy ~= 0 then
        order.drop(slot)
    end
end

-- Walks a unit away from the enemies around its squad: of twenty drawn
-- points, the one whose nearest enemy is farthest.
--
-- With enemies near, the first point stays chosen when no legal point is
-- farther than nothing, and it is not looked at again for being legal.
function orders.scatter(number, slot)
    local x, z = origin_of(number)
    local y = unit.y(slot)
    local reach = squads.radius(number, 0) or far_radius
    local flies = facts.type(unit.type(slot)).traits & rules.can_fly ~= 0
    local points_x, points_z, legal = {}, {}, {}
    local first
    for at = 1, scatter_attempts do
        local distance = draw(reach)
        local heading = draw(full_turn)
        points_x[at], points_z[at] = offset(x, z, distance, heading)
        legal[at] = flies or stands_free(slot, points_x[at], points_z[at])
        if legal[at] and not first then
            first = at
        end
    end
    if not first then
        return
    end
    local near = picture.enemies_near(x, z, reach)
    local chosen = 1
    if #near == 0 then
        chosen = first
    else
        local best = 0
        for at = 1, scatter_attempts do
            if legal[at] then
                local nearest = 0x7FFFFFFF
                for index = 1, #near do
                    local other = near[index]
                    local distance =
                        apart(points_x[at], points_z[at], unit.x(other), unit.z(other))
                    if distance < nearest then
                        nearest = distance
                    end
                end
                if nearest > best then
                    best, chosen = nearest, at
                end
            end
        end
    end
    local to_x, to_z = points_x[chosen], points_z[chosen]
    local script = order.choose(command_move, slot, to_x, y, to_z)
    if script == 0 then
        return
    end
    order.issue(script, false, slot, to_x, y, to_z, scatter_goal, 0)
    if not flies then
        return
    end
    local distance = (draw(5) + 4) << 4
    local heading = draw(full_turn)
    local on_x, on_z = offset(to_x, to_z, distance, heading)
    script = order.choose(command_patrol, slot, on_x, y, on_z)
    if script ~= 0 then
        order.issue(script, true, slot, on_x, y, on_z, 0, 0)
    end
end

-- The spacing a member patrols its squad at.
local function patrol_spacing(row, danger, carries)
    local flies = row.traits & rules.can_fly ~= 0
    if row.capabilities & rules.commander ~= 0 then
        if not danger then
            return 3
        end
        return flies and 1 or 2
    end
    if row.traits & rules.builder ~= 0 then
        return 2
    end
    if flies then
        return 0
    end
    return danger and carries and 0 or 1
end

-- The enemies near the squad which the unit's first weapon can hurt.
local function worth_attacking(number, slot, weapon, x, z, reach)
    local near = picture.enemies_near(x, z, reach)
    local kept = {}
    for index = 1, #near do
        local other = near[index]
        local flags = unit.flags(other)
        if units.live(other) and flags & rules.unit_passed == 0 and
            unit.activity(other) & rules.hidden == 0 and
            not (weapon.melee and flags & rules.unit_class ~= rules.class_ground) and
            weapon_calls.damage_to(weapon.index, other) > 0 then
            kept[#kept + 1] = other
        end
    end
    return kept
end

-- Whether the unit's order, or the unit itself, is already at one of the
-- enemies. Then the unit mostly keeps what it does.
local function already_there(slot, enemies, reach)
    local _, marks, target, order_x, order_z = unit.order(slot)
    local x, z = unit.x(slot), unit.z(slot)
    for index = 1, #enemies do
        local other = enemies[index]
        if marks and marks & rules.order_at_unit ~= 0 and target == other then
            return true
        end
        local other_x, other_z = unit.x(other), unit.z(other)
        if marks and marks & rules.order_at_point ~= 0 and
            length(order_x - other_x, 0, order_z - other_z) <= reach then
            return true
        end
        if length(x - other_x, 0, z - other_z) <= reach then
            return true
        end
    end
    return false
end

-- Sends a member between two drawn points around its squad, close to an enemy
-- when there is danger and the member can hurt one.
function orders.patrol(number, slot, danger)
    local _, marks = unit.order(slot)
    local free = marks == nil or marks & rules.order_droppable ~= 0
    local carries = unit.flags(slot) & rules.unit_armed ~= 0
    local fights = danger and carries
    if not fights and not free and draw(rarely) ~= 0 then
        return
    end
    local row = facts.type(unit.type(slot))
    local x, z = origin_of(number)
    local y = unit.y(slot)
    local flies = row.traits & rules.can_fly ~= 0
    local reach = squads.radius(number, patrol_spacing(row, danger, carries)) or far_radius
    if unit.health(slot) & 0xFFFFFFFF < row.max_damage >> 2 then
        reach = divide(reach, 5)
        if reach < least_radius then
            reach = least_radius
        end
    end

    local enemies = {}
    local weapon, engage
    if fights then
        weapon = facts.weapon(unit.weapon(slot, 0))
        engage = row.sight > weapon.range and row.sight or weapon.range
        enemies = worth_attacking(number, slot, weapon, x, z, i32(engage + reach))
        if not free then
            if #enemies == 0 then
                if draw(rarely) ~= 0 then
                    return
                end
            elseif already_there(slot, enemies, engage) and draw(rarely) ~= 0 then
                return
            end
        end
    end

    local limit_x, limit_z = map.size()
    limit_x, limit_z = i32(limit_x << 16), i32(limit_z << 16)
    local points = {}
    for point = 1, 2 do
        local at_enemy = point == 1 and #enemies > 0
        local limit = 10
        if at_enemy then
            limit = free and 30 or 20
        end
        local counter, accepted = 0, false
        repeat
            counter = counter + 1
            local to_x, to_z
            local to_y = y
            local legal = true
            if at_enemy and counter < 20 then
                local span = counter >= 10 and engage or weapon.range
                local distance = draw(span)
                local heading = draw(full_turn)
                local other = enemies[draw(#enemies) + 1]
                to_y = unit.y(other)
                to_x, to_z = offset(unit.x(other), unit.z(other), distance, heading)
                legal = length(to_x - x, to_y - y, to_z - z) <= i32(engage + reach)
            else
                local distance = draw(divide(reach, 2)) + draw(reach)
                local heading = draw(full_turn)
                to_x, to_z = offset(x, z, distance, heading)
            end
            if legal and to_x >= 0 and to_x < limit_x and to_z >= 0 and to_z < limit_z and
                (flies or stands_free(slot, to_x, to_z)) and
                (point == 1 or apart(points[1].x, points[1].z, to_x, to_z) >= apart_enough) then
                points[point] = { x = to_x, y = to_y, z = to_z }
                accepted = true
            end
        until accepted or counter >= limit
        if not accepted then
            return
        end
    end
    local there, back = points[1], points[2]
    local home = order.choose(command_move, slot, x, y, z)
    local out = order.choose(command_move, slot, there.x, there.y, there.z)
    if home == 0 or out == 0 then
        return
    end
    -- A flyer already in reach of the squad does not return to it first.
    if flies and length(unit.x(slot) - x, 0, unit.z(slot) - z) <= reach then
        order.issue(out, false, slot, there.x, there.y, there.z, 0, -1)
    else
        order.issue(home, false, slot, x, y, z, reach, 0)
        order.issue(out, true, slot, there.x, there.y, there.z, 0, -1)
    end
    local script = order.choose(command_patrol, slot, back.x, back.y, back.z)
    if script ~= 0 then
        order.issue(script, true, slot, back.x, back.y, back.z, 0, 0)
    end
end

-- Whether a member already builds something that stands on a sacred site's
-- own yard. A builder that helps another is at work too, but its order names no
-- type: the count is 0.
local function builds_solid_yard(number)
    local members = squad.members(number)
    for index = 1, #members do
        local _, marks, _, _, _, count = unit.order(members[index])
        if marks and marks & rules.order_busy ~= 0 and count ~= 0 and
            facts.type(count).capabilities & rules.yard_solid ~= 0 then
            return true
        end
    end
    return false
end

-- The cell a builder has to reach so that a building is inside its reach.
local function reaches(slot, own, row, x, z)
    local column = own_cell(x, row.footprint_x)
    local line = own_cell(z, row.footprint_z)
    local shrink = own.build_distance >> 4
    local grown = divide(own.build_distance << 1, 16)
    local at_column, at_line = unit.cell(slot)
    return map.reaches(
        slot, at_column, at_line, 1, 1, column - shrink, line - shrink,
        row.footprint_x + grown, row.footprint_z + grown, false
    )
end

-- Finds a site for a type around the squad that the builder can walk to.
local function find_site(number, slot, own, row, spacing, x, z)
    local reach = squads.radius(number, spacing)
    if reach == nil then
        return nil
    end
    local to_x, to_z = place.find(row, x, z, reach)
    if to_x == nil or not reaches(slot, own, row, to_x, to_z) then
        return nil
    end
    return to_x, to_z
end

-- Whether the squad already has a building of a type whose builder has
-- nothing to build. Another one waits.
local function has_idle_one(number, index)
    local members = squad.members(number)
    for at = 1, #members do
        local slot = members[at]
        if unit.type(slot) == index then
            local kind = unit.order(slot)
            if kind == nil or kind ~= order.kind("BuildingBuild") then
                return true
            end
        end
    end
    return false
end

-- Whether the monarch's third weapon is one it cannot pay for now.
local function short_of_mana(slot)
    local index = unit.weapon(slot, 2)
    if index == nil then
        return false
    end
    local cost = weapon_calls.shot_cost(index, slot)
    return not (cost >= 0.01) or not (cost > unit.mana(slot))
end

-- What the monarch does before it builds. Returns true when it is free to.
local function monarch_may_build(number, slot, own, danger)
    local mana, most = unit.mana(slot), unit.max_mana(slot)
    local scale = mana / most > 0.5 and 1 or 2
    local weakest =
        (own.max_damage * scale & 0xFFFFFFFF) // (short_of_mana(slot) and 8 or 4)
    local hides = false
    if unit.health(slot) & 0xFFFFFFFF < weakest and
        units.strength(number, rules.class_ground_army) > 0 then
        hides = true
        if danger then
            drop_if_busy(slot)
            orders.scatter(number, slot)
            return false
        end
    else
        local kind = unit.order(slot)
        if kind ~= nil then
            local code = order.code(kind)
            if code == 1 or code == 2 then
                return false
            end
        end
        if danger and units.strength(number, rules.class_ground_army) == 0 then
            drop_if_busy(slot)
            orders.patrol(number, slot, danger)
            return false
        end
    end
    if units.count_class(number, rules.class_builder) >=
        squad.value(number, rules.quota_builders) then
        orders.patrol(number, slot, danger)
        return false
    end
    if kingdoms.match.tick() >= kingdoms.schedule.ready_tick() then
        return true
    end
    if hides then
        orders.scatter(number, slot)
    else
        orders.patrol(number, slot, danger)
    end
    return false
end

-- Has a mobile builder place its next building. A mana source on a sacred
-- site goes before anything else, when no other member is at one. Then the
-- builder patrols, which waits behind the building's order.
function orders.build(number, slot, danger)
    local pace = seat.pace()
    local x, z = origin_of(number)
    local own = facts.type(unit.type(slot))
    local monarch = own.capabilities & rules.commander ~= 0
    if monarch and not monarch_may_build(number, slot, own, danger) then
        return
    end
    local _, marks = unit.order(slot)
    if marks and marks & rules.order_busy ~= 0 then
        return
    end

    local index = 0
    local at_x, at_z
    if pace >= good_pace then
        index = place.draw_type(slot, false)
        if index ~= 0 then
            local row = facts.type(index)
            local skip = false
            if row.structure and row.choices > 0 and has_idle_one(number, index) then
                index = 0
                skip = true
            end
            local tower = row.structure and row.traits & rules.has_weapons ~= 0 and row.choices == 0
            if not skip and tower and monarch and knowledge.live[index] >= 4 then
                skip = true
            end
            if not skip then
                local spacing = tower and 1 or 2
                if monarch then
                    spacing = knowledge.live[index] ~= 0 and 3 or 2
                end
                at_x, at_z = find_site(number, slot, own, row, spacing, x, z)
            end
        end
    end

    local source = place.draw_type(slot, true)
    if source ~= 0 and not builds_solid_yard(number) then
        local to_x, to_z =
            find_site(number, slot, own, facts.type(source), monarch and 2 or 1, x, z)
        if to_x then
            index, at_x, at_z = source, to_x, to_z
        end
    end
    if at_x then
        local script = order.choose(command_build, slot, at_x, 0, at_z)
        if script ~= 0 then
            order.issue(script, false, slot, at_x, 0, at_z, index, 1)
        end
    end
    orders.patrol(number, slot, danger)
end

-- Has a building that makes units start its next one. Below a good pace a
-- dear unit is often put off.
function orders.train(number, slot)
    local pace = seat.pace()
    if slow_pace > pace then
        return
    end
    local wanted = order.kind("BUILDINGBUILD")
    local behind = 0
    local kind = unit.order(slot, behind)
    while kind ~= nil do
        if kind == wanted then
            return
        end
        behind = behind + 1
        kind = unit.order(slot, behind)
    end
    local index = place.draw_type(slot, false)
    if index == 0 then
        return
    end
    local row = facts.type(index)
    if not (pace >= good_pace) and row.cost > dear then
        local bound = numbers.truncate((row.cost - dear) * dear_scale + 2.0)
        if draw(bound) ~= 0 then
            local roll = draw(30) + 30
            if seat.unit_count() < roll then
                return
            end
        end
    end
    order.train(slot, index)
end

return orders
