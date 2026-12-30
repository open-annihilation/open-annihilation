// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// AI profile tables, build lists and strategic strengths. The line walk is
// the engine's. Nothing here applies a weight or chooses a build.
#include "oa/sim/brains/detail/profile_lines.hpp"

#include "oa/sim/brains/detail/definitions.hpp"
#include "oa/sim/brains/detail/handles_internal.hpp"
#include "oa/sim/brains/detail/lua_game.hpp"
#include "read_only.hpp"

#include "oa/data/brain_facts.hpp"
#include "oa/data/limits.hpp"
#include "oa/data/script_host/f32.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/data/profile_lines.hpp"

#include "lua.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace oa::sim::brains {
std::span<const uint16_t>
build_run(std::span<const uint16_t> remaining, uint16_t builder) noexcept {
    for (uint32_t i = 0; !remaining.empty(); ++i) {
        const auto count = remaining.front();
        remaining = remaining.subspan(1);
        const auto entries = remaining.first(std::min<std::size_t>(count, remaining.size()));
        if (i == builder)
            return entries;
        remaining = remaining.subspan(entries.size());
    }
    return {};
}

namespace {

constexpr const char* profile_denial = "a profile is read-only";
constexpr uint32_t list_room = data::limits::highest_build_list_copy + 1;

char lower_letter(char letter) noexcept {
    const auto value = static_cast<unsigned char>(letter);
    if (value >= 'A' && value <= 'Z')
        return static_cast<char>(value - 'A' + 'a');
    return letter;
}

bool equal_nocase(const char* left, const char* right) noexcept {
    if (left == nullptr || right == nullptr)
        return false;
    while (*left != '\0' && *right != '\0') {
        if (lower_letter(*left) != lower_letter(*right))
            return false;
        ++left;
        ++right;
    }
    return *left == *right;
}

bool same_word(const char* left, const char* right) noexcept {
    if (left == nullptr || right == nullptr)
        return false;
    return std::strcmp(left, right) == 0;
}

// The Lua profile reader keeps the first twenty words in either game.
constexpr uint32_t words_per_line = 20;
using Words = data::profile_lines::ProfileWords<words_per_line>;

const char* word_at(const Words& line, uint32_t index) noexcept {
    if (index >= line.count || line.words[index] == nullptr)
        return "";
    return line.words[index];
}

bool later_word(const Words& line, const char* keyword) noexcept {
    for (uint32_t index = 1; index < line.count; ++index)
        if (equal_nocase(word_at(line, index), keyword))
            return true;
    return false;
}

void profile_name(std::string_view path, const char** begin, std::size_t* size) noexcept {
    const char* start = path.data();
    const char* const end = path.data() + path.size();
    if (start == nullptr) {
        *begin = "";
        *size = 0;
        return;
    }
    for (const char* cursor = start; cursor < end; ++cursor)
        if (*cursor == '/' || *cursor == '\\')
            start = cursor + 1;
    std::size_t length = static_cast<std::size_t>(end - start);
    if (length >= 4 && start[length - 4] == '.' && start[length - 3] == 't' &&
        start[length - 2] == 'x' && start[length - 1] == 't')
        length -= 4;
    *begin = start;
    *size = length;
}

void lower_word(char* dest, std::size_t room, const char* text) noexcept {
    std::size_t index = 0;
    if (text != nullptr) {
        while (text[index] != '\0' && index + 1 < room) {
            dest[index] = lower_letter(text[index]);
            ++index;
        }
    }
    dest[index] = '\0';
}

bool unit_named(const Seat& seat, const char* name) noexcept {

    if (!name || !*name)
        return false;
    const auto& hooks = seat.hooks;
    const auto count = hooks.definition_count(hooks.context, DefinitionKind::unit);
    for (uint32_t i = 1; i < count; ++i) {
        const auto unit = hooks.definition_name(hooks.context, DefinitionKind::unit, i);
        if (unit.size() != std::strlen(name))
            continue;
        if (std::equal(unit.begin(), unit.end(), name, [](char a, char b) {
                return lower_letter(a) == lower_letter(b);
            }))
            return true;
    }
    return false;
}

void push_unit_flag(lua_State* state, const Seat& seat, const char* name) {
    if (seat.match == nullptr) {
        lua_pushnil(state);
        return;
    }
    lua_pushboolean(state, unit_named(seat, name) ? 1 : 0);
}

void push_line(lua_State* state, const Seat& seat, uint32_t number, const Words& line) {
    lua_createtable(state, 0, 8);
    lua_pushinteger(state, static_cast<lua_Integer>(number));
    lua_setfield(state, -2, "number");

    lua_createtable(state, static_cast<int>(line.count), 0);
    for (uint32_t index = 0; index < line.count; ++index) {
        const char* word = word_at(line, index);
        lua_pushstring(state, word);
        lua_rawseti(state, -2, static_cast<lua_Integer>(index + 1));
    }
    push_read_only(state, profile_denial);
    lua_setfield(state, -2, "words");

    char command[128];
    lower_word(command, sizeof command, word_at(line, 0));
    lua_pushstring(state, command);
    lua_setfield(state, -2, "command");

    if (same_word(command, "plan")) {
        const bool has_word = line.count >= 2;
        lua_pushboolean(state, has_word && equal_nocase(word_at(line, 1), "any") ? 1 : 0);
        lua_setfield(state, -2, "any");
        lua_pushboolean(state, later_word(line, "easy") ? 1 : 0);
        lua_setfield(state, -2, "easy");
        lua_pushboolean(state, later_word(line, "medium") ? 1 : 0);
        lua_setfield(state, -2, "medium");
        lua_pushboolean(state, later_word(line, "hard") ? 1 : 0);
        lua_setfield(state, -2, "hard");
    } else if (same_word(command, "weight")) {
        const char* name = line.count >= 2 ? word_at(line, 1) : "";
        const char* factor_word = line.count >= 3 ? word_at(line, 2) : "";
        lua_pushstring(state, name);
        lua_setfield(state, -2, "name");
        script_host::push_f32(state, static_cast<float>(std::strtod(factor_word, nullptr)));
        lua_setfield(state, -2, "factor");
        push_unit_flag(state, seat, name);
        lua_setfield(state, -2, "unit");
    } else if (same_word(command, "limit")) {
        const char* name = line.count >= 2 ? word_at(line, 1) : "";
        const char* count_word = line.count >= 3 ? word_at(line, 2) : "";
        lua_pushstring(state, name);
        lua_setfield(state, -2, "name");
        const auto count = static_cast<int32_t>(std::strtol(count_word, nullptr, 10));
        lua_pushinteger(state, static_cast<lua_Integer>(count));
        lua_setfield(state, -2, "count");
        push_unit_flag(state, seat, name);
        lua_setfield(state, -2, "unit");
    }
    push_read_only(state, profile_denial);
}

/// One pass over the profile's lines for one difficulty keyword.
///
/// The plan flag starts matched. A plan line replaces it. Weight and limit
/// lines are kept only while it is matched. The flag is not kept after this
/// call, and a downloadable type's own lines are not added: the built-in
/// player does both, and a brain that wants them does them itself.
extern "C" int profile_select(lua_State* state) {
    const char* keyword = luaL_checkstring(state, 2);
    const char* field = nullptr;
    if (same_word(keyword, "easy"))
        field = "easy";
    else if (same_word(keyword, "medium"))
        field = "medium";
    else if (same_word(keyword, "hard"))
        field = "hard";
    else
        return luaL_error(state, "select expects easy, medium or hard");

    lua_getfield(state, 1, "lines");
    const int lines = lua_absindex(state, -1);
    lua_newtable(state);
    const int result = lua_absindex(state, -1);
    lua_newtable(state);
    const int weights = lua_absindex(state, -1);
    lua_newtable(state);
    const int limits = lua_absindex(state, -1);

    bool matched = true;
    lua_Integer weight_count = 0;
    lua_Integer limit_count = 0;
    const lua_Integer count = luaL_len(state, lines);
    for (lua_Integer slot = 1; slot <= count; ++slot) {
        lua_geti(state, lines, slot);
        const int row = lua_absindex(state, -1);
        lua_getfield(state, row, "command");
        const char* command = lua_tostring(state, -1);
        lua_pop(state, 1);
        if (command != nullptr && same_word(command, "plan")) {
            lua_getfield(state, row, "any");
            const bool any = lua_toboolean(state, -1) != 0;
            lua_pop(state, 1);
            lua_getfield(state, row, field);
            const bool named = lua_toboolean(state, -1) != 0;
            lua_pop(state, 1);
            matched = any || named;
            lua_pop(state, 1);
        } else if (matched && command != nullptr && same_word(command, "weight")) {
            ++weight_count;
            lua_rawseti(state, weights, weight_count);
        } else if (matched && command != nullptr && same_word(command, "limit")) {
            ++limit_count;
            lua_rawseti(state, limits, limit_count);
        } else {
            lua_pop(state, 1);
        }
    }
    lua_setfield(state, result, "limits");
    lua_setfield(state, result, "weights");
    lua_remove(state, lines);
    return 1;
}

extern "C" {

int game_ai_profiles(lua_State* state) {
    Seat* seat = seat_of(state);
    if (seat == nullptr)
        return luaL_error(state, "ai_profiles has no seat");
    static const oa::data::brain_facts::GameFacts fallback{};
    const oa::data::brain_facts::GameFacts* facts =
        seat->facts != nullptr ? seat->facts : &fallback;
    lua_createtable(state, static_cast<int>(facts->ai_profiles.size()), 0);
    const int list = lua_gettop(state);
    for (std::size_t index = 0; index < facts->ai_profiles.size(); ++index) {
        const oa::data::brain_facts::ProfileFile& file = facts->ai_profiles[index];
        push_profile(state, *seat, file.path, file.text, false, {});
        lua_rawseti(state, list, static_cast<lua_Integer>(index + 1));
    }
    return 1;
}

int game_parse_profile(lua_State* state) {
    Seat* seat = seat_of(state);
    if (seat == nullptr)
        return luaL_error(state, "parse_profile has no seat");
    std::size_t length = 0;
    const char* text = luaL_checklstring(state, 1, &length);
    push_profile(state, *seat, {}, std::string_view(text, length), false, {});
    return 1;
}

int game_build_list(lua_State* state) {
    auto* seat = seat_of(state);
    if (!seat || !seat->hooks.has_build_list) {
        lua_pushnil(state);
        return 1;
    }
    uint16_t type{};
    if (!resolve_unit_type(state, 1, "build_list", &type))
        return 0;
    const auto& hooks = seat->hooks;
    const auto options = hooks.build_options(hooks.context, type);
    const auto cap = options.cap ? std::min(list_room, options.cap) : list_room;
    uint16_t ids[list_room];
    uint32_t kept = 0;
    if (options.builder && type && type < options.types) {
        for (auto id : build_run(options.list, type)) {
            if (kept == cap)
                break;
            if (id && id < options.types)
                ids[kept++] = id;
        }
    }
    lua_getglobal(state, "units");
    const int units = lua_gettop(state);
    lua_createtable(state, static_cast<int>(kept), 0);
    const int list = lua_gettop(state);
    for (uint32_t index = 0; index < kept; ++index) {
        lua_geti(state, units, static_cast<lua_Integer>(ids[index]));
        lua_rawseti(state, list, static_cast<lua_Integer>(index + 1));
    }
    lua_remove(state, units);
    return 1;
}

// Not noexcept: resolve_unit_type and the Lua allocator can raise, and a
// noexcept boundary taken into this callback ends the program there.
int game_build_menu(lua_State* state) {
    Seat* seat = seat_of(state);
    if (seat == nullptr) {
        lua_pushnil(state);
        return 1;
    }

    const auto& hooks = seat->hooks;
    const auto options = hooks.build_options(hooks.context, 0);
    const auto menu = hooks.menu.data() ? hooks.menu : options.menu;
    if (!menu.data()) {
        lua_pushnil(state);
        return 1;
    }
    const auto types = hooks.menu.data() ? hooks.types.size() : options.types;
    uint16_t unit_type = 0;
    if (!resolve_unit_type(state, 1, "build_menu", &unit_type))
        return 0;
    lua_getglobal(state, "units");
    const int units = lua_gettop(state);
    lua_createtable(state, 0, 0);
    const int list = lua_gettop(state);
    uint32_t kept = 0;

    if (unit_type && unit_type < types) {
        for (auto id : build_run(menu, unit_type)) {
            if (!id || id >= types)
                continue;
            lua_geti(state, units, id);
            lua_rawseti(state, list, static_cast<lua_Integer>(++kept));
        }
    }
    lua_remove(state, units);
    return 1;
}

int brain_strengths(lua_State* state) {
    script_host::charge_work(state, 2);
    Seat* seat = seat_of(state);
    if (seat == nullptr || !seat->hooks.has_strengths) {
        lua_pushnil(state);
        return 1;
    }
    uint16_t unit_type = 0;
    if (!resolve_unit_type(state, 1, "strengths", &unit_type))
        return 0;
    if (seat->player >= most_players) {
        lua_pushnil(state);
        return 1;
    }

    const auto* triple = seat->hooks.strengths(seat->hooks.context, unit_type);
    if (!triple) {
        lua_pushnil(state);
        return 1;
    }
    for (std::size_t i = 0; i < 3; ++i)
        lua_pushinteger(state, static_cast<int8_t>(triple[i]));
    return 3;
}

} // extern "C"

} // namespace

void push_profile(
    lua_State* state,
    Seat& seat,
    std::string_view path,
    std::string_view text,
    bool with_report,
    std::string_view report_path
) {
    lua_createtable(state, 0, 8);
    const int hidden = lua_gettop(state);
    if (!path.empty() && path.data() != nullptr) {
        lua_pushlstring(state, path.data(), path.size());
        lua_setfield(state, hidden, "path");
        const char* name = nullptr;
        std::size_t name_size = 0;
        profile_name(path, &name, &name_size);
        lua_pushlstring(state, name, name_size);
        lua_setfield(state, hidden, "name");
    }
    const bool too_large = text.size() > script_host::string_length_limit;
    if (too_large)
        lua_pushnil(state);
    else if (text.data() == nullptr)
        lua_pushlstring(state, "", 0);
    else
        lua_pushlstring(state, text.data(), text.size());
    lua_setfield(state, hidden, "text");
    lua_pushboolean(state, too_large ? 1 : 0);
    lua_setfield(state, hidden, "too_large");
    if (with_report) {
        if (report_path.empty() || report_path.data() == nullptr)
            lua_pushnil(state);
        else
            lua_pushlstring(state, report_path.data(), report_path.size());
        lua_setfield(state, hidden, "report_path");
    }

    lua_newtable(state);
    const int lines = lua_gettop(state);

    uint32_t total_words = 0;
    data::profile_lines::walk_profile_lines<words_per_line>(
        text, [&](uint32_t number, const Words& words) {
            if (!words.count)
                return;
            push_line(state, seat, number, words);
            const auto slot = luaL_len(state, lines) + 1;
            lua_rawseti(state, lines, slot);
            total_words += words.count;
        }
    );
    push_read_only(state, profile_denial);
    lua_setfield(state, hidden, "lines");
    lua_pushcfunction(state, profile_select);
    lua_setfield(state, hidden, "select");
    script_host::charge_work(
        state,
        script_host::units_for_bytes(text.size()) +
            script_host::element_charge * static_cast<uint64_t>(total_words)
    );
    push_read_only(state, profile_denial);
}

void install_profile(lua_State* state, Seat& seat) {
    static const oa::data::brain_facts::GameFacts fallback{};
    const oa::data::brain_facts::GameFacts* facts = seat.facts != nullptr ? seat.facts : &fallback;
    if (facts->ai_profile.path.empty())
        lua_pushnil(state);
    else
        push_profile(
            state,
            seat,
            facts->ai_profile.path,
            facts->ai_profile.text,
            true,
            facts->ai_profile_report_path
        );
    set_game_field(state, seat, "ai_profile");

    lua_pushcfunction(state, game_ai_profiles);
    set_game_field(state, seat, "ai_profiles");
    lua_pushcfunction(state, game_parse_profile);
    set_game_field(state, seat, "parse_profile");

    lua_getglobal(state, "brain");
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        lua_newtable(state);
    }

    const auto& hooks = seat.hooks;
    const bool menu_here = hooks.has_menu || hooks.menu.data();
    if (hooks.has_build_list)
        lua_pushcfunction(state, game_build_list);
    else
        lua_pushnil(state);
    set_game_field(state, seat, "build_list");
    if (menu_here)
        lua_pushcfunction(state, game_build_menu);
    else
        lua_pushnil(state);
    set_game_field(state, seat, "build_menu");
    const auto options = hooks.build_options(hooks.context, 0);
    if (menu_here || hooks.has_build_list)
        lua_pushinteger(state, options.cap ? options.cap : list_room);
    else
        lua_pushnil(state);
    set_game_field(state, seat, "build_list_cap");
    if (seat.match)
        lua_pushboolean(state, options.downloads_allowed);
    else
        lua_pushnil(state);
    set_game_field(state, seat, "downloadables_allowed");
    if (hooks.has_strengths)
        lua_pushcfunction(state, brain_strengths);
    else
        lua_pushnil(state);
    lua_setfield(state, -2, "strengths");
    lua_setglobal(state, "brain");
}
} // namespace oa::sim::brains
