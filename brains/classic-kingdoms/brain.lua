-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- Classic Kingdoms: the engine's own computer player for Total Annihilation:
-- Kingdoms, written in Lua.
--
-- Every tick has the same four parts in the same order: the squads whose time
-- has come, the walk that keeps weapons aimed, the picture of the map, and the
-- counts. All of them draw from the match's own random stream, so the order
-- is part of how the player plays.

brain.interface(2)

local budgets = require("budgets")
local knowledge = require("knowledge")
local numbers = require("numbers")
local picture = require("picture")
local priorities = require("priorities")
local profile = require("profile")
local retarget = require("retarget")
local rules = require("rules")
local schedule = require("schedule")
local squads = require("squads")

local seat = kingdoms.seat
local record = kingdoms.schedule

local hooks = {}

local land_margin = 6
local water_margin = 9
local first_countdown = 30

-- A draw of the match's set-up, which was made before this seat was opened.
local function setup_draw(bound)
    if bound < 2 then
        return 0
    end
    return brain.setup_random(bound)
end

-- Draws the two grids that buildings are laid out on, for land and for water.
local function open_grids()
    for _, grid in ipairs({ { false, land_margin }, { true, water_margin } }) do
        local on_water, margin = grid[1], grid[2]
        local step_x = setup_draw(on_water and 20 or 10) + margin + 8
        local step_z = setup_draw(3) + margin + 8
        local phase_x = setup_draw(step_x) - step_x // 2
        local phase_z = setup_draw(step_z) - step_z // 2
        kingdoms.grid.set(on_water, step_x, step_z, phase_x, phase_z, margin)
    end
end

-- Sets up the seat of a new match.
local function open_seat()
    record.set_countdown(first_countdown)
    record.set_opened(false)
    record.set_ready_tick(0)
    record.set_cursor(seat.last_unit())
    squads.open_seat(function()
        budgets.open_squads(setup_draw)
    end)
    open_grids()
    knowledge.reset()
    -- The seat was set up before the map placed its first unit.
    priorities.write(setup_draw, 0, seat.setup_mana())
    profile.apply()
    knowledge.keep_profile()
end

function hooks.start()
    kingdoms.duty.take("retarget")
    kingdoms.duty.take("priorities")
    if kingdoms.match.restored() then
        knowledge.restore()
        picture.restore()
    else
        open_seat()
    end
end

function hooks.onTick(tick)
    brain.section("muster")
    schedule.run(tick)
    brain.section("retarget")
    retarget.run()
    brain.section("picture")
    picture.refresh(tick)
end

hooks.rules = rules
hooks.numbers = numbers

return hooks
