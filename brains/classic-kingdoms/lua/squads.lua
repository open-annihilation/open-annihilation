-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The seat's 99 squads: where each stands, how far it reaches, which of them
-- is near or empty, and how units move between them.
--
-- Squads 1 to 20 build. From 21 to 49 and from 51 to 79 an odd squad strikes
-- and the even squad after it follows behind. 81 to 95 fly. 96 is idle, and
-- 97 and 98 are one more striking pair for a mission's gathered army.

local numbers = require("numbers")
local rules = require("rules")
local units = require("units")

local squads = {}

local unit = kingdoms.unit
local squad = kingdoms.squad
local site = kingdoms.site
local order = kingdoms.order
local value = squad.value
local set_value = squad.set_value
local size = squad.size
local member = squad.member
local i32 = numbers.i32
local divide = numbers.divide
local apart = numbers.apart
local high_word = numbers.high_word

local spread_ground = 200000
local spread_naval = 500000
local spread_gathered = 1000000
local strike_command = 6

-- The site a builder squad has claimed: the site's column and row, or nil.
-- A positive value counts the start sites from 1, a negative one the sacred
-- sites from -1.
local function claimed_site(number)
    local claim = value(number, rules.value_site)
    if claim == 0 then
        return nil
    end
    local sacred = claim < 0
    return site.cell(sacred, (sacred and -claim or claim) - 1)
end

-- The middle of a cell on one axis.
local function cell_middle(cell)
    return i32((cell << 20) + 0x80000)
end

-- Where a squad stands: a builder squad on its site when it has one, any
-- other squad at the middle of its units. nil when it stands nowhere.
local function position(number)
    if number <= rules.builder_last then
        local column, row = claimed_site(number)
        if column then
            return cell_middle(column), 0, cell_middle(row)
        end
    end
    return units.middle(number, rules.class_any)
end

local spacings = { [0] = 14, 10, 7, 5 }

-- How far around itself a squad works, in world units, for one of the four
-- spacings. nil when it stands nowhere.
local function radius(number, spacing)
    if position(number) == nil then
        return nil
    end
    local step = spacings[spacing] or 1
    local span = units.footprint_span(number, rules.class_building)
    local length = divide(numbers.truncate(math.sqrt(span) * step), 2)
    if step * 5 > length then
        length = step * 5
    end
    return i32(length << 4)
end

-- The first builder squad from the second on that has no unit, or 0.
local function empty_builder()
    for number = rules.spare_builder_first, rules.builder_last do
        if size(number) == 0 then
            return number
        end
    end
    return 0
end

-- The first ground strike squad that has no unit, or 0. It starts over.
function squads.open_ground()
    for number = rules.ground_first, rules.ground_last, 2 do
        if size(number) == 0 then
            set_value(number, rules.value_state, 0)
            squad.set_engaged(number, 0)
            return number
        end
    end
    return 0
end

-- The first naval strike squad that has no unit, or 0.
function squads.open_naval()
    for number = rules.naval_first, rules.naval_last, 2 do
        if size(number) == 0 then
            return number
        end
    end
    return 0
end

-- The first flying squad that has no unit, or 0.
function squads.open_air()
    for number = rules.air_first, rules.air_last do
        if size(number) == 0 then
            return number
        end
    end
    return 0
end

-- The builder squad nearest a point, or 0. Only a squad at least as strong as
-- asked counts.
local function nearest_builder(x, z, strength)
    local best, best_distance = 0, 0
    for number = rules.builder_first, rules.builder_last do
        if size(number) ~= 0 and
            (strength <= 0 or units.strength(number, rules.class_any) >= strength) then
            local at_x, _, at_z = position(number)
            if at_x then
                local distance = apart(at_x, at_z, x, z)
                if best == 0 or distance < best_distance then
                    best, best_distance = number, distance
                end
            end
        end
    end
    return best
end

-- Where a fighting squad sends its hurt units: the nearest builder squad that
-- is as strong, then the nearest one, then the second.
function squads.refuge(number, x, z)
    local strength = units.strength(number, rules.class_any)
    if strength < 100 then
        strength = 100
    end
    local found = nearest_builder(x, z, strength)
    if found == 0 then
        found = nearest_builder(x, z, 0)
    end
    return found == 0 and 2 or found
end

-- Lays out the seat's squads as a new match does. The draws go to the
-- builder squads alone.
function squads.open_seat(open_builders)
    open_builders()
    local function pair(number, spread)
        set_value(number, rules.value_state, 0)
        set_value(number, rules.value_command, strike_command)
        set_value(number, rules.value_smallest, 0)
        set_value(number, rules.value_spread, spread)
        set_value(number, rules.value_partner, number + 1)
        set_value(number, rules.value_target, 0)
        set_value(number + 1, rules.value_partner, number)
        squad.set_wake(number, 0)
        squad.set_wake(number + 1, 0)
    end
    for number = rules.ground_first, rules.ground_last, 2 do
        pair(number, spread_ground)
    end
    for number = rules.naval_first, rules.naval_last, 2 do
        pair(number, spread_naval)
    end
    for number = rules.air_first, rules.air_last do
        squad.set_wake(number, 0)
    end
    squad.set_wake(rules.idle_squad, 0)
    pair(rules.reserve_squad, spread_gathered)
end

local function place(slot)
    return high_word(unit.x(slot)), high_word(unit.z(slot))
end

local function spread_from(slot, x, z)
    local at_x, at_z = place(slot)
    return i32((at_x - x) * (at_x - x) + (at_z - z) * (at_z - z))
end

-- Keeps a strike squad together: units far from its middle go to the squad
-- behind it, and units of that squad which have caught up come forward.
--
-- The running sum loses the coordinates of the unit that fills the empty
-- place, not those of the unit that left.
function squads.regroup(number, partner, spread)
    if size(number) == 0 then
        if size(partner) == 0 then
            return
        end
        squad.assign(member(partner, 1), number)
        if size(number) == 0 then
            return
        end
    end
    local sum_x, sum_z = 0, 0
    local members = squad.members(number)
    for index = 1, #members do
        local x, z = place(members[index])
        sum_x, sum_z = sum_x + x, sum_z + z
    end
    while #members > 1 do
        local count = #members
        local middle_x, middle_z = divide(sum_x, count), divide(sum_z, count)
        local farthest, best = 0, nil
        for index = 1, count do
            local distance = spread_from(members[index], middle_x, middle_z)
            if farthest < distance then
                farthest, best = distance, index
            end
        end
        if farthest < i32(count * spread) or best == nil then
            break
        end
        local behind = size(partner)
        local leaving = members[best]
        squad.assign(leaving, partner)
        members = squad.members(number)
        local filled = members[best] or leaving
        local x, z = place(filled)
        sum_x, sum_z = sum_x - x, sum_z - z
        if #members == count or size(partner) == behind then
            return
        end
    end
    local count = #members
    if count < 1 then
        return
    end
    local middle_x, middle_z = divide(sum_x, count), divide(sum_z, count)
    local reach = i32(count * spread)
    local forward = {}
    local waiting = squad.members(partner)
    for index = 1, #waiting do
        if spread_from(waiting[index], middle_x, middle_z) < reach then
            forward[#forward + 1] = waiting[index]
        end
    end
    for index = 1, #forward do
        squad.assign(forward[index], number)
    end
end

-- Sends every unit of a squad to another one, without its orders.
function squads.drain(number, into)
    while size(number) > 0 do
        local before = size(number)
        order.drop(member(number, 1))
        squad.assign(member(number, 1), into)
        if size(number) >= before then
            error("squad " .. number .. " did not let go of a unit")
        end
    end
end

-- Units in a strike squad and in the squad behind it.
function squads.pair_size(number)
    return size(number) + size(value(number, rules.value_partner))
end

squads.claimed_site = claimed_site
squads.cell_middle = cell_middle
squads.position = position
squads.radius = radius
squads.empty_builder = empty_builder
squads.nearest_builder = nearest_builder

return squads
