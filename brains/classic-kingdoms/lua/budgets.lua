-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- Quotas and budgets of the builder squads, and the draws that lay out a
-- seat's squads when the match is set up.
--
-- A quota is how many units of a class a squad keeps. A budget is how many it
-- lets gather before they leave. A negative budget counts only what is above
-- the quota.

local numbers = require("numbers")
local rules = require("rules")

local budgets = {}

local squad = kingdoms.squad
local seat = kingdoms.seat
local draw = numbers.draw
local i32 = numbers.i32
local divide = numbers.divide
local value = squad.value
local set_value = squad.set_value

local smallest_bound = 2
local largest_budget = 50
local least_rival = 10
local seat_count = 10

local function at_least(bound)
    return bound >= smallest_bound and bound or smallest_bound
end

-- The units of the largest army among the players this seat is not allied to.
local function largest_rival()
    local most = least_rival
    for index = 0, seat_count - 1 do
        local occupied, status, number, units = seat.player(index)
        if occupied and status >= 1 and status <= 3 and number ~= seat_count and
            not seat.allied(number) and units > most then
            most = units
        end
    end
    return most
end

-- The shared end of a budget: sometimes far larger, never above the cap,
-- and half of the time counted above the quota.
local function finish(budget, draws, rare, less_rare, common)
    if draws(rare) == 0 then
        budget = i32(budget * (draws(10) + 5))
    elseif draws(less_rare) == 0 then
        budget = i32(budget * 5)
    elseif draws(common) == 0 then
        budget = i32(budget * (draws(2) + 2))
    end
    if budget > largest_budget then
        budget = draws(10) + 41
    end
    if draws(2) == 0 then
        budget = i32(-budget)
    end
    return budget
end

local function roll_ground(number, draws, rival)
    local budget = draws(at_least(value(number, rules.quota_ground))) + 1
    if draws(4) ~= 0 then
        budget = i32(budget + draws(at_least(divide(rival, 10))))
        if draws(3) ~= 0 then
            budget = i32(budget + draws(at_least(divide(rival, 5))))
        end
    end
    set_value(number, rules.budget_ground, finish(budget, draws, 60, 6, 2))
end

-- Rolls how many ground units leave the squad together.
function budgets.roll_ground(number)
    roll_ground(number, draw, largest_rival())
end

local function roll_from_quota(number, quota, held, draws, less_rare, common)
    local bound = at_least(value(number, quota))
    local budget = draws(bound) + 1
    if draws(4) ~= 0 then
        budget = i32(budget + draws(bound))
    end
    set_value(number, held, finish(budget, draws, 100, less_rare, common))
end

-- Rolls how many flying units leave the squad together.
function budgets.roll_air(number, draws)
    roll_from_quota(number, rules.quota_air, rules.budget_air, draws or draw, 10, 2)
end

-- Rolls how many ships leave the squad together.
function budgets.roll_naval(number, draws)
    roll_from_quota(number, rules.quota_naval, rules.budget_naval, draws or draw, 20, 3)
end

-- Raises a quota by at least one and at most half of itself.
function budgets.raise(number, quota)
    local kept = value(number, quota)
    set_value(number, quota, i32(kept + draw(divide(kept, 2)) + 1))
end

-- Draws the quotas and budgets of the twenty builder squads. The first
-- squad, the monarch's, keeps more ground units and may keep more ships. A
-- seat is set up before any player's units stand, and a map can place many
-- before the brain opens, so the rivals are not counted here.
function budgets.open_squads(draws)
    for number = rules.builder_first, rules.builder_last do
        local home = number == rules.builder_first
        local wide = home and 4 or 2
        squad.set_wake(number, 0)
        set_value(number, rules.quota_builders, draws(2) + 1)
        set_value(number, rules.quota_ground, draws(wide) + (home and 2 or 1))
        set_value(number, rules.quota_air, draws(wide))
        set_value(number, rules.quota_naval, draws(wide))
        roll_ground(number, draws, least_rival)
        budgets.roll_air(number, draws)
        budgets.roll_naval(number, draws)
    end
end


return budgets
