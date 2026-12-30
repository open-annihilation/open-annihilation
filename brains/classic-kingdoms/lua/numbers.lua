-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The arithmetic of the engine's integers: 32 bits that wrap, division
-- toward zero, and draws from the match's own random stream.

local numbers = {}

local shared_random = brain.shared_random

-- Keeps the low 32 bits, read as signed.
local function i32(value)
    value = value & 0xFFFFFFFF
    if value >= 0x80000000 then
        return value - 0x100000000
    end
    return value
end

-- Keeps the low 16 bits, read as signed.
local function i16(value)
    value = value & 0xFFFF
    if value >= 0x8000 then
        return value - 0x10000
    end
    return value
end

-- Divides toward zero, as the engine divides signed numbers.
local function divide(value, by)
    if (value < 0) ~= (by < 0) then
        return -((value < 0 and -value or value) // (by < 0 and -by or by))
    end
    return (value < 0 and -value or value) // (by < 0 and -by or by)
end

-- A whole number from a double, toward zero.
local function truncate(value)
    if value < 0 then
        return i32(math.ceil(value))
    end
    return i32(math.floor(value))
end

-- The whole world units of a coordinate, counted down.
local function high_word(value)
    return i16(value >> 16)
end

-- The high half of a coordinate difference squared.
local function squared_high(value)
    value = i32(value)
    return (value * value) >> 32
end

-- The two squared differences of a pair of points, added in their high halves.
local function apart(ax, az, bx, bz)
    return squared_high(ax - bx) + squared_high(az - bz)
end

-- One draw from the match's stream, from 0 to one below the bound. A bound
-- below 2 gives 0 and takes nothing from the stream.
local function draw(bound)
    if bound < 2 then
        return 0
    end
    return shared_random(bound)
end

numbers.i32 = i32
numbers.i16 = i16
numbers.divide = divide
numbers.truncate = truncate
numbers.high_word = high_word
numbers.squared_high = squared_high
numbers.apart = apart
numbers.draw = draw

return numbers
