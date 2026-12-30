// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// game.map: the match map a brain can read, whether two points lie in one
// movement region, and an estimate of the route between them. The estimate
// does not change the movement map or any unit. The terrain calls (sight,
// heights and weapon reach) are in lua_terrain.cpp.
#include "class_match.hpp"
#include "oa/sim/match_brains/detail/match_internal.hpp"
#include "oa/sim/match_brains/detail/reach.hpp"
#include "oa/sim/match_brains/detail/route.hpp"
#include "terrain.hpp"

#include "oa/sim/brains/detail/handles_internal.hpp"
#include "oa/sim/match_brains/detail/match_seat_hooks.hpp"
#include "oa/sim/brains/detail/map_checks.hpp"

#include "oa/core/map_plot.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/script_host/f32.hpp"
#include "oa/data/script_host/fixed.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/brains/handles.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/spatial_state/spatial.hpp"

#include "lua.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <cstring>

namespace oa::sim::brains {
namespace {

constexpr const char* unit_record_meta = "oa.brain.unit_def";
constexpr const char* unit_names = "oa.brain.unit_names";
constexpr std::size_t name_room = 128;
constexpr uint64_t reach_charge = 16;

// Same layout as the unit-record userdata the definition library pushes.
struct UnitRecord {
    uint8_t kind{};
    uint16_t index{};
};

enum class ClassKind : uint8_t { ground, aircraft };

struct ClassUse {
    ClassKind kind{ClassKind::ground};
    uint32_t handle{};
    const sim::ground_orders::MovementMap* grid{};
    int16_t footprint_x{};
    int16_t footprint_z{};
};

struct SightView {
    const sim::ground_orders::MovementMap* grid{};
    const uint16_t* bits{};
    std::size_t bit_count{};
    uint32_t world_width{};
    uint32_t world_height{};
    uint32_t player{};
};

struct Endpoint {
    bool hidden{};
    int32_t x{};
    int32_t z{};
};

void copy_text(char* dest, std::size_t room, const char* text, std::size_t length) noexcept {
    if (dest == nullptr || room == 0)
        return;
    std::size_t count = length;
    if (count + 1 > room)
        count = room - 1;
    if (text != nullptr && count > 0)
        std::memcpy(dest, text, count);
    dest[count] = '\0';
}

void copy_decimal(char* dest, std::size_t room, lua_Integer number) noexcept {
    char text[32];
    std::snprintf(text, sizeof text, "%lld", static_cast<long long>(number));
    copy_text(dest, room, text, std::strlen(text));
}

Seat* live_seat(lua_State* lua) noexcept {
    Seat* seat = seat_of(lua);
    if (seat == nullptr || seat->match == nullptr)
        return nullptr;
    return seat;
}

std::optional<std::size_t>
plot_at(const match_runtime::Match& match, int32_t x, int32_t z) noexcept {
    const auto& spatial = match.spatial();
    if (x < 0 || z < 0 || static_cast<uint32_t>(x) >= spatial.terrain_width ||
        static_cast<uint32_t>(z) >= spatial.terrain_height)
        return std::nullopt;
    const auto index =
        static_cast<std::size_t>(z) * spatial.terrain_width + static_cast<std::size_t>(x);
    if (index >= spatial.plots.size() || index >= spatial.map_plots.size())
        return std::nullopt;
    return index;
}

void remember_type_name(
    const oa::World& world, uint16_t type, char* name, std::size_t room
) noexcept {
    if (world.unit_defs == nullptr || type >= world.unit_def_count) {
        copy_decimal(name, room, static_cast<lua_Integer>(type));
        return;
    }
    const char* text = world.unit_defs[type].unit_name;
    std::size_t length = 0;
    while (length < sizeof world.unit_defs[type].unit_name && text[length] != '\0')
        ++length;
    if (length == 0)
        copy_decimal(name, room, static_cast<lua_Integer>(type));
    else
        copy_text(name, room, text, length);
}

bool class_named(
    const match_runtime::Match& match,
    const KnownClass* known,
    uint32_t count,
    const char* text,
    std::size_t length,
    KnownClass* found
) noexcept {
    for (uint32_t i = 0; i < count; ++i) {
        const auto* definition = match.unit_definition(known[i].type);
        if (definition == nullptr)
            continue;
        const char* label = definition->movement_class.data();
        const std::size_t label_length = definition->movement_class.size();
        if (!names_equal(label, label_length, text, length))
            continue;
        *found = known[i];
        return true;
    }
    return false;
}

bool fold_name(char* dest, std::size_t room, const char* text, std::size_t length) noexcept {
    if (dest == nullptr || text == nullptr || length + 1 > room)
        return false;
    for (std::size_t i = 0; i < length; ++i) {
        const auto letter = static_cast<unsigned char>(text[i]);
        const auto lower = letter >= 'A' && letter <= 'Z' ? letter - 'A' + 'a' : letter;
        dest[i] = static_cast<char>(lower);
    }
    dest[length] = '\0';
    return true;
}

bool lookup_unit_name(lua_State* lua, const char* text, std::size_t length, uint16_t* index) {
    char folded[name_room];
    if (index == nullptr || !fold_name(folded, sizeof folded, text, length))
        return false;
    lua_getfield(lua, LUA_REGISTRYINDEX, unit_names);
    if (!lua_istable(lua, -1)) {
        lua_pop(lua, 1);
        return false;
    }
    lua_pushlstring(lua, folded, length);
    lua_rawget(lua, -2);
    const bool found = lua_isinteger(lua, -1) != 0;
    if (found)
        *index = static_cast<uint16_t>(lua_tointeger(lua, -1));
    lua_pop(lua, 2);
    return found;
}

bool type_in_table(const oa::World& world, uint16_t type) noexcept {
    return world.unit_defs != nullptr && type >= 1 && type < world.unit_def_count;
}

void use_type(const match_runtime::Match& match, uint16_t type, ClassUse* out) noexcept {
    const oa::World& world = match.state();
    const uint32_t handle = world.unit_defs[type].move_class;
    if (handle == 0) {
        out->kind = ClassKind::aircraft;
        out->handle = 0;
        out->grid = nullptr;
        return;
    }
    out->kind = ClassKind::ground;
    out->handle = handle;
    out->grid = match.movement_map(static_cast<sim::unit_spawn::AssetHandle>(handle));
    if (out->grid != nullptr) {
        out->footprint_x = out->grid->footprint_x();
        out->footprint_z = out->grid->footprint_z();
    }
}

bool refuse_class(lua_State* lua, const char* name) {
    luaL_error(lua, "unknown movement class: %s", name == nullptr ? "" : name);
    return false;
}

bool resolve_class(
    lua_State* lua, Seat& seat, int index, char* name, std::size_t room, ClassUse* out
) {
    if (name != nullptr && room > 0)
        name[0] = '\0';
    const oa::World& world = seat.match->state();
    KnownClass known[most_classes]{};
    const uint32_t count = collect_classes(*seat.match, known, most_classes);
    auto* record = static_cast<UnitRecord*>(luaL_testudata(lua, index, unit_record_meta));
    if (record != nullptr) {
        if (!type_in_table(world, record->index)) {
            copy_decimal(name, room, static_cast<lua_Integer>(record->index));
            return refuse_class(lua, name);
        }
        remember_type_name(world, record->index, name, room);
        use_type(*seat.match, record->index, out);
        return true;
    }
    if (lua_type(lua, index) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(lua, index, &length);
        copy_text(name, room, text, length);
        KnownClass found{};
        if (class_named(*seat.match, known, count, text, length, &found)) {
            use_type(*seat.match, found.type, out);
            return true;
        }
        uint16_t type = 0;
        if (text != nullptr && lookup_unit_name(lua, text, length, &type) &&
            type_in_table(world, type)) {
            remember_type_name(world, type, name, room);
            use_type(*seat.match, type, out);
            return true;
        }
        return refuse_class(lua, name);
    }
    if (lua_isinteger(lua, index) != 0) {
        const lua_Integer number = lua_tointeger(lua, index);
        copy_decimal(name, room, number);
        if (number > 0 && static_cast<uint64_t>(number) <= UINT32_MAX) {
            const auto handle = static_cast<uint32_t>(number);
            for (uint32_t i = 0; i < count; ++i) {
                if (known[i].handle != handle)
                    continue;
                remember_type_name(world, known[i].type, name, room);
                use_type(*seat.match, known[i].type, out);
                return true;
            }
        }
        if (number >= 1 && number <= 0xffff &&
            type_in_table(world, static_cast<uint16_t>(number))) {
            const auto type = static_cast<uint16_t>(number);
            remember_type_name(world, type, name, room);
            use_type(*seat.match, type, out);
            return true;
        }
        return refuse_class(lua, name);
    }
    UnitRef ignored{};
    if (to_unit(lua, index, &ignored))
        copy_text(name, room, "unit", 4);
    else if (lua_type(lua, index) == LUA_TNIL)
        copy_text(name, room, "nil", 3);
    else
        copy_text(name, room, "value", 5);
    return refuse_class(lua, name);
}

bool metal_spot(const sim::spatial_state::World& spatial, std::size_t index) noexcept {
    return sim::spatial_state::plot_feature_word(spatial, index) < OA_PLOT_FEATURE_RESERVED &&
           sim::spatial_state::plot_metal_feature(spatial, index) &&
           sim::spatial_state::plot_indestructible_feature(spatial, index);
}

bool geo_spot(const sim::spatial_state::World& spatial, std::size_t index) noexcept {
    return sim::spatial_state::plot_geo_feature(spatial, index) &&
           sim::spatial_state::plot_feature_word(spatial, index) <
               sim::spatial_state::first_reserved_feature;
}

using SpotTest = bool (*)(const sim::spatial_state::World& spatial, std::size_t index);

int push_spots(lua_State* lua, const match_runtime::Match& match, SpotTest test) {
    const auto& spatial = match.spatial();
    lua_newtable(lua);
    const int list = lua_gettop(lua);
    lua_Integer row = 1;
    uint64_t scanned = 0;
    if (spatial.terrain_width > 0 && spatial.terrain_height > 0) {
        for (uint32_t z = 0; z < spatial.terrain_height; ++z) {
            for (uint32_t x = 0; x < spatial.terrain_width; ++x) {
                ++scanned;
                const auto plot = plot_at(match, static_cast<int32_t>(x), static_cast<int32_t>(z));
                if (!plot || !test(spatial, *plot))
                    continue;
                lua_createtable(lua, 0, 2);
                lua_pushinteger(lua, static_cast<lua_Integer>(x));
                lua_setfield(lua, -2, "cx");
                lua_pushinteger(lua, static_cast<lua_Integer>(z));
                lua_setfield(lua, -2, "cz");
                lua_rawseti(lua, list, row);
                ++row;
            }
        }
    }
    script_host::charge_work(lua, scanned * script_host::element_charge);
    return 1;
}

int32_t surface_metal(const match_runtime::Match& match) noexcept {
    const auto& spatial = match.spatial();
    for (std::size_t index = 0; index < spatial.map_plots.size(); ++index) {
        if (!sim::spatial_state::plot_metal_feature(spatial, index))
            return sim::spatial_state::plot_metal(spatial, index);
    }
    return 0;
}

bool sight_pass(void* context, uint32_t x, uint32_t z) {
    auto* sight = static_cast<SightView*>(context);
    if (sight == nullptr || sight->grid == nullptr)
        return false;
    if (x >= sight->grid->width() || z >= sight->grid->height())
        return false;
    const auto coarse_x =
        (static_cast<int32_t>(sight->grid->footprint_x()) >> 2) + (static_cast<int32_t>(x) >> 1);
    const auto coarse_z =
        (static_cast<int32_t>(sight->grid->footprint_z()) >> 2) + (static_cast<int32_t>(z) >> 1);
    const auto coarse_w = static_cast<int32_t>(sight->world_width) >> 1;
    const auto coarse_h = static_cast<int32_t>(sight->world_height) >> 1;
    if (coarse_x < 0 || coarse_z < 0 || coarse_x >= coarse_w || coarse_z >= coarse_h)
        return false;
    const auto index = static_cast<std::size_t>(coarse_w) * static_cast<std::size_t>(coarse_z) +
                       static_cast<std::size_t>(coarse_x);
    if (index >= sight->bit_count || sight->bits == nullptr)
        return false;
    const auto bits = static_cast<uint32_t>(sight->bits[index]);
    if (((1u << (sight->player & 31u)) & bits) == 0u)
        return true;
    return sight->grid->cell(x, z) >= 1;
}

bool read_endpoint(lua_State* lua, Seat& seat, int index, const char* method, Endpoint* out) {
    UnitRef ref{};
    if (to_unit(lua, index, &ref)) {
        oa::FixedVec3 at{};
        out->hidden = unit_access(seat, ref, Access::seen) != Read::allow ||
                      !seat.hooks.unit_place(seat.hooks.context, ref.slot, &at);
        out->x = at.x;
        out->z = at.z;
        return true;
    }
    if (lua_type(lua, index) == LUA_TTABLE) {
        oa::FixedVec3 point{};
        if (!read_position(lua, index, method, &point))
            return false;
        out->x = point.x;
        out->z = point.z;
        return true;
    }
    luaL_error(lua, "%s expects a position or a unit", method);
    return false;
}

bool want_route_points(lua_State* lua, bool* points) {
    *points = false;
    if (lua_gettop(lua) < 5 || lua_type(lua, 5) == LUA_TNIL || lua_type(lua, 5) == LUA_TNONE)
        return true;
    if (lua_type(lua, 5) != LUA_TTABLE) {
        luaL_error(lua, "route expects options or nothing");
        return false;
    }
    lua_getfield(lua, 5, "points");
    *points = lua_toboolean(lua, -1) != 0;
    lua_pop(lua, 1);
    return true;
}

void push_axis(lua_State* lua, int32_t fixed_count) {
    if ((static_cast<uint32_t>(fixed_count) & 65535u) == 0u) {
        lua_pushinteger(lua, static_cast<lua_Integer>(fixed_count / 65536));
        return;
    }
    script_host::push_fixed(lua, fixed_count);
}

void push_fixed_point(lua_State* lua, int32_t fixed_x, int32_t fixed_z) {
    lua_createtable(lua, 0, 2);
    push_axis(lua, fixed_x);
    lua_setfield(lua, -2, "x");
    push_axis(lua, fixed_z);
    lua_setfield(lua, -2, "z");
}

void push_world_point(lua_State* lua, int32_t world_x, int32_t world_z) {
    lua_createtable(lua, 0, 2);
    lua_pushinteger(lua, static_cast<lua_Integer>(world_x));
    lua_setfield(lua, -2, "x");
    lua_pushinteger(lua, static_cast<lua_Integer>(world_z));
    lua_setfield(lua, -2, "z");
}

int32_t cell_centre(int32_t cell, int16_t footprint) noexcept {
    return (cell * 2 + static_cast<int32_t>(footprint)) * 8;
}

uint32_t whole_distance(int32_t from_x, int32_t from_z, int32_t to_x, int32_t to_z) noexcept {
    const int64_t delta_x =
        static_cast<int64_t>(to_x / 65536) - static_cast<int64_t>(from_x / 65536);
    const int64_t delta_z =
        static_cast<int64_t>(to_z / 65536) - static_cast<int64_t>(from_z / 65536);
    const uint64_t magnitude_x =
        delta_x < 0 ? static_cast<uint64_t>(-delta_x) : static_cast<uint64_t>(delta_x);
    const uint64_t magnitude_z =
        delta_z < 0 ? static_cast<uint64_t>(-delta_z) : static_cast<uint64_t>(delta_z);
    uint64_t rest = magnitude_x * magnitude_x + magnitude_z * magnitude_z;
    uint64_t estimate = 0;
    uint64_t bit = uint64_t{1} << 62;
    while (bit > rest)
        bit >>= 2;
    while (bit != 0) {
        const uint64_t trial = estimate + bit;
        if (rest >= trial) {
            rest -= trial;
            estimate = (estimate >> 1) + bit;
        } else
            estimate >>= 1;
        bit >>= 2;
    }
    return static_cast<uint32_t>(estimate);
}

void push_route_points(
    lua_State* lua,
    const RouteCell* path,
    uint32_t cells,
    int32_t from_x,
    int32_t from_z,
    int32_t to_x,
    int32_t to_z,
    int16_t footprint_x,
    int16_t footprint_z
) {
    const uint32_t counted = path == nullptr ? 0 : route_turns(path, cells, nullptr, 0);
    RouteCell* turn_cells = nullptr;
    uint32_t turns = counted;
    if (counted > 0) {
        void* memory =
            lua_newuserdatauv(lua, sizeof(RouteCell) * static_cast<std::size_t>(counted), 0);
        turn_cells = static_cast<RouteCell*>(memory);
        turns = route_turns(path, cells, turn_cells, counted);
    }
    lua_createtable(lua, static_cast<int>(turns + 2), 0);
    const int list = lua_gettop(lua);
    lua_Integer row = 1;
    push_fixed_point(lua, from_x, from_z);
    lua_rawseti(lua, list, row);
    ++row;
    for (uint32_t index = 0; index < turns; ++index) {
        push_world_point(
            lua,
            cell_centre(turn_cells[index].column, footprint_x),
            cell_centre(turn_cells[index].row, footprint_z)
        );
        lua_rawseti(lua, list, row);
        ++row;
    }
    push_fixed_point(lua, to_x, to_z);
    lua_rawseti(lua, list, row);
    if (counted > 0)
        lua_remove(lua, list - 1);
}

extern "C" {

static int method_wind(lua_State* lua) {
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    const match_runtime::Match::WindState& wind = seat->match->wind();
    lua_pushinteger(lua, static_cast<lua_Integer>(wind.speed));
    lua_pushinteger(lua, static_cast<lua_Integer>(wind.direction));
    return 2;
}

static int method_height(lua_State* lua) {
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    int32_t x = 0;
    int32_t z = 0;
    if (!read_map_cell(lua, 2, "height", &x) || !read_map_cell(lua, 3, "height", &z))
        return 0;
    const oa::MapPlot* plot = oa::world_plot(&seat->match->state(), x, z);
    if (plot == nullptr) {
        lua_pushnil(lua);
        return 1;
    }
    lua_pushinteger(lua, static_cast<lua_Integer>(plot->height));
    return 1;
}

static int method_heights(lua_State* lua) {
    int32_t x = 0;
    int32_t z = 0;
    if (!read_map_cell(lua, 2, "heights", &x) || !read_map_cell(lua, 3, "heights", &z))
        return 0;
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    const auto plot = plot_at(*seat->match, x, z);
    if (!plot) {
        lua_pushnil(lua);
        return 1;
    }
    const auto& spatial = seat->match->spatial();
    lua_pushinteger(
        lua, static_cast<lua_Integer>(sim::spatial_state::plot_low_height(spatial, *plot))
    );
    lua_pushinteger(
        lua, static_cast<lua_Integer>(sim::spatial_state::plot_high_height(spatial, *plot))
    );
    return 2;
}

static int method_ground(lua_State* lua) {
    int32_t x = 0;
    int32_t z = 0;
    if (!read_map_coordinate(lua, 2, "ground", "x", &x) ||
        !read_map_coordinate(lua, 3, "ground", "z", &z))
        return 0;
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    const int32_t height =
        seat->match->map_height(static_cast<uint32_t>(x), static_cast<uint32_t>(z));
    lua_pushinteger(lua, static_cast<lua_Integer>(height));
    return 1;
}

static int method_metal(lua_State* lua) {
    int32_t x = 0;
    int32_t z = 0;
    if (!read_map_cell(lua, 2, "metal", &x) || !read_map_cell(lua, 3, "metal", &z))
        return 0;
    Seat* seat = seat_of(lua);
    if (seat == nullptr)
        return 0;
    if (seat->binding->calls.host.cell_metal != nullptr) {
        uint8_t metal = 0;
        try {
            metal = seat->binding->calls.host.cell_metal(seat->binding->calls.host.context, x, z);
        } catch (...) {
            metal = 0;
        }
        lua_pushinteger(lua, static_cast<lua_Integer>(metal));
        return 1;
    }
    if (seat->match == nullptr)
        return 0;
    const auto plot = plot_at(*seat->match, x, z);
    lua_pushinteger(
        lua,
        !plot ? lua_Integer{0}
              : static_cast<lua_Integer>(
                    sim::spatial_state::plot_metal(seat->match->spatial(), *plot)
                )
    );
    return 1;
}

static int method_metal_feature(lua_State* lua) {
    int32_t x = 0;
    int32_t z = 0;
    if (!read_map_cell(lua, 2, "metal_feature", &x) || !read_map_cell(lua, 3, "metal_feature", &z))
        return 0;
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    if (seat->binding->calls.host.metal_feature != nullptr) {
        bool feature = false;
        try {
            feature =
                seat->binding->calls.host.metal_feature(seat->binding->calls.host.context, x, z);
        } catch (...) {
            feature = false;
        }
        lua_pushboolean(lua, feature ? 1 : 0);
        return 1;
    }
    const auto plot = plot_at(*seat->match, x, z);
    lua_pushboolean(lua, plot && metal_spot(seat->match->spatial(), *plot) ? 1 : 0);
    return 1;
}

int push_host_spots(lua_State* lua, const Seat& seat) {
    const auto& host = seat.binding->calls.host;
    lua_newtable(lua);
    const int list = lua_gettop(lua);
    lua_Integer row = 1;
    uint64_t scanned = 0;
    for (int32_t z = 0; z < host.map_cells_z; ++z) {
        for (int32_t x = 0; x < host.map_cells_x; ++x) {
            ++scanned;
            bool feature = false;
            try {
                feature = host.metal_feature(host.context, x, z);
            } catch (...) {
                feature = false;
            }
            if (!feature)
                continue;
            lua_createtable(lua, 0, 2);
            lua_pushinteger(lua, static_cast<lua_Integer>(x));
            lua_setfield(lua, -2, "cx");
            lua_pushinteger(lua, static_cast<lua_Integer>(z));
            lua_setfield(lua, -2, "cz");
            lua_rawseti(lua, list, row);
            ++row;
        }
    }
    script_host::charge_work(lua, scanned * script_host::element_charge);
    return 1;
}

static int method_metal_spots(lua_State* lua) {
    Seat* seat = seat_of(lua);
    if (seat == nullptr)
        return 0;
    if (seat->match != nullptr)
        return push_spots(lua, *seat->match, metal_spot);
    if (seat->binding->calls.host.metal_feature == nullptr ||
        seat->binding->calls.host.map_cells_x <= 0 || seat->binding->calls.host.map_cells_z <= 0)
        return 0;
    return push_host_spots(lua, *seat);
}

static int method_geo_spots(lua_State* lua) {
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    return push_spots(lua, *seat->match, geo_spot);
}

static int method_starts(lua_State* lua) {
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    const std::size_t count = seat->facts != nullptr ? seat->facts->map_starts.size() : 0;
    lua_createtable(lua, static_cast<int>(count), 0);
    const int list = lua_gettop(lua);
    for (std::size_t row = 0; row < count; ++row) {
        const oa::data::brain_facts::MapStart& marker = seat->facts->map_starts[row];
        lua_createtable(lua, 0, 5);
        lua_pushinteger(lua, static_cast<lua_Integer>(marker.index) + 1);
        lua_setfield(lua, -2, "index");
        const int64_t world_x = static_cast<int64_t>(marker.x) << 16;
        const int64_t world_z = static_cast<int64_t>(marker.z) << 16;
        script_host::push_fixed(lua, world_x);
        lua_setfield(lua, -2, "x");
        script_host::push_fixed(lua, world_z);
        lua_setfield(lua, -2, "z");
        lua_pushinteger(lua, static_cast<lua_Integer>(static_cast<int32_t>(marker.x) >> 4));
        lua_setfield(lua, -2, "cx");
        lua_pushinteger(lua, static_cast<lua_Integer>(static_cast<int32_t>(marker.z) >> 4));
        lua_setfield(lua, -2, "cz");
        lua_rawseti(lua, list, static_cast<lua_Integer>(row + 1));
    }
    script_host::charge_work(lua, script_host::element_charge * (static_cast<uint64_t>(count) + 1));
    return 1;
}

static int method_classes(lua_State* lua) {
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    KnownClass known[most_classes]{};
    const oa::World& world = seat->match->state();
    uint32_t walked = 0;
    if (world.unit_defs != nullptr) {
        for (uint32_t type = 1; type < world.unit_def_count; ++type)
            ++walked;
    }
    const uint32_t count = collect_classes(*seat->match, known, most_classes);
    lua_createtable(lua, static_cast<int>(count), 0);
    lua_Integer row = 1;
    for (uint32_t i = 0; i < count; ++i) {
        const sim::ground_orders::MovementMap* grid =
            seat->match->movement_map(static_cast<sim::unit_spawn::AssetHandle>(known[i].handle));
        if (grid == nullptr)
            continue;
        const auto* definition = seat->match->unit_definition(known[i].type);
        lua_createtable(lua, 0, 8);
        if (definition == nullptr)
            lua_pushstring(lua, "");
        else
            lua_pushlstring(
                lua, definition->movement_class.data(), definition->movement_class.size()
            );
        lua_setfield(lua, -2, "name");
        lua_pushinteger(lua, static_cast<lua_Integer>(known[i].handle));
        lua_setfield(lua, -2, "handle");
        lua_pushinteger(lua, static_cast<lua_Integer>(grid->footprint_x()));
        lua_setfield(lua, -2, "footprint_x");
        lua_pushinteger(lua, static_cast<lua_Integer>(grid->footprint_z()));
        lua_setfield(lua, -2, "footprint_z");
        const int16_t max_water_depth = definition == nullptr ? 0 : definition->max_water_depth;
        const int16_t min_water_depth = definition == nullptr ? 0 : definition->min_water_depth;
        const int slope = definition == nullptr ? 0 : static_cast<int>(definition->max_slope);
        const int water_slope =
            definition == nullptr ? 0 : static_cast<int>(definition->max_water_slope);
        lua_pushinteger(lua, static_cast<lua_Integer>(slope));
        lua_setfield(lua, -2, "max_slope");
        lua_pushinteger(lua, static_cast<lua_Integer>(water_slope));
        lua_setfield(lua, -2, "max_water_slope");
        lua_pushinteger(lua, static_cast<lua_Integer>(min_water_depth));
        lua_setfield(lua, -2, "min_water_depth");
        lua_pushinteger(lua, static_cast<lua_Integer>(max_water_depth));
        lua_setfield(lua, -2, "max_water_depth");
        lua_rawseti(lua, -2, row);
        ++row;
    }
    script_host::charge_work(lua, static_cast<uint64_t>(walked) * script_host::element_charge);
    return 1;
}

static int method_passable(lua_State* lua) {
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    char name[name_room];
    ClassUse used{};
    if (!resolve_class(lua, *seat, 2, name, sizeof name, &used))
        return 0;
    if (used.kind == ClassKind::aircraft)
        return refuse_class(lua, name) ? 0 : 0;
    int32_t x = 0;
    int32_t z = 0;
    if (!read_map_cell(lua, 3, "passable", &x) || !read_map_cell(lua, 4, "passable", &z))
        return 0;
    uint8_t value = 0;
    if (used.grid != nullptr && x >= 0 && z >= 0)
        value = used.grid->cell(static_cast<uint32_t>(x), static_cast<uint32_t>(z));
    lua_pushinteger(lua, static_cast<lua_Integer>(value));
    return 1;
}

static int method_anchor(lua_State* lua) {
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    char name[name_room];
    ClassUse used{};
    if (!resolve_class(lua, *seat, 2, name, sizeof name, &used))
        return 0;
    if (used.kind == ClassKind::aircraft)
        return refuse_class(lua, name) ? 0 : 0;
    oa::FixedVec3 point{};
    if (!read_position(lua, 3, "anchor", &point))
        return 0;
    int32_t cx = 0;
    int32_t cz = 0;
    anchor_cell(point.x, point.z, used.footprint_x, used.footprint_z, &cx, &cz);
    lua_pushinteger(lua, static_cast<lua_Integer>(cx));
    lua_pushinteger(lua, static_cast<lua_Integer>(cz));
    return 2;
}

static int method_reachable(lua_State* lua) {
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    Endpoint from{};
    Endpoint to{};
    if (!read_endpoint(lua, *seat, 2, "reachable", &from) ||
        !read_endpoint(lua, *seat, 3, "reachable", &to))
        return 0;
    if (from.hidden || to.hidden) {
        script_host::charge_work(lua, reach_charge);
        lua_pushnil(lua);
        return 1;
    }
    char name[name_room];
    ClassUse used{};
    if (!resolve_class(lua, *seat, 4, name, sizeof name, &used))
        return 0;
    if (used.kind == ClassKind::aircraft) {
        script_host::charge_work(lua, reach_charge);
        lua_pushboolean(lua, 1);
        return 1;
    }
    uint64_t built = 0;
    if (used.grid != nullptr) {
        RegionBuild build;
        build.map = used.grid;
        build.handle = used.handle;
        build.tick = seat->match->state().game.tick;
        SightView sight;
        if (!seat->full_awareness) {
            const auto mapped = seat->match->seat_mapped(seat->player);
            sight.grid = used.grid;
            sight.bits = mapped.data();
            sight.bit_count = mapped.size();
            sight.world_width = seat->match->spatial().terrain_width;
            sight.world_height = seat->match->spatial().terrain_height;
            sight.player = seat->player;
            build.context = &sight;
            build.pass = sight_pass;
        }
        built = ensure_regions(seat->binding->regions, build);
    }
    int32_t ax = 0;
    int32_t az = 0;
    int32_t bx = 0;
    int32_t bz = 0;
    anchor_cell(from.x, from.z, used.footprint_x, used.footprint_z, &ax, &az);
    anchor_cell(to.x, to.z, used.footprint_x, used.footprint_z, &bx, &bz);
    const bool meets = regions_meet(seat->binding->regions, used.handle, ax, az, bx, bz);
    script_host::charge_work(lua, built + reach_charge);
    lua_pushboolean(lua, meets ? 1 : 0);
    return 1;
}

static int method_route(lua_State* lua) {
    Seat* seat = live_seat(lua);
    if (seat == nullptr)
        return 0;
    Endpoint from{};
    Endpoint to{};
    if (!read_endpoint(lua, *seat, 2, "route", &from) ||
        !read_endpoint(lua, *seat, 3, "route", &to))
        return 0;
    bool points = false;
    if (!want_route_points(lua, &points))
        return 0;
    if (from.hidden || to.hidden) {
        script_host::charge_work(lua, route_call_charge);
        lua_pushnil(lua);
        return 1;
    }
    char name[name_room];
    ClassUse used{};
    if (!resolve_class(lua, *seat, 4, name, sizeof name, &used))
        return 0;
    if (used.kind == ClassKind::aircraft) {
        script_host::charge_work(lua, route_call_charge);
        lua_createtable(lua, 0, points ? 3 : 2);
        lua_pushinteger(lua, static_cast<lua_Integer>(whole_distance(from.x, from.z, to.x, to.z)));
        lua_setfield(lua, -2, "length");
        lua_pushinteger(lua, 0);
        lua_setfield(lua, -2, "cells");
        if (points) {
            push_route_points(lua, nullptr, 0, from.x, from.z, to.x, to.z, 0, 0);
            lua_setfield(lua, -2, "points");
        }
        return 1;
    }
    int32_t from_column = 0;
    int32_t from_row = 0;
    int32_t to_column = 0;
    int32_t to_row = 0;
    RouteResult route;
    if (used.grid != nullptr) {
        anchor_cell(from.x, from.z, used.footprint_x, used.footprint_z, &from_column, &from_row);
        anchor_cell(to.x, to.z, used.footprint_x, used.footprint_z, &to_column, &to_row);
        route = find_route(
            *used.grid, from_column, from_row, to_column, to_row, route_cell_cap, nullptr, 0
        );
    }
    // The search has returned, so nothing here owns memory a raise would skip.
    script_host::charge_work(lua, route_charge(route.expanded));
    if (!route.found) {
        lua_pushnil(lua);
        return 1;
    }
    RouteCell* path = nullptr;
    if (points) {
        if (used.grid == nullptr || route.cells == 0 ||
            static_cast<uint64_t>(route.cells) >
                static_cast<uint64_t>(SIZE_MAX) / sizeof(RouteCell)) {
            lua_pushnil(lua);
            return 1;
        }
        void* memory =
            lua_newuserdatauv(lua, sizeof(RouteCell) * static_cast<std::size_t>(route.cells), 0);
        path = static_cast<RouteCell*>(memory);
        const RouteResult again = find_route(
            *used.grid, from_column, from_row, to_column, to_row, route_cell_cap, path, route.cells
        );
        script_host::charge_work(lua, route_charge(again.expanded));
        if (!again.found || again.cells != route.cells || again.length != route.length) {
            lua_pop(lua, 1);
            lua_pushnil(lua);
            return 1;
        }
    }
    lua_createtable(lua, 0, points ? 3 : 2);
    lua_pushinteger(lua, static_cast<lua_Integer>(route.length));
    lua_setfield(lua, -2, "length");
    lua_pushinteger(lua, static_cast<lua_Integer>(route.cells));
    lua_setfield(lua, -2, "cells");
    if (points) {
        push_route_points(
            lua, path, route.cells, from.x, from.z, to.x, to.z, used.footprint_x, used.footprint_z
        );
        lua_setfield(lua, -2, "points");
        lua_remove(lua, -2);
    }
    return 1;
}

} // extern "C"

SeatMethod map_method(std::string_view key) {
    if (key == "wind")
        return method_wind;
    if (key == "height")
        return method_height;
    if (key == "heights")
        return method_heights;
    if (key == "ground")
        return method_ground;
    if (key == "metal")
        return method_metal;
    if (key == "metal_feature")
        return method_metal_feature;
    if (key == "metal_spots")
        return method_metal_spots;
    if (key == "geo_spots")
        return method_geo_spots;
    if (key == "starts")
        return method_starts;
    if (key == "classes")
        return method_classes;
    if (key == "passable")
        return method_passable;
    if (key == "anchor")
        return method_anchor;
    if (key == "reachable")
        return method_reachable;
    if (key == "route")
        return method_route;
    return terrain_method(key.data(), key.size());
}

MapSize live_map_size(void* context, MapSize) {
    const auto& seat = *static_cast<Seat*>(context);
    const auto& host = seat.binding->calls.host;
    const auto& game = seat_world(seat)->game;
    return {
        host.world ? host.map_cells_x : static_cast<int32_t>(game.map_width),
        host.world ? host.map_cells_z : static_cast<int32_t>(game.map_height),
        static_cast<int32_t>(game.map_width_world),
        static_cast<int32_t>(game.map_height_world),
        true
    };
}

int map_field(lua_State* lua, std::string_view key) {
    const auto* seat = seat_of(lua);
    if (push_terrain_field(lua, *seat, key.data(), key.size()))
        return 1;
    const auto* game = &seat_world(*seat)->game;
    if (key == "sea_level") {
        lua_pushinteger(lua, static_cast<lua_Integer>(game->sea_level));
        return 1;
    }
    if (key == "tide") {
        script_host::push_f32(lua, game->tidal_strength);
        return 1;
    }
    if (key == "wind_min") {
        if (seat->match == nullptr) {
            lua_pushnil(lua);
            return 1;
        }
        lua_pushinteger(
            lua, static_cast<lua_Integer>(seat->match->environment_wind().minimum_strength)
        );
        return 1;
    }
    if (key == "wind_max") {
        if (seat->match == nullptr) {
            lua_pushnil(lua);
            return 1;
        }
        lua_pushinteger(
            lua, static_cast<lua_Integer>(seat->match->environment_wind().maximum_strength)
        );
        return 1;
    }
    if (key == "gravity") {
        if (seat->match == nullptr) {
            lua_pushnil(lua);
            return 1;
        }
        lua_pushinteger(lua, static_cast<lua_Integer>(seat->match->scenario_gravity()));
        return 1;
    }
    if (key == "lava") {
        if (seat->match == nullptr) {
            lua_pushnil(lua);
            return 1;
        }
        lua_pushinteger(lua, static_cast<lua_Integer>(seat->match->lava_world()));
        return 1;
    }
    if (key == "water_damage") {
        if (seat->match == nullptr) {
            lua_pushnil(lua);
            return 1;
        }
        lua_pushinteger(lua, static_cast<lua_Integer>(seat->match->state().environment_damage));
        return 1;
    }
    if (key == "surface_metal") {
        int32_t metal = 0;
        if (seat->binding->calls.host.world != nullptr)
            metal = seat->binding->calls.host.surface_metal;
        else if (seat->match != nullptr)
            metal = surface_metal(*seat->match);
        else {
            lua_pushnil(lua);
            return 1;
        }
        lua_pushinteger(lua, static_cast<lua_Integer>(metal));
        return 1;
    }
    lua_pushnil(lua);
    return 1;
}

} // namespace

void bind_match_map(SeatHooks& hooks) noexcept {
    hooks.map_size = live_map_size;
    hooks.map_field = map_field;
    hooks.map_method = map_method;
}
} // namespace oa::sim::brains
