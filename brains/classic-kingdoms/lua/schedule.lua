-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The seat's clock: every few ticks new units join squads, and on every tick
-- the squads whose time has come take their turns, lowest number first.

local air_patrol = require("tasks.air_patrol")
local build = require("build")
local facts = require("facts")
local numbers = require("numbers")
local rally = require("tasks.rally")
local rules = require("rules")
local squads = require("squads")
local strike = require("tasks.strike")
local units = require("units")

local schedule = {}

local unit = kingdoms.unit
local seat = kingdoms.seat
local squad = kingdoms.squad
local match = kingdoms.match
local record = kingdoms.schedule

local opening_ticks = 30
local offensive = 2
local idle_delay = 1800
local crusade = 1

-- One turn of the idle squad: it does nothing for a minute.
local function rest(number, tick)
    squad.set_wake(number, tick + idle_delay)
end

-- The task of every squad, by its number, and its name in the shadow's logs.
-- Squads without one never wake.
local tasks, names = {}, {}
for number = rules.builder_first, rules.builder_last do
    tasks[number], names[number] = build.run, "builder"
end
for _, band in ipairs({
    { rules.ground_first, rules.ground_last },
    { rules.naval_first, rules.naval_last },
    { rules.reserve_squad, rules.reserve_squad },
}) do
    for number = band[1], band[2], 2 do
        tasks[number], names[number] = strike.run, "strike"
        tasks[number + 1], names[number + 1] = rally.run, "rally"
    end
end
for number = rules.air_first, rules.air_last do
    tasks[number], names[number] = air_patrol.run, "air-patrol"
end
tasks[rules.idle_squad], names[rules.idle_squad] = rest, "rest"

-- Lets held units go from their squads.
local function release_held()
    local wanted = rules.unit_alive | rules.unit_held
    for slot = seat.first_unit(), seat.last_unit() do
        if unit.flags(slot) & wanted == wanted and unit.squad(slot) ~= -1 then
            squad.assign(slot, -1)
        end
    end
end

-- The builder squad a unit starts in: the nearest one it stands in reach of,
-- an empty one, or the idle squad.
local function opening_squad(slot)
    local at_x, at_z = unit.x(slot), unit.z(slot)
    local nearest = squads.nearest_builder(at_x, at_z, 0)
    if nearest > 0 then
        local reach = squads.radius(nearest, 1)
        local x, _, z = squads.position(nearest)
        if reach and x then
            local apart =
                kingdoms.map.distance(numbers.i32(x - at_x), numbers.i32(z - at_z))
            if numbers.high_word(apart) <= reach then
                return nearest
            end
        end
    end
    local empty = squads.empty_builder()
    return empty == 0 and rules.idle_squad or empty
end

-- The first assignment. The monarch founds the first builder squad on the
-- seat's start site. In a crusade the units the map gives the seat are spread
-- over builder squads instead.
local function open_squads()
    local first, last = seat.first_unit(), seat.last_unit()
    local in_crusade = match.kind() == crusade
    for slot = first, last do
        if units.live(slot) and
            facts.type(unit.type(slot)).capabilities & rules.commander ~= 0 then
            squad.assign(slot, rules.builder_first)
            if not in_crusade then
                local start = seat.start_site()
                if kingdoms.site.cell(false, start) then
                    squad.set_value(rules.builder_first, rules.value_site, start + 1)
                end
            end
        end
    end
    if not in_crusade then
        return
    end
    for slot = first, last do
        if units.live(slot) and
            facts.type(unit.type(slot)).capabilities & rules.yard_solid ~= 0 then
            squad.assign(slot, opening_squad(slot))
        end
    end
    for slot = first, last do
        if units.live(slot) and unit.squad(slot) <= 0 and
            facts.type(unit.type(slot)).traits & rules.builder ~= 0 then
            squad.assign(slot, opening_squad(slot))
        end
    end
    for number = rules.builder_first, rules.builder_last do
        if squad.size(number) ~= 0 then
            return
        end
    end
    for slot = first, last do
        if units.live(slot) then
            squad.assign(slot, rules.idle_squad)
        end
    end
end

-- From the tick the map asks for, everything that can fight and walk joins
-- one army.
local function gather_army(tick)
    local due = seat.gathering_tick()
    if due == 0 or tick < due then
        return
    end
    for slot = seat.first_unit(), seat.last_unit() do
        if units.live(slot) then
            local number = unit.squad(slot)
            if number ~= rules.gathered_squad and number ~= rules.reserve_squad and
                unit.flags(slot) & rules.unit_armed ~= 0 and unit.mobile(slot) and
                facts.type(unit.type(slot)).choices <= 0 then
                kingdoms.aim.stance(slot, offensive)
                kingdoms.order.drop(slot)
                squad.assign(slot, rules.gathered_squad)
            end
        end
    end
end

-- Units without a squad join the nearest builder squad.
local function place_newcomers()
    for slot = seat.first_unit(), seat.last_unit() do
        if units.takes_orders(slot) and unit.squad(slot) == 0 then
            kingdoms.aim.stance(slot, offensive)
            local number = squads.nearest_builder(unit.x(slot), unit.z(slot), 0)
            squad.assign(slot, number > 0 and number or rules.spare_builder_first)
        end
    end
end

-- One tick of the squads.
function schedule.run(tick)
    local countdown = record.countdown()
    record.set_countdown(numbers.i32(countdown - 1))
    if countdown == -0x80000000 then
        countdown = 0x7FFFFFFF
    end
    local released = false
    if countdown - 1 < 1 then
        record.set_countdown(numbers.draw(7) + 3)
        release_held()
        released = true
        if not record.opened() then
            record.set_opened(true)
            if tick <= opening_ticks then
                open_squads()
            end
        end
        gather_army(tick)
        place_newcomers()
    end
    for number = 0, rules.squad_count - 1 do
        local wake = squad.wake(number)
        if wake ~= nil and wake <= tick then
            if not released then
                release_held()
                released = true
            end
            local task = tasks[number]
            if task then
                brain.section(names[number])
                task(number, tick)
            end
        end
    end
end

return schedule
