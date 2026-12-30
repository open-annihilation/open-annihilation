-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- How much the seat wants one more of every unit type. The draws put dear
-- types off while the seat has few units.

local facts = require("facts")
local knowledge = require("knowledge")
local numbers = require("numbers")
local rules = require("rules")

local priorities = {}

local tables = kingdoms.tables
local divide = numbers.divide
local i32 = numbers.i32

local least_mana = 0.01
local least_ratio = f32(0.01):tonumber()
local yard_ratio = f32(0.3):tonumber()
local cost_scale = f32(0.01):tonumber()
local dear = 500.0
local armed_base = 21
local plain_base = 1

-- A signed byte.
local function i8(value)
    value = value & 0xFF
    return value >= 0x80 and value - 0x100 or value
end

local function clamp_score(value)
    if value > 100 then
        return 100
    end
    if value < -100 then
        return -100
    end
    return value
end

-- How dangerous a type is, by the reach and damage of its weapons.
local function threat(row)
    local score = row.traits & rules.has_weapons ~= 0 and 11 or 1
    for slot = 0, 2 do
        local weapon = facts.type_weapon(row, slot)
        if weapon then
            score = score + divide(weapon.range, 100) + 5 + divide(weapon.damage, 40)
        end
    end
    return clamp_score(1 + i8(clamp_score(score)))
end

-- Another builder is worth more while the seat has few for its limit.
local function builder_bonus(owned, limit, scarce)
    if limit <= 2 then
        return scarce and 5 or 15
    end
    local bonus = 30
    if owned > divide(limit, 2) then
        bonus = 6
    elseif owned > divide(limit, 4) then
        bonus = 10
    end
    return scarce and divide(bonus, 2) or bonus
end

-- What a dear type loses. Each part taken lowers the bound of the next draw.
local function cost_penalty(draws, priority, cost, units, builder)
    if not (cost > dear) then
        return 0
    end
    local by_cost = numbers.truncate((cost - dear) * cost_scale)
    local penalty = 0
    local function part()
        local left = priority - penalty
        return draws(left < by_cost and left or by_cost)
    end
    if units < 10 + draws(30) then
        penalty = penalty + part()
        penalty = penalty + part()
        if not builder then
            penalty = penalty + part()
        end
    elseif units < 40 + draws(40) then
        penalty = penalty + part()
        if not builder then
            penalty = penalty + part()
        end
    elseif units < 80 + draws(80) then
        penalty = divide(part(), 2)
    end
    return penalty
end

-- Writes the priority of every type from how many units the seat has and from
-- its mana: what it makes, what is asked of it, what it holds and the most it
-- can hold.
function priorities.write(draws, units, produced, requested, level, most)
    local balance = f32(produced):tonumber() - requested
    local ratio = 0.0
    if most > least_mana then
        ratio = f32(level / most):tonumber()
    end
    local scarce = not (balance >= -least_mana) or
        (balance < least_mana and not (level >= least_mana))
    for index = 1, knowledge.type_count - 1 do
        local row = facts.type(index)
        if not row.threat then
            row.threat = threat(row)
        end
        local owned, finished = knowledge.live[index], knowledge.finished[index]
        local builder = row.traits & rules.builder ~= 0
        local yard = row.capabilities & rules.yard_solid ~= 0
        local bonus = 0
        if builder and owned == finished then
            bonus = builder_bonus(owned, knowledge.limit[index], scarce)
        end
        if yard and not (ratio >= least_ratio) then
            bonus = bonus + 30
        end
        if yard and not (ratio >= yard_ratio) then
            bonus = bonus + 30
        end
        local base = row.traits & rules.has_weapons ~= 0 and armed_base or plain_base
        local priority = base + bonus
        priority = priority - cost_penalty(draws, priority, row.cost, units, builder)
        if owned == 0 then
            priority = i32(priority << 2)
        end
        if owned == 1 then
            priority = i32(priority << 1)
        end
        if row.shallowest >= 0 then
            priority = i32(priority * 3)
        end
        if row.traits & rules.feature ~= 0 or
            (yard and (ratio >= yard_ratio or not scarce or owned > finished)) then
            priority = 0
        end
        if priority > 99 then
            priority = 100
        end
        priority = i8(priority)
        knowledge.priority[index] = priority
        tables.set_priority(index, priority, row.threat)
    end
end

return priorities
