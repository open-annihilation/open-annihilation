-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- What to build and where: the draw over a builder's menu, the search for a
-- free footprint, and the sacred site nearest to a point.

local facts = require("facts")
local knowledge = require("knowledge")
local numbers = require("numbers")
local rules = require("rules")

local place = {}

local map = kingdoms.map
local unit = kingdoms.unit
local site = kingdoms.site
local draw = numbers.draw
local divide = numbers.divide
local i32 = numbers.i32
local i16 = numbers.i16

local attempts = 30
local short_range = 1000

-- How much the seat wants one more of a type: its priority, scaled by the
-- profile's weight. 0 at the type's limit.
local function weight_of(index)
    if not knowledge.allows(index) then
        return 0
    end
    return divide(knowledge.percent[index] * knowledge.priority[index] * 100, 10000)
end

-- Draws one type from a builder's menu, or 0. Only types that stand on a
-- sacred site, or only the others, take part. Each candidate replaces the
-- last with a chance of its weight in the total so far. A type of another
-- side is refused after it was drawn.
function place.draw_type(slot, sacred)
    local row = facts.type(unit.type(slot))
    if row.choices <= 0 then
        return 0
    end
    local menu = facts.menu(row)
    local chosen, total = 0, 0
    for at = 1, #menu do
        local index = menu[at]
        local weight = weight_of(index)
        if weight > 0 and facts.type(index).on_sacred_site == sacred then
            total = total + weight
            if draw(total) < weight then
                chosen = index
            end
        end
    end
    if chosen == 0 or facts.type(chosen).side ~= row.side then
        return 0
    end
    return chosen
end

-- One axis of a drawn cell: the point is brought to the seat's grid, moved by
-- the grid's own offset, and jittered inside the grid's step.
local function grid_cell(point, offset, footprint, step, phase, margin)
    local shifted = i32(point - offset + 0x80000 - footprint * 0x80000)
    local tile = shifted // 0x100000
    local jitter = draw(step - footprint - margin)
    return i16(divide(tile, step) * step + phase + jitter)
end

-- Draws up to thirty cells around a point until one takes the type's
-- footprint. An armed structure of short range that builds nothing stays
-- closer. Returns the cell, or nil.
local function find_cell(row, x, z, radius)
    local step_x, step_z, phase_x, phase_z, margin = kingdoms.grid.read(row.shallowest >= 0)
    local close = false
    if row.structure and row.traits & rules.has_weapons ~= 0 then
        close = facts.type_weapon(row, 0).range < short_range and row.choices == 0
    end
    for _ = 1, attempts do
        local distance
        if close then
            local half = divide(radius, 2)
            repeat
                distance = draw(half) + draw(half) + draw(half)
            until distance <= radius
        else
            distance = draw(radius)
        end
        local direction = draw(0x10000)
        local reach = fixed.raw(i32(distance << 16))
        local column = grid_cell(
            x, geometry.sine_scaled(direction, reach):raw(), row.footprint_x,
            step_x, phase_x, margin
        )
        local line = grid_cell(
            z, geometry.cosine_scaled(direction, reach):raw(), row.footprint_z,
            step_z, phase_z, margin
        )
        if map.fits(row.index, 0, column, line, false) and
            not map.on_sacred_site(column, line, row.footprint_x, row.footprint_z) then
            return column, line
        end
    end
    return nil
end

-- The top left cell of a footprint around a point on one axis.
local function origin_cell(point, footprint)
    local shifted = i32(point - footprint * 0x80000 + 0x80000)
    return shifted // 0x100000
end

-- The nearest sacred site in reach that takes the type's footprint. Returns
-- its cell, or nil.
local function find_sacred(row, x, z, radius)
    local column = origin_cell(x, row.footprint_x)
    local line = origin_cell(z, row.footprint_z)
    local best = i32(radius * 2)
    local found_column, found_line
    for index = 0, site.count(true) - 1 do
        local at_column, at_line = site.cell(true, index)
        if at_column then
            local across, down = (column - at_column) * 16, (line - at_line) * 16
            local distance = numbers.truncate(math.sqrt(across * across + down * down))
            if distance <= radius and distance < best and
                map.on_sacred_site(at_column, at_line, 1, 1) and
                map.fits(row.index, 0, at_column, at_line, false) then
                found_column, found_line, best = at_column, at_line, distance
            end
        end
    end
    return found_column, found_line
end

-- Finds where a type goes around a point: the middle of its footprint, or nil.
function place.find(row, x, z, radius)
    local column, line
    if row.on_sacred_site then
        column, line = find_sacred(row, x, z, radius)
    else
        column, line = find_cell(row, x, z, radius)
    end
    if column == nil then
        return nil
    end
    return i32((row.footprint_x + column * 2) << 19), i32((row.footprint_z + line * 2) << 19)
end

place.weight_of = weight_of

return place
