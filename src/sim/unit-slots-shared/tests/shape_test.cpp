// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/unit_slots_shared.hpp"
#include "oa/test/check.hpp"

#include <cstdint>

namespace {

using oa::sim::unit_slots_shared::clear_slot;
using oa::sim::unit_slots_shared::count_matching;
using oa::sim::unit_slots_shared::explicit_slot;
using oa::sim::unit_slots_shared::nth_free_slot;
using oa::sim::unit_slots_shared::order_seats;
using oa::sim::unit_slots_shared::pool_slot_count;
using oa::sim::unit_slots_shared::release_from_owner;
using oa::sim::unit_slots_shared::seat_before;
using oa::sim::unit_slots_shared::slot_window;

void windows() {
    OA_CHECK(pool_slot_count(5, 10) == 51);
    OA_CHECK(pool_slot_count(3, 10) == 31);
    OA_CHECK(pool_slot_count(1, 10) == 11);
    const auto first = slot_window(5, 0);
    OA_CHECK(first.first == 1 && first.last == 5);
    const auto second = slot_window(5, 1);
    OA_CHECK(second.first == 6 && second.last == 10);
    const auto last = slot_window(5, 9);
    OA_CHECK(last.first == 46 && last.last == 50);
    const auto single = slot_window(1, 3);
    OA_CHECK(single.first == 4 && single.last == 4);
}

void choices() {
    // Slots 2 and 4 of the window 1..5 are occupied.
    const auto occupied = [](uint32_t slot) { return slot == 2 || slot == 4; };
    OA_CHECK(nth_free_slot(1, 5, 0, occupied) == std::optional<uint32_t>{1});
    OA_CHECK(nth_free_slot(1, 5, 1, occupied) == std::optional<uint32_t>{3});
    OA_CHECK(nth_free_slot(1, 5, 2, occupied) == std::optional<uint32_t>{5});
    OA_CHECK(nth_free_slot(1, 5, 3, occupied) == std::nullopt);
    OA_CHECK(nth_free_slot(5, 1, 0, occupied) == std::nullopt);

    OA_CHECK(explicit_slot(1, 5, 51, 3, occupied) == std::optional<uint32_t>{3});
    OA_CHECK(explicit_slot(1, 5, 51, 2, occupied) == std::nullopt);
    OA_CHECK(explicit_slot(1, 5, 51, 0, occupied) == std::nullopt);
    OA_CHECK(explicit_slot(1, 5, 51, 6, occupied) == std::nullopt);
    OA_CHECK(explicit_slot(1, 5, 5, 5, occupied) == std::nullopt);
    OA_CHECK(explicit_slot(5, 1, 51, 3, occupied) == std::nullopt);
}

void seat_order() {
    OA_CHECK(seat_before({0x200u, 1}, {0x300u, 0}, true));
    OA_CHECK(!seat_before({0x300u, 0}, {0x200u, 1}, true));
    OA_CHECK(!seat_before({0x200u, 1}, {0x200u, 0}, true));
    OA_CHECK(seat_before({0x80000000u, 0}, {0x200u, 1}, false));
    OA_CHECK(!seat_before({0x200u, 1}, {0x80000000u, 0}, false));
    OA_CHECK(seat_before({0x200u, 0}, {0x80000000u, 1}, true));
    OA_CHECK(!seat_before({0u, 2}, {0u, 2}, false));
    OA_CHECK(!seat_before({0u, 2}, {0u, 2}, true));

    // Ids 0x300, 0x200, 0x200 in seats 0, 1, 2: the two equal ids keep
    // seat order, so the order is seats 1, 2, 0.
    int seats[3] = {0, 1, 2};
    const uint32_t ids[3] = {0x300u, 0x200u, 0x200u};
    order_seats(seats, seats + 3, [&](int left, int right) {
        return seat_before({ids[left], left}, {ids[right], right}, true);
    });
    OA_CHECK(seats[0] == 1 && seats[1] == 2 && seats[2] == 0);

    int by_seat[3] = {2, 0, 1};
    order_seats(by_seat, by_seat + 3, [&](int left, int right) {
        return seat_before({0u, left}, {0u, right}, false);
    });
    OA_CHECK(by_seat[0] == 0 && by_seat[1] == 1 && by_seat[2] == 2);
}

void counts() {
    const auto is_two_or_four = [](uint32_t slot) { return slot == 2 || slot == 4; };
    OA_CHECK(count_matching(1, 5, is_two_or_four) == 2u);
    OA_CHECK(count_matching(1, 1, is_two_or_four) == 0u);
    OA_CHECK(count_matching(2, 2, is_two_or_four) == 1u);
    OA_CHECK(count_matching(5, 1, is_two_or_four) == 0u);
}

void releases() {
    struct Slot {
        uint16_t type_index{};
        uint32_t flags{};
        uint32_t def{};
        uint16_t id{};
    };

    Slot slot{7, 0xffffffffu, 8, 3};
    constexpr uint32_t live_bit = 1u << 28;
    constexpr uint32_t selection_bits = 3u << 4;
    clear_slot(slot, live_bit | selection_bits, 1u);
    OA_CHECK(slot.type_index == 0);
    OA_CHECK(slot.flags == 0xefffffcfu);
    OA_CHECK(slot.def == 1);
    OA_CHECK(slot.id == 3);

    const auto many = release_from_owner(2);
    OA_CHECK(many.left == 1 && !many.last);
    const auto one = release_from_owner(1);
    OA_CHECK(one.left == 0 && one.last);
    const auto none = release_from_owner(0);
    OA_CHECK(none.left == 65535 && !none.last);
}

} // namespace

int main() {
    windows();
    choices();
    seat_order();
    counts();
    releases();
    return oa::test::check_exit_status();
}
