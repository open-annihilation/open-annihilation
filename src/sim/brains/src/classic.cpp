// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recognising Classic. The fingerprint of brains/classic/ is baked in at
// build time. A seat is Classic only when its files hash to that value and
// the value is not empty. brain.shared_random is installed for a Classic
// seat, including one opened with no match when its random stream is set,
// and for a shadow. A shadow draws its turn's copy.

#include "oa/sim/brains/classic.hpp"

#include "classic_fingerprint.hpp"
#include "oa/sim/brains/detail/internal.hpp"

#include "oa/base/sha256.hpp"
#include "oa/base/game_math.hpp"

#include "lua.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string_view>

namespace oa::sim::brains {
namespace {

bool origin_record(std::string_view path) noexcept {
    return path == ".oa-origin.yaml";
}

bool path_before(std::string_view left, std::string_view right) noexcept {
    const std::size_t count = left.size() < right.size() ? left.size() : right.size();
    for (std::size_t index = 0; index < count; ++index) {
        const auto left_byte = static_cast<unsigned char>(left[index]);
        const auto right_byte = static_cast<unsigned char>(right[index]);
        if (left_byte != right_byte)
            return left_byte < right_byte;
    }
    return left.size() < right.size();
}

void feed(oa::base::sha256::Hasher& hasher, std::string_view text) noexcept {
    if (text.empty())
        return;
    oa::base::sha256::update(
        hasher, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size())
    );
}

void feed_byte(oa::base::sha256::Hasher& hasher, uint8_t byte) noexcept {
    oa::base::sha256::update(hasher, std::span<const uint8_t>(&byte, 1));
}

bool same_text(const std::array<char, 65>& got, std::string_view expected) noexcept {
    if (expected.size() != 64 || got[0] == '\0')
        return false;
    for (std::size_t index = 0; index < 64; ++index) {
        if (got[index] != expected[index])
            return false;
    }
    return got[64] == '\0';
}

extern "C" int brain_shared_random(lua_State* state) {
    auto* seat = static_cast<Seat*>(lua_touserdata(state, lua_upvalueindex(1)));
    if (seat == nullptr)
        return luaL_error(state, "brain.shared_random: there is no match");
    if (seat->match == nullptr && (!seat->classic || seat->hooks.random == nullptr))
        return luaL_error(state, "brain.shared_random: there is no match");
    if (lua_gettop(state) != 1 || lua_isinteger(state, 1) == 0)
        return luaL_error(
            state, "brain.shared_random: argument 1 must be an integer from 0 to 4294967295"
        );
    const lua_Integer bound = lua_tointeger(state, 1);
    if (bound < 0 || static_cast<uint64_t>(bound) > uint64_t{4294967295u})
        return luaL_error(
            state, "brain.shared_random: argument 1 must be an integer from 0 to 4294967295"
        );
    if (seat->match != nullptr && seat->shadow && !seat->hooks.stream_ready(*seat))
        return luaL_error(state, "brain.shared_random: the stream is not ready");
    if (seat->hooks.random == nullptr)
        return luaL_error(state, "brain.shared_random: the stream is not ready");
    note_classic_call(*seat, ClassicCall::shared_random);
    const uint32_t drawn = seat->hooks.random(seat->hooks.context, static_cast<uint32_t>(bound));
    lua_pushinteger(state, static_cast<lua_Integer>(drawn));
    return 1;
}

bool section_characters(const char* text, std::size_t length) noexcept {
    if (text == nullptr || length < 1 || length > 15)
        return false;
    for (std::size_t index = 0; index < length; ++index) {
        const unsigned char byte = static_cast<unsigned char>(text[index]);
        const bool letter = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
        const bool digit = byte >= '0' && byte <= '9';
        if (!letter && !digit && byte != '-')
            return false;
    }
    return true;
}

extern "C" int brain_section(lua_State* state) {
    auto* seat = static_cast<Seat*>(lua_touserdata(state, lua_upvalueindex(1)));
    if (seat == nullptr)
        return luaL_error(
            state, "brain.section: a section name is up to 15 letters, digits or hyphens"
        );
    std::size_t length = 0;
    const char* text = nullptr;
    if (lua_type(state, 1) == LUA_TSTRING)
        text = lua_tolstring(state, 1, &length);
    if (!section_characters(text, length))
        return luaL_error(
            state, "brain.section: a section name is up to 15 letters, digits or hyphens"
        );
    if (seat->hooks.section != nullptr)
        seat->hooks.section(seat->hooks.context, text);
    return 0;
}

extern "C" int brain_setup_random(lua_State* state) {
    auto* seat = static_cast<Seat*>(lua_touserdata(state, lua_upvalueindex(1)));
    if (seat == nullptr)
        return luaL_error(state, "brain.setup_random: the seat is not set up yet");
    if (lua_gettop(state) != 1 || lua_isinteger(state, 1) == 0)
        return luaL_error(
            state, "brain.setup_random: argument 1 must be an integer from 0 to 4294967295"
        );
    const lua_Integer bound = lua_tointeger(state, 1);
    if (bound < 0 || static_cast<uint64_t>(bound) > uint64_t{4294967295u})
        return luaL_error(
            state, "brain.setup_random: argument 1 must be an integer from 0 to 4294967295"
        );
    if (!seat->setup_ready)
        return luaL_error(state, "brain.setup_random: the seat is not set up yet");
    const auto bound_value = static_cast<uint32_t>(bound);
    uint32_t drawn = 0;
    // A tool seat replays the set-up draws it was handed, in order. A bound
    // below 2 returns 0 and does not consume one, as the shared stream does.
    // After the record, it draws the copy. A match seat only draws the copy.
    if (seat->match == nullptr && static_cast<int32_t>(bound_value) < 2) {
        drawn = 0;
    } else if (seat->match == nullptr && seat->setup_cursor < seat->setup_draws.size()) {
        drawn = seat->setup_draws[seat->setup_cursor];
        seat->setup_cursor = static_cast<uint8_t>(seat->setup_cursor + 1u);
    } else {
        drawn = base::game_math::random_bounded(seat->setup_copy, bound_value);
    }
    if (seat->shadow)
        seat->hooks.setup_draw(*seat, bound_value, drawn);
    note_classic_call(*seat, ClassicCall::setup_random);
    lua_pushinteger(state, static_cast<lua_Integer>(drawn));
    return 1;
}

} // namespace

std::array<char, 65> classic_fingerprint(std::span<const PackageFile> files) noexcept {
    std::array<char, 65> text{};
    std::size_t kept = 0;
    for (const PackageFile& file : files) {
        if (!origin_record(file.path))
            ++kept;
    }
    if (kept == 0)
        return text;
    auto* order = new (std::nothrow) std::size_t[kept];
    if (order == nullptr)
        return text;
    std::size_t filled = 0;
    for (std::size_t index = 0; index < files.size(); ++index) {
        if (origin_record(files[index].path))
            continue;
        std::size_t place = filled;
        while (place > 0 && path_before(files[index].path, files[order[place - 1]].path)) {
            order[place] = order[place - 1];
            --place;
        }
        order[place] = index;
        ++filled;
    }
    oa::base::sha256::Hasher hasher;
    for (std::size_t index = 0; index < filled; ++index) {
        const PackageFile& file = files[order[index]];
        const oa::base::sha256::Digest digest = oa::base::sha256::digest_of(file.bytes);
        const std::array<char, oa::base::sha256::hex_size> hex = oa::base::sha256::to_hex(digest);
        feed(hasher, std::string_view(hex.data(), hex.size()));
        feed_byte(hasher, ' ');
        feed(hasher, file.path);
        feed_byte(hasher, '\n');
    }
    delete[] order;
    const oa::base::sha256::Digest whole = oa::base::sha256::finish(hasher);
    const std::array<char, oa::base::sha256::hex_size> hex = oa::base::sha256::to_hex(whole);
    for (std::size_t index = 0; index < hex.size(); ++index)
        text[index] = hex[index];
    text[hex.size()] = '\0';
    return text;
}

void note_classic(Seat& seat, const SeatSpec& spec) noexcept {
    const std::array<char, 65> got = classic_fingerprint(spec.files);
    std::string_view expected = classic_fingerprint_builtin;
    if (!seat.hooks.library.classic_fingerprint.empty())
        expected = seat.hooks.library.classic_fingerprint;
    if (!spec.classic_fingerprint_for_tests.empty())
        expected = spec.classic_fingerprint_for_tests;
    seat.classic = same_text(got, expected);
    seat.classic_granted = !seat.classic && spec.classic_calls;
    seat.classic = seat.classic || spec.classic_calls;
    seat.classic_noted = 0;
}

void note_classic_call(Seat& seat, ClassicCall call) noexcept {
    const auto bit = static_cast<uint8_t>(1U << static_cast<unsigned>(call));
    if (!seat.classic_granted || (seat.classic_noted & bit) != 0)
        return;
    seat.classic_noted = static_cast<uint8_t>(seat.classic_noted | bit);
    std::string_view line;
    switch (call) {
    case ClassicCall::shared_random:
        line = "brain.shared_random is Classic's alone: outside Brain Lab this changed copy "
               "must draw brain.random instead";
        break;
    case ClassicCall::setup_random:
        line = "brain.setup_random is Classic's alone: outside Brain Lab this changed copy "
               "must draw brain.random instead";
        break;
    case ClassicCall::direct_stance:
        line = "unit:stance's direct write is Classic's alone: outside Brain Lab this changed "
               "copy must leave direct out";
        break;
    }
    seat.hooks.line(seat, line);
}

bool package_is_classic(std::span<const PackageFile> files) noexcept {
    return same_text(classic_fingerprint(files), classic_fingerprint_builtin);
}

void install_named(lua_State* state, Seat& seat, const char* name, lua_CFunction function) {
    if (state == nullptr || name == nullptr || function == nullptr)
        return;
    lua_getglobal(state, "brain");
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        return;
    }
    lua_pushlightuserdata(state, &seat);
    lua_pushcclosure(state, function, 1);
    lua_setfield(state, -2, name);
    lua_pop(state, 1);
}

void install_shared_random(lua_State* state, Seat& seat) {
    // A replay seat never reaches the shared stream, Classic's
    // files or not.
    if (state == nullptr || seat.replay_seat)
        return;
    if (seat.match == nullptr) {
        if (seat.classic && seat.hooks.random != nullptr)
            install_named(state, seat, "shared_random", brain_shared_random);
        return;
    }
    if (!seat.classic && !seat.shadow)
        return;
    install_named(state, seat, "shared_random", brain_shared_random);
}

void install_section(lua_State* state, Seat& seat) {
    install_named(state, seat, "section", brain_section);
}

void install_setup_random(lua_State* state, Seat& seat) {
    if (state == nullptr || seat.replay_seat)
        return;
    if (!seat.classic && !seat.shadow)
        return;
    install_named(state, seat, "setup_random", brain_setup_random);
}

} // namespace oa::sim::brains
