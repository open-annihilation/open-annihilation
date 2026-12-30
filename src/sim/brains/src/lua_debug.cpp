// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// brain.debug: lines, circles, text and unit marks that a Brain Lab match
// draws over its battlefield, and a pause that stops a Brain Lab match at
// the end of the turn. A call is checked and charged the same in every
// match, replay, headless run and tool seat, and returns nothing. Its shape
// or its pause goes to the seat's brain log only while one is open, a
// pause with the file and the line that called it; Brain Lab draws what
// each turn's log holds and pauses for it, and nothing in the match reads
// it.

#include "oa/sim/brains/detail/internal.hpp"

#include "oa/sim/brains/detail/handles_internal.hpp"

#include "oa/data/script_host/fixed.hpp"
#include "oa/data/script_host/script_host.hpp"

#include "lua.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace oa::sim::brains {
namespace {

/// Instructions one call costs, whether or not a log keeps it.
constexpr uint64_t debug_charge = 16;
/// Most bytes of a text or a mark's label.
constexpr std::size_t text_most = 64;
/// The largest radius, in world units.
constexpr int64_t radius_most = 32767;
/// The largest colour, 0xRRGGBB.
constexpr lua_Integer colour_most = 0xffffff;
/// Bytes of a colour word, `seat` or `#rrggbb`, with room for any unsigned.
constexpr std::size_t colour_room = 16;
/// Bytes of the longest line a call writes, with room to spare.
constexpr std::size_t line_room = 160;
/// Most bytes of a pause's message.
constexpr std::size_t message_most = 120;
/// Most bytes of the calling file's name a pause line writes.
constexpr int path_most = 200;
/// Bytes of the longest pause line: its words, the file, the line and the message.
constexpr std::size_t pause_room = 400;

constexpr char mark_text_message[] =
    "brain.debug.mark: the text must be nil, or 1 to 64 bytes of UTF-8 with no control characters";
constexpr char radius_message[] =
    "brain.debug.circle: the radius must be a fixed value or a whole number from 1 to 32767";
constexpr char pause_message[] = "brain.debug.pause: the message must be nil, or 1 to 120 "
                                 "bytes of UTF-8 with no control characters";

/// The colour a shape is written with: the seat's own, or 0xRRGGBB.
struct Colour {
    bool seat{true};
    uint32_t rgb{};
};

/// Tells whether a text may be drawn or shown: 1 to `most` bytes of whole
/// UTF-8 characters, none of them a control character.
bool drawable_text(const char* text, std::size_t length, std::size_t most = text_most) noexcept {
    if (text == nullptr || length < 1 || length > most)
        return false;
    std::size_t index = 0;
    while (index < length) {
        const auto lead = static_cast<unsigned char>(text[index]);
        std::size_t need = 1;
        if (lead < 0x80U) {
            if (lead < 0x20U || lead == 0x7fU)
                return false;
        } else if ((lead & 0xe0U) == 0xc0U && lead >= 0xc2U) {
            need = 2;
        } else if ((lead & 0xf0U) == 0xe0U) {
            need = 3;
        } else if ((lead & 0xf8U) == 0xf0U && lead <= 0xf4U) {
            need = 4;
        } else {
            return false;
        }
        if (index + need > length)
            return false;
        for (std::size_t extra = 1; extra < need; ++extra)
            if ((static_cast<unsigned char>(text[index + extra]) & 0xc0U) != 0x80U)
                return false;
        // The C1 controls, U+0080 to U+009F.
        if (need == 2 && lead == 0xc2U && static_cast<unsigned char>(text[index + 1]) < 0xa0U)
            return false;
        index += need;
    }
    return true;
}

/// Reads an optional colour: nil is the seat's own.
///
/// @return false after a raising call
bool read_colour(lua_State* state, int index, const char* function, Colour* colour) {
    if (lua_type(state, index) == LUA_TNONE || lua_type(state, index) == LUA_TNIL) {
        *colour = Colour{};
        return true;
    }
    if (lua_isinteger(state, index) == 0) {
        luaL_error(state, "%s: the colour must be nil or an integer from 0 to 16777215", function);
        return false;
    }
    const lua_Integer value = lua_tointeger(state, index);
    if (value < 0 || value > colour_most) {
        luaL_error(state, "%s: the colour must be nil or an integer from 0 to 16777215", function);
        return false;
    }
    colour->seat = false;
    colour->rgb = static_cast<uint32_t>(value);
    return true;
}

/// Reads a text that must be there.
///
/// @return false after a raising call
bool read_text(
    lua_State* state, int index, const char* function, const char** text, std::size_t* length
) {
    if (lua_type(state, index) == LUA_TSTRING)
        *text = lua_tolstring(state, index, length);
    if (lua_type(state, index) != LUA_TSTRING || !drawable_text(*text, *length)) {
        luaL_error(
            state,
            "%s: the text must be 1 to 64 bytes of UTF-8 with no control characters",
            function
        );
        return false;
    }
    return true;
}

/// Writes the colour word: `seat`, or `#rrggbb`.
void colour_word(const Colour& colour, char (&word)[colour_room]) noexcept {
    if (colour.seat)
        std::snprintf(word, sizeof word, "seat");
    else
        std::snprintf(word, sizeof word, "#%06x", static_cast<unsigned>(colour.rgb & 0xffffffU));
}

/// A position's whole world units.
long whole(int32_t count) noexcept {
    return static_cast<long>(count >> 16);
}

/// Hands one written line to the seat's log, when one is open.
void keep_line(Seat& seat, const char* line, int wrote) noexcept {
    if (wrote <= 0 || static_cast<std::size_t>(wrote) >= line_room)
        return;
    seat.hooks.debug(seat, line, static_cast<uint32_t>(wrote));
}

Seat* debug_seat(lua_State* state) noexcept {
    return static_cast<Seat*>(lua_touserdata(state, lua_upvalueindex(1)));
}

/// Finds the file and the line of the Lua code that called a C function:
/// the first frame above it that is not C. Lua's own record of the frames
/// is read; nothing is allocated and nothing runs.
///
/// @param state the Lua state, inside the C function
/// @param[out] source the file, as its chunk is named, `@` taken off; `?` when unknown
/// @param[out] line the line, from 1; 0 when unknown
void calling_place(lua_State* state, const char** source, int* line) noexcept {
    *source = "?";
    *line = 0;
    lua_Debug frame;
    for (int level = 1; lua_getstack(state, level, &frame) != 0; ++level) {
        if (lua_getinfo(state, "Sl", &frame) == 0)
            continue;
        if (frame.what != nullptr && frame.what[0] == 'C')
            continue;
        if (frame.source != nullptr && (frame.source[0] == '@' || frame.source[0] == '='))
            *source = frame.source + 1;
        *line = frame.currentline > 0 ? frame.currentline : 0;
        return;
    }
}

extern "C" {

static int brain_debug_line(lua_State* state) {
    constexpr char function[] = "brain.debug.line";
    oa::FixedVec3 from{};
    oa::FixedVec3 to{};
    Colour colour{};
    if (!read_position(state, 1, function, &from) || !read_position(state, 2, function, &to) ||
        !read_colour(state, 3, function, &colour))
        return 0;
    script_host::charge_work(state, debug_charge);
    Seat* seat = debug_seat(state);
    if (seat == nullptr || !seat->log_open)
        return 0;
    char word[colour_room];
    colour_word(colour, word);
    char line[line_room];
    const int wrote = std::snprintf(
        line,
        sizeof line,
        "debug line %s %ld %ld %ld %ld",
        word,
        whole(from.x),
        whole(from.z),
        whole(to.x),
        whole(to.z)
    );
    keep_line(*seat, line, wrote);
    return 0;
}

static int brain_debug_circle(lua_State* state) {
    constexpr char function[] = "brain.debug.circle";
    oa::FixedVec3 at{};
    Colour colour{};
    if (!read_position(state, 1, function, &at))
        return 0;
    int64_t radius = 0;
    if (script_host::to_fixed(state, 2, &radius)) {
        if (radius < int64_t{65536} || radius > radius_most * int64_t{65536})
            return luaL_error(state, "%s", radius_message);
    } else if (lua_isinteger(state, 2) != 0) {
        const lua_Integer units = lua_tointeger(state, 2);
        if (units < 1 || units > radius_most)
            return luaL_error(state, "%s", radius_message);
        radius = static_cast<int64_t>(units) * int64_t{65536};
    } else {
        return luaL_error(state, "%s", radius_message);
    }
    if (!read_colour(state, 3, function, &colour))
        return 0;
    script_host::charge_work(state, debug_charge);
    Seat* seat = debug_seat(state);
    if (seat == nullptr || !seat->log_open)
        return 0;
    char word[colour_room];
    colour_word(colour, word);
    char line[line_room];
    const int wrote = std::snprintf(
        line,
        sizeof line,
        "debug circle %s %ld %ld %ld",
        word,
        whole(at.x),
        whole(at.z),
        static_cast<long>(radius >> 16)
    );
    keep_line(*seat, line, wrote);
    return 0;
}

static int brain_debug_text(lua_State* state) {
    constexpr char function[] = "brain.debug.text";
    oa::FixedVec3 at{};
    const char* text = nullptr;
    std::size_t length = 0;
    Colour colour{};
    if (!read_position(state, 1, function, &at) || !read_text(state, 2, function, &text, &length) ||
        !read_colour(state, 3, function, &colour))
        return 0;
    script_host::charge_work(state, debug_charge);
    Seat* seat = debug_seat(state);
    if (seat == nullptr || !seat->log_open)
        return 0;
    char word[colour_room];
    colour_word(colour, word);
    char line[line_room];
    const int wrote = std::snprintf(
        line,
        sizeof line,
        "debug text %s %ld %ld %.*s",
        word,
        whole(at.x),
        whole(at.z),
        static_cast<int>(length),
        text
    );
    keep_line(*seat, line, wrote);
    return 0;
}

static int brain_debug_mark(lua_State* state) {
    constexpr char function[] = "brain.debug.mark";
    UnitRef unit{};
    check_unit(state, 1, function, &unit);
    const char* text = nullptr;
    std::size_t length = 0;
    const int kind = lua_type(state, 2);
    if (kind != LUA_TNONE && kind != LUA_TNIL) {
        if (kind == LUA_TSTRING)
            text = lua_tolstring(state, 2, &length);
        if (kind != LUA_TSTRING || !drawable_text(text, length))
            return luaL_error(state, "%s", mark_text_message);
    }
    Colour colour{};
    if (!read_colour(state, 3, function, &colour))
        return 0;
    script_host::charge_work(state, debug_charge);
    Seat* seat = debug_seat(state);
    if (seat == nullptr || !seat->log_open)
        return 0;
    char word[colour_room];
    colour_word(colour, word);
    char line[line_room];
    const int wrote = text == nullptr ? std::snprintf(
                                            line,
                                            sizeof line,
                                            "debug mark %s %u %lu",
                                            word,
                                            static_cast<unsigned>(unit.slot),
                                            static_cast<unsigned long>(unit.generation)
                                        )
                                      : std::snprintf(
                                            line,
                                            sizeof line,
                                            "debug mark %s %u %lu %.*s",
                                            word,
                                            static_cast<unsigned>(unit.slot),
                                            static_cast<unsigned long>(unit.generation),
                                            static_cast<int>(length),
                                            text
                                        );
    keep_line(*seat, line, wrote);
    return 0;
}

static int brain_debug_pause(lua_State* state) {
    const char* message = nullptr;
    std::size_t length = 0;
    const int kind = lua_type(state, 1);
    if (kind != LUA_TNONE && kind != LUA_TNIL) {
        if (kind == LUA_TSTRING)
            message = lua_tolstring(state, 1, &length);
        if (kind != LUA_TSTRING || !drawable_text(message, length, message_most))
            return luaL_error(state, "%s", pause_message);
    }
    script_host::charge_work(state, debug_charge);
    Seat* seat = debug_seat(state);
    if (seat == nullptr || !seat->log_open)
        return 0;
    const char* source = "?";
    int line_number = 0;
    calling_place(state, &source, &line_number);
    // The file's name stops at its first space or control character, so
    // that the line reads back as `<path>:<line>`.
    int source_bytes = 0;
    while (source_bytes < path_most && static_cast<unsigned char>(source[source_bytes]) > 0x20U)
        ++source_bytes;
    if (source_bytes == 0) {
        source = "?";
        source_bytes = 1;
    }
    char line[pause_room];
    const int wrote =
        message == nullptr
            ? std::snprintf(
                  line, sizeof line, "debug pause %.*s:%d", source_bytes, source, line_number
              )
            : std::snprintf(
                  line,
                  sizeof line,
                  "debug pause %.*s:%d %.*s",
                  source_bytes,
                  source,
                  line_number,
                  static_cast<int>(length),
                  message
              );
    if (wrote > 0 && static_cast<std::size_t>(wrote) < sizeof line)
        seat->hooks.pause(*seat, line, static_cast<uint32_t>(wrote));
    return 0;
}

} // extern "C"

} // namespace

void install_debug(lua_State* state, Seat& seat) {
    if (state == nullptr)
        return;
    lua_getglobal(state, "brain");
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        return;
    }
    lua_createtable(state, 0, 5);

    const struct {
        const char* name;
        lua_CFunction function;
    } calls[] = {
        {"line", brain_debug_line},
        {"circle", brain_debug_circle},
        {"text", brain_debug_text},
        {"mark", brain_debug_mark},
        {"pause", brain_debug_pause},
    };

    for (const auto& call : calls) {
        lua_pushlightuserdata(state, &seat);
        lua_pushcclosure(state, call.function, 1);
        lua_setfield(state, -2, call.name);
    }
    lua_setfield(state, -2, "debug");
    lua_pop(state, 1);
}

} // namespace oa::sim::brains
