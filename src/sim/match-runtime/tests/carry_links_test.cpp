// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Moving a squad member between carriers with the match's own slot and bucket tables.
#include "combat_fixture.hpp"
#include "oa/sim/ai.hpp"
#include "oa/netgame/transport/wire.hpp"
#include "oa/sim/ground_orders/search_heap.hpp"
#include "oa/sim/match_runtime/attachment_links.hpp"
#include "oa/test/check.hpp"

#include <string_view>

namespace {
using namespace oa::sim;
using namespace oa::sim::match_runtime;

void check_reused_path() {
    ground_orders::SearchHeap heap;
    OA_CHECK(heap.insert({}) == 0);
    OA_CHECK(heap.insert({}) == 1);
    heap.pop();
    (void)heap.peek();
    OA_CHECK(heap.free_head() == 0);
    OA_CHECK(heap.insert({}) == 0);
    OA_CHECK(heap.free_head() == -1 && heap.allocated_slots() == 2);
}

void check_links() {
    OA_CHECK(carry_link_record_type == static_cast<uint8_t>(oa::netgame::RecordType::unit_link));
    combat_fixture::Options options;
    options.per_player_limit = 8;
    combat_fixture::Fixture f(options);
    auto& match = *f.match;
    auto& first = f.spawn(0, 40, 40);
    auto& second = f.spawn(0, 72, 40);
    auto& cargo = f.spawn(0, 104, 40);
    auto& other = f.spawn(0, 136, 40);
    auto& last = f.spawn(0, 168, 40);
    const auto a = first.unit_index;
    const auto b = second.unit_index;
    const auto id = cargo.unit_index;

    const auto host = ai::match_computer_host(match);
    match.set_unit_squad(id, 2);
    match.set_unit_squad(other.unit_index, 2);
    OA_CHECK(host.squad_size(host.context, 0, ai::Squad::land_strike) == 2);
    match.set_unit_squad(id, 3);
    OA_CHECK(host.squad_size(host.context, 0, ai::Squad::land_strike) == 1);

    constexpr uint32_t no_piece_flag = 0x20000u;

    struct Events {
        unsigned loaded{};
        unsigned dropped{};
    } events;

    EventHooks hooks{};
    hooks.context = &events;
    hooks.unit_carried = [](void* ctx, const oa::World&, uint16_t, uint16_t, bool loaded) {
        auto& log = *static_cast<Events*>(ctx);
        ++(loaded ? log.loaded : log.dropped);
    };
    OA_CHECK(match.add_event_listener(hooks) != 0);

    struct Shares {
        uint16_t child{};
        uint16_t carrier{};
        unsigned count{};
    } shares;

    match.multiplayer.context = &shares;
    match.multiplayer.carry_link_changed =
        [](void* ctx, uint16_t child, uint16_t carrier, int8_t, uint8_t) {
            auto& log = *static_cast<Shares*>(ctx);
            log.child = child;
            log.carrier = carrier;
            ++log.count;
        };
    match.set_carry_link(0, a, 0, 0);
    match.set_carry_link(id, 65535, 0, 0);
    match.set_carry_link(id, static_cast<uint16_t>(match.state().unit_slot_count), 0, 0);
    match.set_carry_link(id, id, 0, 0);
    OA_CHECK(shares.count == 0);
    OA_CHECK(match.project_spatial_slot(cargo).bucket_linked);
    auto& world = match.spatial();
    const auto bucket = match.project_spatial_slot(last).bucket;
    const auto& chain = bucket ? world.buckets[*bucket] : world.outside_bucket;
    OA_CHECK(chain.head == last.unit_index);
    const auto successor = link_next(last.record);
    match.set_carry_link(last.unit_index, a, 1, 0);
    OA_CHECK(chain.head == successor);
    OA_CHECK(!world.fill_unit && !world.fill_context);
    cargo.record.flags |= OA_UNIT_FLAG_SELECTED;
    match.set_carry_link(id, a, -1, 2);
    OA_CHECK(shares.child == id && shares.carrier == a);
    OA_CHECK(!(cargo.record.flags & OA_UNIT_FLAG_SELECTED));
    match.apply_carry_link(other.unit_index, a, 3, 1);
    OA_CHECK(shares.count == 2);
    OA_CHECK(events.loaded == 3 && events.dropped == 0);
    OA_CHECK(!match.project_spatial_slot(cargo).bucket_linked);
    OA_CHECK(link_first_child(first.record) == other.unit_index);
    OA_CHECK(link_next(other.record) == id && link_next(cargo.record) == last.unit_index);
    OA_CHECK(link_parent(cargo.record) == a && cargo.record.attach_piece == 255);
    OA_CHECK((cargo.record.flags & no_piece_flag) != 0);
    OA_CHECK(combat_fixture::head_is(cargo, 11));
    OA_CHECK(unit_spawn::attached_child_count(match.state(), first.record) == 3);
    match.apply_carry_link(id, 65535, 0, 1);
    OA_CHECK(link_parent(cargo.record) == a);
    match.apply_carry_link(id, b, 2, 1);
    OA_CHECK(link_next(other.record) == last.unit_index);
    OA_CHECK(link_parent(cargo.record) == b && link_first_child(second.record) == id);
    OA_CHECK(cargo.record.attach_piece == 2 && !(cargo.record.flags & no_piece_flag));
    OA_CHECK(unit_spawn::attached_child_count(match.state(), first.record) == 2);
    match.apply_carry_link(id, 0, -1, 2);
    OA_CHECK(!link_parent(cargo.record) && !link_first_child(second.record));
    OA_CHECK(!world.fill_unit && !world.fill_context);
    OA_CHECK(shares.count == 2 && !match.fault());
    OA_CHECK(events.loaded == 4 && events.dropped == 2);
    OA_CHECK(match.project_spatial_slot(cargo).bucket_linked);

    // Dropping a child with a missing bucket reports the fault.
    match.apply_carry_link(id, b, 1, 0);
    match.project_spatial_slot(cargo).bucket = match.spatial().buckets.size();
    match.apply_carry_link(id, 0, -1, 1);
    OA_CHECK(match.fault() && std::string_view(match.fault()) == "attachment bucket outside world");
    match.clear_fault();

    // A corrupt sibling link stops the move and leaves the list intact.
    set_link_next(other.record, other.unit_index);
    OA_CHECK(unit_spawn::attached_child_count(match.state(), first.record) == 65535);
    match.apply_carry_link(last.unit_index, b, 0, 0);
    OA_CHECK(match.fault() && std::string_view(match.fault()) == "attachment sibling cycle");
    OA_CHECK(link_parent(last.record) == a);
    match.clear_fault();
    set_link_next(other.record, match.state().unit_slot_count);
    match.apply_carry_link(last.unit_index, b, 0, 0);
    OA_CHECK(
        match.fault() && std::string_view(match.fault()) == "attachment sibling index outside pool"
    );
    OA_CHECK(link_parent(last.record) == a);
}
} // namespace

int main() {
    check_reused_path();
    check_links();
    return oa::test::check_exit_status();
}
