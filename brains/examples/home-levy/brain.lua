-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The monarch stays home. Its death is the seat's loss. From its own build
-- menu the script picks a land income building, the one whose metalmake is
-- highest, and a land yard that builds a land fighter. The fighter is the
-- cheapest, and on a tie the one with the longest range. The monarch builds
-- two of those yards, then the income building. Each finished yard keeps
-- replacing that fighter as soldiers die. A fighter walks toward a seen
-- monarch, or else the nearest enemy this seat can see, and fires on that
-- ground inside its own weapon range. With nothing in sight the fighters
-- scout around the point opposite their monarch. Nothing here is a stored
-- start or a side's unit name.

local hooks = {}
local barracks, soldier, income
local reach = 0
local plan = {}
local placed = 0
local failures = 0
local site = 1
local next_yard = 1
local sent = {}
local waiting_since = nil
local aim_x, aim_z

local sites = {
    {300, 300},
    {-300, 300},
    {300, -300},
    {-300, -300},
    {480, 160},
    {-160, 480},
    {480, -160},
    {-480, 160},
    {200, 80},
    {-200, 80},
    {200, -80},
    {-200, -80},
    {80, 200},
    {-80, 200},
    {80, -200},
    {-80, -200},
    {640, 240},
    {-640, 240},
    {640, -240},
    {-640, -240},
}

local function whole(value)
    if type(value) == "userdata" and type(value.tonumber) == "function" then
        return math.floor(value:tonumber())
    end
    if type(value) == "number" then
        return math.floor(value)
    end
    return nil
end

local function number_of(record, key)
    local value = record[key]
    if type(value) == "userdata" and type(value.tonumber) == "function" then
        return value:tonumber()
    end
    if type(value) == "number" then
        return value
    end
    return 0
end

local function land(record)
    return number_of(record, "minwaterdepth") <= 0
end

local function structure(record)
    return record.bmcode == 0 and record.canmove ~= true and record.canfly ~= true and land(record)
end

local function fighter(record)
    return record.canmove == true and record.canattack == true and record.builder ~= true and
        record.canfly ~= true and record.bmcode == 1 and land(record)
end

local function yard_record(record)
    -- A yard is any land builder that is not the monarch. Kingdoms yards are
    -- not all published with bmcode 0, so the structure test is not used here.
    return record.builder == true and record.commander ~= true and land(record)
end

local function income_record(record)
    return structure(record) and record.builder ~= true and record.commander ~= true and
        number_of(record, "metalmake") > 0
end

local function cheaper(cost, span, best_cost, best_span)
    if best_cost == nil then
        return true
    end
    if cost < best_cost - 0.0001 then
        return true
    end
    if cost > best_cost + 0.0001 then
        return false
    end
    return span > best_span
end

local function choose(menu)
    local plant, unit, price, span = nil, nil, nil, nil
    local mine, rate = nil, nil
    if type(menu) ~= "table" then
        return nil, nil, nil
    end
    for index = 1, #menu do
        local made = menu[index]
        if income_record(made) then
            local made_rate = number_of(made, "metalmake")
            if mine == nil or made_rate > rate then
                mine, rate = made, made_rate
            end
        end
        if yard_record(made) then
            local built = game.build_menu(made)
            if type(built) == "table" then
                for slot = 1, #built do
                    local body = built[slot]
                    if fighter(body) then
                        local cost = number_of(body, "buildcostmetal")
                        local weapon = number_of(body, "range")
                        if cheaper(cost, weapon, price, span) then
                            plant, unit, price, span = made, body, cost, weapon
                        end
                    end
                end
            end
        end
    end
    return plant, unit, mine
end

local function monarch()
    local units = me:units()
    for index = 1, #units do
        if units[index].monarch == true then
            return units[index]
        end
    end
    return nil
end

local function prepare(king)
    if barracks ~= nil or income ~= nil then
        return
    end
    if king.type == nil then
        return
    end
    local menu = game.build_menu(king.type)
    barracks, soldier, income = choose(menu)
    reach = 0
    if soldier ~= nil then
        reach = number_of(soldier, "range")
    end
    plan = {}
    -- The second yard comes before income so soldiers keep coming while the
    -- income building looks for a site.
    if barracks ~= nil and barracks.unitname ~= nil then
        plan[#plan + 1] = barracks.unitname
        plan[#plan + 1] = barracks.unitname
    end
    if income ~= nil and income.unitname ~= nil and
        (barracks == nil or income.unitname ~= barracks.unitname) then
        plan[#plan + 1] = income.unitname
    end
end

local function count_named(name)
    local count = 0
    local units = me:units()
    for index = 1, #units do
        if units[index].type_name == name then
            count = count + 1
        end
    end
    return count
end

local function ordered_count(name)
    local count = 0
    for index = 1, placed do
        if plan[index] == name then
            count = count + 1
        end
    end
    return count
end

local any_full

-- An accepted order can still leave no building. Give it this long, then
-- stop and try the next offset.
local hang_ticks = 500

local function order_building(king, tick)
    if placed > 0 then
        local name = plan[placed]
        if count_named(name) < ordered_count(name) then
            if waiting_since == nil or tick - waiting_since <= hang_ticks then
                return
            end
            placed = placed - 1
            waiting_since = nil
            if king.stop ~= nil then
                king:stop()
            end
            return
        end
        waiting_since = nil
        if placed >= #plan or not any_full(name) then
            return
        end
    end
    if placed >= #plan then
        return
    end
    if site > #sites then
        site = 1
    end
    local spot = sites[site]
    local built = king:build(
        plan[placed + 1], {x = king.x + spot[1], y = king.y, z = king.z + spot[2]}
    )
    site = site + 1
    if built then
        placed = placed + 1
        failures = 0
        waiting_since = tick
        return
    end
    failures = failures + 1
    if failures >= #sites then
        table.remove(plan, placed + 1)
        failures = 0
        site = 1
    end
end

any_full = function(name)
    local units = me:units()
    for index = 1, #units do
        local unit = units[index]
        if unit.type_name == name then
            local health = unit.health
            local full = unit.max_health
            if type(health) == "number" and type(full) == "number" and full > 0 and
                health >= full then
                return true
            end
        end
    end
    return false
end

local function wanted(tick)
    local count = 8 + math.floor(tick / 600)
    if count > 48 then
        count = 48
    end
    return count
end

local function soldier_count()
    if soldier == nil or soldier.unitname == nil then
        return 0
    end
    local count = 0
    local units = me:units()
    for index = 1, #units do
        local unit = units[index]
        if unit.type_name == soldier.unitname and unit.monarch ~= true then
            local health = unit.health
            if type(health) == "number" and health > 0 then
                count = count + 1
            end
        end
    end
    return count
end

local function finished_yard(unit)
    if barracks == nil or unit.type_name ~= barracks.unitname then
        return false
    end
    local health = unit.health
    local full = unit.max_health
    return type(health) == "number" and type(full) == "number" and full > 0 and health >= full
end

local function queue_soldiers(tick)
    if barracks == nil or soldier == nil or soldier.unitname == nil then
        return
    end
    -- Count soldiers that are alive, not orders ever given. Dead ones are
    -- replaced until the yard is holding the target again.
    local need = wanted(tick) - soldier_count()
    if need < 1 then
        return
    end
    local units = me:units()
    local yards = {}
    for index = 1, #units do
        if finished_yard(units[index]) then
            yards[#yards + 1] = units[index]
        end
    end
    if #yards == 0 then
        return
    end
    if next_yard > #yards then
        next_yard = 1
    end
    local batch = need
    if batch > 2 then
        batch = 2
    end
    yards[next_yard]:queue(soldier.unitname, batch)
    next_yard = next_yard + 1
end

local function far_corner(king)
    if game.map == nil then
        return nil, nil
    end
    local x = whole(king.x)
    local z = whole(king.z)
    local width = game.map.world_width
    local height = game.map.world_height
    if x == nil or z == nil or type(width) ~= "number" or type(height) ~= "number" then
        return nil, nil
    end
    if width <= 128 or height <= 128 then
        return nil, nil
    end
    -- The other seat of a symmetric map stands opposite this monarch.
    local corner_x = width - x
    local corner_z = height - z
    if corner_x < 64 then
        corner_x = 64
    elseif corner_x > width - 64 then
        corner_x = width - 64
    end
    if corner_z < 64 then
        corner_z = 64
    elseif corner_z > height - 64 then
        corner_z = height - 64
    end
    return corner_x, corner_z
end

local function hold_distance()
    if reach <= 0 then
        return 48
    end
    local hold = math.floor(reach * 0.85)
    if hold < 24 then
        hold = 24
    end
    return hold
end

local function nearest_seen(unit)
    local seen = me.seen
    if type(seen) ~= "table" then
        return nil
    end
    local ux = whole(unit.x)
    local uz = whole(unit.z)
    if ux == nil or uz == nil then
        return nil
    end
    local best, best_d, monarch_target = nil, nil, nil
    for index = 1, #seen do
        local other = seen[index]
        if other.alive ~= false then
            local ox = whole(other.x)
            local oz = whole(other.z)
            if ox ~= nil and oz ~= nil then
                if other.monarch == true then
                    monarch_target = other
                end
                local dx = ox - ux
                local dz = oz - uz
                local dist = math.sqrt(dx * dx + dz * dz)
                if best == nil or dist < best_d then
                    best, best_d = other, dist
                end
            end
        end
    end
    if monarch_target ~= nil then
        return monarch_target
    end
    return best
end

local function order_move(unit, x, z)
    return unit:move({x = x, y = unit.y, z = z}) == true
end

local function bombard(unit, tick, target, tx, tz, hold, spacing)
    local id = unit.slot
    if sent[id] ~= nil and tick - sent[id] < 60 then
        return
    end
    local ux = whole(unit.x)
    local uz = whole(unit.z)
    if ux == nil or uz == nil or tx == nil or tz == nil then
        return
    end
    local dx = tx - ux
    local dz = tz - uz
    local dist = math.sqrt(dx * dx + dz * dz)
    local given = false
    if target == nil then
        -- The opposite point is a guess. Spread out over a three-by-three
        -- grid and walk to each post so the far side comes into sight.
        local x = tx + (id % 3 - 1) * spacing
        local z = tz + (math.floor(id / 3) % 3 - 1) * spacing
        x = math.max(64, math.min(game.map.world_width - 64, x))
        z = math.max(64, math.min(game.map.world_height - 64, z))
        given = order_move(unit, x, z)
    elseif dist <= hold then
        -- Fire at the seen unit's ground so the soldier stays at weapon
        -- range. A chase order is only the fallback when that shot is refused.
        given = unit:attack_ground({x = tx, y = unit.y, z = tz}) == true
        if not given then
            local attacked, result = pcall(function()
                return unit:attack(target)
            end)
            given = attacked and result == true
        end
    else
        local scale = (dist - hold) / dist
        local step_x = math.floor(ux + dx * scale)
        local step_z = math.floor(uz + dz * scale)
        given = order_move(unit, step_x, step_z)
    end
    if given then
        sent[id] = tick
    end
end

local function finished_soldier(unit)
    if soldier == nil or unit.type_name ~= soldier.unitname then
        return false
    end
    if unit.monarch == true then
        return false
    end
    local health = unit.health
    local full = unit.max_health
    if type(health) ~= "number" or health <= 0 then
        return false
    end
    if sent[unit.slot] ~= nil then
        return true
    end
    if type(full) ~= "number" or full <= 0 then
        return false
    end
    return health >= full
end

function hooks.fits()
    return true
end

function hooks.start()
    brain.interface(2)
end

function hooks.onTick(tick)
    local king = monarch()
    if king == nil then
        return
    end
    prepare(king)
    if tick % 30 == 10 or waiting_since ~= nil or failures > 0 then
        order_building(king, tick)
    end
    if tick % 80 == 40 then
        queue_soldiers(tick)
    end
    if tick % 30 ~= 0 or soldier == nil then
        return
    end
    if aim_x == nil then
        aim_x, aim_z = far_corner(king)
    end
    local hold = hold_distance()
    -- Alternate between a close search and a wider sweep every 600 ticks.
    local spacing = hold * (1 + math.floor(tick / 600) % 2)
    local units = me:units()
    for index = 1, #units do
        local unit = units[index]
        if finished_soldier(unit) then
            local target = nearest_seen(unit)
            local tx, tz = aim_x, aim_z
            if target ~= nil then
                tx = whole(target.x)
                tz = whole(target.z)
            end
            bombard(unit, tick, target, tx, tz, hold, spacing)
        end
    end
end

return hooks
