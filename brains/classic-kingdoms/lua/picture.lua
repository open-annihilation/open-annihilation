-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The seat's picture of the map: which enemies and allies it sees, which
-- enemies are marked, and the middle of its own units. It is drawn anew every
-- seventh tick, and between two drawings a unit may move or die.

local facts = require("facts")
local knowledge = require("knowledge")
local numbers = require("numbers")
local priorities = require("priorities")
local rules = require("rules")

local picture = {}

local unit = kingdoms.unit
local seat = kingdoms.seat
local record = kingdoms.picture
local i32 = numbers.i32
local flags_of = unit.flags
local alive = rules.unit_alive
local live_mask = alive | rules.unit_held

local interval = 7
local priority_period = 30
local unit_scale = 1.52587890625e-05

local seen_enemies = {}
local marked_enemies = {}
local seen_allies = {}
local targeting = false
local middle_x, middle_y, middle_z = 0, 0, 0

-- A double rounded to single precision.
local function single(value)
    return f32(value):tonumber()
end

local function draw_lists()
    local enemies, marked, allies = {}, {}, {}
    local sum_x, sum_y, sum_z, weights = 0.0, 0.0, 0.0, 0.0
    local own = seat.index()
    local allied = {}
    for index = 0, 10 do
        allied[index] = seat.allied(index)
    end
    targeting = false
    for slot = 1, kingdoms.match.last_unit() do
        local flags = flags_of(slot)
        if flags & live_mask == alive then
            local owner = unit.seat(slot)
            if not allied[owner] then
                if flags & rules.unit_passed == 0 and unit.seen(slot) then
                    enemies[#enemies + 1] = slot
                end
                if flags & rules.unit_marked ~= 0 then
                    marked[#marked + 1] = slot
                end
            else
                if unit.seen(slot) then
                    allies[#allies + 1] = slot
                end
                if owner == own and unit.finished(slot) then
                    local index = unit.type(slot)
                    if facts.type(index).traits & rules.targeting_upgrade ~= 0 and
                        unit.activity(slot) & rules.active ~= 0 then
                        targeting = true
                    end
                    local pull = knowledge.pull[index]
                    sum_x = single(sum_x + unit.x(slot) * unit_scale * pull)
                    sum_y = single(sum_y + unit.y(slot) * unit_scale * pull)
                    sum_z = single(sum_z + unit.z(slot) * unit_scale * pull)
                    weights = single(weights + pull)
                end
            end
        end
    end
    if weights ~= 0.0 then
        sum_x = single(sum_x / weights)
        sum_y = single(sum_y / weights)
        sum_z = single(sum_z / weights)
    end
    middle_x = numbers.truncate(sum_x * 65536.0)
    middle_y = numbers.truncate(sum_y * 65536.0)
    middle_z = numbers.truncate(sum_z * 65536.0)
    seen_enemies, marked_enemies, seen_allies = enemies, marked, allies
end

-- The end of the seat's turn: a new picture when it is due, sometimes new
-- build priorities, and the counts. The seat's record is drawn after this
-- turn, and notes the tick.
function picture.refresh(tick)
    if (record.drawn_at() + interval) & 0xFFFFFFFF <= tick then
        draw_lists()
        if numbers.draw(priority_period) == 0 then
            priorities.write(numbers.draw, seat.unit_count(), seat.mana())
        end
    end
    knowledge.count()
end

-- Takes over the picture of a match that was under way.
function picture.restore()
    seen_enemies = record.enemies()
    marked_enemies = record.marked()
    seen_allies = record.allies()
    targeting = record.targeting()
    middle_x, middle_y, middle_z = record.middle()
end

local function within(list, x, z, reach, kept)
    local limit = i32(reach * reach)
    for index = 1, #list do
        local slot = list[index]
        if flags_of(slot) & live_mask == alive then
            local across, down = i32(x - unit.x(slot)), i32(z - unit.z(slot))
            if ((across * across) >> 32) + ((down * down) >> 32) <= limit then
                kept[#kept + 1] = slot
            end
        end
    end
    return kept
end

-- The enemies in reach of a point. With a targeting upgrade, marked enemies
-- stand in when none is seen.
function picture.enemies_near(x, z, reach)
    local kept = within(seen_enemies, x, z, reach, {})
    if targeting and #kept == 0 then
        within(marked_enemies, x, z, reach, kept)
    end
    return kept
end

-- The allied units in reach of a point, the seat's own among them.
function picture.allies_near(x, z, reach)
    return within(seen_allies, x, z, reach, {})
end

-- Whether a seen enemy is in reach of a point.
function picture.enemy_within(x, z, reach)
    local limit = i32(reach * reach)
    for index = 1, #seen_enemies do
        local slot = seen_enemies[index]
        if flags_of(slot) & live_mask == alive and
            numbers.apart(x, z, unit.x(slot), unit.z(slot)) <= limit then
            return true
        end
    end
    return false
end

-- The middle of the seat's units, by their pull.
function picture.middle()
    return middle_x, middle_y, middle_z
end

function picture.unit_count()
    return knowledge.total
end

return picture
