// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The library a game adds for its brains. Each call becomes one Lua function
// that remembers its entry and the library's context.

#include "oa/sim/brains/game_library.hpp"

#include "oa/sim/brains/detail/internal.hpp"

#include "oa/data/script_host/script_host.hpp"

#include "lua.hpp"

#include <cstring>

namespace oa::sim::brains {
namespace {

extern "C" int run_game_call(lua_State* state) {
    const auto* call = static_cast<const GameCall*>(lua_touserdata(state, lua_upvalueindex(1)));
    void* context = lua_touserdata(state, lua_upvalueindex(2));
    GameCallFrame frame(state, lua_gettop(state));
    const bool ran = call->run(context, call->code, frame);
    if (!ran || frame.refusal() != nullptr) {
        const char* reason = frame.refusal() != nullptr ? frame.refusal() : "the call was refused";
        const char* group = call->group != nullptr ? call->group : "";
        const char* dot = call->group != nullptr ? "." : "";
        if (frame.refused_argument() > 0)
            return luaL_error(
                state,
                "%s%s%s: argument %d %s",
                group,
                dot,
                call->name,
                frame.refused_argument(),
                reason
            );
        return luaL_error(state, "%s%s%s: %s", group, dot, call->name, reason);
    }
    if (frame.entries() != 0)
        script_host::charge_work(
            state, static_cast<uint64_t>(frame.entries()) * script_host::element_charge
        );
    return frame.results();
}

/// Leaves the table a call belongs in on top of the library.
void open_group(lua_State* state, int library, const char* group) {
    if (group == nullptr) {
        lua_pushvalue(state, library);
        return;
    }
    if (lua_getfield(state, library, group) == LUA_TTABLE)
        return;
    lua_pop(state, 1);
    lua_newtable(state);
    lua_pushvalue(state, -1);
    lua_setfield(state, library, group);
}

bool same_group(const char* left, const char* right) noexcept {
    if (left == nullptr || right == nullptr)
        return left == right;
    return std::strcmp(left, right) == 0;
}

} // namespace

bool GameCallFrame::refuse(const char* reason) noexcept {
    return refuse_argument(0, reason);
}

bool GameCallFrame::refuse_argument(int index, const char* reason) noexcept {
    if (reason_text == nullptr) {
        reason_text = reason;
        reason_argument = index;
    }
    return false;
}

bool GameCallFrame::absent(int index) const noexcept {
    return index > arguments || lua_isnil(state, index);
}

bool GameCallFrame::integer(int index, int64_t& value) noexcept {
    if (index > arguments || lua_isinteger(state, index) == 0)
        return refuse_argument(index, "must be an integer");
    value = lua_tointeger(state, index);
    return true;
}

bool GameCallFrame::word(int index, int32_t& value) noexcept {
    int64_t whole = 0;
    if (!integer(index, whole))
        return false;
    value = static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint64_t>(whole)));
    return true;
}

bool GameCallFrame::number(int index, double& value) noexcept {
    if (index > arguments || lua_type(state, index) != LUA_TNUMBER)
        return refuse_argument(index, "must be a number");
    value = lua_tonumber(state, index);
    return true;
}

bool GameCallFrame::text(int index, std::string_view& value) noexcept {
    if (index > arguments || lua_type(state, index) != LUA_TSTRING)
        return refuse_argument(index, "must be a text");
    std::size_t length = 0;
    const char* start = lua_tolstring(state, index, &length);
    value = {start, length};
    return true;
}

bool GameCallFrame::flag(int index) const noexcept {
    return index <= arguments && lua_toboolean(state, index) != 0;
}

void GameCallFrame::give(int64_t value) noexcept {
    lua_pushinteger(state, static_cast<lua_Integer>(value));
    ++given_results;
}

void GameCallFrame::give_number(double value) noexcept {
    lua_pushnumber(state, value);
    ++given_results;
}

void GameCallFrame::give_flag(bool value) noexcept {
    lua_pushboolean(state, value ? 1 : 0);
    ++given_results;
}

void GameCallFrame::give_text(std::string_view value) noexcept {
    if (value.empty())
        lua_pushlstring(state, "", 0);
    else
        lua_pushlstring(state, value.data(), value.size());
    ++given_results;
}

void GameCallFrame::give_nothing() noexcept {
    lua_pushnil(state);
    ++given_results;
}

void GameCallFrame::give_list(int32_t room) noexcept {
    lua_createtable(state, room > 0 ? room : 0, 0);
    list_length = 0;
    ++given_results;
}

void GameCallFrame::add(int64_t value) noexcept {
    lua_pushinteger(state, static_cast<lua_Integer>(value));
    ++list_length;
    ++listed;
    lua_rawseti(state, -2, static_cast<lua_Integer>(list_length));
}

void install_game_library(lua_State* state, Seat& seat) {
    const GameLibrary& library = seat.hooks.library;
    if (state == nullptr || library.name == nullptr || library.calls.empty())
        return;
    lua_newtable(state);
    const int table = lua_gettop(state);
    const char* opened = nullptr;
    bool any = false;
    for (const GameCall& call : library.calls) {
        if (call.name == nullptr || call.run == nullptr)
            continue;
        if (!any || !same_group(opened, call.group)) {
            lua_settop(state, table);
            open_group(state, table, call.group);
            opened = call.group;
            any = true;
        }
        lua_pushlightuserdata(state, const_cast<GameCall*>(&call));
        lua_pushlightuserdata(state, library.context);
        lua_pushcclosure(state, run_game_call, 2);
        lua_setfield(state, -2, call.name);
    }
    lua_settop(state, table);
    lua_setglobal(state, library.name);
}

} // namespace oa::sim::brains
