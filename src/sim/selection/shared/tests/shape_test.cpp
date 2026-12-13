// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selection on two made-up records. They differ in size and in where each
// field sits, and neither is the game unit record. The same calls produce
// the same selection, so the walks no longer assume that record's layout.
#include "oa/sim/selection_shared.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>

namespace {

namespace shared = oa::sim::selection_shared;

// The game unit record these stand-ins must not match.
constexpr int32_t game_unit_bytes = 280;
constexpr int32_t game_type_at = 166;
constexpr int32_t game_id_at = 168;
constexpr int32_t game_squad_at = 172;
constexpr int32_t game_map_x_at = 106;
constexpr int32_t game_map_y_at = 110;
constexpr int32_t game_map_z_at = 114;
constexpr int32_t game_flags_at = 272;

constexpr uint32_t packed_selected = 0x00000010u;
constexpr uint32_t packed_visited = 0x00000040u;
constexpr uint32_t packed_skip = 0x00000080u;
constexpr uint32_t spread_selected = 0x00000400u;
constexpr uint32_t spread_visited = 0x00000800u;
constexpr uint32_t spread_skip = 0x00001000u;
constexpr uint32_t spare_bit = 0x00020000u;

constexpr uint32_t narrow_type_bits = 40;
constexpr uint32_t wide_type_bits = 64;

// Tight record. The type id is 16 bits and the map point is 32 bits.
struct Packed {
    uint16_t type_id{};
    uint16_t unit_id{};
    int32_t squad{};
    int32_t map_x{};
    int32_t map_y{};
    int32_t map_z{};
    uint32_t flags{};
};

// Padded record. The type id is 32 bits and the map point is 16 bits.
struct Spread {
    uint8_t lead[3]{};
    uint32_t flags{};
    uint8_t after_flags[9]{};
    uint32_t type_id{};
    uint8_t after_type[7]{};
    uint16_t unit_id{};
    uint8_t after_id[6]{};
    int32_t squad{};
    uint8_t after_squad[2]{};
    int16_t map_x{};
    int16_t map_y{};
    int16_t map_z{};
    uint8_t tail[17]{};
};

static_assert(sizeof(Packed) != game_unit_bytes);
static_assert(sizeof(Spread) != game_unit_bytes);
static_assert(sizeof(Packed) != sizeof(Spread));
static_assert(offsetof(Packed, type_id) != game_type_at);
static_assert(offsetof(Spread, type_id) != game_type_at);
static_assert(offsetof(Packed, type_id) != offsetof(Spread, type_id));
static_assert(offsetof(Packed, unit_id) != game_id_at);
static_assert(offsetof(Spread, unit_id) != game_id_at);
static_assert(offsetof(Packed, unit_id) != offsetof(Spread, unit_id));
static_assert(offsetof(Packed, squad) != game_squad_at);
static_assert(offsetof(Spread, squad) != game_squad_at);
static_assert(offsetof(Packed, squad) != offsetof(Spread, squad));
static_assert(offsetof(Packed, map_x) != game_map_x_at);
static_assert(offsetof(Spread, map_x) != game_map_x_at);
static_assert(offsetof(Packed, map_x) != offsetof(Spread, map_x));
static_assert(offsetof(Packed, map_y) != game_map_y_at);
static_assert(offsetof(Spread, map_y) != game_map_y_at);
static_assert(offsetof(Packed, map_z) != game_map_z_at);
static_assert(offsetof(Spread, map_z) != game_map_z_at);
static_assert(offsetof(Packed, flags) != game_flags_at);
static_assert(offsetof(Spread, flags) != game_flags_at);
static_assert(offsetof(Packed, flags) != offsetof(Spread, flags));
static_assert(sizeof(Packed::type_id) != sizeof(Spread::type_id));
static_assert(sizeof(Packed::map_x) != sizeof(Spread::map_x));

struct PackedAccess {
    static uint32_t type_id(const Packed& unit) noexcept { return unit.type_id; }

    static uint32_t flags(const Packed& unit) noexcept { return unit.flags; }

    static void set_flags(Packed& unit, uint32_t value) noexcept { unit.flags = value; }

    static int32_t squad(const Packed& unit) noexcept { return unit.squad; }

    static int32_t map_x(const Packed& unit) noexcept { return unit.map_x; }

    static int32_t map_y(const Packed& unit) noexcept { return unit.map_y; }

    static int32_t map_z(const Packed& unit) noexcept { return unit.map_z; }
};

struct SpreadAccess {
    static uint32_t type_id(const Spread& unit) noexcept { return unit.type_id; }

    static uint32_t flags(const Spread& unit) noexcept { return unit.flags; }

    static void set_flags(Spread& unit, uint32_t value) noexcept { unit.flags = value; }

    static int32_t squad(const Spread& unit) noexcept { return unit.squad; }

    static int32_t map_x(const Spread& unit) noexcept { return unit.map_x; }

    static int32_t map_y(const Spread& unit) noexcept { return unit.map_y; }

    static int32_t map_z(const Spread& unit) noexcept { return unit.map_z; }
};

template <class Unit>
void place(
    Unit& unit,
    uint32_t type,
    uint16_t id,
    int32_t squad,
    int32_t x,
    int32_t y,
    int32_t z,
    uint32_t flags
) {
    unit.type_id = static_cast<decltype(unit.type_id)>(type);
    unit.unit_id = id;
    unit.squad = squad;
    unit.map_x = static_cast<decltype(unit.map_x)>(x);
    unit.map_y = static_cast<decltype(unit.map_y)>(y);
    unit.map_z = static_cast<decltype(unit.map_z)>(z);
    unit.flags = flags;
}

template <class Unit, class Access>
bool carries(const Unit& unit, uint32_t bit) {
    return (Access::flags(unit) & bit) != 0;
}

template <class Unit, class Access>
void exercise(Unit* units, uint32_t selected, uint32_t visited, uint32_t skip, uint32_t unused) {
    constexpr uint32_t count = 4;
    const int32_t type_at[count] = {
        static_cast<int32_t>(Access::type_id(units[0])),
        static_cast<int32_t>(Access::type_id(units[1])),
        static_cast<int32_t>(Access::type_id(units[2])),
        static_cast<int32_t>(Access::type_id(units[3])),
    };
    const uint16_t id_at[count] = {
        units[0].unit_id, units[1].unit_id, units[2].unit_id, units[3].unit_id
    };
    const int32_t map_at[count] = {
        Access::map_x(units[0]),
        Access::map_x(units[1]),
        Access::map_x(units[2]),
        Access::map_x(units[3]),
    };
    // Named so a check's argument holds no comma. The check macro splits on one.
    auto selected_on = [&](const Unit& unit) { return (Access::flags(unit) & selected) != 0; };
    auto unused_on = [&](const Unit& unit) { return (Access::flags(unit) & unused) != 0; };
    auto visited_on = [&](const Unit& unit) { return (Access::flags(unit) & visited) != 0; };
    auto skip_on = [&](const Unit& unit) { return (Access::flags(unit) & skip) != 0; };

    const uint16_t listed[] = {11, 13};
    OA_CHECK(shared::id_listed(listed, 2, 4, 11));
    OA_CHECK(!shared::id_listed(listed, 2, 4, 10));
    OA_CHECK(!shared::id_listed(listed, 0, 4, 11));
    OA_CHECK(!shared::id_listed(nullptr, 2, 4, 11));

    OA_CHECK(shared::count_where(units, count, [&](const Unit& unit) {
                 return Access::squad(unit) == 2;
             }) == 3);

    int32_t seen = 0;
    const bool found = shared::any_where(units, count, [&](const Unit& unit) {
        ++seen;
        return Access::type_id(unit) == 7;
    });
    OA_CHECK(found);
    OA_CHECK(seen == 2);

    uint32_t words[4]{};
    shared::TypeBits narrow{words, narrow_type_bits};
    shared::select_matching<Unit, Access>(
        units,
        count,
        narrow,
        selected,
        [&](const Unit& unit) noexcept { return carries<Unit, Access>(unit, selected); },
        [](const Unit&) noexcept { return true; },
        [](const Unit&) noexcept { return true; }
    );
    OA_CHECK(!selected_on(units[0]));
    OA_CHECK(selected_on(units[1]));
    OA_CHECK(selected_on(units[2]));
    OA_CHECK(!selected_on(units[3]));
    OA_CHECK(!unused_on(units[2]));
    OA_CHECK(Access::type_id(units[0]) == 1);
    OA_CHECK(units[2].unit_id == 12);
    OA_CHECK(Access::map_x(units[2]) == 120);

    Access::set_flags(units[0], 0);
    Access::set_flags(units[1], selected);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], 0);
    for (uint32_t word = 0; word < 4; ++word)
        words[word] = 0;
    shared::select_matching<Unit, Access>(
        units,
        count,
        narrow,
        selected,
        [&](const Unit& unit) noexcept { return carries<Unit, Access>(unit, selected); },
        [](const Unit&) noexcept { return true; },
        [&](const Unit& unit) noexcept { return shared::id_listed(listed, 1, 4, unit.unit_id); }
    );
    OA_CHECK(selected_on(units[1]));
    OA_CHECK(!selected_on(units[2]));

    Access::set_flags(units[0], 0);
    Access::set_flags(units[1], selected);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], selected);
    for (uint32_t word = 0; word < 4; ++word)
        words[word] = 0;
    shared::TypeBits wide{words, wide_type_bits};
    shared::select_matching<Unit, Access>(
        units,
        count,
        wide,
        selected,
        [&](const Unit& unit) noexcept { return carries<Unit, Access>(unit, selected); },
        [](const Unit&) noexcept { return true; },
        [](const Unit&) noexcept { return true; }
    );
    OA_CHECK(shared::type_bit_test(wide, 7));
    OA_CHECK(shared::type_bit_test(wide, 40));
    OA_CHECK(selected_on(units[2]));

    for (uint32_t word = 0; word < 4; ++word)
        words[word] = 0;
    shared::type_bit_set(narrow, 39);
    shared::type_bit_set(narrow, 40);
    OA_CHECK(shared::type_bit_test(narrow, 39));
    OA_CHECK(!shared::type_bit_test(narrow, 40));
    shared::TypeBits empty{};
    shared::type_bit_set(empty, 0);
    OA_CHECK(!shared::type_bit_test(empty, 0));

    for (uint32_t word = 0; word < 4; ++word)
        words[word] = 0;
    shared::type_bit_set(narrow, 7);
    Access::set_flags(units[0], selected);
    Access::set_flags(units[1], 0);
    Access::set_flags(units[2], selected);
    Access::set_flags(units[3], selected);
    shared::apply_type_mask<Unit, Access>(
        units,
        count,
        narrow,
        false,
        selected,
        [](const Unit&) noexcept { return true; },
        [](const Unit&) noexcept { return true; }
    );
    OA_CHECK(!selected_on(units[0]));
    OA_CHECK(selected_on(units[1]));
    OA_CHECK(selected_on(units[2]));
    OA_CHECK(!selected_on(units[3]));

    Access::set_flags(units[0], selected);
    Access::set_flags(units[1], 0);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], selected);
    shared::apply_type_mask<Unit, Access>(
        units,
        count,
        narrow,
        true,
        selected,
        [](const Unit&) noexcept { return true; },
        [](const Unit&) noexcept { return true; }
    );
    OA_CHECK(selected_on(units[0]));
    OA_CHECK(selected_on(units[1]));
    OA_CHECK(selected_on(units[2]));
    OA_CHECK(selected_on(units[3]));

    Access::set_flags(units[0], selected);
    Access::set_flags(units[1], selected);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], selected);
    const uint16_t only_twelve[] = {12};
    shared::apply_type_mask<Unit, Access>(
        units,
        count,
        narrow,
        false,
        selected,
        [](const Unit&) noexcept { return true; },
        [&](const Unit& unit) noexcept {
            return shared::id_listed(only_twelve, 1, 1, unit.unit_id);
        }
    );
    OA_CHECK(!selected_on(units[0]));
    OA_CHECK(!selected_on(units[1]));
    OA_CHECK(selected_on(units[2]));
    OA_CHECK(!selected_on(units[3]));

    Access::set_flags(units[0], 0);
    Access::set_flags(units[1], 0);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], 0);
    const uint16_t pick_ids[] = {12, 99, 13};
    const int32_t picked = shared::select_listed<Unit, Access>(
        pick_ids,
        3,
        3,
        selected,
        [&](uint16_t id) noexcept {
            for (uint32_t i = 0; i < count; ++i)
                if (units[i].unit_id == id)
                    return &units[i];
            return static_cast<Unit*>(nullptr);
        },
        [&](const Unit& unit) noexcept { return Access::type_id(unit) != 40; }
    );
    OA_CHECK(picked == 1);
    OA_CHECK(selected_on(units[2]));
    OA_CHECK(!selected_on(units[3]));
    const int32_t none_listed = shared::select_listed<Unit, Access>(
        pick_ids,
        0,
        3,
        selected,
        [](uint16_t) noexcept { return static_cast<Unit*>(nullptr); },
        [](const Unit&) noexcept { return true; }
    );
    OA_CHECK(none_listed == 0);

    Access::set_flags(units[0], skip);
    Access::set_flags(units[1], 0);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], 0);
    const uint16_t mark_ids[] = {10, 11};
    shared::mark_listed<Unit, Access>(
        mark_ids,
        2,
        2,
        skip,
        visited,
        [&](uint16_t id) noexcept {
            for (uint32_t i = 0; i < count; ++i)
                if (units[i].unit_id == id)
                    return &units[i];
            return static_cast<Unit*>(nullptr);
        },
        [](const Unit&) noexcept { return true; }
    );
    OA_CHECK(visited_on(units[0]));
    OA_CHECK(!skip_on(units[0]));
    OA_CHECK(visited_on(units[1]));
    OA_CHECK(!visited_on(units[2]));

    Access::set_flags(units[0], 0);
    Access::set_flags(units[1], selected);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], selected);
    auto find_selected = [&](uint16_t id) noexcept -> Unit* {
        if (id == 0)
            return nullptr;
        for (uint32_t i = 0; i < count; ++i)
            if (units[i].unit_id == id && carries<Unit, Access>(units[i], selected))
                return &units[i];
        return nullptr;
    };
    OA_CHECK(shared::next_selected<Unit>(10, 13, 11, false, find_selected) == &units[3]);
    OA_CHECK(shared::next_selected<Unit>(10, 13, 13, false, find_selected) == &units[1]);
    OA_CHECK(shared::next_selected<Unit>(10, 13, 11, true, find_selected) == &units[3]);
    OA_CHECK(shared::next_selected<Unit>(10, 13, 10, false, find_selected) == &units[1]);

    const shared::ScreenBox box = shared::screen_box(100, 20, 80, 110, 10, 90, 0, 0, 0, 0);
    OA_CHECK(box.min_x == 100 && box.max_x == 110);
    OA_CHECK(box.min_y == 70 && box.max_y == 85);
    auto in_box = [&](const Unit& unit) {
        return shared::unit_in_screen_box<Unit, Access>(unit, box, 0, 0, 0, 0);
    };
    OA_CHECK(in_box(units[0]));
    OA_CHECK(in_box(units[1]));
    OA_CHECK(!in_box(units[2]));

    Access::set_flags(units[0], 0);
    Access::set_flags(units[1], 0);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], 0);
    const shared::PickResult<Unit> taken = shared::select_where<Unit, Access>(
        units,
        count,
        false,
        selected,
        [](const Unit&) noexcept { return true; },
        [&](const Unit& unit) noexcept {
            return shared::unit_in_screen_box<Unit, Access>(unit, box, 0, 0, 0, 0);
        }
    );
    OA_CHECK(taken.changed);
    OA_CHECK(taken.selected == 2);
    OA_CHECK(taken.last == &units[1]);
    OA_CHECK(selected_on(units[0]));
    OA_CHECK(!selected_on(units[2]));

    Access::set_flags(units[0], selected);
    Access::set_flags(units[1], 0);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], 0);
    const shared::PickResult<Unit> flipped = shared::select_where<Unit, Access>(
        units,
        count,
        true,
        selected,
        [](const Unit&) noexcept { return true; },
        [&](const Unit& unit) noexcept {
            return shared::unit_in_screen_box<Unit, Access>(unit, box, 0, 0, 0, 0);
        }
    );
    OA_CHECK(flipped.changed);
    OA_CHECK(flipped.selected == 1);
    OA_CHECK(flipped.last == &units[1]);
    OA_CHECK(!selected_on(units[0]));
    OA_CHECK(selected_on(units[1]));

    Access::set_flags(units[0], 0);
    Access::set_flags(units[1], selected);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], 0);
    shared::assign_squad<Unit, Access>(
        units,
        count,
        4,
        selected,
        [&](const Unit& unit) noexcept { return Access::type_id(unit) != 40; },
        [](Unit& unit, int32_t squad) { unit.squad = squad; }
    );
    OA_CHECK(Access::squad(units[0]) == 2);
    OA_CHECK(Access::squad(units[1]) == 4);
    OA_CHECK(Access::squad(units[2]) == 0);
    OA_CHECK(Access::squad(units[3]) == 2);

    units[0].squad = 2;
    units[1].squad = 2;
    units[2].squad = 0;
    units[3].squad = 0;
    Access::set_flags(units[0], 0);
    Access::set_flags(units[1], selected);
    Access::set_flags(units[2], 0);
    Access::set_flags(units[3], 0);
    const shared::SquadRecall<Unit> recalled = shared::recall_squad<Unit, Access>(
        units,
        count,
        2,
        false,
        selected,
        [](const Unit&) noexcept { return true; },
        [&](const Unit& unit) noexcept {
            return Access::type_id(unit) == 1 && Access::squad(unit) == 2;
        }
    );
    OA_CHECK(recalled.already);
    OA_CHECK(recalled.members == 1);
    OA_CHECK(recalled.sum_x == 110);
    OA_CHECK(recalled.sum_z == 90);
    OA_CHECK(recalled.selected == 1);
    OA_CHECK(!selected_on(units[0]));
    OA_CHECK(selected_on(units[1]));
    OA_CHECK(!selected_on(units[3]));

    Access::set_flags(units[0], selected);
    const shared::SquadRecall<Unit> mismatched = shared::recall_squad<Unit, Access>(
        units,
        count,
        2,
        false,
        selected,
        [](const Unit&) noexcept { return true; },
        [&](const Unit& unit) noexcept {
            return Access::type_id(unit) == 1 && Access::squad(unit) == 2;
        }
    );
    OA_CHECK(!mismatched.already);

    const uint32_t marks = selected | visited | skip;
    for (uint32_t i = 0; i < count; ++i)
        Access::set_flags(units[i], marks | spare_bit);
    shared::clear_flag_bits<Unit, Access>(units, count, marks, [&](const Unit& unit) noexcept {
        return unit.unit_id != 11;
    });
    OA_CHECK(Access::flags(units[1]) == (marks | spare_bit));
    OA_CHECK(Access::flags(units[0]) == spare_bit);
    OA_CHECK(Access::flags(units[2]) == spare_bit);
    OA_CHECK(!selected_on(units[0]));

    shared::select_matching<Unit, Access>(
        nullptr,
        0,
        narrow,
        selected,
        [](const Unit&) noexcept { return true; },
        [](const Unit&) noexcept { return true; },
        [](const Unit&) noexcept { return true; }
    );

    for (uint32_t i = 0; i < count; ++i) {
        OA_CHECK(static_cast<int32_t>(Access::type_id(units[i])) == type_at[i]);
        OA_CHECK(units[i].unit_id == id_at[i]);
        OA_CHECK(Access::map_x(units[i]) == map_at[i]);
    }
}

void swapped_drag_orders_the_corners() {
    const shared::ScreenBox box = shared::screen_box(10, 4, 30, 0, 20, 8, 0, 0, 0, 0);
    OA_CHECK(box.min_x == 0 && box.max_x == 10);
    OA_CHECK(box.min_y == 8 - 10 && box.max_y == 30 - 2);
}

template <class Unit, class Access>
void fill(Unit* units, uint32_t selected) {
    place(units[0], 1, 10, 2, 100, 20, 80, 0);
    place(units[1], 7, 11, 2, 110, 10, 90, selected);
    place(units[2], 7, 12, 0, 120, 0, 100, 0);
    place(units[3], 40, 13, 2, 130, 0, 110, 0);
}

} // namespace

int main() {
    Packed packed[4]{};
    fill<Packed, PackedAccess>(packed, packed_selected);
    exercise<Packed, PackedAccess>(
        packed, packed_selected, packed_visited, packed_skip, spread_selected
    );

    Spread spread[4]{};
    fill<Spread, SpreadAccess>(spread, spread_selected);
    exercise<Spread, SpreadAccess>(
        spread, spread_selected, spread_visited, spread_skip, packed_selected
    );

    swapped_drag_orders_the_corners();
    return oa::test::check_exit_status();
}
