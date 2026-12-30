-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- One turn of a flying squad: send the hurt home, and patrol to a point
-- drawn on the map or on its edge.

local numbers = require("numbers")
local rules = require("rules")
local squads = require("squads")
local strike = require("tasks.strike")

local air_patrol = {}

local unit = kingdoms.unit
local squad = kingdoms.squad
local draw = numbers.draw
local i32 = numbers.i32

local command_patrol = 9

-- Draws anywhere on the map, or somewhere along one of its edges. A side that
-- loses its last coin is the edge at 0.
local function draw_point()
    local width, height = kingdoms.map.size()
    local x, z = 0, 0
    if draw(2) == 0 then
        x = i32(draw(width) << 16)
        z = i32(draw(height) << 16)
    elseif draw(2) == 0 then
        x = i32(draw(width) << 16)
        if draw(2) == 0 then
            z = i32((height + 0xFFFF) << 16)
        end
    else
        if draw(2) == 0 then
            x = i32((width + 0xFFFF) << 16)
        end
        z = i32(draw(height) << 16)
    end
    return x, z
end

function air_patrol.run(number, tick)
    squad.set_wake(number, tick + draw(30) + 15)
    if squad.size(number) == 0 then
        squad.set_engaged(number, 0)
        return
    end
    local x, _, z = squads.position(number)
    if x == nil then
        return
    end
    local refuge = squads.refuge(number, x, z)
    local flying = false
    local leaving = {}
    local members = squad.members(number)
    for index = 1, #members do
        local slot = members[index]
        if strike.too_hurt(slot) then
            leaving[#leaving + 1] = slot
        else
            local _, marks = unit.order(slot)
            if marks and marks & rules.order_droppable == 0 then
                flying = true
            end
        end
    end
    if #leaving ~= 0 then
        strike.send_home(leaving, refuge)
    end
    if squad.size(number) == 0 then
        squad.set_engaged(number, 0)
        return
    end
    squad.set_engaged(number, 1)
    if flying and draw(30) ~= 0 then
        return
    end
    local to_x, to_z = draw_point()
    kingdoms.order.squad(number, command_patrol, to_x, 0, to_z, 0, 0)
end

return air_patrol
