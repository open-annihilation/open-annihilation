-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- What the seat keeps for every unit type: how many it has, how many it may
-- have, how much the profile wants it, and its priority now.
--
-- The counts are taken anew every tick. The rest is also written to the
-- seat's own record, so that a saved game keeps it.

local rules = require("rules")
local facts = require("facts")
local numbers = require("numbers")

local knowledge = {
    -- Units of a type, finished and not.
    live = {},
    -- Finished units of a type.
    finished = {},
    -- The profile's weight, 0 to 100.
    percent = {},
    percent_locked = {},
    -- The most the seat builds of a type, or -1 for no limit.
    limit = {},
    limit_locked = {},
    priority = {},
    -- How much a unit of the type pulls the middle of the seat's units.
    pull = {},
    -- Every live unit of the seat.
    total = 0,
}

local unit = kingdoms.unit
local seat = kingdoms.seat
local tables = kingdoms.tables

local full_weight = 100
local no_limit = -1
local building_pull = 40
local maker_pull = 20

knowledge.type_count = kingdoms.match.type_count()

local function clear_counts()
    local live, finished = knowledge.live, knowledge.finished
    for index = 0, knowledge.type_count - 1 do
        live[index] = 0
        finished[index] = 0
    end
end

-- The tables of a new match.
function knowledge.reset()
    clear_counts()
    knowledge.total = 0
    for index = 0, knowledge.type_count - 1 do
        local pull = 0
        if index > 0 then
            local row = facts.type(index)
            pull = (row.structure and building_pull or 0) + (row.has_menu and maker_pull or 0)
        end
        knowledge.pull[index] = pull
        knowledge.percent[index] = full_weight
        knowledge.percent_locked[index] = false
        knowledge.limit[index] = no_limit
        knowledge.limit_locked[index] = false
        knowledge.priority[index] = 0
    end
end

-- The tables of a match that was under way.
function knowledge.restore()
    clear_counts()
    for index = 0, knowledge.type_count - 1 do
        knowledge.pull[index] = tables.pull(index)
        knowledge.percent[index], knowledge.percent_locked[index] = tables.percent(index)
        knowledge.limit[index], knowledge.limit_locked[index] = tables.limit(index)
        knowledge.priority[index] = tables.priority(index)
        knowledge.live[index], knowledge.finished[index] = tables.counts(index)
    end
    knowledge.total = tables.total()
end

-- Writes the profile's tables to the seat's record.
function knowledge.keep_profile()
    for index = 0, knowledge.type_count - 1 do
        tables.set_percent(index, knowledge.percent[index], knowledge.percent_locked[index])
        tables.set_limit(index, knowledge.limit[index], knowledge.limit_locked[index])
    end
end

-- Counts the seat's units by type.
function knowledge.count()
    clear_counts()
    local live, finished = knowledge.live, knowledge.finished
    local total = 0
    local wanted = rules.unit_alive
    local mask = wanted | rules.unit_held
    for slot = seat.first_unit(), seat.last_unit() do
        if unit.flags(slot) & mask == wanted then
            local index = unit.type(slot)
            total = total + 1
            live[index] = numbers.i16(live[index] + 1)
            if unit.finished(slot) then
                finished[index] = numbers.i16(finished[index] + 1)
            end
        end
    end
    knowledge.total = total
end

-- Whether the seat may have one more of a type.
function knowledge.allows(index)
    if index <= 0 or index >= knowledge.type_count then
        return false
    end
    local limit = knowledge.limit[index]
    return limit == no_limit or knowledge.live[index] < limit
end

return knowledge
