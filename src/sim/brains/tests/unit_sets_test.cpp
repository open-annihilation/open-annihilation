// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit sets. steady-commander is the made-up brain. ridge is the made-up mod.
// The fixture map is the computer-build map.

#include "match_fixture.hpp"

#include "oa/sim/brains/detail/lua_networks.hpp"

#include "oa/base/sha256.hpp"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/neural/network.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/formats/oann/oann.hpp"
#include "oa/sim/brains/check.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/sim/detection.hpp"
#include "oa/sim/unit_movement/movement.hpp"

#include "lua.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace brains = oa::sim::brains;
namespace host = oa::data::script_host;
namespace neural = oa::data::neural;
namespace oann = oa::formats::oann;

constexpr uint8_t ally_player = 2;
constexpr int32_t radar_reach = 400;
constexpr uint16_t mapping_and_line_of_sight = static_cast<uint16_t>(
    sim::visibility_state::terrain_mapping | sim::visibility_state::update_sight_grid
);
constexpr const char* idle_script = "return { fits = function() return true end }\n";
constexpr const char* brain_id = "steady-commander";
constexpr int32_t share_one = 65536;

struct Chunk {
    const char* source{};
};

struct IntGlobal {
    const char* name{};
    lua_Integer value{};
    bool found{};
};

struct TextGlobal {
    const char* name{};
    std::string value;
    bool found{};
};

struct HeldTensor {
    bool ok{};
    uint8_t rank{};
    uint32_t count{};
    uint32_t dims[4]{};
    std::vector<int32_t> values;
};

struct Measure {
    host::Sandbox* sandbox{};
    const char* who{};
    uint32_t limit{};
    uint8_t fields{};
    bool bad{};
    uint64_t delta{};
    bool ok{};
};

struct Packed {
    std::string script{idle_script};
    std::vector<std::string> ids;
    std::vector<std::string> paths;
    std::vector<std::vector<uint8_t>> bytes;
};

int32_t share_at(const Fixture& fixture, int32_t cell, bool east) {
    const oa::Game& game = fixture.match->state().game;
    const int32_t span = east ? game.map_width_world : game.map_height_world;
    const auto fixed = static_cast<int32_t>(static_cast<uint32_t>(cell * 16 + 8) << 16);
    if (span <= 0 || fixed <= 0)
        return 0;
    const int64_t scaled = static_cast<int64_t>(fixed) / static_cast<int64_t>(span);
    if (scaled >= share_one)
        return share_one;
    return static_cast<int32_t>(scaled);
}

uint32_t live_units(const Fixture& fixture) {
    const oa::World& world = fixture.match->state();
    uint32_t count = 0;
    if (world.units == nullptr)
        return 0;
    for (uint32_t slot = 0; slot < world.unit_slot_count; ++slot) {
        const oa::Unit& unit = world.units[slot];
        if (unit.type_index != 0 && oa::unit_is_live_target(unit.flags))
            ++count;
    }
    return count;
}

uint32_t owned_units(const Fixture& fixture, uint8_t owner) {
    const oa::World& world = fixture.match->state();
    uint32_t count = 0;
    if (world.units == nullptr)
        return 0;
    for (uint32_t slot = 0; slot < world.unit_slot_count; ++slot) {
        const oa::Unit& unit = world.units[slot];
        if (unit.type_index != 0 && oa::unit_is_live_target(unit.flags) &&
            unit.owner_index == owner)
            ++count;
    }
    return count;
}

bool listed(const std::string& text, uint16_t id) {
    const std::string padded = " " + text + " ";
    const std::string needle = " " + std::to_string(id) + " ";
    return padded.find(needle) != std::string::npos;
}

oann::Tensor
valued(std::string name, oann::Role role, int8_t exponent, std::initializer_list<uint32_t> dims) {
    oann::Tensor tensor;
    tensor.name = std::move(name);
    tensor.role = role;
    tensor.type = oann::ElementType::int16;
    tensor.exponent = exponent;
    tensor.rank = static_cast<uint8_t>(dims.size());
    uint8_t axis = 0;
    for (const uint32_t dim : dims) {
        tensor.dims[axis] = dim;
        ++axis;
    }
    return tensor;
}

oann::Layer make_layer(oann::LayerKind kind, uint16_t input, uint16_t output) {
    oann::Layer layer;
    layer.kind = kind;
    layer.input_count = 1;
    layer.inputs.fill(oann::no_tensor);
    layer.inputs[0] = input;
    layer.output = output;
    layer.weights = oann::no_tensor;
    layer.bias = oann::no_tensor;
    return layer;
}

std::vector<uint8_t> file_of(const oann::Model& model) {
    oann::Problem problem;
    const std::optional<std::vector<uint8_t>> bytes = oann::write(model, problem);
    if (!bytes)
        throw std::runtime_error("write: " + problem.message);
    return *bytes;
}

void add_model(Packed& packed, const char* id, const char* path, const oann::Model& model) {
    packed.ids.emplace_back(id);
    packed.paths.emplace_back(path);
    packed.bytes.push_back(file_of(model));
}

oann::Model copy_model() {
    oann::Model model;
    model.tensors.push_back(valued("units", oann::Role::input, -16, {1, 2, 1}));
    model.tensors.push_back(valued("kept", oann::Role::output, -16, {1, 2, 1}));
    model.layers.push_back(make_layer(oann::LayerKind::relu, 0, 1));
    return model;
}

void require_seated(const brains::SeatOutcome& outcome) {
    if (outcome.result == brains::SeatResult::seated)
        return;
    throw std::runtime_error(
        std::string("seat failed: ") + outcome.reason.data() + " " + outcome.error.message
    );
}

Fixture mapped_fixture() {
    return Fixture(0, true, {}, 0, 1, {}, mapping_and_line_of_sight);
}

void use_ridge(Fixture& fixture) {
    oa::data::brain_facts::GameFacts facts;
    facts.mod.id = "ridge";
    facts.mod.name = "Ridge";
    facts.mod.version = "28";
    brains::set_match_game_facts(*fixture.match, std::move(facts));
}

brains::SeatOutcome load_packed(Fixture& fixture, Packed& packed, bool full) {
    use_ridge(fixture);
    std::vector<brains::PackageFile> files;
    files.push_back(
        brains::PackageFile{
            "brain.lua",
            std::span<const uint8_t>{
                reinterpret_cast<const uint8_t*>(packed.script.data()), packed.script.size()
            }
        }
    );
    std::vector<brains::NetworkFile> networks;
    for (std::size_t index = 0; index < packed.ids.size(); ++index) {
        files.push_back(brains::PackageFile{packed.paths[index], packed.bytes[index]});
        brains::NetworkFile network;
        network.id = packed.ids[index];
        network.path = packed.paths[index];
        network.sha256 = oa::base::sha256::digest_of(packed.bytes[index]);
        networks.push_back(network);
    }
    brains::SeatSpec spec;
    spec.player = computer;
    spec.id = brain_id;
    spec.name = "Steady Commander";
    spec.version = "1.0";
    spec.entry = "brain.lua";
    spec.level = "steady";
    spec.difficulty = OA_DIFFICULTY_MEDIUM;
    spec.full_awareness = full;
    spec.files = files;
    spec.networks = networks;
    return brains::seat_brain(*fixture.match, spec);
}

void require_seat(Fixture& fixture, Packed& packed, bool full) {
    require_seated(load_packed(fixture, packed, full));
}

int push_chunk(void* context, lua_State* lua) {
    const auto* chunk = static_cast<const Chunk*>(context);
    if (chunk == nullptr || chunk->source == nullptr)
        return luaL_error(lua, "missing probe");
    if (luaL_loadstring(lua, chunk->source) != 0) {
        const char* message = lua_tostring(lua, -1);
        if (message == nullptr)
            message = "probe failed to load";
        return luaL_error(lua, "%s", message);
    }
    return 0;
}

void probe(host::Sandbox& sandbox, const char* source) {
    Chunk chunk{source};
    host::CallHooks hooks;
    hooks.context = &chunk;
    hooks.push = push_chunk;
    host::ScriptError error;
    if (!sandbox.call("probe", hooks, error))
        throw std::runtime_error(error.message.empty() ? "probe failed" : error.message);
}

void read_int(void* context, lua_State* lua) {
    auto* box = static_cast<IntGlobal*>(context);
    lua_getglobal(lua, box->name);
    box->found = lua_isinteger(lua, -1) != 0;
    if (box->found)
        box->value = lua_tointeger(lua, -1);
    lua_pop(lua, 1);
}

void read_text(void* context, lua_State* lua) {
    auto* box = static_cast<TextGlobal*>(context);
    lua_getglobal(lua, box->name);
    box->found = lua_type(lua, -1) == LUA_TSTRING;
    if (box->found) {
        std::size_t length = 0;
        const char* text = lua_tolstring(lua, -1, &length);
        box->value.assign(text, length);
    }
    lua_pop(lua, 1);
}

void read_held(void* context, lua_State* lua) {
    auto* box = static_cast<HeldTensor*>(context);
    lua_getglobal(lua, "held");
    brains::TensorView view;
    box->ok = brains::tensor_view(lua, -1, view);
    if (box->ok) {
        box->rank = view.rank;
        box->count = view.count;
        for (uint8_t axis = 0; axis < 4; ++axis)
            box->dims[axis] = view.dims[axis];
        box->values.assign(view.values, view.values + view.count);
    }
    lua_pop(lua, 1);
}

lua_Integer global_int(host::Sandbox& sandbox, const char* name) {
    IntGlobal box{name, 0, false};
    host::ScriptError error;
    if (!sandbox.run_host("read-int", &box, read_int, error))
        throw std::runtime_error(error.message.empty() ? "read failed" : error.message);
    CHECK(box.found);
    return box.value;
}

std::string global_text(host::Sandbox& sandbox, const char* name) {
    TextGlobal box{name, {}, false};
    host::ScriptError error;
    if (!sandbox.run_host("read-text", &box, read_text, error))
        throw std::runtime_error(error.message.empty() ? "read failed" : error.message);
    CHECK(box.found);
    return box.value;
}

HeldTensor held_tensor(host::Sandbox& sandbox) {
    HeldTensor box;
    host::ScriptError error;
    if (!sandbox.run_host("read-tensor", &box, read_held, error))
        throw std::runtime_error(error.message.empty() ? "tensor failed" : error.message);
    CHECK(box.ok);
    return box;
}

void expect_int(host::Sandbox& sandbox, const char* name, lua_Integer want) {
    const lua_Integer got = global_int(sandbox, name);
    if (got != want)
        throw std::runtime_error(std::string(name) + " got " + std::to_string(got));
}

void expect_has(host::Sandbox& sandbox, const char* name, const char* part) {
    const std::string got = global_text(sandbox, name);
    if (got.find(part) == std::string::npos)
        throw std::runtime_error(got + " missing " + part);
}

void advance(Fixture& fixture) {
    ++fixture.match->state().game.tick;
    fixture.match->tick();
}

void lift(Fixture& fixture, sim::unit_spawn::Slot& slot, int32_t cell_x, int32_t cell_z) {
    const auto centre = [](int32_t cell) {
        return static_cast<int32_t>(static_cast<uint32_t>(cell * 16 + 8) << 16);
    };
    fixture.match->place_unit_at(slot.unit_index, centre(cell_x), share_one, centre(cell_z), 1);
}

void give_radar(Fixture& fixture, sim::unit_spawn::Slot& slot) {
    auto& table = fixture.match->state().unit_defs[vehicle];
    table.radar_distance = static_cast<int16_t>(radar_reach);
    table.sonar_distance = 0;
    oa::UnitDef* live = oa::world_unit_def_of(&fixture.match->state(), &slot.record);
    CHECK(live != nullptr);
    live->radar_distance = static_cast<int16_t>(radar_reach);
    live->sonar_distance = 0;
    slot.state_flags = static_cast<uint8_t>(slot.state_flags | OA_UNIT_STATE_ACTIVE);
}

void ally_with(Fixture& fixture) {
    fixture.match->simulation().players[ally_player].present = true;
    fixture.match->simulation().players[ally_player].status = OA_PLAYER_STATUS_LOCAL;
    std::array<uint8_t, 10> allies{};
    allies[computer] = 1;
    allies[ally_player] = 1;
    fixture.match->configure_player_alliances(computer, allies);
    fixture.match->configure_player_alliances(ally_player, allies);
    CHECK(fixture.match->allied(computer, ally_player));
    CHECK(!fixture.match->allied(computer, 0));
}

host::Sandbox& sandbox_of(Fixture& fixture) {
    host::Sandbox* sandbox = brains::seat_sandbox(*fixture.match, computer);
    CHECK(sandbox != nullptr);
    return *sandbox;
}

void call_set(void* context, lua_State* lua) {
    auto* box = static_cast<Measure*>(context);
    lua_getglobal(lua, "brain");
    lua_getfield(lua, -1, "unit_set");
    lua_remove(lua, -2);
    lua_createtable(lua, 0, 3);
    lua_pushstring(lua, box->bad ? "nope" : box->who);
    lua_setfield(lua, -2, "who");
    if (!box->bad) {
        lua_createtable(lua, box->fields, 0);
        lua_pushstring(lua, "x");
        lua_rawseti(lua, -2, 1);
        if (box->fields > 1) {
            lua_pushstring(lua, "z");
            lua_rawseti(lua, -2, 2);
        }
        lua_setfield(lua, -2, "fields");
        lua_pushinteger(lua, static_cast<lua_Integer>(box->limit));
        lua_setfield(lua, -2, "limit");
    }
    const uint64_t before = box->sandbox->instructions_used();
    const int status = lua_pcall(lua, 1, box->bad ? 0 : 2, 0);
    box->delta = box->sandbox->instructions_used() - before;
    box->ok = status == 0;
    lua_settop(lua, 0);
}

uint64_t
charged(host::Sandbox& sandbox, const char* who, uint32_t limit, uint8_t fields, bool bad) {
    Measure box;
    box.sandbox = &sandbox;
    box.who = who;
    box.limit = limit;
    box.fields = fields;
    box.bad = bad;
    host::ScriptError error;
    if (!sandbox.run_host("charge", &box, call_set, error))
        throw std::runtime_error(error.message.empty() ? "charge failed" : error.message);
    if (bad)
        CHECK(!box.ok);
    else
        CHECK(box.ok);
    return box.delta;
}

int32_t at(const HeldTensor& held, uint32_t field, uint32_t row) {
    return held.values[static_cast<std::size_t>(field) * held.dims[1] + row];
}

void test_fields() {
    Fixture fixture;
    Packed packed;
    require_seat(fixture, packed, false);
    auto& mover = fixture.spawn(computer, vehicle, 4, 6);
    auto& shed = fixture.spawn(computer, collector, 8, 2);
    oa::Unit& moving = mover.record;
    oa::Unit& still = shed.record;
    oa::UnitDef* moving_def = oa::world_unit_def_of(&fixture.match->state(), &moving);
    oa::UnitDef* still_def = oa::world_unit_def_of(&fixture.match->state(), &still);
    CHECK(moving_def != nullptr && still_def != nullptr);
    moving_def->max_damage = 80;
    moving_def->build_cost_metal = 3000.0F;
    moving_def->build_cost_energy = 60000.0F;
    moving_def->flags |= OA_UNIT_DEF_FLAG_CAN_FLY | OA_UNIT_DEF_FLAG_BUILDER;
    moving.health = 40;
    moving.build_remaining = 0.25F;
    moving.heading = 1000;
    moving.flags |= OA_UNIT_FLAG_HAS_WEAPONS;
    still_def->max_damage = 100;
    still_def->build_cost_metal = 0.0F;
    still_def->build_cost_energy = 0.0F;
    still_def->flags &= ~static_cast<uint32_t>(
        OA_UNIT_DEF_FLAG_BUILDER | OA_UNIT_DEF_FLAG_HAS_WEAPONS | OA_UNIT_DEF_FLAG_CAN_FLY
    );
    still.health = 100;
    still.build_remaining = 0.0F;
    still.heading = 0;
    still.flags &= ~OA_UNIT_FLAG_HAS_WEAPONS;
    sim::ground_orders::GroundRuntime* ground = fixture.match->ground_runtime(moving.id);
    CHECK(ground != nullptr);
    ground->movement.velocity = {share_one, 0, -share_one / 2};
    CHECK(fixture.match->orders(moving.id).primary == nullptr);
    CHECK(fixture.match->ground_runtime(still.id) == nullptr);

    host::Sandbox& sandbox = sandbox_of(fixture);
    probe(
        sandbox,
        "held, handles = brain.unit_set{\n"
        "  who = 'own',\n"
        "  fields = {'x', 'z', 'health', 'build', 'vx', 'vz', 'heading_x', 'heading_z',\n"
        "    'type', 'cost', 'builder', 'idle', 'moving', 'armed', 'air'},\n"
        "  limit = 4\n"
        "}\n"
        "count = #handles\n"
        "label = tostring(held)\n"
        "id0 = handles[1].slot\n"
        "id1 = handles[2].slot\n"
        "from_lua = held:get(1):raw()\n"
        "move_ok = handles[1]:move({x = 200, z = 200}) and 1 or 0\n"
        "local again = brain.unit_set{who = 'own', fields = {'idle'}, limit = 4}\n"
        "idle_after = again:get(1):raw()\n"
    );
    expect_int(sandbox, "count", 2);
    expect_int(sandbox, "id0", moving.id);
    expect_int(sandbox, "id1", still.id);
    CHECK(global_text(sandbox, "label") == "tensor: 15x4x1");
    const HeldTensor held = held_tensor(sandbox);
    CHECK(held.rank == 3);
    CHECK(held.dims[0] == 15 && held.dims[1] == 4 && held.dims[2] == 1);
    CHECK(held.count == 60);

    const int32_t moving_row[15] = {
        share_at(fixture, 4, true),
        share_at(fixture, 6, false),
        40 * share_one / 80,
        (share_one * 3) / 4,
        share_one,
        -share_one / 2,
        -sim::unit_movement::sine_scaled(1000, share_one),
        -sim::unit_movement::cosine_scaled(1000, share_one),
        static_cast<int32_t>(moving.type_index) * share_one,
        4 * share_one,
        share_one,
        share_one,
        share_one,
        share_one,
        share_one,
    };
    const int32_t still_row[15] = {
        share_at(fixture, 8, true),
        share_at(fixture, 2, false),
        share_one,
        share_one,
        0,
        0,
        0,
        -share_one,
        static_cast<int32_t>(still.type_index) * share_one,
        0,
        0,
        share_one,
        0,
        0,
        0,
    };
    for (uint32_t field = 0; field < 15; ++field) {
        if (at(held, field, 0) != moving_row[field] || at(held, field, 1) != still_row[field]) {
            throw std::runtime_error(
                "field " + std::to_string(field) + " got " + std::to_string(at(held, field, 0)) +
                " " + std::to_string(at(held, field, 1))
            );
        }
        CHECK(at(held, field, 2) == 0);
        CHECK(at(held, field, 3) == 0);
    }
    expect_int(sandbox, "from_lua", moving_row[0]);
    expect_int(sandbox, "move_ok", 1);
    expect_int(sandbox, "idle_after", 0);
}

void test_order() {
    Fixture fixture;
    Packed packed;
    require_seat(fixture, packed, false);
    auto& west = fixture.spawn(computer, vehicle, 4, 4);
    auto& east = fixture.spawn(computer, vehicle, 20, 4);
    auto& again = fixture.spawn(computer, collector, 4, 4);
    host::Sandbox& sandbox = sandbox_of(fixture);
    probe(
        sandbox,
        "local function ids(extra)\n"
        "  local tensor, handles = brain.unit_set{\n"
        "    who = 'own', fields = {'x'}, limit = 2, near = extra\n"
        "  }\n"
        "  local text = ''\n"
        "  for i = 1, #handles do text = text .. handles[i].slot .. ' ' end\n"
        "  return text, #handles, tensor:get(2):raw()\n"
        "end\n"
        "by_id, short_n, short_kept = ids(nil)\n"
        "by_near, near_n, near_kept = ids({x = 20 * 16 + 8, z = 4 * 16 + 8})\n"
        "local wide, handles = brain.unit_set{who = 'own', fields = {'x'}, limit = 4}\n"
        "wide_n = #handles\n"
        "wide_pad = wide:get(4):raw()\n"
    );
    const std::string by_id =
        std::to_string(west.unit_index) + " " + std::to_string(east.unit_index) + " ";
    const std::string by_near =
        std::to_string(east.unit_index) + " " + std::to_string(west.unit_index) + " ";
    CHECK(global_text(sandbox, "by_id") == by_id);
    CHECK(global_text(sandbox, "by_near") == by_near);
    expect_int(sandbox, "short_n", 2);
    expect_int(sandbox, "near_n", 2);
    CHECK(global_int(sandbox, "short_kept") != 0);
    CHECK(global_int(sandbox, "near_kept") != 0);
    expect_int(sandbox, "wide_n", 3);
    expect_int(sandbox, "wide_pad", 0);
    CHECK(again.unit_index != west.unit_index);
    CHECK(west.record.position.x == again.record.position.x);
    CHECK(west.record.position.z == again.record.position.z);
}

void test_who() {
    Fixture fixture = mapped_fixture();
    ally_with(fixture);
    auto& own = fixture.spawn(computer, vehicle, 4, 4);
    auto& ally = fixture.spawn(ally_player, vehicle, 5, 4);
    auto& seen = fixture.spawn(0, vehicle, 4, 5);
    auto& armed = fixture.spawn(0, silo, 6, 4);
    auto& far = fixture.spawn(0, vehicle, 40, 8);
    auto& tower = fixture.spawn(computer, vehicle, 8, 8);
    auto& blip = fixture.spawn(0, vehicle, 32, 8);
    lift(fixture, own, 4, 4);
    lift(fixture, ally, 5, 4);
    lift(fixture, seen, 4, 5);
    lift(fixture, armed, 6, 4);
    lift(fixture, far, 40, 8);
    lift(fixture, tower, 8, 8);
    lift(fixture, blip, 32, 8);
    give_radar(fixture, tower);
    oa::UnitDef* vehicle_def = oa::world_unit_def_of(&fixture.match->state(), &blip.record);
    CHECK(vehicle_def != nullptr);
    vehicle_def->flags |= OA_UNIT_DEF_FLAG_CAN_FLY;
    blip.record.health = 7;
    blip.record.flags |= OA_UNIT_FLAG_HAS_WEAPONS;
    seen.record.health = 11;
    oa::UnitDef* seen_def = oa::world_unit_def_of(&fixture.match->state(), &seen.record);
    CHECK(seen_def != nullptr);
    seen_def->flags |= OA_UNIT_DEF_FLAG_HIDE_DAMAGE;
    Packed packed;
    require_seat(fixture, packed, false);
    advance(fixture);
    const auto picture = fixture.match->player_contact_bits(computer);
    CHECK(blip.unit_index < picture.size());
    CHECK((picture[blip.unit_index] & sim::detection::picture_radar) != 0);
    CHECK(!fixture.match->unit_visible(computer, blip.unit_index));
    CHECK(!fixture.match->unit_visible(computer, far.unit_index));
    CHECK(fixture.match->unit_visible(computer, seen.unit_index));

    host::Sandbox& sandbox = sandbox_of(fixture);
    probe(
        sandbox,
        "local function ids(who, fields)\n"
        "  local tensor, handles = brain.unit_set{who = who, fields = fields, limit = 32}\n"
        "  local text = ''\n"
        "  for i = 1, #handles do text = text .. (handles[i] and handles[i].slot or '-') .. ' ' "
        "end\n"
        "  return text, tensor\n"
        "end\n"
        "own_ids = ids('own', {'x'})\n"
        "ally_ids = ids('allies', {'x'})\n"
        "enemy_ids = ids('enemies', {'health'})\n"
        "contact_ids, contacts = ids('contacts', {'x', 'z', 'health', 'type', 'cost', 'air', "
        "'armed'})\n"
        "contact_n = #contact_ids == nil and -1 or 0\n"
        "do\n"
        "  local tensor, handles = brain.unit_set{\n"
        "    who = 'contacts',\n"
        "    fields = {'x', 'z', 'health', 'type', 'cost', 'air', 'armed'},\n"
        "    limit = 4\n"
        "  }\n"
        "  contact_n = #handles\n"
        "  contact_false = handles[1] == false and 1 or 0\n"
        "  contact_x = tensor:get(1):raw()\n"
        "  contact_z = tensor:get(1 + 4):raw()\n"
        "  contact_health = tensor:get(1 + 8):raw()\n"
        "  contact_type = tensor:get(1 + 12):raw()\n"
        "  contact_cost = tensor:get(1 + 16):raw()\n"
        "  contact_air = tensor:get(1 + 20):raw()\n"
        "  contact_armed = tensor:get(1 + 24):raw()\n"
        "  contact_pad = tensor:get(2):raw()\n"
        "end\n"
        "enemy_health = brain.unit_set{who = 'enemies', fields = {'health'}, limit = "
        "8}:get(1):raw()\n"
        "enemy_idle = brain.unit_set{who = 'enemies', fields = {'idle'}, limit = 8}:get(1):raw()\n"
    );
    const std::string own_ids = global_text(sandbox, "own_ids");
    const std::string ally_ids = global_text(sandbox, "ally_ids");
    const std::string enemy_ids = global_text(sandbox, "enemy_ids");
    const std::string contact_ids = global_text(sandbox, "contact_ids");
    CHECK(listed(own_ids, own.unit_index));
    CHECK(listed(own_ids, tower.unit_index));
    CHECK(!listed(own_ids, ally.unit_index));
    CHECK(!listed(own_ids, seen.unit_index));
    CHECK(!listed(own_ids, far.unit_index));
    CHECK(!listed(own_ids, blip.unit_index));
    CHECK(ally_ids == std::to_string(ally.unit_index) + " ");
    CHECK(listed(enemy_ids, seen.unit_index));
    CHECK(listed(enemy_ids, armed.unit_index));
    CHECK(!listed(enemy_ids, far.unit_index));
    CHECK(!listed(enemy_ids, blip.unit_index));
    CHECK(!listed(enemy_ids, own.unit_index));
    CHECK(contact_ids == "- ");
    expect_int(sandbox, "contact_n", 1);
    expect_int(sandbox, "contact_false", 1);
    expect_int(sandbox, "enemy_idle", 0);
    expect_int(sandbox, "contact_x", share_at(fixture, 32, true));
    expect_int(sandbox, "contact_z", share_at(fixture, 8, false));
    expect_int(sandbox, "contact_health", 0);
    expect_int(sandbox, "contact_type", 0);
    expect_int(sandbox, "contact_cost", 0);
    expect_int(sandbox, "contact_armed", 0);
    expect_int(sandbox, "contact_air", share_one);
    expect_int(sandbox, "contact_pad", 0);
    expect_int(sandbox, "enemy_health", 0);
    CHECK(blip.record.health == 7);
    CHECK(seen.record.health == 11);
}

void test_awareness() {
    Fixture fixture = mapped_fixture();
    ally_with(fixture);
    auto& near = fixture.spawn(computer, vehicle, 8, 8);
    auto& far = fixture.spawn(0, vehicle, 40, 8);
    auto& blip = fixture.spawn(0, vehicle, 32, 8);
    auto& tower = fixture.spawn(computer, vehicle, 8, 8);
    lift(fixture, near, 8, 8);
    lift(fixture, far, 40, 8);
    lift(fixture, blip, 32, 8);
    lift(fixture, tower, 8, 8);
    give_radar(fixture, tower);
    blip.record.health = 9;
    Packed packed;
    require_seat(fixture, packed, true);
    advance(fixture);
    host::Sandbox& sandbox = sandbox_of(fixture);
    probe(
        sandbox,
        "local function ids(who)\n"
        "  local tensor, handles = brain.unit_set{who = who, fields = {'health'}, limit = 32}\n"
        "  local text = ''\n"
        "  for i = 1, #handles do text = text .. (handles[i] and handles[i].slot or '-') .. ' ' "
        "end\n"
        "  return text\n"
        "end\n"
        "enemy_ids = ids('enemies')\n"
        "contact_ids = ids('contacts')\n"
        "local tensor = brain.unit_set{who = 'contacts', fields = {'health'}, limit = 4}\n"
        "contact_health = tensor:get(1):raw()\n"
    );
    const std::string enemy_ids = global_text(sandbox, "enemy_ids");
    const std::string contact_ids = global_text(sandbox, "contact_ids");
    CHECK(listed(enemy_ids, far.unit_index));
    CHECK(listed(enemy_ids, blip.unit_index));
    CHECK(contact_ids == "- ");
    expect_int(sandbox, "contact_health", 0);
}

void test_refusals() {
    Fixture fixture;
    Packed packed;
    require_seat(fixture, packed, false);
    host::Sandbox& sandbox = sandbox_of(fixture);
    probe(
        sandbox,
        "local function refused(body)\n"
        "  local ok, err = pcall(body)\n"
        "  if ok then return 'unexpected success' end\n"
        "  return tostring(err)\n"
        "end\n"
        "unknown_who = refused(function() brain.unit_set{who = 'friend', fields = {'x'}, limit = "
        "1} end)\n"
        "missing_who = refused(function() brain.unit_set{fields = {'x'}, limit = 1} end)\n"
        "unknown_field = refused(function() brain.unit_set{who = 'own', fields = {'foo'}, limit = "
        "1} end)\n"
        "repeated = refused(function() brain.unit_set{who = 'own', fields = {'x', 'z', 'x'}, limit "
        "= 1} end)\n"
        "empty = refused(function() brain.unit_set{who = 'own', fields = {}, limit = 1} end)\n"
        "long = refused(function()\n"
        "  local names = {}\n"
        "  for i = 1, 17 do names[i] = 'x' end\n"
        "  brain.unit_set{who = 'own', fields = names, limit = 1}\n"
        "end)\n"
        "low = refused(function() brain.unit_set{who = 'own', fields = {'x'}, limit = 0} end)\n"
        "high = refused(function() brain.unit_set{who = 'own', fields = {'x'}, limit = 1025} end)\n"
        "fraction = refused(function() brain.unit_set{who = 'own', fields = {'x'}, limit = 1.5} "
        "end)\n"
        "bare = refused(function() brain.unit_set('own') end)\n"
        "near = refused(function() brain.unit_set{who = 'own', fields = {'x'}, limit = 1, near = "
        "3} end)\n"
        "axis = refused(function()\n"
        "  brain.unit_set{who = 'own', fields = {'x'}, limit = 1, near = {x = 'east', z = 1}}\n"
        "end)\n"
        "top = brain.unit_set{who = 'own', fields = {'x'}, limit = 1024} ~= nil and 1 or 0\n"
    );
    expect_has(sandbox, "unknown_who", "brain.unit_set: unknown who 'friend'");
    expect_has(sandbox, "missing_who", "brain.unit_set: unknown who ''");
    expect_has(sandbox, "unknown_field", "brain.unit_set: unknown field 'foo'");
    expect_has(sandbox, "repeated", "brain.unit_set: field 'x' is repeated");
    expect_has(sandbox, "empty", "brain.unit_set: expects 1 to 16 field names");
    expect_has(sandbox, "long", "brain.unit_set: expects 1 to 16 field names");
    expect_has(sandbox, "low", "brain.unit_set: limit must be from 1 to 1024");
    expect_has(sandbox, "high", "brain.unit_set: limit must be from 1 to 1024");
    expect_has(sandbox, "fraction", "brain.unit_set: limit must be from 1 to 1024");
    expect_has(sandbox, "bare", "brain.unit_set: expects one table");
    expect_has(sandbox, "near", "brain.unit_set expects a position: a table with x and z");
    expect_has(sandbox, "axis", "brain.unit_set: x must be a fixed value or a whole number");
    expect_int(sandbox, "top", 1);
}

void test_open_health() {
    Fixture fixture = mapped_fixture();
    auto& watcher = fixture.spawn(computer, vehicle, 4, 4);
    auto& seen = fixture.spawn(0, vehicle, 4, 5);
    lift(fixture, watcher, 4, 4);
    lift(fixture, seen, 4, 5);
    seen.record.health = 40;
    oa::UnitDef* seen_def = oa::world_unit_def_of(&fixture.match->state(), &seen.record);
    CHECK(seen_def != nullptr);
    seen_def->max_damage = 80;
    seen_def->flags &= ~static_cast<uint32_t>(OA_UNIT_DEF_FLAG_HIDE_DAMAGE);
    Packed packed;
    require_seat(fixture, packed, false);
    advance(fixture);
    CHECK(fixture.match->unit_visible(computer, seen.unit_index));
    host::Sandbox& sandbox = sandbox_of(fixture);
    probe(
        sandbox,
        "health = brain.unit_set{who = 'enemies', fields = {'health'}, limit = 4}:get(1):raw()\n"
    );
    expect_int(sandbox, "health", 40 * share_one / 80);
}

void test_charge() {
    Fixture fixture;
    Packed packed;
    require_seat(fixture, packed, false);
    fixture.spawn(computer, vehicle, 4, 4);
    fixture.spawn(computer, vehicle, 6, 4);
    host::Sandbox& sandbox = sandbox_of(fixture);
    const uint32_t slots = fixture.match->state().unit_slot_count;
    const uint32_t live = live_units(fixture);
    const uint32_t own = owned_units(fixture, computer);
    CHECK(live == 2 && own == 2);
    CHECK(slots > live);
    const uint64_t one_field = charged(sandbox, "own", 4, 1, false);
    CHECK(one_field == uint64_t{1} + slots + own);
    const uint64_t two_fields = charged(sandbox, "own", 4, 2, false);
    CHECK(two_fields == uint64_t{1} + slots + static_cast<uint64_t>(own) * 2);
    const uint64_t short_limit = charged(sandbox, "own", 1, 1, false);
    CHECK(short_limit == uint64_t{1} + slots + 1);
    auto& stranger = fixture.spawn(0, vehicle, 40, 8);
    const uint32_t with_stranger = live_units(fixture);
    CHECK(with_stranger == live + 1);
    CHECK(owned_units(fixture, computer) == own);
    CHECK(!fixture.match->unit_visible(computer, stranger.unit_index));
    const uint64_t after_stranger = charged(sandbox, "own", 4, 1, false);
    CHECK(after_stranger == one_field);
    const uint64_t enemies = charged(sandbox, "enemies", 4, 1, false);
    CHECK(enemies == uint64_t{1} + slots);
    const uint64_t enemies_wide = charged(sandbox, "enemies", 4, 2, false);
    CHECK(enemies_wide == uint64_t{1} + slots);
    const uint64_t refused = charged(sandbox, "own", 1, 1, true);
    CHECK(refused == 0);
}

void test_network() {
    Fixture fixture;
    Packed packed;
    add_model(packed, "copy", "nets/copy.oann", copy_model());
    require_seat(fixture, packed, false);
    const auto& west = fixture.spawn(computer, vehicle, 4, 4);
    const auto& east = fixture.spawn(computer, vehicle, 12, 4);
    host::Sandbox& sandbox = sandbox_of(fixture);
    probe(
        sandbox,
        "local tensor = brain.unit_set{who = 'own', fields = {'x'}, limit = 2}\n"
        "local out = brain.network('copy'):run({units = tensor})\n"
        "label = tostring(out.kept)\n"
        "raw0 = out.kept:get(1):raw()\n"
        "raw1 = out.kept:get(2):raw()\n"
        "want0 = tensor:get(1):raw()\n"
        "want1 = tensor:get(2):raw()\n"
    );
    expect_int(sandbox, "want0", share_at(fixture, 4, true));
    expect_int(sandbox, "want1", share_at(fixture, 12, true));
    expect_int(sandbox, "raw0", share_at(fixture, 4, true));
    expect_int(sandbox, "raw1", share_at(fixture, 12, true));
    CHECK(global_text(sandbox, "label") == "tensor: 1x2x1");
    CHECK(west.unit_index < east.unit_index);
}

void test_outside() {
    const char* script =
        "return { fits = function()\n"
        "  if brain.unit_set{who = 'nope', fields = {'no'}, limit = 0} ~= nil then\n"
        "    return 'outside'\n"
        "  end\n"
        "  return true\n"
        "end }\n";
    std::vector<brains::PackageFile> files;
    files.push_back(
        brains::PackageFile{
            "brain.lua",
            std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(script), std::strlen(script)}
        }
    );
    brains::SeatSpec spec;
    spec.player = computer;
    spec.id = brain_id;
    spec.name = "Steady Commander";
    spec.version = "1.0";
    spec.entry = "brain.lua";
    spec.level = "steady";
    spec.difficulty = OA_DIFFICULTY_MEDIUM;
    spec.files = files;
    oa::data::brain_facts::GameFacts facts;
    facts.mod.id = "ridge";
    facts.mod.name = "Ridge";
    facts.mod.version = "28";
    require_seated(brains::check_brain(spec, facts));
}

} // namespace

int main() {
    try {
        test_fields();
        test_order();
        test_who();
        test_open_health();
        test_awareness();
        test_refusals();
        test_charge();
        test_network();
        test_outside();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
