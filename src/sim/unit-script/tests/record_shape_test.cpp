// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A second record shape. Field names, the live flag, the order masks, the
// changed word's width and the carry links all differ from either game. The
// stride check tells this record's size from 280 bytes, both ways.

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

#pragma pack(push, 1)

/// Eighty bytes. A 280-byte stride does not land on the same slots.
struct Record {
    uint32_t word{};
    uint8_t motion{};
    uint8_t job{};
    uint32_t touch{};
    int16_t life{};
    float left{};
    uint16_t face{};
    int32_t at_x{};
    int32_t at_y{};
    int32_t at_z{};
    Record* carried{};
    Record* carried_next{};
    Record* carried_by{};
    uint16_t tag{};
    uint8_t pad[48 - 3 * sizeof(Record*)]{};
};

#pragma pack(pop)

struct Narrow {
    uint32_t word{};
    uint8_t raw[16]{};
};

struct Wide {
    uint32_t word{};
    uint8_t raw[0x114]{};
};

struct Def {
    uint32_t max_hit{};
    int32_t tall{};
};

struct World {
    Record* units{};
    uint32_t unit_slot_count{};
};

/// Slot 0 is a record, so a two-slot table can still name its first one.
struct OpenWorld {
    Record* units{};
    uint32_t unit_slot_count{};
};

/// A definition whose hit points the test sets, including zero.
struct BareDefWorld {
    Record* units{};
    uint32_t unit_slot_count{};
    Def stored{};
};

struct NarrowWorld {
    Narrow* units{};
    uint32_t unit_slot_count{};
};

struct WideWorld {
    Wide* units{};
    uint32_t unit_slot_count{};
};

inline const Record* world_unit_at(const World* world, uint32_t slot) {
    if (world == nullptr || world->units == nullptr || slot == 0 || slot >= world->unit_slot_count)
        return nullptr;
    return &world->units[slot];
}

inline const Narrow* world_unit_at(const NarrowWorld* world, uint32_t slot) {
    if (world == nullptr || world->units == nullptr || slot == 0 || slot >= world->unit_slot_count)
        return nullptr;
    return &world->units[slot];
}

inline const Wide* world_unit_at(const WideWorld* world, uint32_t slot) {
    if (world == nullptr || world->units == nullptr || slot == 0 || slot >= world->unit_slot_count)
        return nullptr;
    return &world->units[slot];
}

inline const Record* world_unit_at(const OpenWorld* world, uint32_t slot) {
    if (world == nullptr || world->units == nullptr || slot >= world->unit_slot_count)
        return nullptr;
    return &world->units[slot];
}

inline const Record* world_unit_at(const BareDefWorld* world, uint32_t slot) {
    if (world == nullptr || world->units == nullptr || slot == 0 || slot >= world->unit_slot_count)
        return nullptr;
    return &world->units[slot];
}

inline const Def* world_unit_def_of(const BareDefWorld* world, const Record*) {
    return world == nullptr ? nullptr : &world->stored;
}

inline const Def* world_unit_def_of(const World*, const Record*) {
    static const Def def{400, 0};
    return &def;
}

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
    bool bare = false;
    bool used_arguments = false;
    int32_t started_index = -1;
    int32_t queried_index = -1;
    std::array<int32_t, 4> locals{};
    std::size_t arg_count = 0;

    struct TickResult {
        std::optional<Fault> error{};
    };

    StartResult start(uint32_t index) {
        bare = true;
        used_arguments = false;
        started_index = static_cast<int32_t>(index);
        arg_count = 0;
        return {};
    }

    StartResult
    start_parameterized(uint32_t index, const std::array<int32_t, 4>& values, std::size_t count) {
        bare = false;
        used_arguments = true;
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
    for (std::size_t i = 0; i < names.size(); ++i)
        if (names[i] != nullptr && std::strcmp(names[i], name) == 0)
            return static_cast<int32_t>(i);
    return -1;
}

struct GetPast {
    template <class WorldT, class Unit>
    [[nodiscard]] int32_t
    operator()(WorldT*, const Unit*, int32_t selector, int32_t, int32_t) const noexcept {
        return selector == 30 ? 77 : 0;
    }
};

struct SetPast {
    int* wrote{};

    template <class WorldT, class Unit>
    void operator()(WorldT*, Unit*, int32_t selector, int32_t value) const noexcept {
        if (selector == 22 && wrote != nullptr)
            *wrote = value;
    }
};

} // namespace shape

namespace {

static_assert(sizeof(shape::Record) == 80);
static_assert(sizeof(shape::Record) != 0x118);
static_assert(0x118 % sizeof(shape::Record) != 0);
static_assert(sizeof(shape::Narrow) == 20);
static_assert(sizeof(shape::Wide) == 0x118);
static_assert(offsetof(shape::Record, word) == 0);
static_assert(offsetof(shape::Record, motion) == 4);
static_assert(offsetof(shape::Record, job) == 5);
static_assert(offsetof(shape::Record, touch) == 6);
static_assert(offsetof(shape::Record, life) == 10);
static_assert(offsetof(shape::Record, left) == 12);
static_assert(offsetof(shape::Record, face) == 16);
static_assert(offsetof(shape::Record, at_x) == 18);
static_assert(offsetof(shape::Record, carried) == 30);
static_assert(offsetof(shape::Record, tag) == 30 + 3 * sizeof(void*));

constexpr uint32_t live_mask = 0x00000080u;
constexpr uint32_t move_mask = 0x00030000u;
constexpr uint32_t move_shift = 16;
constexpr uint32_t changed_bit = 4u;
/// 1 + 2^28 lands on slot 1 of an 80-byte record and misses a 280-byte record.
constexpr uint32_t hits_eighty = 1u + (1u << 28);
/// 1 + 2^29 lands on slot 1 of a 280-byte record and misses a 20-byte record.
constexpr uint32_t hits_game = 1u + (1u << 29);

us::UnitValueFields<shape::Record, uint32_t> fields_of() {
    us::UnitValueFields<shape::Record, uint32_t> fields;
    fields.flags = &shape::Record::word;
    fields.live_mask = live_mask;
    fields.move_order_mask = move_mask;
    fields.move_order_shift = move_shift;
    fields.fire_order_mask = 0x000c0000u;
    fields.fire_order_shift = 18;
    fields.activity = &shape::Record::motion;
    fields.script_bits = &shape::Record::job;
    fields.changed = &shape::Record::touch;
    fields.changed_bit = changed_bit;
    fields.health = &shape::Record::life;
    fields.build_remaining = &shape::Record::left;
    fields.heading = &shape::Record::face;
    fields.pos_x = &shape::Record::at_x;
    fields.pos_y = &shape::Record::at_y;
    fields.pos_z = &shape::Record::at_z;
    return fields;
}

us::UnitDefFields<shape::Def> def_fields() {
    return {&shape::Def::max_hit, &shape::Def::tall, false};
}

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

void stride_tells_the_sizes_apart() {
    shape::Record packed[4]{};
    shape::World packed_world{packed, 4};
    shape::Narrow narrow[4]{};
    shape::NarrowWorld narrow_world{narrow, 4};
    shape::Wide wide[4]{};
    shape::WideWorld wide_world{wide, 4};

    const shape::Record* packed_hit = us::unit_script_at_record_size(
        &packed_world, hits_eighty, false, &shape::Record::word, live_mask
    );
    const shape::Wide* wide_miss =
        us::unit_script_at_record_size(&wide_world, hits_eighty, false, &shape::Wide::word, 0u);
    OA_CHECK(packed_hit == &packed[1]);
    OA_CHECK(wide_miss == nullptr);

    const shape::Narrow* narrow_miss =
        us::unit_script_at_record_size(&narrow_world, hits_game, false, &shape::Narrow::word, 0u);
    const shape::Wide* wide_hit =
        us::unit_script_at_record_size(&wide_world, hits_game, false, &shape::Wide::word, 0u);
    OA_CHECK(narrow_miss == nullptr);
    OA_CHECK(wide_hit == &wide[1]);
}

void slot_past_the_table_is_refused() {
    shape::Record records[6]{};
    shape::World world{records, 5};
    const char* const names[] = {"Create"};
    const std::span<const char* const> name_span{names};
    const us::EngineCall calls[] = {us::engine_call(us::ScriptFunction::create)};
    shape::Machine machine;
    OA_CHECK(
        us::unit_script_attach(
            &world,
            &records[1],
            &machine,
            name_span,
            std::span<const us::EngineCall>{calls},
            shape::find_name
        )
    );
    world.unit_slot_count = 4;
    OA_CHECK(!us::unit_script_attach(
        &world,
        &records[4],
        &machine,
        name_span,
        std::span<const us::EngineCall>{calls},
        shape::find_name
    ));
    OA_CHECK(
        us::unit_script_attach(
            &world,
            &records[3],
            &machine,
            name_span,
            std::span<const us::EngineCall>{calls},
            shape::find_name
        )
    );
    us::unit_script_detach<shape::Machine>(&world, &records[1]);
    us::unit_script_detach<shape::Machine>(&world, &records[3]);
    us::unit_script_detach<shape::Machine>(&world, &records[4]);
}

void second_record_runs_calls_and_values() {
    shape::Record records[4]{};
    shape::World world{records, 4};
    const char* const names[] = {"Create", "WindChange"};
    const std::span<const char* const> name_span{names};
    const us::EngineCall calls[] = {us::engine_call(us::ScriptFunction::create)};
    shape::Machine machine;
    OA_CHECK(
        us::unit_script_attach(
            &world,
            &records[1],
            &machine,
            name_span,
            std::span<const us::EngineCall>{calls},
            shape::find_name
        )
    );

    const us::ScriptCallStatus bare = us::unit_script_call_name<shape::Machine>(
        &world,
        &records[1],
        "WindChange",
        name_span,
        shape::find_name,
        us::script_args(9),
        us::CallForm::bare
    );
    OA_CHECK(bare == us::ScriptCallStatus::started);
    OA_CHECK(machine.bare);
    OA_CHECK(!machine.used_arguments);
    OA_CHECK(machine.arg_count == 0);
    OA_CHECK(machine.started_index == 1);

    const us::ScriptCallStatus with_arguments = us::unit_script_call_name<shape::Machine>(
        &world,
        &records[1],
        "WindChange",
        name_span,
        shape::find_name,
        us::script_args(9),
        us::CallForm::arguments
    );
    OA_CHECK(with_arguments == us::ScriptCallStatus::started);
    OA_CHECK(machine.used_arguments);
    OA_CHECK(machine.arg_count == 1);
    OA_CHECK(machine.locals[0] == 9);

    int32_t queried = 0;
    OA_CHECK(
        us::unit_script_query_name<shape::Machine>(
            &world, &records[1], "WindChange", name_span, shape::find_name, &queried
        ) == us::ScriptCallStatus::started
    );
    OA_CHECK(queried == 42);

    records[1].carried = &records[2];
    records[2].carried_next = &records[3];
    records[2].tag = 77;
    records[3].tag = 9;
    records[3].carried_by = &records[1];
    records[1].tag = 11;
    const auto first = [](const shape::World*, const shape::Record* unit) { return unit->carried; };
    const auto next = [](const shape::World*, const shape::Record* unit) {
        return unit->carried_next;
    };
    const auto parent = [](const shape::World*, const shape::Record* unit) {
        return unit->carried_by;
    };
    const auto id_of = [](const shape::Record* unit) { return static_cast<uint32_t>(unit->tag); };
    OA_CHECK(us::unit_script_is_carrying(&world, &records[1], 77, first, next, id_of) == 1);
    OA_CHECK(us::unit_script_is_carrying(&world, &records[1], 5, first, next, id_of) == 0);
    OA_CHECK(us::unit_script_carrier_id(&world, &records[3], parent, id_of) == 11);
    records[3].carried_next = &records[2];
    OA_CHECK(us::unit_script_is_carrying(&world, &records[1], 8, first, next, id_of) == 0);

    int wrote = 0;
    using Services = us::UnitValueServices<
        std::nullptr_t,
        std::nullptr_t,
        std::nullptr_t,
        std::nullptr_t,
        shape::GetPast,
        shape::SetPast>;
    const Services services{
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, {}, shape::SetPast{&wrote}
    };
    const auto fields = fields_of();
    const auto defs = def_fields();
    const auto get = [&](int32_t selector, int32_t first_arg = 0) {
        return us::unit_script_get_value(
            &world, &records[1], selector, first_arg, 0, services, fields, defs
        );
    };
    const auto set = [&](int32_t selector, int32_t value) {
        us::unit_script_set_value(&world, &records[1], selector, value, services, fields);
    };

    records[1].word = 2u << move_shift;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::standing_move_orders)) == 2);
    records[1].word = 1u << 18;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::standing_fire_orders)) == 1);

    records[1].at_x = 0x00100000;
    records[1].at_z = 0x00300000;
    records[1].word = 0x10000000u;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::unit_xz), 1) == 0);
    records[1].word = live_mask;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::unit_xz), 1) == 0x00100030);

    records[1].job = 0x04;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::yard_open)) == 1);
    records[1].job = 0x08;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::yard_open)) == 0);

    records[1].life = 100;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::health)) == 25);
    records[1].life = -100;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::health)) == 10737393);
    records[1].life = 100;
    records[1].left = 1.0F;
    OA_CHECK(get(static_cast<int32_t>(us::UnitValue::build_percent_left)) == 100);
    OA_CHECK(get(30) == 77);

    records[1].job = 0;
    records[1].touch = 0x10000u;
    set(static_cast<int32_t>(us::UnitValue::in_build_stance), 1);
    set(static_cast<int32_t>(us::UnitValue::in_build_stance), 1);
    OA_CHECK(records[1].job == 1);
    OA_CHECK(records[1].touch == (0x10000u | changed_bit));

    records[1].touch = 0;
    wrote = 0;
    set(22, 9);
    OA_CHECK(wrote == 9);
    OA_CHECK(records[1].touch == changed_bit);

    us::unit_script_detach<shape::Machine>(&world, &records[1]);
}

void exact_offset_stops_before_the_last_slot() {
    shape::Record records[4]{};
    shape::World world{records, 4};
    const shape::Record* last =
        us::unit_script_at_record_size(&world, 3, false, &shape::Record::word, live_mask);
    const shape::Record* kept =
        us::unit_script_at_record_size(&world, 1, false, &shape::Record::word, live_mask);
    OA_CHECK(last == nullptr);
    OA_CHECK(kept == &records[1]);
}

void two_slots_still_name_the_first_record() {
    shape::Record records[2]{};
    shape::OpenWorld world{records, 2};
    const shape::Record* first =
        us::unit_script_at_record_size(&world, 0, false, &shape::Record::word, live_mask);
    OA_CHECK(first == &records[0]);
}

void health_of_no_hit_points_is_zero() {
    shape::Record records[2]{};
    records[1].life = 100;
    shape::BareDefWorld world{records, 2, {}};
    int wrote = 0;
    using Services = us::UnitValueServices<
        std::nullptr_t,
        std::nullptr_t,
        std::nullptr_t,
        std::nullptr_t,
        shape::GetPast,
        shape::SetPast>;
    const Services services{
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, {}, shape::SetPast{&wrote}
    };
    OA_CHECK(
        us::unit_script_get_value(
            &world,
            &records[1],
            static_cast<int32_t>(us::UnitValue::health),
            0,
            0,
            services,
            fields_of(),
            def_fields()
        ) == 0
    );
}

void build_percent_rejects_a_fraction_past_the_count() {
    OA_CHECK(us::build_percent_of(1.0F) == 100);
    OA_CHECK(us::build_percent_of(1.0e20F) == 0);
}

void the_binding_table_holds_sixteen_worlds() {
    constexpr std::size_t count = us::detail::binding_capacity;
    shape::Record records[count][2]{};
    shape::World worlds[count]{};
    shape::Machine machines[count]{};
    const char* const names[] = {"Create"};
    const std::span<const char* const> name_span{names};
    const us::EngineCall calls[] = {us::engine_call(us::ScriptFunction::create)};
    const std::span<const us::EngineCall> call_span{calls};
    for (std::size_t i = 0; i < count; ++i) {
        worlds[i] = {records[i], 2};
        OA_CHECK(
            us::unit_script_attach(
                &worlds[i], &records[i][1], &machines[i], name_span, call_span, shape::find_name
            )
        );
    }
    shape::Record extra_records[2]{};
    shape::World extra{extra_records, 2};
    shape::Machine extra_machine;
    OA_CHECK(!us::unit_script_attach(
        &extra, &extra_records[1], &extra_machine, name_span, call_span, shape::find_name
    ));
    for (std::size_t i = 0; i < count; ++i)
        us::unit_script_detach<shape::Machine>(&worlds[i], &records[i][1]);
    us::unit_script_detach<shape::Machine>(&extra, &extra_records[1]);
}

} // namespace

int main() {
    catalogue_keeps_only_its_own_names();
    stride_tells_the_sizes_apart();
    slot_past_the_table_is_refused();
    second_record_runs_calls_and_values();
    exact_offset_stops_before_the_last_slot();
    two_slots_still_name_the_first_record();
    health_of_no_hit_points_is_zero();
    build_percent_rejects_a_fraction_past_the_count();
    the_binding_table_holds_sixteen_worlds();
    return oa::test::check_exit_status();
}
