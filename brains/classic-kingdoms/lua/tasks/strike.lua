-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- One turn of a strike squad: keep it together, choose an enemy, send the
-- hurt home, and go.

local facts = require("facts")
local numbers = require("numbers")
local orders = require("orders")
local picture = require("picture")
local rules = require("rules")
local squads = require("squads")
local units = require("units")

local strike = {}

local unit = kingdoms.unit
local squad = kingdoms.squad
local seat = kingdoms.seat
local order = kingdoms.order
local map = kingdoms.map
local weapon_calls = kingdoms.weapon
local draw = numbers.draw
local divide = numbers.divide
local i32 = numbers.i32
local value = squad.value
local set_value = squad.set_value

local gathering = 1
local attacking = 2
local command_move = 2

local seat_count = 10
local near_order = 2500

-- The distance an order counts between two units, in whole world units.
local function between(ax, az, bx, bz)
    return order.reach(
        numbers.high_word(ax) - numbers.high_word(bx), numbers.high_word(az) - numbers.high_word(bz)
    )
end

-- A higher number is a better target. The draws make near enemies likely
-- choices, not certain ones, and favour a building that makes mana.
local function score(owner_limit, enemy, hunter, x, z)
    local enemy_x, enemy_z = unit.x(enemy), unit.z(enemy)
    local from_squad = divide(between(x, z, enemy_x, enemy_z), 8)
    local from_hunter = divide(between(unit.x(hunter), unit.z(hunter), enemy_x, enemy_z), 2)
    local first, second = draw(from_squad), draw(from_squad)
    local third, fourth = draw(from_hunter), draw(from_hunter)
    local near = divide(first + second, 4) + 1
    local far = divide(third + fourth, 4) + 1
    local result = divide(divide(0x7FFFFFFF, near), far)
    if not unit.seen(enemy) then
        local left, right = draw(10), draw(10)
        result = divide(result, left + 1 + right)
    end
    if facts.type(unit.type(enemy)).capabilities & rules.yard_solid == 0 then
        local left, right = draw(5), draw(5)
        result = divide(result, left + 1 + right)
    end
    if not (units.live(enemy) and unit.finished(enemy)) then
        result = divide(result, draw(3) + 1)
    end
    if unit.flags(enemy) & rules.unit_armed == 0 then
        result = divide(result, draw(3) + 1)
    end
    local limit = owner_limit < 20 and 20 or owner_limit
    local bound = kingdoms.match.units_per_player() // limit
    if bound >= 21 then
        bound = 20
    end
    return divide(result, draw(bound) + 1)
end

-- The unit's first weapon's range in cells, at least one.
local function range_cells(slot)
    local cells = divide(facts.weapon(unit.weapon(slot, 0)).range, 16)
    return cells < 1 and 1 or cells
end

-- Whether a unit can walk to where its first weapon reaches another unit.
local function can_reach(slot, other, afloat)
    local column, line = unit.cell(slot)
    local across, down = unit.footprint(slot)
    local to_column, to_line = unit.cell(other)
    local cells = range_cells(slot)
    return map.reaches(
        slot, column, line, across, down, to_column, to_line, cells, cells, afloat
    )
end

-- Scores every enemy a hunter can hurt and returns the best one it can walk
-- to, or nil. Enemies out of sight count too.
local function choose_target(x, z, hunter)
    if unit.flags(hunter) & rules.unit_armed == 0 or not unit.mobile(hunter) then
        return nil
    end
    local row = facts.type(unit.type(hunter))
    local afloat = row.traits & rules.floater ~= 0 and row.shallowest > 0
    local weapon = unit.weapon(hunter, 0)
    local best, best_score = nil, 0
    for index = 0, seat_count - 1 do
        local occupied, status, number, limit, first, last = seat.player(index)
        if occupied and status >= 1 and status <= 3 and number ~= seat_count and
            not seat.allied(number) and first <= last then
            for enemy = first, last do
                local flags = unit.flags(enemy)
                if units.live(enemy) and flags & rules.unit_class == rules.class_ground and
                    flags & rules.unit_passed == 0 and
                    unit.activity(enemy) & rules.hidden == 0 and
                    weapon_calls.damage_to(weapon, enemy) > 0 then
                    local result = score(limit, enemy, hunter, x, z)
                    if result > best_score and can_reach(hunter, enemy, afloat) then
                        best, best_score = enemy, result
                    end
                end
            end
        end
    end
    return best
end

local function remember(number, slot)
    if slot == nil or unit.flags(slot) & rules.unit_alive == 0 then
        set_value(number, rules.value_target, 0)
    else
        set_value(number, rules.value_target, slot)
    end
end

-- The unit the squad is after, or nil. A slot whose unit died and was used
-- again names the new unit.
local function remembered(number)
    local slot = value(number, rules.value_target) & 0xFFFF
    if slot == 0 or slot > kingdoms.match.last_unit() or
        unit.flags(slot) & rules.unit_alive == 0 then
        return nil
    end
    return slot
end

-- Below a drawn part of its health: a third, a quarter or a fifth.
local function too_hurt(slot)
    local part = draw(3) + 3
    return unit.health(slot) & 0xFFFFFFFF < facts.type(unit.type(slot)).max_damage // part
end

-- Moves units to a builder squad and walks them there.
local function send_home(leaving, into)
    for index = 1, #leaving do
        local slot = leaving[index]
        squad.assign(slot, into)
        order.drop(slot)
        local x, y, z = squads.position(into)
        if x then
            local reach = squads.radius(into, 0)
            local script = order.choose(command_move, slot, x, y, z)
            if script ~= 0 then
                order.issue(script, false, slot, x, y, z, reach, 0)
            end
        end
    end
end

local function stand_down(number)
    set_value(number, rules.value_state, 0)
    squad.set_engaged(number, 0)
end

-- Sends the members at the target. A member that already goes there keeps its
-- order most of the time.
local function go(number, target, changed, attacks)
    local x, y, z = unit.x(target), unit.y(target), unit.z(target)
    local members = squad.members(number)
    local under_way, near = false, false
    if attacks and not changed then
        for index = 1, #members do
            local slot = members[index]
            local script = order.choose(command_move, slot, x, y, z)
            local kind, marks, _, to_x, to_z = unit.order(slot)
            if script ~= 0 and kind == script then
                under_way = true
                if marks & rules.order_at_point ~= 0 and
                    numbers.apart(to_x, to_z, x, z) < near_order then
                    near = true
                    break
                end
            end
        end
    end
    for index = 1, #members do
        local slot = members[index]
        local script = order.choose(command_move, slot, x, y, z)
        if script ~= 0 then
            local kind, marks
            if not changed then
                kind, marks = unit.order(slot)
            end
            local issue
            if not attacks then
                issue = kind == nil or marks & rules.order_loose ~= 0 or
                    (kind == script and draw(10) == 0)
            else
                issue = changed or not under_way or kind == nil or
                    (marks & rules.order_loose ~= 0 and draw(50) == 0) or
                    (kind == script and (not near or draw(10) == 0))
            end
            if issue then
                order.issue(script, false, slot, x, y, z, 0, -1)
            end
        end
    end
end

-- Finds the members that cannot fight on: unarmed, hurt, or cut off from the
-- target. The way there is only looked at again now and then.
local function unfit(number, target, changed)
    local leaving = {}
    local members = squad.members(number)
    for index = 1, #members do
        local slot = members[index]
        if unit.flags(slot) & rules.unit_armed == 0 or not unit.mobile(slot) or too_hurt(slot) then
            leaving[#leaving + 1] = slot
        elseif unit.has_class(slot) and (changed or draw(20) == 0) and
            not can_reach(slot, target, false) then
            leaving[#leaving + 1] = slot
        end
    end
    return leaving
end

-- Whether the squad fights where it is instead of going on: a member already
-- fights, or an enemy is near.
local function fights_here(number, x, z)
    local reach = 10
    local members = squad.members(number)
    for index = 1, #members do
        local slot = members[index]
        if unit.flags(slot) & rules.unit_armed ~= 0 then
            local range = facts.weapon(unit.weapon(slot, 0)).range
            local sight = facts.type(unit.type(slot)).sight
            local best = sight > range and sight or range
            if best > reach then
                reach = best
            end
        end
        local kind = unit.order(slot)
        if kind ~= nil then
            local code = order.code(kind)
            if code == 1 or code == 2 then
                return true
            end
        end
    end
    return picture.enemy_within(x, z, divide(i32(reach * 3), 2))
end

-- One turn of a strike squad.
function strike.run(number, tick)
    squad.set_wake(number, tick + draw(60) + 15)
    squads.regroup(number, value(number, rules.value_partner), value(number, rules.value_spread))
    if squad.size(number) == 0 then
        stand_down(number)
        return
    end
    local x, _, z = squads.position(number)
    if x == nil then
        return
    end
    local refuge = squads.refuge(number, x, z)
    if squads.pair_size(number) <= value(number, rules.value_smallest) then
        squads.drain(number, refuge)
        squads.drain(value(number, rules.value_partner), refuge)
        stand_down(number)
        return
    end

    local old = remembered(number)
    local changed = false
    if value(number, rules.value_state) == 0 or old == nil or not units.live(old) or
        draw(250) == 0 then
        local hunter = squad.member(number, draw(squad.size(number)) + 1)
        remember(number, choose_target(x, z, hunter))
        local now = remembered(number)
        if now == nil then
            squad.set_wake(number, tick + draw(900) + 150)
        elseif now ~= old then
            changed = true
        end
    end

    local target = remembered(number)
    if target ~= nil then
        local leaving = unfit(number, target, changed)
        if #leaving ~= 0 then
            send_home(leaving, refuge)
        end
        if squad.size(number) == 0 then
            stand_down(number)
            return
        end
        target = remembered(number)
    end
    if target == nil then
        stand_down(number)
        return
    end
    local state = fights_here(number, x, z) and gathering or attacking
    set_value(number, rules.value_state, state)
    go(number, target, changed, state == attacking)
    squad.set_engaged(number, state == attacking and 1 or 0)
end

strike.send_home = send_home
strike.too_hurt = too_hurt

return strike
