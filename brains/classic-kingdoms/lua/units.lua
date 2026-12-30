-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The questions the computer player asks of one unit, and of the units of a
-- squad: which class a unit is, whether it may take orders, and what a squad
-- adds up to.

local facts = require("facts")
local numbers = require("numbers")
local rules = require("rules")

local units = {}

local unit = kingdoms.unit
local squad = kingdoms.squad
local flags_of = unit.flags
local type_of = unit.type
local fact_type = facts.type
local fact_weapon = facts.weapon
local divide = numbers.divide
local high_word = numbers.high_word

local alive = rules.unit_alive
local held = rules.unit_held
local live_mask = alive | held
local ready = rules.unit_ready
local structure = rules.unit_structure
local armed = rules.unit_armed

-- Alive and not held by anything.
local function live(slot)
    return flags_of(slot) & live_mask == alive
end

-- Whether a live unit is one of a class.
local function is_class(slot, class)
    local flags = flags_of(slot)
    if flags & live_mask ~= alive then
        return false
    end
    if class == 0 then
        return true
    end
    local building = flags & structure ~= 0
    if class == 1 then
        return building
    end
    if class < 2 or class > 7 then
        return false
    end
    local row = fact_type(type_of(slot))
    local builds = row.choices ~= 0
    if class == 2 or class == 3 then
        if building or not builds or row.capabilities & rules.commander ~= 0 or
            not unit.mobile(slot) then
            return false
        end
        if class == 2 then
            return true
        end
        local _, marks = unit.order(slot)
        return marks == nil or marks & rules.order_busy == 0
    end
    local flies = row.traits & rules.can_fly ~= 0
    local carries = flags & armed ~= 0
    if class == 4 then
        return not building and not builds and not flies and carries
    end
    if class == 5 then
        return not building and not builds and carries and flies
    end
    if class == 6 then
        return not building and not builds and carries and unit.mobile(slot) and
            row.traits & rules.floater ~= 0 and row.shallowest > 0
    end
    return not builds
end

-- Finished, free, and carried by nothing but an airbase.
local function takes_orders(slot)
    local flags = flags_of(slot)
    if flags & live_mask ~= alive or flags & ready == 0 then
        return false
    end
    if not unit.finished(slot) or unit.follows(slot) then
        return false
    end
    local carrier = unit.carrier(slot)
    return carrier == nil or flags_of(carrier) & rules.unit_airbase ~= 0
end

-- At least three quarters of its health.
local function healthy(slot, row)
    return unit.health(slot) & 0xFFFFFFFF >= (row.max_damage * 3 & 0xFFFFFFFF) >> 2
end

-- Healthy members of a class that may take orders.
function units.count_ready(number, class)
    local count = 0
    local members = squad.members(number)
    for index = 1, #members do
        local slot = members[index]
        if is_class(slot, class) and takes_orders(slot) and
            healthy(slot, fact_type(type_of(slot))) then
            count = count + 1
        end
    end
    return count
end

-- Members of a class.
function units.count_class(number, class)
    local count = 0
    local members = squad.members(number)
    for index = 1, #members do
        if is_class(members[index], class) then
            count = count + 1
        end
    end
    return count
end

-- The sides of every member's footprint, added.
function units.footprint_span(number, class)
    local sum = 0
    local members = squad.members(number)
    for index = 1, #members do
        local slot = members[index]
        if is_class(slot, class) then
            local x, z = unit.footprint(slot)
            sum = sum + x + z
        end
    end
    return sum
end

-- What the first weapons of a class do in one unit of reload.
function units.strength(number, class)
    local sum = 0
    local members = squad.members(number)
    for index = 1, #members do
        local slot = members[index]
        if is_class(slot, class) and flags_of(slot) & armed ~= 0 then
            local weapon = fact_weapon(unit.weapon(slot, 0))
            if weapon.reload == 0 then
                sum = sum + weapon.damage
            else
                sum = sum + divide(weapon.damage, weapon.reload)
            end
        end
    end
    return numbers.i32(sum)
end

-- The middle of a class, in whole world units, or nil when it has no member.
function units.middle(number, class)
    local x, y, z, count = 0, 0, 0, 0
    local members = squad.members(number)
    for index = 1, #members do
        local slot = members[index]
        if is_class(slot, class) then
            x = x + high_word(unit.x(slot))
            y = y + high_word(unit.y(slot))
            z = z + high_word(unit.z(slot))
            count = count + 1
        end
    end
    if count == 0 then
        return nil
    end
    return numbers.i32(divide(x, count) << 16), numbers.i32(divide(y, count) << 16),
        numbers.i32(divide(z, count) << 16)
end

units.live = live
units.is_class = is_class
units.takes_orders = takes_orders
units.healthy = healthy

return units
