// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/transport_groups.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <vector>

namespace groups = oa::sim::transport_groups;

namespace {
constexpr uint16_t near_unit = 4, far_unit = 9, cargo = 20, other_cargo = 21;
constexpr std::array<uint16_t, 2> both{near_unit, far_unit};

// An empty transport of one place, `x` from the unit to load.
groups::Transport empty(uint16_t unit, int64_t x) {
    return {.unit = unit, .x = x, .room = true, .can_take = true};
}

groups::Transport loaded(uint16_t unit, uint64_t first_pickup) {
    return {.unit = unit, .aboard = 1, .at_queue_end = 1, .first_pickup = first_pickup};
}

void loads_go_to_the_nearest_transport_without_one() {
    std::vector<groups::Transport> transports{empty(far_unit, 900), empty(near_unit, -300)};
    groups::Shares shares;
    shares.follow(groups::Command::load, both);
    const auto choose = [&](uint16_t unit, bool queued) {
        return groups::choose_loader(transports, unit, 0, 0, queued, shares);
    };
    OA_CHECK((choose(cargo, false) == groups::Choice{near_unit, false}));
    // Of two as near, the lower slot.
    transports[0].x = 300;
    OA_CHECK(choose(cargo, false).unit == near_unit);
    // No room, or a unit it cannot take.
    transports[1].room = false;
    OA_CHECK(choose(cargo, false).unit == far_unit);
    transports[0].can_take = false;
    OA_CHECK(choose(cargo, false).unit == 0);
    transports[0].can_take = transports[1].room = true;
    // A transport on its way to another unit comes after an idle one, but a
    // queued click only measures from the end of its queue.
    transports[1].loading = true;
    OA_CHECK(choose(cargo, false).unit == far_unit);
    OA_CHECK(choose(cargo, true).unit == near_unit);
    transports[1].loading = false;
    // One click each, then another round. A unit is given out once.
    shares.note_given(choose(cargo, true), cargo);
    OA_CHECK(choose(cargo, true).unit == 0);
    OA_CHECK((choose(other_cargo, true) == groups::Choice{far_unit, false}));
    shares.note_given({far_unit, false}, other_cargo);
    OA_CHECK((choose(30, true) == groups::Choice{near_unit, true}));
    shares.note_given({near_unit, true}, 30);
    OA_CHECK(shares.used(near_unit) && !shares.used(far_unit) && shares.given(cargo));
    // A transport is never loaded into itself.
    OA_CHECK(choose(far_unit, true).unit == near_unit);
}

void load_command_ends_when_the_transports_are_full() {
    std::vector<groups::Transport> transports{empty(near_unit, 0), empty(far_unit, 0)};
    groups::Shares shares;
    const auto give = [&](std::size_t index, bool full, bool queued) {
        shares.note_given({transports[index].unit, false}, static_cast<uint16_t>(40 + index));
        transports[index].room = !full;
        return shares.finish_load(transports, queued);
    };
    // One place each: the second click ends the command, with Shift held too.
    shares.follow(groups::Command::load, both);
    OA_CHECK(!give(0, true, true));
    OA_CHECK(give(1, true, true));
    OA_CHECK(shares.command() == groups::Command::none);
    // Room left: Shift begins another round, a plain click ends the command.
    transports[0].room = transports[1].room = true;
    shares.follow(groups::Command::load, both);
    OA_CHECK(!give(0, false, true));
    OA_CHECK(!give(1, false, true));
    OA_CHECK(!shares.used(near_unit) && !shares.used(far_unit));
    OA_CHECK(!give(0, false, false));
    OA_CHECK(give(1, false, false));
    // A click that picks up without a Load command has none to end.
    shares.follow(groups::Command::pick_up, both);
    OA_CHECK(!give(0, true, false));
    OA_CHECK(!give(1, true, false));
}

void unloads_go_in_the_order_of_the_pickups() {
    constexpr uint16_t from_save = 2, on_its_way = 1;
    std::vector<groups::Transport> transports{
        loaded(from_save, 0),
        loaded(near_unit, 8),
        loaded(far_unit, 3),
        {.unit = on_its_way, .at_queue_end = 1, .loading = true, .load_given = 1}
    };
    const std::array<uint16_t, 4> selected{on_its_way, from_save, near_unit, far_unit};
    groups::Shares shares;
    shares.follow(groups::Command::unload, selected);
    const auto choose = [&](bool queued) {
        return groups::choose_unloader(transports, queued, shares);
    };
    // The pickup nobody recorded comes last of those aboard, and a transport
    // still on its way only takes a queued click.
    for (const auto expected : {far_unit, near_unit, from_save}) {
        OA_CHECK((choose(true) == groups::Choice{expected, false}));
        shares.note_given(choose(true), 0);
        OA_CHECK(!shares.finish_unload(transports, true));
    }
    OA_CHECK((choose(false) == groups::Choice{far_unit, true}));
    OA_CHECK((choose(true) == groups::Choice{on_its_way, false}));
    // Nothing is left at the end of any queue: the command is over.
    shares.note_given(choose(true), 0);
    for (auto& transport : transports)
        transport.at_queue_end = 0;
    OA_CHECK(shares.finish_unload(transports, true));
    // A plain click comes back last to one that has an unload queued.
    shares.follow(groups::Command::unload, selected);
    transports[2].unloading = true;
    OA_CHECK(choose(false).unit == near_unit);
}

void transports_on_their_way_unload_in_the_order_they_were_sent() {
    std::vector<groups::Transport> transports{
        {.unit = 1, .at_queue_end = 1, .load_tick = 5},
        {.unit = 2, .at_queue_end = 1, .load_given = 7},
        {.unit = 3, .at_queue_end = 1, .load_given = 6},
    };
    groups::Shares shares;
    const std::array<uint16_t, 3> selected{1, 2, 3};
    shares.follow(groups::Command::unload, selected);
    for (const int expected : {3, 2, 1}) {
        const auto choice = groups::choose_unloader(transports, true, shares);
        OA_CHECK(choice.unit == expected);
        shares.note_given(choice, 0);
    }
}

void shares_follow_the_command_and_the_selection() {
    groups::Shares shares;
    const std::array<uint16_t, 1> one{near_unit};
    const auto start = [&] {
        shares.reset();
        shares.follow(groups::Command::load, both);
        shares.note_given({near_unit, false}, cargo);
    };
    start();
    shares.follow(groups::Command::load, one); // one died
    OA_CHECK(shares.used(near_unit) && shares.given(cargo));
    shares.follow(groups::Command::load, both); // one added
    OA_CHECK(!shares.used(near_unit) && !shares.given(cargo));
    start();
    shares.follow(groups::Command::unload, both);
    OA_CHECK(!shares.used(near_unit));
    start();
    shares.follow(groups::Command::load, {});
    OA_CHECK(shares.command() == groups::Command::none);
    // The highest slot there can be, whatever the unit limit.
    const std::array<uint16_t, 2> ends{1, UINT16_MAX};
    shares.follow(groups::Command::load, ends);
    shares.note_given({UINT16_MAX, false}, UINT16_MAX - 1);
    OA_CHECK(shares.used(UINT16_MAX) && !shares.used(1) && shares.given(UINT16_MAX - 1));
}

void log_numbers_pickups_and_loads() {
    groups::PickupLog log;
    std::array<groups::UnitLog, 32> units{}; // by slot
    log.note_attached(units[cargo], near_unit, true);
    log.note_attached(units[other_cargo], near_unit, true);
    const auto first = log.pickup(units[cargo], near_unit);
    OA_CHECK(first != 0 && first < log.pickup(units[other_cargo], near_unit));
    // The crane sets it on the deck: still the first pickup. Another
    // transport's pickup is a new one.
    log.note_attached(units[cargo], near_unit, true);
    OA_CHECK(log.pickup(units[cargo], near_unit) == first);
    log.note_attached(units[cargo], far_unit, true);
    OA_CHECK(log.pickup(units[cargo], near_unit) == 0);
    OA_CHECK(log.pickup(units[cargo], far_unit) > log.pickup(units[other_cargo], near_unit));
    log.note_detached(units[cargo]);
    OA_CHECK(log.pickup(units[cargo], far_unit) == 0);

    log.note_load_given(units[near_unit], 5, false);
    const auto given = log.load_given(units[near_unit], 5);
    log.note_load_given(units[near_unit], 5, true);
    OA_CHECK(given != 0 && log.load_given(units[near_unit], 5) == given);
    OA_CHECK(log.load_given(units[near_unit], 6) == 0); // the slot has another unit now
    log.note_load_given(units[near_unit], 5, false);
    OA_CHECK(log.load_given(units[near_unit], 5) > given);
    log.forget_load_given(units[near_unit]);
    OA_CHECK(log.load_given(units[near_unit], 5) == 0);
}
} // namespace

int main() {
    loads_go_to_the_nearest_transport_without_one();
    load_command_ends_when_the_transports_are_full();
    unloads_go_in_the_order_of_the_pickups();
    transports_on_their_way_unload_in_the_order_they_were_sent();
    shares_follow_the_command_and_the_selection();
    log_numbers_pickups_and_loads();
    return oa::test::check_exit_status();
}
