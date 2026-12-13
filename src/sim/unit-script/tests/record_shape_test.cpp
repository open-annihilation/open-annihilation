// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared unit-script calls take the record as a parameter. This record is
// a different stride from the game's unit, and its id and attach links sit at
// different positions. Attach, a named call, a query, carrying and a build
// percent that indexes by the record's size all use this shape.

#include "oa/core/unit.h"
#include "oa/sim/unit_script.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>

namespace us = oa::sim::unit_script;

namespace shape {

struct Def {
    uint32_t max_damage{};
    int32_t model_height{};
};

struct Position {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// A unit record whose size is not the game record's, with id ahead of the
/// attach links. Forty bytes of padding put both fields off the game record.
struct Record {
    uint8_t pad[40]{};
    uint32_t id{};
    uint32_t attach_first_child{};
    uint32_t attach_next{};
    uint32_t attach_parent{};
    uint8_t state_flags{};
    uint8_t build_flags{};
    uint16_t events{};
    uint32_t flags{};
    int32_t health{};
    float build_remaining{};
    Position position{};
    uint16_t heading{};
    uint16_t heading_pad{};
    int32_t veteran_level{};
    uint32_t owner_index{};
};

struct Player {
    uint8_t status{};
    uint8_t alliance[10]{};
};

struct Game {
    uint32_t max_units_setting{};
    uint32_t units_per_player{};
    Player players[10]{};
};

struct World {
    Record* units{};
    uint32_t unit_slot_count{};
    Game game{};
};

inline const Record* world_unit(const World* world, uint32_t slot) {
    if (world == nullptr || world->units == nullptr || slot == 0 || slot >= world->unit_slot_count)
        return nullptr;
    return &world->units[slot];
}

inline const Record* world_unit_at(const World* world, uint32_t slot) {
    return world_unit(world, slot);
}

inline const Def* world_unit_def_of(const World*, const Record*) {
    static const Def def{};
    return &def;
}

/// Mounts build-percent-left-of at selector 21 and nothing else.
struct Rules {
    struct Get {
        uint32_t count = 1;

        [[nodiscard]] uint8_t find(uint16_t index) const noexcept { return index == 21 ? 6 : 0; }
    };

    struct Body {
        Get script_get{};
        uint8_t script_fidelity = 0;
    };

    [[nodiscard]] const Body& rules() const noexcept {
        static const Body body{};
        return body;
    }
};

enum class FaultCode : int32_t { none = 0, no_free_context = 1 };

struct Fault {
    FaultCode code{};
};

struct StartResult {
    std::optional<Fault> error{};

    [[nodiscard]] bool ok() const { return !error; }
};

struct Slots {
    int32_t* first{};
    int32_t* second{};
    int32_t* third{};
    int32_t* fourth{};
};

struct QueryResult {
    std::optional<Fault> error{};
};

struct Machine {
    int32_t started_index = -1;
    int32_t queried_index = -1;
    std::array<int32_t, 4> locals{};
    std::size_t arg_count = 0;

    struct TickResult {
        std::optional<Fault> error{};
    };

    StartResult start(uint32_t index) {
        started_index = static_cast<int32_t>(index);
        arg_count = 0;
        return {};
    }

    StartResult
    start_parameterized(uint32_t index, const std::array<int32_t, 4>& values, std::size_t count) {
        started_index = static_cast<int32_t>(index);
        locals = values;
        arg_count = count;
        return {};
    }

    QueryResult query(uint32_t index, Slots slots) {
        queried_index = static_cast<int32_t>(index);
        if (slots.first != nullptr)
            *slots.first = 42;
        return {};
    }

    TickResult tick(uint32_t) { return {}; }
};

inline int32_t find_name(std::span<const char* const> names, const char* name) {
    if (name == nullptr)
        return -1;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (names[i] != nullptr && std::strcmp(names[i], name) == 0)
            return static_cast<int32_t>(i);
    }
    return -1;
}

} // namespace shape

namespace {

constexpr uint32_t game_record_bytes = 0x118;

static_assert(sizeof(shape::Record) != game_record_bytes);
static_assert(game_record_bytes % sizeof(shape::Record) != 0);
static_assert(offsetof(shape::Record, id) != offsetof(oa::Unit, id));
static_assert(
    offsetof(shape::Record, attach_first_child) != offsetof(oa::Unit, attach_first_child)
);

bool catalogue_has(const char* name) {
    for (std::size_t i = 0; i < us::script_function_count; ++i) {
        const char* entry = us::script_function_name(static_cast<us::ScriptFunction>(i));
        if (entry != nullptr && std::strcmp(entry, name) == 0)
            return true;
    }
    return false;
}

void catalogue_keeps_only_its_own_names() {
    OA_CHECK(!catalogue_has("QueryWeapon"));
    OA_CHECK(!catalogue_has("AimFrom"));
    OA_CHECK(!catalogue_has("WindChange"));
    OA_CHECK(catalogue_has("AimFromPrimary"));
    OA_CHECK(catalogue_has("Create"));
}

void second_record_runs_calls_and_values() {
    shape::Record records[4]{};
    shape::World world;
    world.units = records;
    world.unit_slot_count = 4;
    world.game.max_units_setting = 2;
    world.game.units_per_player = 2;

    const char* const names[] = {"Create", "WindChange"};
    const std::span<const char* const> name_span{names};
    const us::EngineCall calls[] = {us::engine_call(us::ScriptFunction::create)};
    shape::Machine first;
    shape::Machine second;
    shape::Record outsider{};

    OA_CHECK(!us::unit_script_attach(
        &world,
        &outsider,
        &first,
        name_span,
        std::span<const us::EngineCall>{calls},
        shape::find_name
    ));
    OA_CHECK(!us::unit_script_attach(
        &world,
        &records[0],
        &first,
        name_span,
        std::span<const us::EngineCall>{calls},
        shape::find_name
    ));
    OA_CHECK(
        us::unit_script_attach(
            &world,
            &records[1],
            &first,
            name_span,
            std::span<const us::EngineCall>{calls},
            shape::find_name
        )
    );
    OA_CHECK(
        us::unit_script_attach(
            &world,
            &records[2],
            &second,
            name_span,
            std::span<const us::EngineCall>{calls},
            shape::find_name
        )
    );

    const us::UnitScript<shape::Machine>* script =
        us::unit_script_of<shape::Machine>(&world, &records[1]);
    OA_CHECK(script != nullptr && script->vm == &first);
    OA_CHECK(script->function_index[static_cast<std::size_t>(us::ScriptFunction::create)] == 0);
    OA_CHECK(
        script->function_index[static_cast<std::size_t>(us::ScriptFunction::killed)] ==
        us::no_script_index
    );

    const us::ScriptCallStatus started = us::unit_script_call_name<shape::Machine>(
        &world,
        &records[1],
        "WindChange",
        name_span,
        shape::find_name,
        us::script_args(9),
        us::CallForm::arguments
    );
    OA_CHECK(started == us::ScriptCallStatus::started);
    OA_CHECK(first.started_index == 1);
    OA_CHECK(first.arg_count == 1);
    OA_CHECK(first.locals[0] == 9);
    OA_CHECK(second.started_index == -1);

    int32_t queried = 0;
    const us::ScriptCallStatus query = us::unit_script_query_name<shape::Machine>(
        &world, &records[1], "WindChange", name_span, shape::find_name, &queried
    );
    OA_CHECK(query == us::ScriptCallStatus::started);
    OA_CHECK(queried == 42);
    OA_CHECK(first.queried_index == 1);
    OA_CHECK(
        us::unit_script_query_name<shape::Machine>(
            &world, &records[1], "QueryWeapon", name_span, shape::find_name, &queried
        ) == us::ScriptCallStatus::no_function
    );

    records[1].id = 5;
    records[1].attach_first_child = 2;
    records[2].id = 77;
    records[2].attach_parent = 1;
    OA_CHECK(us::unit_script_is_carrying(&world, &records[1], 77) == 1);
    OA_CHECK(us::unit_script_is_carrying(&world, &records[1], 5) == 0);
    OA_CHECK(us::unit_script_carrier_id(&world, &records[2]) == 5);

    records[1].build_remaining = 1.0F;
    records[2].build_remaining = 0.0F;
    const us::UnitValueServices<
        std::nullptr_t,
        std::nullptr_t,
        std::nullptr_t,
        std::nullptr_t,
        shape::Rules>
        services{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, shape::Rules{}};
    // Argument 1 times this record's size lands on slot 1. The game record's
    // size does not divide that stride, so a fixed stride would miss the slot.
    OA_CHECK(us::unit_script_get_value(&world, &records[2], 21, 1, 0, services) == 100);
    OA_CHECK(us::unit_script_get_value(&world, &records[2], 21, 2, 0, services) == 0);
    OA_CHECK(us::unit_script_get_value(&world, &records[1], 17, 0, 0, services) == 100);

    records[1].build_flags = 0;
    records[1].events = 0;
    us::unit_script_set_value(&world, &records[1], 5, 1, services);
    us::unit_script_set_value(&world, &records[1], 5, 1, services);
    OA_CHECK(records[1].build_flags == us::build_flag_in_build_stance);
    OA_CHECK(
        (records[1].events & us::event_script_state_changed) == us::event_script_state_changed
    );

    us::unit_script_detach<shape::Machine>(&world, &records[1]);
    us::unit_script_detach<shape::Machine>(&world, &records[2]);
}

} // namespace

int main() {
    catalogue_keeps_only_its_own_names();
    second_record_runs_calls_and_values();
    return oa::test::check_exit_status();
}
