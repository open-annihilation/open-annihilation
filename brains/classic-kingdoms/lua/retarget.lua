-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The walk over the seat's finished units: a few of them each tick choose
-- the weapon they use and what each weapon aims at. Gates open for units of
-- their own side.

local facts = require("facts")
local numbers = require("numbers")
local picture = require("picture")
local rules = require("rules")
local units = require("units")

local retarget = {}

local unit = kingdoms.unit
local seat = kingdoms.seat
local map = kingdoms.map
local aim = kingdoms.aim
local type_calls = kingdoms.type
local weapon_calls = kingdoms.weapon
local record = kingdoms.schedule
local draw = numbers.draw
local divide = numbers.divide
local i32 = numbers.i32

local quota_divisor = 30
local most_scored = 50
local small_area = 50
local large_area = 200
local own_list = 3
local none = 0x7FFFFFFF
local penalty = 10
local road = 0x800
local water = 0x1000
local gate_ground = 0x2000

local function is_paralyzer(weapon)
    return weapon.flags & rules.damage_kind == rules.damage_paralyzer
end

-- Finished and not held.
local function ready(slot)
    return units.live(slot) and unit.finished(slot)
end

-- What the heading to a target adds: a slow unit prefers what is in front.
local function heading_cost(slot, target, row, divisor)
    if not unit.mobile(slot) then
        return 0
    end
    local marks = unit.motion_marks(slot)
    local turn = row.turn_rate
    if marks & road ~= 0 then
        turn = numbers.truncate(turn * row.road_scale * (1.0 / 65536.0))
    elseif marks & water ~= 0 then
        turn = numbers.truncate(turn * row.water_scale * (1.0 / 65536.0))
    end
    turn = turn & 0xFFFF
    if turn >= 1000 then
        return 0
    end
    if turn < 1 then
        turn = 1
    end
    local heading = map.heading(unit.x(slot), unit.z(slot), unit.x(target), unit.z(target))
    local gap = numbers.i16(heading - unit.heading(slot))
    if gap < 0 then
        gap = -gap
    end
    local bound = divide(gap * 250 // turn, divisor)
    return i32(draw(bound) + draw(bound))
end

-- What the distance to a target costs. Some units shoot at anything alike.
local function distance_cost(slot, target, row, divisor, melee)
    if row.capabilities & rules.fire_at_random ~= 0 then
        local bound = divide(none, divisor)
        local half = divide(draw(bound), 2)
        return i32(half + draw(bound))
    end
    local bound = divide(
        i32(numbers.apart(unit.x(slot), unit.z(slot), unit.x(target), unit.z(target))), divisor
    )
    local cost = divide(draw(bound), 2)
    cost = i32(cost + draw(bound))
    if melee then
        for _ = 1, 3 do
            cost = i32(cost + draw(bound))
        end
    end
    return cost
end

-- Whether a weapon can be used on a target at all.
local function can_use(slot, target, row, weapon, index)
    if row.traits & rules.kamikaze == 0 and not weapon.melee and
        not aim.in_range(slot, target, index) then
        return false
    end
    local other = facts.type(unit.type(target))
    if type_calls.avoids(row.index, own_list, other.index) then
        return false
    end
    if weapon.stones and (other.specials & rules.cant_stone ~= 0 or not ready(target)) then
        return false
    end
    if weapon.freezes and (other.specials & rules.cant_freeze ~= 0 or not ready(target)) then
        return false
    end
    if weapon.captures and
        (other.capabilities & rules.cant_capture ~= 0 or not ready(target)) then
        return false
    end
    if is_paralyzer(weapon) and other.traits & rules.immune_paralyzer ~= 0 then
        return false
    end
    local held = facts.weapon(unit.weapon(slot, index))
    if is_paralyzer(held) and unit.activity(target) & rules.paralysed ~= 0 then
        return false
    end
    local class = unit.flags(target) & rules.unit_class
    if weapon.melee and class ~= rules.class_ground then
        return false
    end
    if held.flags & rules.to_air ~= 0 and class ~= rules.class_air then
        return false
    end
    if held.flags & rules.no_air ~= 0 and class == rules.class_air then
        return false
    end
    return unit.mobile(slot) or not aim.too_close(slot, target, index)
end

-- Draws a target for one weapon, or nil: at most fifty enemies in range, in a
-- drawn order, and the cheapest of them. Types the weapon does badly against
-- are only taken when there is no other.
local function pick(slot, index)
    local row = facts.type(unit.type(slot))
    local weapon = facts.type_weapon(row, index)
    if weapon == nil then
        return nil
    end
    local near = picture.enemies_near(unit.x(slot), unit.z(slot), aim.range(slot, index))
    local best, best_cost = nil, none
    local poor, poor_cost = nil, none
    local scored = 0
    while #near > 0 and scored < most_scored do
        local at = draw(#near) + 1
        local target = near[at]
        near[at] = near[#near]
        near[#near] = nil
        if units.live(target) and can_use(slot, target, row, weapon, index) then
            local divisor = weapon_calls.damage_to(weapon.index, target)
            if divisor ~= 0 then
                local cost = distance_cost(slot, target, row, divisor, weapon.melee)
                cost = i32(cost + heading_cost(slot, target, row, divisor))
                if aim.too_close(slot, target, index) then
                    cost = i32(cost * penalty)
                end
                if not ready(target) then
                    cost = i32(cost * penalty)
                end
                if type_calls.avoids(row.index, index, unit.type(target)) then
                    if cost < poor_cost then
                        poor, poor_cost = target, cost
                    end
                elseif cost < best_cost then
                    best, best_cost = target, cost
                end
            end
        end
        scored = scored + 1
    end
    return best or poor
end

-- Whether a weapon would do nothing special to a target.
local function wasted(weapon, target)
    local other = facts.type(unit.type(target))
    local building = unit.building(target)
    if weapon.stones and (other.specials & rules.cant_stone ~= 0 or building) then
        return true
    end
    if weapon.freezes and (other.specials & rules.cant_freeze ~= 0 or building) then
        return true
    end
    if weapon.captures and (other.capabilities & rules.cant_capture ~= 0 or building) then
        return true
    end
    return is_paralyzer(weapon) and (other.traits & rules.immune_paralyzer ~= 0 or
        unit.activity(target) & rules.paralysed ~= 0)
end

-- Looks at one of the two special weapons. Returns the choice so far and
-- whether it is settled.
local function consider(slot, target, index, hurt, chosen)
    local held = unit.weapon(slot, index)
    if held == nil then
        return chosen, false
    end
    local cost = weapon_calls.shot_cost(held, slot)
    if cost >= 0.01 and cost > unit.mana(slot) then
        return chosen, false
    end
    local weapon = facts.weapon(held)
    if wasted(weapon, target) then
        return chosen, false
    end
    if weapon.area <= small_area then
        return index, true
    end
    local x, z = unit.x(target), unit.z(target)
    local enemies = #picture.enemies_near(x, z, weapon.area)
    local wide = weapon.area >= large_area
    if wide and enemies <= 2 then
        return chosen, index == 2 and chosen == 2
    end
    local allies = #picture.allies_near(x, z, weapon.area)
    if allies * (wide and 3 or 5) < enemies or hurt then
        chosen = index
    end
    return chosen, not (index == 2 and chosen ~= 2)
end

-- Chooses among a unit's weapons by its target. Its first weapon is given up
-- for a strong spell, or when it would take more than two hits.
local function choose_weapon(slot, target, selected, row)
    local hurt = row.capabilities & rules.commander ~= 0 and
        unit.health(slot) & 0xFFFFFFFF < row.max_damage // 3
    local chosen, settled = consider(slot, target, 2, hurt, 0)
    if not settled then
        chosen = consider(slot, target, 1, hurt, chosen)
    end
    if chosen == selected then
        return
    end
    if selected == 0 then
        local weapon = facts.weapon(unit.weapon(slot, chosen))
        if not weapon.captures and weapon.area < large_area and
            facts.weapon(unit.weapon(slot, 0)).damage >= divide(unit.health(target), 2) then
            return
        end
    end
    aim.switch(slot, chosen)
end

-- Without a target, a unit sometimes goes back to its first weapon when the
-- one in its hand is special or dear.
local function rest_weapon(slot, selected)
    if selected == 0 then
        return
    end
    local held = unit.weapon(slot, selected)
    local weapon = facts.weapon(held)
    local special = weapon.stones or weapon.freezes or weapon.captures or
        is_paralyzer(weapon) or weapon.area >= large_area or
        not (weapon_calls.shot_cost(held, slot) <= unit.max_mana(slot) * 0.1)
    if special and draw(10) == 0 then
        aim.switch(slot, 0)
    end
end

-- Whether a weapon may keep the target it has.
local function keeps(slot, target, index, row, weapon)
    if target == nil or not units.live(target) then
        return false
    end
    if seat.allied(unit.seat(target)) or unit.activity(target) & rules.hidden ~= 0 then
        return false
    end
    local class = unit.flags(target) & rules.unit_class
    if class == 0 or (weapon.melee and class ~= rules.class_ground) then
        return false
    end
    if type_calls.avoids(row.index, index, unit.type(target)) then
        return false
    end
    return not (is_paralyzer(weapon) and unit.activity(target) & rules.paralysed ~= 0)
end

-- Gives every weapon that may fire at will a target.
local function aim_weapons(slot, row)
    if unit.flags(slot) & rules.fire_order ~= rules.fire_at_will or
        unit.activity(slot) & rules.busy ~= 0 then
        return
    end
    local selected = (unit.flags(slot) & 0xFFFFFFFF) >> 30
    local only_selected = row.traits & rules.has_weapons ~= 0 and selected ~= 3
    for index = 0, 2 do
        local held = unit.weapon(slot, index)
        if held ~= nil and unit.attached(slot, index) and
            not (only_selected and index ~= selected) then
            local weapon = facts.weapon(held)
            if weapon.flags & rules.dropped == 0 and
                not keeps(slot, unit.target(slot, index), index, row, weapon) then
                local target = pick(slot, index)
                if target then
                    aim.set(slot, target, index)
                else
                    aim.clear(slot, index)
                end
            end
        end
    end
end

-- Whether a unit is on its way through a gate: it moves, or it stands on the
-- gate's own ground.
local function passes_gate(slot)
    if unit.speed(slot) ~= 0 then
        return true
    end
    local column, line = unit.cell(slot)
    local across, down = unit.footprint(slot)
    for z = line, line + down - 1 do
        for x = column, column + across - 1 do
            if map.marks(x, z) & gate_ground ~= 0 then
                return true
            end
        end
    end
    return false
end

-- Opens a gate when a unit of its seat is at it, and closes it otherwise.
local function work_gate(slot)
    local column, line = unit.cell(slot)
    local across, down = unit.footprint(slot)
    local found = false
    for x = -1, across do
        for z = -1, down do
            local other = map.unit_at(column + x, line + z)
            if other ~= nil and other ~= slot and
                unit.flags(other) & rules.unit_alive ~= 0 and
                unit.seat(other) == unit.seat(slot) and unit.mobile(other) and
                passes_gate(other) then
                found = true
                break
            end
        end
        if found then
            break
        end
    end
    local open = unit.activity(slot) & rules.active ~= 0
    if found and not open then
        kingdoms.order.perform("Activate", slot)
    elseif open and not found then
        kingdoms.order.perform("Deactivate", slot)
    end
end

local function look_after(slot)
    local row = facts.type(unit.type(slot))
    if row.capabilities & rules.gate ~= 0 and record.works_gates() then
        work_gate(slot)
    end
    local flags = unit.flags(slot)
    if flags & rules.unit_armed == 0 then
        return
    end
    local selected = (flags & 0xFFFFFFFF) >> 30
    if row.traits & rules.has_weapons ~= 0 and selected ~= 3 then
        local target = unit.target(slot, selected)
        if target == nil or not units.live(target) then
            rest_weapon(slot, selected)
        else
            choose_weapon(slot, target, selected, row)
        end
    end
    aim_weapons(slot, row)
end

-- One tick of the walk. It goes on where the last one stopped.
function retarget.run()
    local quota = divide(kingdoms.match.unit_modulus(), quota_divisor)
    if quota < 0 then
        return
    end
    local first, last = seat.first_unit(), seat.last_unit()
    local start = record.cursor()
    local current = start
    local done = 0
    while done <= quota do
        current = current == last and first or current + 1
        record.set_cursor(current)
        if current == start then
            return
        end
        if ready(current) then
            look_after(current)
            done = done + 1
        end
    end
end

return retarget
