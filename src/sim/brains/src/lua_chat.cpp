// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// brain.say, and the lines a seat has heard since its last turn. Hearing a
// line only queues it. The seat's turn delivers it.

#include "oa/sim/brains/detail/internal.hpp"

#include "oa/sim/brains/detail/handles_internal.hpp"

#include "oa/sim/brains/chat.hpp"

#include "oa/data/script_host/script_host.hpp"

#include "lua.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string_view>

namespace oa::sim::brains {
namespace {

constexpr uint64_t say_charge = 16;
constexpr char say_to_message[] =
    "say expects \"all\", \"allies\", \"enemies\" or a player from 0 to 9";

bool same_word(const char* text, const char* literal) noexcept {
    if (text == nullptr || literal == nullptr)
        return false;
    while (*text != '\0' && *text == *literal) {
        ++text;
        ++literal;
    }
    return *text == '\0' && *literal == '\0';
}

const char* say_reason(uint8_t answer) noexcept {
    if (answer == 1)
        return "not_a_seat";
    if (answer == 2)
        return "empty";
    if (answer == 3)
        return "command";
    if (answer == 4)
        return "too_soon";
    if (answer == 5)
        return "no_target";
    return "no_chat";
}

int refuse_chat(lua_State* state) {
    lua_pushboolean(state, 0);
    lua_pushstring(state, "no_chat");
    return 2;
}

extern "C" {
static int brain_say(lua_State* state) {
    if (lua_type(state, 1) != LUA_TSTRING)
        return luaL_error(state, "say expects text");
    std::size_t length = 0;
    const char* text = lua_tolstring(state, 1, &length);
    if (text == nullptr) {
        text = "";
        length = 0;
    }
    uint8_t mode = 0;
    uint8_t target = 0;
    const int top = lua_gettop(state);
    if (top >= 2 && lua_type(state, 2) != LUA_TNIL) {
        if (lua_type(state, 2) == LUA_TSTRING) {
            const char* word = lua_tostring(state, 2);
            if (same_word(word, "all"))
                mode = 0;
            else if (same_word(word, "allies"))
                mode = 1;
            else if (same_word(word, "enemies"))
                mode = 2;
            else
                return luaL_error(state, "%s", say_to_message);
        } else if (lua_isinteger(state, 2) != 0) {
            const lua_Integer player = lua_tointeger(state, 2);
            if (player < 0 || player >= static_cast<lua_Integer>(most_players))
                return luaL_error(state, "%s", say_to_message);
            mode = 3;
            target = static_cast<uint8_t>(player);
        } else
            return luaL_error(state, "%s", say_to_message);
    }

    script_host::charge_work(state, say_charge + script_host::units_for_bytes(length));

    Seat* seat = seat_of(state);
    if (seat == nullptr || seat->match == nullptr)
        return refuse_chat(state);
    // A replay seat sends nothing.
    if (seat->replay_seat) {
        lua_pushboolean(state, 0);
        lua_pushstring(state, "replay");
        return 2;
    }
    const uint8_t answer = seat->hooks.say(seat->hooks.context, {text, length}, mode, target);
    if (answer == 0) {
        lua_pushboolean(state, 1);
        return 1;
    }
    lua_pushboolean(state, 0);
    lua_pushstring(state, say_reason(answer));
    return 2;
}
}

} // namespace

void install_chat(lua_State* state, Seat& seat) {
    store_seat(state, seat);
    lua_getglobal(state, "brain");
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        lua_newtable(state);
    }
    lua_pushcfunction(state, brain_say);
    lua_setfield(state, -2, "say");
    lua_setglobal(state, "brain");
}

} // namespace oa::sim::brains
