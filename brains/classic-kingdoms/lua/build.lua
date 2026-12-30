-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- One turn of a builder squad: every member is given work, then the squad
-- sends its spare builders and its gathered army away.

local budgets = require("budgets")
local facts = require("facts")
local numbers = require("numbers")
local orders = require("orders")
local picture = require("picture")
local rules = require("rules")
local squads = require("squads")
local units = require("units")

local build = {}

local unit = kingdoms.unit
local squad = kingdoms.squad
local site = kingdoms.site
local order = kingdoms.order
local draw = numbers.draw
local divide = numbers.divide
local i32 = numbers.i32
local i16 = numbers.i16
local value = squad.value
local set_value = squad.set_value

-- Healthy members of a class. `free` also asks that they take orders.
local function healthy_members(number, class, free)
    local kept = {}
    local members = squad.members(number)
    for index = 1, #members do
        local slot = members[index]
        if (not free or units.takes_orders(slot)) and
            units.healthy(slot, facts.type(unit.type(slot))) and units.is_class(slot, class) then
            kept[#kept + 1] = slot
        end
    end
    return kept
end

-- Moves drawn members of a class to another squad, without their orders.
local function send(number, into, count, class)
    local held = healthy_members(number, class, false)
    while #held > 0 and count > 0 do
        local slot = table.remove(held, draw(#held) + 1)
        order.drop(slot)
        squad.assign(slot, into)
        count = count - 1
    end
end

-- The group of joined ground a claimed site lies in, for one unit.
local function group_of_claim(slot, claim)
    if claim < 0 then
        return site.group(slot, true, -claim - 1)
    end
    return site.group(slot, false, claim - 1)
end

-- Moves drawn members of a class to another squad which they can walk to.
-- Both squads need a site. One that cannot get there still uses up the count.
local function lend(number, into, count, class)
    local claim = value(number, rules.value_site)
    if claim == 0 then
        return
    end
    local other = value(into, rules.value_site)
    if other == 0 then
        return
    end
    local held = healthy_members(number, class, false)
    while #held > 0 and count > 0 do
        local slot = table.remove(held, draw(#held) + 1)
        if not site.grouped(slot) or group_of_claim(slot, claim) == group_of_claim(slot, other) then
            squad.assign(slot, into)
        end
        count = count - 1
    end
end

-- The nearest other builder squad that has fewer ready units of a class than
-- its quota, or 0.
local function nearest_short(number, class, quota)
    local own_x, _, own_z = squads.position(number)
    if own_x == nil then
        return 0
    end
    local best, best_distance = 0, 0
    for other = rules.builder_first, rules.builder_last do
        if other ~= number and squad.size(other) ~= 0 and
            units.count_ready(other, class) < value(other, quota) then
            local x, _, z = squads.position(other)
            if x then
                local distance = numbers.apart(x, z, own_x, own_z)
                if best == 0 or distance < best_distance then
                    best, best_distance = other, distance
                end
            end
        end
    end
    return best
end

-- Whole world units between two points.
local function whole_distance(ax, az, bx, bz)
    local x = i16(ax >> 16) - i16(bx >> 16)
    local z = i16(az >> 16) - i16(bz >> 16)
    return numbers.truncate(math.sqrt(x * x + z * z))
end

-- Whether another builder squad has claimed a sacred site, or works so near
-- to it that the site is its own.
local function taken(claim, x, z)
    for other = rules.builder_first, rules.builder_last do
        if squad.size(other) ~= 0 then
            if value(other, rules.value_site) == claim then
                return true
            end
            local at_x, _, at_z = squads.position(other)
            if at_x and whole_distance(at_x, at_z, x, z) <= squads.radius(other, 2) then
                return true
            end
        end
    end
    return false
end

-- Sends one spare builder to found a new squad at the nearest sacred site
-- nobody has, unless more enemies stand there than a third of the escort.
-- Of two sites as near, the later one is taken.
local function found_squad(number, into, escort)
    local builders = healthy_members(number, rules.class_idle_builder, true)
    if #builders == 0 then
        builders = healthy_members(number, rules.class_builder, true)
    end
    if #builders == 0 then
        return false
    end
    local slot = builders[draw(#builders) + 1]
    local grouped = site.grouped(slot)
    local home
    if grouped then
        local claim = value(number, rules.value_site)
        if claim == 0 then
            return false
        end
        home = group_of_claim(slot, claim)
    end
    local own_x, _, own_z = squads.position(number)
    if own_x == nil then
        return false
    end
    local best, best_distance, best_x, best_z
    for index = 0, site.count(true) - 1 do
        local column, row = site.cell(true, index)
        if column and (not grouped or site.group(slot, true, index) == home) then
            local x, z = squads.cell_middle(column), squads.cell_middle(row)
            local distance = whole_distance(own_x, own_z, x, z)
            if (best == nil or distance <= best_distance) and not taken(-1 - index, x, z) then
                best, best_distance, best_x, best_z = index, distance, x, z
            end
        end
    end
    if best == nil then
        return false
    end
    if #picture.enemies_near(best_x, best_z, 50) * 3 > escort & 0xFFFFFFFF then
        return false
    end
    squad.assign(slot, into)
    if site.cell(true, best) then
        set_value(into, rules.value_site, -1 - best)
    end
    return true
end

-- Gives every member its work.
local function employ(number, danger)
    local index = 1
    while index <= squad.size(number) do
        local slot = squad.member(number, index)
        if units.takes_orders(slot) then
            local row = facts.type(unit.type(slot))
            if row.choices == 0 then
                if unit.mobile(slot) then
                    orders.patrol(number, slot, danger)
                end
            elseif unit.flags(slot) & rules.unit_structure ~= 0 then
                orders.train(number, slot)
            else
                local works = false
                if row.capabilities & rules.commander == 0 then
                    local kind = unit.order(slot)
                    if kind ~= nil then
                        local code = order.code(kind)
                        works = code == 1 or code == 2
                    end
                end
                if not works and unit.mobile(slot) then
                    orders.build(number, slot, danger)
                end
            end
        end
        index = index + 1
    end
end

-- Sends the gathered ground and flying units away as one army.
--
-- They join the squad behind the strike squad that was opened, which brings
-- them forward on its own turn. The strike squad keeps what it needs to stay
-- whole in its numbers 2 and 3.
local function send_army(number, ground, ground_full, air, air_full)
    local into = squads.open_ground()
    if into == 0 then
        return
    end
    set_value(into, rules.value_command, 0)
    set_value(into, rules.value_smallest, 0)
    if ground_full then
        send(number, into + 1, ground, rules.class_ground_army)
        set_value(into, rules.value_command, value(into, rules.value_command) + ground)
        set_value(
            into, rules.value_smallest,
            value(into, rules.value_smallest) + draw(divide(i32(ground * 2), 3))
        )
        budgets.roll_ground(number)
    end
    if air > 0 then
        if air_full and draw(3) ~= 0 then
            send(number, squads.open_air(), air, rules.class_air_army)
            set_value(into, rules.value_command, air)
            set_value(into, rules.value_smallest, draw(divide(i32(air * 2), 3)))
        else
            send(number, into + 1, air, rules.class_air_army)
            set_value(into, rules.value_command, value(into, rules.value_command) + air)
            set_value(
                into, rules.value_smallest,
                value(into, rules.value_smallest) + draw(divide(i32(air * 2), 3))
            )
        end
        if air_full then
            budgets.roll_air(number)
        end
    end
end

-- What a squad may send of a class, and whether that is its whole budget.
local function gathered(number, class, quota, budget)
    local count = units.count_ready(number, class)
    local limit = value(number, budget)
    if limit < 0 then
        count = i32(count - value(number, quota))
        limit = i32(-limit)
    end
    return count, count >= limit
end

-- One turn of a builder squad.
function build.run(number, tick)
    squad.set_wake(number, tick + draw(30) + 15)
    if squad.size(number) == 0 then
        set_value(number, rules.value_site, 0)
        return
    end
    if value(number, rules.value_site) ~= 0 and squads.claimed_site(number) == nil then
        set_value(number, rules.value_site, 0)
    end
    local x, _, z = squads.position(number)
    if x == nil then
        return
    end
    employ(number, picture.enemy_within(x, z, squads.radius(number, 0)))

    local home = number == rules.builder_first
    if divide(picture.unit_count(), home and 20 or 30) > value(number, rules.quota_builders) then
        budgets.raise(number, rules.quota_builders)
        budgets.raise(number, rules.quota_ground)
        budgets.raise(number, rules.quota_air)
        budgets.raise(number, rules.quota_naval)
    end
    local idle = units.count_ready(number, rules.class_idle_builder)
    if not home then
        idle = idle - 1
    end
    local surplus =
        i32(units.count_ready(number, rules.class_builder) - value(number, rules.quota_builders))
    local ground, ground_full =
        gathered(number, rules.class_ground_army, rules.quota_ground, rules.budget_ground)
    local air, air_full = gathered(number, rules.class_air_army, rules.quota_air, rules.budget_air)
    local naval, naval_full =
        gathered(number, rules.class_naval_army, rules.quota_naval, rules.budget_naval)

    local lent = false
    if surplus > 0 and draw(2) == 0 then
        local found = nearest_short(number, rules.class_builder, rules.quota_builders)
        if found ~= 0 then
            lend(number, found, 1, rules.class_builder)
            lent = true
        end
    end
    if not lent and (surplus > 0 or idle > 0) then
        local into = squads.empty_builder()
        local escort = ground > 0 and ground or (air > 0 and air or 0)
        if into ~= 0 and found_squad(number, into, escort) then
            if ground > 0 then
                send(number, into, ground, rules.class_ground_army)
                if ground_full then
                    budgets.roll_ground(number)
                    ground_full = false
                end
            end
            if air > 0 then
                send(number, into, air, rules.class_air_army)
                if air_full then
                    budgets.roll_air(number)
                    air_full = false
                end
            end
        end
    end
    if ground > 0 and draw(10) == 0 then
        local found = nearest_short(number, rules.class_ground_army, rules.quota_ground)
        if found ~= 0 then
            lend(number, found, 1, rules.class_ground_army)
            ground_full = false
            budgets.roll_ground(number)
        end
    end
    if air > 0 and draw(10) == 0 then
        local found = nearest_short(number, rules.class_air_army, rules.quota_air)
        if found ~= 0 then
            lend(number, found, 1, rules.class_air_army)
            air_full = false
            budgets.roll_air(number)
        end
    end
    if ground_full or air_full then
        send_army(number, ground, ground_full, air, air_full)
    end
    if naval_full then
        local into = squads.open_naval()
        if into ~= 0 then
            send(number, into + 1, naval, rules.class_naval_army)
            set_value(into, rules.value_command, naval)
            set_value(into, rules.value_smallest, draw(divide(i32(naval * 2), 3)))
            budgets.roll_naval(number)
        end
    end
end

return build
