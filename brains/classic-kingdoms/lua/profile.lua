-- SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
-- SPDX-License-Identifier: GPL-3.0-only

-- The computer player's profile: a text of weight and limit lines. A line
-- names one unit type or a category. A line that names one type is final for
-- it; a category line passes over the types that such a line has settled.

local knowledge = require("knowledge")
local numbers = require("numbers")

local profile = {}

local type_calls = kingdoms.type

local word_limit = 128
local text_limit = 126
-- A line reaches the first 512 types.
local named_types = 512

-- Splits a line at white space. A '#' ends it. A line longer than the buffer
-- keeps the part of the last word that fits.
local function split(line)
    local words = {}
    local used = 0
    local at = 1
    local length = #line
    while at <= length do
        at = string.find(line, "[^ \t-\r]", at)
        if at == nil or string.sub(line, at, at) == "#" then
            return words
        end
        local stop = string.find(line, "[ \t-\r#]", at) or length + 1
        local word = string.sub(line, at, stop - 1)
        local full = #word > text_limit - used
        if full then
            word = string.sub(word, 1, text_limit - used > 0 and text_limit - used or 0)
        end
        if #words < word_limit then
            words[#words + 1] = word
        end
        used = used + #word + 1
        if full then
            return words
        end
        at = stop
    end
    return words
end

-- The number a word starts with, or 0.
local function read_factor(word)
    local sign, rest = string.match(word, "^[ \t-\r]*([-+]?)(.*)$")
    local whole = string.match(rest, "^%d*")
    local part = string.match(rest, "^%.%d*", #whole + 1) or ""
    if whole == "" and #part < 2 then
        return 0.0
    end
    local power = string.match(rest, "^[eE][-+]?%d+", #whole + #part + 1) or ""
    local value = tonumber((whole == "" and "0" or whole) .. part .. power) + 0.0
    if sign == "-" then
        value = -value
    end
    return f32(value):tonumber()
end

-- The whole number a word starts with, or 0. It wraps in 32 bits.
local function read_limit(word)
    local sign, digits = string.match(word, "^[ \t-\r]*([-+]?)(%d*)")
    local value = 0
    for at = 1, #digits do
        value = (value * 10 + string.byte(digits, at) - 48) & 0xFFFFFFFF
    end
    return numbers.i32(sign == "-" and -value or value)
end

-- The types a line speaks of, and whether it names one type.
local function select_types(name)
    local index = type_calls.find(name)
    if index then
        return { index < named_types and index or nil }, true
    end
    return type_calls.in_category(name), false
end

local function apply_weight(name, factor)
    local chosen, single = select_types(name)
    for at = 1, #chosen do
        local index = chosen[at]
        if index > 0 and index < knowledge.type_count and
            not knowledge.percent_locked[index] then
            local percent = numbers.truncate(knowledge.percent[index] * factor)
            if percent < 1 then
                percent = 0
            elseif percent > 100 then
                percent = 100
            end
            knowledge.percent[index] = percent
            if single then
                knowledge.percent_locked[index] = true
            end
        end
    end
end

local function apply_limit(name, limit)
    local chosen, single = select_types(name)
    for at = 1, #chosen do
        local index = chosen[at]
        if index > 0 and index < knowledge.type_count and not knowledge.limit_locked[index] then
            knowledge.limit[index] = limit
            if single then
                knowledge.limit_locked[index] = true
            end
        end
    end
end

-- A `plan` line is read and changes nothing: every plan is played.
local function run(text)
    local at = 1
    while at <= #text do
        local stop = string.find(text, "\n", at, true) or #text + 1
        local words = split(string.sub(text, at, stop - 1))
        if #words > 0 and string.sub(words[1], 1, 2) ~= "//" then
            local command = string.lower(words[1])
            if command == "weight" then
                apply_weight(words[2] or "", read_factor(words[3] or ""))
            elseif command == "limit" then
                apply_limit(words[2] or "", read_limit(words[3] or ""))
            end
        end
        at = stop + 1
    end
end

-- Applies the map's profile, or the default one, and then the lines that
-- downloadable units bring along.
--
-- Those lines are applied twice for each computer player in the match, so a
-- factor among them counts that often.
function profile.apply()
    run(kingdoms.match.profile())
    for _ = 1, kingdoms.match.computer_seats() do
        for pass = 1, 2 do
            local locked = pass == 1 and knowledge.percent_locked or knowledge.limit_locked
            for index = 1, knowledge.type_count - 1 do
                if type_calls.downloadable(index) and not locked[index] then
                    run(type_calls.profile(index))
                end
            end
        end
    end
end

profile.split = split
profile.read_factor = read_factor
profile.read_limit = read_limit

return profile
