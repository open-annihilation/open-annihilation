// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Orders a game plays itself, and the fields a seat reads when it has no match.
#include "oa/sim/brains/seat.hpp"

#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/script_host/script_host.hpp"
#include "oa/data/unit_definitions.hpp"
#include "oa/sim/brains/handles.hpp"
#include "oa/sim/detection.hpp"
#include "oa/test/check.hpp"

#include "lua.hpp"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace oa::sim::brains {
struct Seat;
Seat* seat_of(lua_State* lua) noexcept;
void push_unit(lua_State* lua, Seat& seat, UnitRef ref);
} // namespace oa::sim::brains

extern "C" {
int getter_owner(lua_State*);
int getter_type_index(lua_State*);
int getter_type_name(lua_State*);
int getter_x(lua_State*);
int getter_y(lua_State*);
int getter_z(lua_State*);
int getter_position(lua_State*);
int getter_health(lua_State*);
int getter_alive(lua_State*);
int getter_monarch(lua_State*);
}

namespace {

using oa::sim::brains::ListedUnit;
using oa::sim::brains::PlayedOrder;
using oa::sim::brains::ToolSeat;
using oa::sim::brains::ToolSeatSpec;
using oa::sim::brains::UnitRef;

struct Heard {
    std::string name;
    uint16_t slot{};
    int32_t target{-1};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    bool has_point{};
    int32_t number{};
    bool flag{};
    std::string detail;
    int32_t type{-1};
};

struct Deck {
    std::vector<ListedUnit> units;
    std::string name{"King"};
    bool any_slot{false};
    bool refuse_read{false};
    uint8_t owner{0};
    bool alive{true};
    int32_t x{};
    std::vector<Heard> heard;
    int32_t cells_x{};
    int32_t cells_z{};
    int32_t world_x{};
    int32_t world_z{};
    std::string map_name{};
    std::vector<uint16_t> menu{};
    std::vector<oa::data::unit_definitions::UnitDefinition> definitions{};
    std::vector<uint16_t> seen{};
    oa::sim::detection::Sightings sight{};
    bool use_sight{false};
    uint16_t type_index{0};
};

const oa::sim::detection::Sightings* deck_sightings(void* context, uint8_t) {
    return &static_cast<Deck*>(context)->sight;
}

void bind_sight(Deck& deck, uint32_t tick) {
    deck.use_sight = true;
    deck.sight = {};
    deck.sight.seen = deck.seen.empty() ? nullptr : deck.seen.data();
    deck.sight.seen_count = static_cast<uint32_t>(deck.seen.size());
    deck.sight.capacity = deck.sight.seen_count;
    deck.sight.refreshed_tick = tick;
}

int32_t list_units(void* context, uint8_t, ListedUnit* out, int32_t capacity) {
    auto* host = static_cast<oa::sim::ai::ComputerHost*>(context);
    auto* deck = static_cast<Deck*>(host->context);
    int32_t wrote = 0;
    for (const ListedUnit& unit : deck->units) {
        if (wrote >= capacity)
            break;
        out[wrote] = unit;
        if (out[wrote].type_name == nullptr)
            out[wrote].type_name = deck->name.c_str();
        ++wrote;
    }
    return wrote;
}

bool read_unit(void* context, uint16_t slot, ListedUnit* out) {
    auto* host = static_cast<oa::sim::ai::ComputerHost*>(context);
    auto* deck = static_cast<Deck*>(host->context);
    if (deck->any_slot) {
        *out = {};
        out->slot = slot;
        out->owner = deck->owner;
        out->alive = deck->alive;
        out->x = deck->x;
        out->type_index = deck->type_index;
        out->type_name = deck->name.c_str();
        return !deck->refuse_read;
    }
    for (const ListedUnit& unit : deck->units) {
        if (unit.slot != slot)
            continue;
        *out = unit;
        if (out->type_name == nullptr)
            out->type_name = deck->name.c_str();
        return true;
    }
    return false;
}

bool play_order(void* context, const PlayedOrder* order) {
    auto* host = static_cast<oa::sim::ai::ComputerHost*>(context);
    auto* deck = static_cast<Deck*>(host->context);
    if (order == nullptr)
        return false;
    Heard heard;
    heard.name = order->name != nullptr ? order->name : "";
    heard.slot = order->slot;
    heard.target = order->target;
    heard.x = order->x;
    heard.y = order->y;
    heard.z = order->z;
    heard.has_point = order->has_point;
    heard.number = order->number;
    heard.flag = order->flag;
    heard.detail = order->detail != nullptr ? order->detail : "";
    heard.type = order->type;
    deck->heard.push_back(std::move(heard));
    return true;
}

const Heard* find_name(const Deck& deck, const char* name) {
    for (const Heard& heard : deck.heard) {
        if (heard.name == name)
            return &heard;
    }
    return nullptr;
}

const char* hooks_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "return hooks\n";
}

const char* listed_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  local units = me:units()\n"
           "  local king, dead, foe\n"
           "  for i = 1, #units do\n"
           "    local unit = units[i]\n"
           "    if unit.slot == 4 then king = unit end\n"
           "    if unit.slot == 7 then dead = unit end\n"
           "    if unit.slot == 6 then foe = unit end\n"
           "  end\n"
           "  if king == nil or dead == nil or foe == nil then error(\"roster\") end\n"
           "  if king.monarch ~= true then error(\"monarch\") end\n"
           "  if king.health ~= 89 then error(\"health\") end\n"
           "  if king.owner ~= 0 then error(\"owner\") end\n"
           "  if not king:move({x = 1, y = 0, z = 0}) then error(\"move\") end\n"
           "  if dead:move({x = 1, y = 0, z = 0}) then error(\"dead moved\") end\n"
           "  if not king:attack(foe) then error(\"attack\") end\n"
           "  if not king:dgun(foe) then error(\"dgun\") end\n"
           "  if not king:guard(foe) then error(\"guard\") end\n"
           "  if not king:repair(foe) then error(\"repair\") end\n"
           "  if not king:help(foe) then error(\"help\") end\n"
           "  if not king:capture(foe) then error(\"capture\") end\n"
           "  if not king:load(foe) then error(\"load\") end\n"
           "  if not king:reclaim(foe) then error(\"reclaim\") end\n"
           "  if not king:attack_ground({x = 10, y = 20, z = 30}) then error(\"ground\") end\n"
           "  if not king:heal({x = 10, y = 20, z = 30}) then error(\"heal\") end\n"
           "  if not king:cloak(true) then error(\"cloak\") end\n"
           "  if not king:on(true) then error(\"on\") end\n"
           "  if not king:stance({move = \"roam\", fire = \"at_will\"}) then error(\"stance\") "
           "end\n"
           "  if not king:spell(nil, 6) then error(\"spell\") end\n"
           "  if not king:weapon(4) then error(\"weapon\") end\n"
           "  if not king:clear() then error(\"clear\") end\n"
           "  if not king:blast() then error(\"blast\") end\n"
           "  if not king:heal() then error(\"heal0\") end\n"
           "  if not king:build(\"Tower\", {x = 1, y = 2, z = 3}, 0) then error(\"named\") end\n"
           "  if not king:queue(\"Tower\", 3) then error(\"queue\") end\n"
           "  if not king:requeue(\"Tower\", -2) then error(\"requeue\") end\n"
           "  if not king:attack_point({x = 10, y = 20, z = 30}) then error(\"point\") end\n"
           "  if not king:stockpile(2) then error(\"stockpile\") end\n"
           "end\n"
           "return hooks\n";
}

const char* world_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  if units[1] == nil or units[1].unitname ~= \"WORLD\" then error(\"type1\") end\n"
           "  local past = pcall(function() game.build_menu(4) end)\n"
           "  if past then error(\"past\") end\n"
           "  local one = pcall(function() game.build_menu(1) end)\n"
           "  if not one then error(\"menu type\") end\n"
           "  local units = me:units()\n"
           "  if #units ~= 1 then error(\"units\") end\n"
           "  if me:unit_count() ~= 1 then error(\"count\") end\n"
           "  local seen = 0\n"
           "  me:each_unit(function() seen = seen + 1 end)\n"
           "  if seen ~= 1 then error(\"each\") end\n"
           "  local unit = units[1]\n"
           "  if not unit:move({x = 1, y = 0, z = 0}) then error(\"move\") end\n"
           "  if not unit:attack(unit) then error(\"attack\") end\n"
           "  if not unit:build(1, {x = 1, y = 2, z = 3}, 0) then error(\"build\") end\n"
           "  if not unit:queue(2, 4) then error(\"queue\") end\n"
           "  if not unit:requeue(2, 5) then error(\"requeue\") end\n"
           "  if unit.type == nil or unit.type.unitname ~= \"WORLD\" then error(\"live\") end\n"
           "end\n"
           "return hooks\n";
}

std::optional<ToolSeat> open_deck(
    Deck& deck,
    const std::string& script,
    bool list,
    bool read,
    bool play,
    oa::World* world,
    oa::data::script_host::ScriptError& error
) {
    const std::vector<uint8_t> bytes(script.begin(), script.end());
    oa::sim::brains::PackageFile file{"brain.lua", bytes};
    ToolSeatSpec spec;
    spec.spec.player = 0;
    spec.spec.id = "played";
    spec.spec.name = "Played";
    spec.spec.version = "1";
    spec.spec.entry = "brain.lua";
    spec.spec.level = "only";
    spec.spec.difficulty = 2;
    spec.spec.files = std::span<const oa::sim::brains::PackageFile>(&file, 1);
    spec.calls.host.context = &deck;
    spec.calls.host.world = world;
    spec.calls.host.map_cells_x = deck.cells_x;
    spec.calls.host.map_cells_z = deck.cells_z;
    spec.calls.host.map_world_x = deck.world_x;
    spec.calls.host.map_world_z = deck.world_z;
    if (deck.use_sight)
        spec.calls.host.sightings = deck_sightings;
    if (!deck.menu.empty()) {
        spec.calls.build_menu_runs = deck.menu.data();
        spec.calls.build_menu_run_length = static_cast<uint32_t>(deck.menu.size());
    }
    if (!deck.map_name.empty())
        spec.facts.map_name = deck.map_name;
    if (!deck.definitions.empty()) {
        spec.definitions = deck.definitions.data();
        spec.definition_count = deck.definitions.size();
    }
    if (list)
        spec.calls.list_units = list_units;
    if (read)
        spec.calls.read_unit = read_unit;
    if (play)
        spec.calls.play_order = play_order;
    return ToolSeat::open(spec, error);
}

bool tick_of(ToolSeat& seat, const char* label) {
    oa::data::script_host::ScriptError error;
    if (seat.tick(1, error) == oa::sim::brains::ToolTurn::played)
        return true;
    std::cerr << label << ": " << error.message << '\n';
    return false;
}

void direct_getters_return_one_nil() {
    lua_State* lua = luaL_newstate();
    const lua_CFunction nil_getters[] = {
        getter_owner,
        getter_type_index,
        getter_x,
        getter_y,
        getter_z,
        getter_position,
        getter_health,
        getter_monarch,
        getter_type_name,
    };
    for (lua_CFunction getter : nil_getters) {
        lua_settop(lua, 0);
        OA_CHECK(getter(lua) == 1);
        OA_CHECK(lua_isnil(lua, -1));
    }
    // A seat that is not stored reports the unit dead, which is a boolean.
    lua_settop(lua, 0);
    OA_CHECK(getter_alive(lua) == 1);
    OA_CHECK(lua_isboolean(lua, -1));
    OA_CHECK(lua_toboolean(lua, -1) == 0);
    lua_close(lua);
}

struct Poke {
    UnitRef ref{};
    lua_CFunction getter{};
    int returned{};
    bool nil{true};
    bool seated{false};
};

void poke_unit(void* context, lua_State* lua) {
    auto* poke = static_cast<Poke*>(context);
    oa::sim::brains::Seat* seat = oa::sim::brains::seat_of(lua);
    poke->seated = seat != nullptr;
    if (seat == nullptr)
        return;
    const int before = lua_gettop(lua);
    oa::sim::brains::push_unit(lua, *seat, poke->ref);
    lua_insert(lua, 1);
    poke->returned = poke->getter(lua);
    poke->nil = lua_isnil(lua, -1) != 0;
    lua_settop(lua, before);
}

void listed_orders() {
    Deck deck;
    ListedUnit king{};
    king.slot = 4;
    king.owner = 0;
    king.alive = true;
    king.health = 89;
    king.monarch = true;
    king.type_index = 1;
    ListedUnit foe{};
    foe.slot = 6;
    foe.owner = 2;
    foe.alive = true;
    foe.type_index = 2;
    ListedUnit dead{};
    dead.slot = 7;
    dead.owner = 0;
    dead.alive = false;
    dead.type_index = 1;
    deck.units = {king, foe, dead};
    oa::data::script_host::ScriptError error;
    auto seat = open_deck(deck, listed_script(), true, true, true, nullptr, error);
    OA_CHECK(seat.has_value());
    if (!seat)
        return;
    OA_CHECK(tick_of(*seat, "listed"));
    const int32_t scaled = 65536;
    const Heard* move = find_name(deck, "move");
    OA_CHECK(move != nullptr && move->slot == 4 && move->x == scaled);
    const Heard* attack = find_name(deck, "attack");
    OA_CHECK(attack != nullptr && attack->slot == 4 && attack->target == 6);
    const char* swapped[] = {"dgun", "guard", "repair", "help", "capture", "load", "reclaim"};
    for (const char* name : swapped) {
        const Heard* heard = find_name(deck, name);
        OA_CHECK(heard != nullptr && heard->slot == 4 && heard->target == 6);
    }
    const Heard* ground = find_name(deck, "attack_ground");
    OA_CHECK(ground != nullptr && ground->z == 30 * scaled);
    const Heard* point = find_name(deck, "attack_point");
    OA_CHECK(point != nullptr && point->slot == 4 && point->z == 30 * scaled);
    const Heard* heal = nullptr;
    const Heard* heal_plain = nullptr;
    for (const Heard& heard : deck.heard) {
        if (heard.name != "heal")
            continue;
        if (heard.has_point)
            heal = &heard;
        else
            heal_plain = &heard;
    }
    OA_CHECK(heal != nullptr && heal->z == 30 * scaled && heal->number == 0);
    OA_CHECK(heal_plain != nullptr && heal_plain->number == 0);
    const Heard* cloak = find_name(deck, "cloak");
    OA_CHECK(cloak != nullptr && cloak->flag);
    const Heard* on = find_name(deck, "activate");
    OA_CHECK(on != nullptr && on->flag);
    const Heard* move_order = find_name(deck, "move_order");
    OA_CHECK(move_order != nullptr && move_order->number == 2);
    const Heard* fire_order = find_name(deck, "fire_order");
    OA_CHECK(fire_order != nullptr && fire_order->number == 2);
    const Heard* spell = find_name(deck, "spell");
    OA_CHECK(spell != nullptr && spell->number == 6);
    const Heard* weapon = find_name(deck, "weapon");
    OA_CHECK(weapon != nullptr && weapon->number == 4);
    const Heard* blast = find_name(deck, "blast");
    OA_CHECK(blast != nullptr && blast->number == 0);
    OA_CHECK(find_name(deck, "clear") != nullptr);
    const Heard* build = find_name(deck, "build");
    OA_CHECK(build != nullptr && build->detail == "Tower" && build->slot == 4 && build->type == -1);
    const Heard* queue = find_name(deck, "queue");
    OA_CHECK(
        queue != nullptr && queue->detail == "Tower" && queue->number == 3 && queue->type == -1
    );
    const Heard* requeue = find_name(deck, "requeue");
    OA_CHECK(requeue != nullptr && requeue->detail == "Tower" && requeue->number == -2);
    // A seat with no match hands a stockpile to the game, which may refuse it.
    const Heard* stockpile = find_name(deck, "stockpile");
    OA_CHECK(stockpile != nullptr && stockpile->slot == 4 && stockpile->number == 2);
}

void world_orders() {
    oa::World* world = oa::world_create();
    OA_CHECK(world != nullptr);
    if (world == nullptr)
        return;
    oa::WorldCapacity capacity{};
    capacity.unit_slots = 8;
    capacity.unit_defs = 4;
    capacity.feature_defs = 1;
    OA_CHECK(oa::world_alloc_tables(world, &capacity) == 1);
    oa::Unit* unit = oa::world_unit_at(world, 4);
    OA_CHECK(unit != nullptr);
    if (unit != nullptr) {
        unit->type_index = 1;
        unit->owner_index = 0;
    }
    world->unit_defs[1].flags = OA_UNIT_DEF_FLAG_BUILDER;
    // Four definitions: types 1, 2 and 3 are real, so a queued type 2 is known
    // and type 4, one past the table, is not.
    world->unit_def_count = 4;
    const char world_name[] = "WORLD";
    std::memcpy(world->unit_defs[1].unit_name, world_name, sizeof world_name);
    world->game.players[0].first_unit = 5;
    world->game.players[0].last_unit = 5;

    Deck deck;
    deck.any_slot = true;
    deck.owner = 99;
    deck.alive = false;
    deck.x = 123;
    deck.type_index = 1;
    deck.menu = {0};
    oa::data::unit_definitions::UnitDefinition unused{};
    oa::data::unit_definitions::UnitDefinition plain{};
    plain.unit_name = "PLAIN";
    plain.display_name = "PLAIN";
    deck.definitions = {unused, plain};
    oa::data::script_host::ScriptError error;
    auto seat = open_deck(deck, world_script(), false, true, true, world, error);
    OA_CHECK(seat.has_value());
    if (seat) {
        OA_CHECK(tick_of(*seat, "world"));
        const Heard* move = find_name(deck, "move");
        OA_CHECK(move != nullptr && move->slot == 4);
        const Heard* attack = find_name(deck, "attack");
        OA_CHECK(attack != nullptr && attack->slot == 4 && attack->target == 4);
        const Heard* build = find_name(deck, "build");
        OA_CHECK(build != nullptr && build->type == 1 && build->detail.empty());
        const Heard* queue = find_name(deck, "queue");
        OA_CHECK(queue != nullptr && queue->type == 2 && queue->number == 4);
        const Heard* requeue = find_name(deck, "requeue");
        OA_CHECK(requeue != nullptr && requeue->number == 5);

        Poke poke;
        poke.ref = UnitRef{99, 0};
        poke.getter = getter_x;
        oa::data::script_host::ScriptError host_error;
        OA_CHECK(seat->host("poke", &poke, poke_unit, host_error));
        OA_CHECK(poke.seated);
        OA_CHECK(poke.returned == 1);
        OA_CHECK(poke.nil);
    }
    oa::world_destroy(world);
}

void a_failed_read_keeps_the_type_name_nil() {
    Deck deck;
    deck.any_slot = true;
    deck.refuse_read = true;
    deck.name = "PEASANT";
    oa::data::script_host::ScriptError error;
    auto seat = open_deck(deck, hooks_script(), false, true, false, nullptr, error);
    OA_CHECK(seat.has_value());
    if (!seat)
        return;
    Poke poke;
    poke.ref = UnitRef{4, 0};
    poke.getter = getter_type_name;
    OA_CHECK(seat->host("name", &poke, poke_unit, error));
    OA_CHECK(poke.seated);
    OA_CHECK(poke.returned == 1);
    OA_CHECK(poke.nil);

    Deck bare;
    auto quiet = open_deck(bare, hooks_script(), false, false, false, nullptr, error);
    OA_CHECK(quiet.has_value());
    if (!quiet)
        return;
    poke = {};
    poke.ref = UnitRef{4, 0};
    poke.getter = getter_x;
    OA_CHECK(quiet->host("read", &poke, poke_unit, error));
    OA_CHECK(poke.seated);
    OA_CHECK(poke.returned == 1);
    OA_CHECK(poke.nil);
}

oa::data::unit_definitions::UnitDefinition named_type(const char* name) {
    oa::data::unit_definitions::UnitDefinition made;
    made.unit_name = name;
    made.display_name = name;
    return made;
}

const char* published_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  if #units ~= 3 then error(\"type count\") end\n"
           "  if units[1] == nil or units[1].unitname ~= \"KING\" then error(\"king\") end\n"
           "  if game.map == nil then error(\"map\") end\n"
           "  if game.map.name ~= \"Quadrille\" then error(\"name\") end\n"
           "  if game.map.width ~= 16 or game.map:height() ~= 8 then error(\"cells\") end\n"
           "  if game.map.world_width ~= 300 or game.map.world_height ~= 180 then error(\"world\") "
           "end\n"
           "  local mine = me:units()\n"
           "  local king, foe\n"
           "  for i = 1, #mine do\n"
           "    local unit = mine[i]\n"
           "    if unit.slot == 4 then king = unit end\n"
           "    if unit.slot == 6 then foe = unit end\n"
           "  end\n"
           "  if king == nil or foe == nil then error(\"roster\") end\n"
           "  if king.monarch ~= true then error(\"monarch\") end\n"
           "  if #me.seen ~= 1 or me.seen[1].slot ~= 6 then error(\"seen\") end\n"
           "  if me.seen_tick ~= 44 then error(\"seen tick\") end\n"
           "  if not me:sees_unit(foe) then error(\"sees foe\") end\n"
           "  if foe.type_name ~= \"FOE\" or foe.type.unitname ~= \"SWORD\" then error(\"foe\") "
           "end\n"
           "  if king.type == nil or king.type.unitname ~= \"KING\" then error(\"king type\") end\n"
           "  local menu = game.build_menu(king.type)\n"
           "  if menu == nil or #menu ~= 1 or menu[1].unitname ~= \"KEEP\" then error(\"menu\") "
           "end\n"
           "  local keep = menu[1]\n"
           "  if keep.bmcode ~= 0 or keep.builder ~= true then error(\"keep\") end\n"
           "  local income = keep.metalmake\n"
           "  if type(income) == \"userdata\" then income = income:tonumber() end\n"
           "  if income ~= 3 then error(\"income\") end\n"
           "  local made = game.build_menu(keep)\n"
           "  if made == nil or #made ~= 1 or made[1].unitname ~= \"SWORD\" then error(\"yard\") "
           "end\n"
           "  local sword = made[1]\n"
           "  if sword.bmcode ~= 1 or sword.canmove ~= true or sword.canattack ~= true then "
           "error(\"arms\") end\n"
           "  if sword.builder ~= false or sword.canfly ~= false then error(\"kind\") end\n"
           "  if sword.minwaterdepth ~= 0 or sword.buildcostmetal ~= 50 then error(\"cost\") end\n"
           "  local pace = sword.maxvelocity\n"
           "  if type(pace) == \"userdata\" then pace = pace:tonumber() end\n"
           "  if pace ~= 2 or sword.range ~= 80 then error(\"pace\") end\n"
           "  if keep.range ~= nil then error(\"keep range\") end\n"
           "end\n"
           "return hooks\n";
}

const char* quiet_script() {
    return "local hooks = {}\n"
           "function hooks.start()\n"
           "  brain.interface(2)\n"
           "end\n"
           "function hooks.onTick()\n"
           "  if game.map ~= nil then error(\"map\") end\n"
           "  if game.build_menu ~= nil then error(\"menu\") end\n"
           "  if #me.seen ~= 0 then error(\"seen\") end\n"
           "  local mine = me:units()\n"
           "  if mine[1] == nil then error(\"unit\") end\n"
           "  if me:sees_unit(mine[1]) then error(\"sees\") end\n"
           "end\n"
           "return hooks\n";
}

void a_seat_reads_the_map_the_menu_and_what_it_sees() {
    Deck deck;
    deck.map_name = "Quadrille";
    deck.cells_x = 16;
    deck.cells_z = 8;
    deck.world_x = 300;
    deck.world_z = 180;
    // One keep on the king's menu, and one sword on the keep's menu.
    deck.menu = {0, 1, 2, 1, 3, 0};
    oa::data::unit_definitions::UnitDefinition unused{};
    oa::data::unit_definitions::UnitDefinition king = named_type("KING");
    king.commander = true;
    oa::data::unit_definitions::UnitDefinition keep = named_type("KEEP");
    keep.builder = true;
    keep.bm_code = 0;
    keep.metal_make = 3;
    oa::data::unit_definitions::UnitDefinition sword = named_type("SWORD");
    sword.bm_code = 1;
    sword.can_move = true;
    sword.can_attack = true;
    sword.can_fly = false;
    sword.builder = false;
    sword.min_water_depth = 0;
    sword.build_cost_metal = 50;
    sword.max_velocity_fixed = 2 * 65536;
    sword.weapon_range = 80;
    deck.definitions = {unused, king, keep, sword};
    ListedUnit monarch{};
    monarch.slot = 4;
    monarch.owner = 0;
    monarch.alive = true;
    monarch.monarch = true;
    monarch.type_index = 1;
    monarch.type_name = "KING";
    ListedUnit foe{};
    foe.slot = 6;
    foe.owner = 2;
    foe.alive = true;
    foe.type_index = 3;
    foe.type_name = "FOE";
    deck.units = {monarch, foe};
    deck.seen = {6};
    bind_sight(deck, 44);
    oa::data::script_host::ScriptError error;
    auto seat = open_deck(deck, published_script(), true, true, false, nullptr, error);
    OA_CHECK(seat.has_value());
    if (seat)
        OA_CHECK(tick_of(*seat, "published"));
}

void a_seat_with_no_sight_callback_sees_nothing() {
    Deck deck;
    ListedUnit foe{};
    foe.slot = 6;
    foe.owner = 2;
    foe.alive = true;
    foe.type_name = "FOE";
    deck.units = {foe};
    oa::data::script_host::ScriptError error;
    auto seat = open_deck(deck, quiet_script(), true, true, false, nullptr, error);
    OA_CHECK(seat.has_value());
    if (seat)
        OA_CHECK(tick_of(*seat, "quiet"));
}

} // namespace

int main() {
    direct_getters_return_one_nil();
    listed_orders();
    world_orders();
    a_failed_read_keeps_the_type_name_nil();
    a_seat_reads_the_map_the_menu_and_what_it_sees();
    a_seat_with_no_sight_callback_sees_nothing();
    return oa::test::check_exit_status();
}
