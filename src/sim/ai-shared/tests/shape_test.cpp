// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared computer-player steps on two made-up records. They differ in
// size and in where each field sits, and neither is the game's unit or
// definition record. The same calls produce the same results.
#include "oa/sim/ai_shared.hpp"

#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

namespace shared = oa::sim::ai_shared;

struct NarrowDef {
    uint8_t can_attack{};
    uint8_t present[4]{};
    int32_t range[4]{};
    int16_t damage[4]{};
};

struct WideDef {
    uint8_t lead[8]{};
    int16_t damage[4]{};
    uint8_t after_damage[5]{};
    int32_t range[4]{};
    uint8_t after_range[2]{};
    uint8_t present[4]{};
    uint8_t after_present[7]{};
    uint8_t can_attack{};
    uint8_t tail[9]{};
};

static_assert(sizeof(NarrowDef) != sizeof(WideDef));
static_assert(sizeof(NarrowDef) != sizeof(oa::UnitDef));
static_assert(sizeof(WideDef) != sizeof(oa::UnitDef));
static_assert(offsetof(NarrowDef, can_attack) != offsetof(WideDef, can_attack));
static_assert(offsetof(NarrowDef, range) != offsetof(WideDef, range));
static_assert(offsetof(NarrowDef, damage) != offsetof(WideDef, damage));
static_assert(offsetof(NarrowDef, can_attack) != offsetof(oa::UnitDef, abilities));
static_assert(offsetof(WideDef, can_attack) != offsetof(oa::UnitDef, abilities));

struct NarrowDefAccess {
    static bool can_attack(const NarrowDef& def) noexcept { return def.can_attack != 0; }

    static bool weapon_present(const NarrowDef& def, int slot) noexcept {
        return def.present[slot] != 0;
    }

    static int32_t range(const NarrowDef& def, int slot) noexcept { return def.range[slot]; }

    static int damage(const NarrowDef& def, int slot) noexcept { return def.damage[slot]; }
};

struct WideDefAccess {
    static bool can_attack(const WideDef& def) noexcept { return def.can_attack != 0; }

    static bool weapon_present(const WideDef& def, int slot) noexcept {
        return def.present[slot] != 0;
    }

    static int32_t range(const WideDef& def, int slot) noexcept { return def.range[slot]; }

    static int damage(const WideDef& def, int slot) noexcept { return def.damage[slot]; }
};

template <class Def>
void fill_def(Def& def, bool attack, int slot, bool present, int32_t range, int damage) noexcept {
    def.can_attack = attack ? 1 : 0;
    def.present[slot] = present ? 1 : 0;
    def.range[slot] = range;
    def.damage[slot] = static_cast<int16_t>(damage);
}

/// A fourth weapon the three-slot walk must ignore. Visiting it would add 6.
template <class Def>
void arm_spare(Def& def) noexcept {
    def.present[3] = 1;
    def.range[3] = 100;
    def.damage[3] = 0;
}

template <class Def, class Access>
void check_threat() {
    Def idle{};
    arm_spare(idle);
    OA_CHECK((shared::threat_score<Def, Access>(idle) == 1));

    Def armed{};
    armed.can_attack = 1;
    arm_spare(armed);
    OA_CHECK((shared::threat_score<Def, Access>(armed) == 11));

    Def one{};
    fill_def(one, true, 0, true, 200, 80);
    arm_spare(one);
    OA_CHECK((shared::threat_score<Def, Access>(one) == 20));

    Def third{};
    fill_def(third, false, 2, true, 100, 0);
    arm_spare(third);
    OA_CHECK((shared::threat_score<Def, Access>(third) == 7));

    Def heavy{};
    heavy.can_attack = 1;
    for (int slot = 0; slot < 3; ++slot)
        fill_def(heavy, true, slot, true, 10000, 4000);
    arm_spare(heavy);
    OA_CHECK((shared::threat_score<Def, Access>(heavy) == 100));

    Def negative{};
    fill_def(negative, false, 0, true, -20000, 0);
    arm_spare(negative);
    OA_CHECK((shared::threat_score<Def, Access>(negative) == -100));

    Def inside{};
    fill_def(inside, false, 0, true, -10000, 0);
    arm_spare(inside);
    OA_CHECK((shared::threat_score<Def, Access>(inside) == -94));

    // 11 + 8000/100 + 5 + 200/40 = 101, which clamps to 100.
    Def just_over{};
    fill_def(just_over, true, 0, true, 8000, 200);
    arm_spare(just_over);
    OA_CHECK((shared::threat_score<Def, Access>(just_over) == 100));

    // 1 + -10700/100 + 5 = -101, which clamps to -100.
    Def just_under{};
    fill_def(just_under, false, 0, true, -10700, 0);
    arm_spare(just_under);
    OA_CHECK((shared::threat_score<Def, Access>(just_under) == -100));
}

void check_classification() {
    OA_CHECK((shared::classification(1, 11) == 12));
    OA_CHECK((shared::classification(1, 200) == -55));
    OA_CHECK((shared::classification(90, 20) == 100));
    OA_CHECK((shared::classification(-50, -60) == -100));
    OA_CHECK((shared::classification(0, -100) == -100));
    OA_CHECK((shared::classification(0, 100) == 100));
    OA_CHECK((shared::classification(1, 100) == 100));
    OA_CHECK((shared::classification(-1, -100) == -100));
}

void check_priority() {
    shared::PriorityTerms plain{};
    plain.owned = 2;
    OA_CHECK((shared::build_priority(plain) == 1));

    shared::PriorityTerms armed{};
    armed.can_attack = true;
    armed.owned = 5;
    OA_CHECK((shared::build_priority(armed) == 21));

    shared::PriorityTerms bonus{};
    bonus.bonus = 30;
    bonus.owned = 5;
    OA_CHECK((shared::build_priority(bonus) == 31));

    shared::PriorityTerms none_owned{};
    OA_CHECK((shared::build_priority(none_owned) == 4));

    shared::PriorityTerms one_owned{};
    one_owned.owned = 1;
    OA_CHECK((shared::build_priority(one_owned) == 2));

    shared::PriorityTerms water{};
    water.owned = 2;
    water.in_water = true;
    OA_CHECK((shared::build_priority(water) == 3));

    shared::PriorityTerms capped{};
    capped.can_attack = true;
    capped.in_water = true;
    OA_CHECK((shared::build_priority(capped) == 100));

    shared::PriorityTerms at_cap{};
    at_cap.owned = 2;
    at_cap.bonus = 98;
    OA_CHECK((shared::build_priority(at_cap) == 99));

    shared::PriorityTerms over_cap{};
    over_cap.owned = 2;
    over_cap.bonus = 99;
    OA_CHECK((shared::build_priority(over_cap) == 100));

    shared::PriorityTerms suppressed{};
    suppressed.can_attack = true;
    suppressed.owned = 5;
    suppressed.suppress = true;
    OA_CHECK((shared::build_priority(suppressed) == 0));

    shared::PriorityTerms trailing{};
    trailing.owned = 2;
    trailing.after = 50;
    OA_CHECK((shared::build_priority(trailing) == 51));

    shared::PriorityTerms energy{};
    energy.owned = 5;
    energy.energy = 10.5;
    OA_CHECK((shared::build_priority(energy) == 11));
}

struct NarrowTable {
    uint8_t percent[6]{};
    uint32_t weight_lock[6]{};
    int32_t limits[6]{};
    uint32_t limit_lock[6]{};
    int16_t owned[6]{};
    int32_t builders{};
    int32_t live{};
    int8_t weight[6]{};
};

struct WideTable {
    uint8_t lead[4]{};
    int32_t limits[6]{};
    uint8_t after_limits[3]{};
    uint32_t limit_lock[6]{};
    uint8_t after_limit_lock[9]{};
    uint8_t percent[6]{};
    uint8_t after_percent[5]{};
    uint32_t weight_lock[6]{};
    uint8_t after_weight_lock[2]{};
    int8_t weight[6]{};
    uint8_t after_weight[7]{};
    int16_t owned[6]{};
    int32_t builders{};
    int32_t live{};
    uint8_t tail[8]{};
};

static_assert(sizeof(NarrowTable) != sizeof(WideTable));
static_assert(offsetof(NarrowTable, percent) != offsetof(WideTable, percent));
static_assert(offsetof(NarrowTable, limits) != offsetof(WideTable, limits));
static_assert(offsetof(NarrowTable, owned) != offsetof(WideTable, owned));
static_assert(offsetof(NarrowTable, weight) != offsetof(WideTable, weight));

struct NarrowWeightAccess {
    static uint32_t locked(const NarrowTable& table, uint32_t index) noexcept {
        return table.weight_lock[index];
    }

    static uint8_t percent(const NarrowTable& table, uint32_t index) noexcept {
        return table.percent[index];
    }

    static void set_percent(NarrowTable& table, uint32_t index, uint8_t value) noexcept {
        table.percent[index] = value;
    }

    static void lock(NarrowTable& table, uint32_t index) noexcept { table.weight_lock[index] = 1; }
};

struct WideWeightAccess {
    static uint32_t locked(const WideTable& table, uint32_t index) noexcept {
        return table.weight_lock[index];
    }

    static uint8_t percent(const WideTable& table, uint32_t index) noexcept {
        return table.percent[index];
    }

    static void set_percent(WideTable& table, uint32_t index, uint8_t value) noexcept {
        table.percent[index] = value;
    }

    static void lock(WideTable& table, uint32_t index) noexcept { table.weight_lock[index] = 1; }
};

struct NarrowLimitAccess {
    static uint32_t locked(const NarrowTable& table, uint32_t index) noexcept {
        return table.limit_lock[index];
    }

    static void set_limit(NarrowTable& table, uint32_t index, int32_t value) noexcept {
        table.limits[index] = value;
    }

    static void lock(NarrowTable& table, uint32_t index) noexcept { table.limit_lock[index] = 1; }
};

struct WideLimitAccess {
    static uint32_t locked(const WideTable& table, uint32_t index) noexcept {
        return table.limit_lock[index];
    }

    static void set_limit(WideTable& table, uint32_t index, int32_t value) noexcept {
        table.limits[index] = value;
    }

    static void lock(WideTable& table, uint32_t index) noexcept { table.limit_lock[index] = 1; }
};

template <class Table, class WeightAccess, class LimitAccess, class Convert>
void check_weights_and_limits(Table& table, Convert convert, uint8_t huge_factor) {
    for (uint32_t index = 0; index < 6; ++index)
        table.percent[index] = 80;
    table.percent[0] = 77;
    table.weight_lock[2] = 1;
    const auto selected = [](uint32_t index) noexcept { return index != 3; };
    shared::scale_weights<Table, WeightAccess>(table, 4, true, 0.25F, selected, convert);
    OA_CHECK((table.percent[0] == 77));
    OA_CHECK((table.percent[1] == 20));
    OA_CHECK((table.weight_lock[1] == 1));
    OA_CHECK((table.percent[2] == 80));
    OA_CHECK((table.weight_lock[2] == 1));
    OA_CHECK((table.percent[3] == 80));
    OA_CHECK((table.weight_lock[3] == 0));

    table.percent[1] = 40;
    table.weight_lock[1] = 0;
    shared::scale_weights<Table, WeightAccess>(
        table, 4, false, 2.5F, [](uint32_t index) noexcept { return index == 1; }, convert
    );
    OA_CHECK((table.percent[1] == 100));
    OA_CHECK((table.weight_lock[1] == 0));

    table.percent[1] = 10;
    shared::scale_weights<Table, WeightAccess>(
        table, 4, false, -1.0F, [](uint32_t index) noexcept { return index == 1; }, convert
    );
    OA_CHECK((table.percent[1] == 0));

    table.percent[1] = 1;
    shared::scale_weights<Table, WeightAccess>(
        table, 4, false, 1.0F, [](uint32_t index) noexcept { return index == 1; }, convert
    );
    OA_CHECK((table.percent[1] == 1));

    table.percent[1] = 99;
    shared::scale_weights<Table, WeightAccess>(
        table, 4, false, 1.0F, [](uint32_t index) noexcept { return index == 1; }, convert
    );
    OA_CHECK((table.percent[1] == 99));

    table.percent[1] = 40;
    table.weight_lock[1] = 7;
    shared::scale_weights<Table, WeightAccess>(
        table, 4, false, 2.0F, [](uint32_t index) noexcept { return index == 1; }, convert
    );
    OA_CHECK((table.percent[1] == 40));
    OA_CHECK((table.weight_lock[1] == 7));

    table.percent[1] = 1;
    table.weight_lock[1] = 0;
    shared::scale_weights<Table, WeightAccess>(
        table, 4, false, 4300000000.0F, [](uint32_t index) noexcept { return index == 1; }, convert
    );
    OA_CHECK((table.percent[1] == huge_factor));

    table.limits[0] = 9;
    table.limit_lock[2] = 4;
    shared::store_limits<Table, LimitAccess>(table, 4, true, 6, selected);
    OA_CHECK((table.limits[0] == 9));
    OA_CHECK((table.limits[1] == 6));
    OA_CHECK((table.limit_lock[1] == 1));
    OA_CHECK((table.limits[2] == 0));
    OA_CHECK((table.limit_lock[2] == 4));
    OA_CHECK((table.limits[3] == 0));

    shared::store_limits<Table, LimitAccess>(table, 4, false, 12, [](uint32_t index) noexcept {
        return index == 3;
    });
    OA_CHECK((table.limits[3] == 12));
    OA_CHECK((table.limit_lock[3] == 0));
}

struct NarrowType {
    uint8_t downloadable{};
    char text[8]{};
    uint32_t lock{};
};

struct WideType {
    uint8_t lead[5]{};
    uint32_t lock{};
    uint8_t mid[6]{};
    char text[8]{};
    uint8_t after_text[3]{};
    uint8_t downloadable{};
    uint8_t tail[4]{};
};

static_assert(sizeof(NarrowType) != sizeof(WideType));
static_assert(sizeof(NarrowType) != sizeof(oa::UnitDef));
static_assert(sizeof(WideType) != sizeof(oa::UnitDef));
static_assert(offsetof(NarrowType, text) != offsetof(WideType, text));
static_assert(offsetof(NarrowType, lock) != offsetof(WideType, lock));
static_assert(offsetof(NarrowType, downloadable) != offsetof(WideType, downloadable));

struct NarrowTypeAccess {
    static bool downloadable(const NarrowType* types, uint32_t index) noexcept {
        return types[index].downloadable != 0;
    }

    static bool locked(const NarrowType* types, uint32_t index) noexcept {
        return types[index].lock == 1;
    }

    static const char* text(const NarrowType* types, uint32_t index) noexcept {
        return types[index].text;
    }
};

struct WideTypeAccess {
    static bool downloadable(const WideType* types, uint32_t index) noexcept {
        return types[index].downloadable != 0;
    }

    static bool locked(const WideType* types, uint32_t index) noexcept {
        return types[index].lock == 1;
    }

    static const char* text(const WideType* types, uint32_t index) noexcept {
        return types[index].text;
    }
};

template <class Type>
void arm_type(Type& type, bool downloadable, const char* text, uint32_t lock) {
    type.downloadable = downloadable ? 1 : 0;
    type.lock = lock;
    // At most one byte short of the field, the rest of it zero.
    const std::size_t length = ::strnlen(text, sizeof(type.text) - 1);
    std::memcpy(type.text, text, length);
    std::memset(type.text + length, 0, sizeof(type.text) - 1 - length);
}

template <class Type, class Access>
void check_downloadable() {
    Type types[5]{};
    arm_type(types[0], true, "skip", 0);
    arm_type(types[1], true, "one", 0);
    arm_type(types[2], false, "two", 0);
    arm_type(types[3], true, "three", 1);
    arm_type(types[4], true, "", 0);
    int draws = 0;
    int ran = 0;
    bool plan = false;
    const auto run = [&](const char* text, std::size_t length, bool& flag) noexcept {
        ++draws;
        OA_CHECK((flag));
        OA_CHECK((length == 3));
        OA_CHECK((text[0] == 'o' && text[1] == 'n' && text[2] == 'e'));
        ++ran;
    };
    shared::apply_downloadable<const Type*, Access>(types, 5, plan, run);
    OA_CHECK((plan));
    OA_CHECK((ran == 1));
    OA_CHECK((draws == 1));
    ran = 0;
    draws = 0;
    plan = false;
    shared::apply_downloadable<const Type*, Access>(types, 5, plan, run);
    OA_CHECK((plan));
    OA_CHECK((ran == 1));
    OA_CHECK((draws == 1));

    Type tail[5]{};
    arm_type(tail[4], true, "end", 0);
    int tail_ran = 0;
    plan = false;
    shared::apply_downloadable<const Type*, Access>(
        tail, 5, plan, [&](const char* text, std::size_t length, bool&) noexcept {
            OA_CHECK((length == 3));
            OA_CHECK((text[0] == 'e' && text[1] == 'n' && text[2] == 'd'));
            ++tail_ran;
        }
    );
    OA_CHECK((plan));
    OA_CHECK((tail_ran == 1));
}

struct NarrowSeat {
    uint8_t present{};
    uint8_t id{};
};

struct WideSeat {
    uint8_t lead[7]{};
    uint8_t id{};
    uint8_t mid[2]{};
    uint8_t present{};
    uint8_t tail[6]{};
};

static_assert(sizeof(NarrowSeat) != sizeof(WideSeat));
static_assert(offsetof(NarrowSeat, present) != offsetof(WideSeat, present));

template <class Seat>
void check_profile() {
    Seat seats[3]{};
    seats[0].present = 1;
    seats[0].id = 4;
    seats[1].present = 0;
    seats[1].id = 5;
    seats[2].present = 1;
    seats[2].id = 6;
    int draws = 0;
    int step = 0;
    shared::profile_order<Seat>(
        seats,
        3,
        [&]() noexcept {
            ++draws;
            OA_CHECK((step == 0));
            step = 1;
        },
        [](const Seat& seat) noexcept { return seat.present != 0; },
        [&](Seat& seat, uint32_t) noexcept {
            OA_CHECK((step == 1 || step == 2));
            OA_CHECK((seat.id == (step == 1 ? 4 : 6)));
            ++step;
        }
    );
    OA_CHECK((draws == 1));
    OA_CHECK((step == 3));
}

struct NarrowUnit {
    uint16_t type_index{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

struct WideUnit {
    uint8_t lead[9]{};
    int32_t z{};
    uint8_t after_z[4]{};
    int32_t y{};
    uint8_t after_y[6]{};
    uint32_t type_index{};
    uint8_t after_type[3]{};
    int32_t x{};
    uint8_t tail[11]{};
};

static_assert(sizeof(NarrowUnit) != sizeof(WideUnit));
static_assert(sizeof(NarrowUnit) != sizeof(oa::Unit));
static_assert(sizeof(WideUnit) != sizeof(oa::Unit));
static_assert(offsetof(NarrowUnit, x) != offsetof(oa::Unit, position));
static_assert(offsetof(WideUnit, x) != offsetof(oa::Unit, position));
static_assert(offsetof(NarrowUnit, x) != offsetof(WideUnit, x));
static_assert(offsetof(NarrowUnit, type_index) != offsetof(oa::Unit, type_index));
static_assert(offsetof(WideUnit, type_index) != offsetof(oa::Unit, type_index));
static_assert(offsetof(NarrowUnit, type_index) != offsetof(WideUnit, type_index));

struct Sums {
    float sum_x{};
    float sum_y{};
    float sum_z{};
    float weights{};
};

struct ExactSums {
    double sum_x{};
    double sum_y{};
    double sum_z{};
    double weights{};
};

struct NarrowCountAccess {
    static void clear_extras(NarrowTable& counts) noexcept {
        counts.builders = 0;
        counts.live = 0;
    }

    static void clear_type(NarrowTable& counts, uint32_t index) noexcept {
        counts.owned[index] = 0;
    }

    static void add_owned(NarrowTable& counts, uint32_t index) noexcept { ++counts.owned[index]; }

    static void add_builders(NarrowTable& counts) noexcept { ++counts.builders; }

    static int32_t weight(const NarrowTable& counts, uint32_t index) noexcept {
        return counts.weight[index];
    }
};

struct WideCountAccess {
    static void clear_extras(WideTable& counts) noexcept {
        counts.builders = 0;
        counts.live = 0;
    }

    static void clear_type(WideTable& counts, uint32_t index) noexcept { counts.owned[index] = 0; }

    static void add_owned(WideTable& counts, uint32_t index) noexcept { ++counts.owned[index]; }

    static void add_builders(WideTable& counts) noexcept { ++counts.builders; }

    static int32_t weight(const WideTable& counts, uint32_t index) noexcept {
        return counts.weight[index];
    }
};

struct NarrowUnitAccess {
    static uint32_t type_index(const NarrowUnit& unit) noexcept { return unit.type_index; }

    static int32_t x(const NarrowUnit& unit) noexcept { return unit.x; }

    static int32_t y(const NarrowUnit& unit) noexcept { return unit.y; }

    static int32_t z(const NarrowUnit& unit) noexcept { return unit.z; }
};

struct WideUnitAccess {
    static uint32_t type_index(const WideUnit& unit) noexcept { return unit.type_index; }

    static int32_t x(const WideUnit& unit) noexcept { return unit.x; }

    static int32_t y(const WideUnit& unit) noexcept { return unit.y; }

    static int32_t z(const WideUnit& unit) noexcept { return unit.z; }
};

template <class Table, class CountAccess>
void check_clear(Table& table) {
    table.builders = 4;
    table.live = 8;
    for (uint32_t index = 0; index < 6; ++index)
        table.owned[index] = 9;
    shared::clear_counts<Table, CountAccess>(table, 4);
    OA_CHECK((table.builders == 0));
    OA_CHECK((table.live == 0));
    OA_CHECK((table.owned[0] == 0));
    OA_CHECK((table.owned[3] == 0));
    OA_CHECK((table.owned[4] == 9));
}

template <class Unit, class UnitAccess, class Table, class CountAccess, class Convert>
void check_centre(Table& table, Convert convert, int32_t overflow) {
    table.weight[1] = 1;
    Unit first{};
    first.type_index = 1;
    first.x = 65536;
    first.y = 0;
    first.z = 131072;
    Sums sums{};
    shared::count_owned<Unit, UnitAccess, Table, CountAccess>(first, table, sums, true, true);
    OA_CHECK((table.owned[1] == 1));
    OA_CHECK((table.builders == 1));
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
    shared::settle_centre(x, y, z, sums, convert);
    OA_CHECK((x == 65536));
    OA_CHECK((y == 0));
    OA_CHECK((z == 131072));

    Unit second{};
    second.type_index = 1;
    second.x = 196608;
    second.y = 65536;
    second.z = 131072;
    shared::count_owned<Unit, UnitAccess, Table, CountAccess>(second, table, sums, false, true);
    OA_CHECK((table.owned[1] == 2));
    OA_CHECK((table.builders == 1));
    shared::settle_centre(x, y, z, sums, convert);
    OA_CHECK((x == 131072));
    OA_CHECK((y == 32768));
    OA_CHECK((z == 131072));

    Sums held{};
    held.sum_x = 1.0F;
    held.sum_y = 2.0F;
    held.sum_z = 3.0F;
    Unit skipped{};
    skipped.type_index = 1;
    skipped.x = 65536;
    shared::count_owned<Unit, UnitAccess, Table, CountAccess>(skipped, table, held, false, false);
    OA_CHECK((held.sum_x == 1.0F));
    OA_CHECK((held.weights == 0.0F));
    OA_CHECK((table.owned[1] == 3));

    // A coordinate of 2^23 moves by one when the 1/65536 scale is one float step away.
    Sums far_sums{};
    Unit far{};
    far.type_index = 1;
    far.x = 8388608;
    far.y = -8388608;
    far.z = 0;
    shared::count_owned<Unit, UnitAccess, Table, CountAccess>(far, table, far_sums, false, true);
    shared::settle_centre(x, y, z, far_sums, convert);
    OA_CHECK((x == 8388608));
    OA_CHECK((y == -8388608));
    OA_CHECK((z == 0));
    OA_CHECK((table.owned[1] == 4));

    table.weight[2] = 2;
    Unit weighted{};
    weighted.type_index = 2;
    weighted.x = 65536;
    weighted.y = -65536;
    weighted.z = 0;
    Sums weighted_sums{};
    shared::count_owned<Unit, UnitAccess, Table, CountAccess>(
        weighted, table, weighted_sums, false, true
    );
    shared::settle_centre(x, y, z, weighted_sums, convert);
    OA_CHECK((x == 65536));
    OA_CHECK((y == -65536));
    OA_CHECK((z == 0));
    OA_CHECK((table.owned[2] == 1));

    Sums divided{};
    divided.sum_x = -4.0F;
    divided.sum_y = 6.0F;
    divided.sum_z = -2.0F;
    divided.weights = -2.0F;
    shared::settle_centre(x, y, z, divided, convert);
    OA_CHECK((x == 131072));
    OA_CHECK((y == -196608));
    OA_CHECK((z == 65536));

    Sums overflow_sums{};
    overflow_sums.sum_x = 40000.0F;
    shared::settle_centre(x, y, z, overflow_sums, convert);
    OA_CHECK((x == overflow));
    OA_CHECK((y == 0));
    OA_CHECK((z == 0));

    Sums below{};
    below.sum_x = 32767.99609375F;
    shared::settle_centre(x, y, z, below, convert);
    OA_CHECK((x == 2147483392));

    Sums bound{};
    bound.sum_x = 32768.0F;
    shared::settle_centre(x, y, z, bound, convert);
    OA_CHECK((x == -2147483648));

    ExactSums at_limit{};
    at_limit.sum_x = 32768.0 - (1.0 / 65536.0);
    shared::settle_centre(x, y, z, at_limit, convert);
    OA_CHECK((x == 2147483647));
}

struct NarrowTask {
    uint8_t kind{};
    uint32_t next_tick{};
};

struct WideTask {
    uint8_t lead[8]{};
    uint32_t next_tick{};
    uint8_t mid[7]{};
    uint8_t kind{};
    uint8_t tail[8]{};
};

struct NarrowOrder {
    int32_t countdown{};
    uint8_t mark{};
};

struct WideOrder {
    uint8_t lead[6]{};
    uint8_t mark{};
    uint8_t mid[3]{};
    int32_t countdown{};
    uint8_t tail[5]{};
};

static_assert(sizeof(NarrowTask) != sizeof(WideTask));
static_assert(sizeof(NarrowOrder) != sizeof(WideOrder));
static_assert(offsetof(NarrowTask, next_tick) != offsetof(WideTask, next_tick));
static_assert(offsetof(NarrowTask, kind) != offsetof(WideTask, kind));
static_assert(offsetof(NarrowOrder, countdown) != offsetof(WideOrder, countdown));

template <class Order, class Task>
void check_tick() {
    Order seat{};
    seat.countdown = 2;
    Task tasks[3]{};
    tasks[0].kind = 0;
    tasks[0].next_tick = 0;
    tasks[1].kind = 1;
    tasks[1].next_tick = 10;
    tasks[2].kind = 1;
    tasks[2].next_tick = 4;
    int resets = 0;
    int draws = 0;
    int ran = 0;
    shared::tick_orders(
        seat,
        tasks,
        2,
        seat.countdown,
        [](const Task& task) noexcept { return task.kind != 0 && task.next_tick <= 10; },
        [&](Order& current) noexcept {
            ++resets;
            ++draws;
            current.countdown = 30;
        },
        [&](Order&, Task&) noexcept { ++ran; }
    );
    OA_CHECK((seat.countdown == 1));
    OA_CHECK((resets == 0));
    OA_CHECK((draws == 0));
    OA_CHECK((ran == 1));

    ran = 0;
    seat.countdown = 1;
    shared::tick_orders(
        seat,
        tasks,
        2,
        seat.countdown,
        [](const Task& task) noexcept { return task.kind != 0 && task.next_tick <= 10; },
        [&](Order& current) noexcept {
            ++resets;
            ++draws;
            current.countdown = 30;
        },
        [&](Order&, Task&) noexcept { ++ran; }
    );
    OA_CHECK((seat.countdown == 30));
    OA_CHECK((resets == 1));
    OA_CHECK((draws == 1));
    OA_CHECK((ran == 1));

    Task due_first[2]{};
    due_first[0].kind = 1;
    due_first[0].next_tick = 0;
    due_first[1].kind = 0;
    due_first[1].next_tick = 0;
    int first_ran = 0;
    int second_ran = 0;
    seat.countdown = 5;
    shared::tick_orders(
        seat,
        due_first,
        2,
        seat.countdown,
        [](const Task& task) noexcept { return task.kind != 0; },
        [&](Order&) noexcept {},
        [&](Order&, Task& task) noexcept {
            if (task.kind != 0)
                ++first_ran;
            else
                ++second_ran;
        }
    );
    OA_CHECK((first_ran == 1));
    OA_CHECK((second_ran == 0));
}

} // namespace

int main() {
    check_threat<NarrowDef, NarrowDefAccess>();
    check_threat<WideDef, WideDefAccess>();
    check_classification();
    check_priority();

    NarrowTable narrow{};
    WideTable wide{};
    check_weights_and_limits<NarrowTable, NarrowWeightAccess, NarrowLimitAccess>(
        narrow, shared::trunc_to_int32, 0
    );
    check_weights_and_limits<WideTable, WideWeightAccess, WideLimitAccess>(
        wide, oa::base::game_math::truncate_low32, 100
    );
    check_downloadable<NarrowType, NarrowTypeAccess>();
    check_downloadable<WideType, WideTypeAccess>();
    check_profile<NarrowSeat>();
    check_profile<WideSeat>();
    check_clear<NarrowTable, NarrowCountAccess>(narrow);
    check_clear<WideTable, WideCountAccess>(wide);
    check_centre<NarrowUnit, NarrowUnitAccess, NarrowTable, NarrowCountAccess>(
        narrow, shared::trunc_to_int32, -2147483648
    );
    check_centre<WideUnit, WideUnitAccess, WideTable, WideCountAccess>(
        wide, oa::base::game_math::truncate_low32, -1673527296
    );
    check_tick<NarrowOrder, NarrowTask>();
    check_tick<WideOrder, WideTask>();
    return oa::test::check_exit_status();
}
