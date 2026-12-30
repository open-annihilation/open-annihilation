-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- One turn of the squad behind a strike squad: walk to where that one is.

local rules = require("rules")
local squads = require("squads")

local rally = {}

local squad = kingdoms.squad
local command_move = 2

function rally.run(number, tick)
    squad.set_wake(number, tick + 150)
    local ahead = squad.value(number, rules.value_partner)
    if squad.size(number) == 0 or squad.size(ahead) == 0 then
        return
    end
    local x, y, z = squads.position(ahead)
    if x then
        kingdoms.order.squad(number, command_move, x, y, z, 0, -1)
    end
end

return rally
