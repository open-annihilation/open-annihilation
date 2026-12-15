// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path slots and squad ranges with different record strides and field positions.
#include "oa/sim/ai_shared/slots.hpp"
#include "oa/test/check.hpp"

#include <cstdint>

namespace {
using namespace oa::sim::ai_shared;

// Reference cases, generated: set mzxgqnspyr, 5 cases. Do not edit by hand.
enum PathSlotBuffer : int8_t { path_slot_heap, path_slot_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathSlotCase {
    PathSlotRef object{};
    PathSlotRef heap_store{};
    int32_t heap_head{};
    uint32_t heap_count{};
    int32_t nodes_first{};
    int32_t nodes_third{};
    uint32_t result{};
    /// Index into path_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathSlotCase path_slot_cases[] = {
    {{path_slot_heap, 0}, {path_slot_nodes, 0}, -1, 0u, -1, 0, 0u, 0, 1},
    {{path_slot_heap, 0}, {path_slot_nodes, 0}, -1, 255u, -1, 0, 255u, 1, 2},
    {{path_slot_heap, 0}, {path_slot_nodes, 0}, -1, 4294967295u, -1, 0, 4294967295u, 3, 4},
    {{path_slot_heap, 0}, {path_slot_nodes, 0}, 0, 3u, -1, 0, 0u, 7, 4},
    {{path_slot_heap, 0}, {path_slot_nodes, 0}, 2, 3u, -1, 0, 2u, 11, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathSlotChange path_slot_changes[] = {
    {path_slot_heap, 12, 0x01},
    {path_slot_heap, 12, 0x00},
    {path_slot_heap, 13, 0x01},
    {path_slot_heap, 12, 0x00},
    {path_slot_heap, 13, 0x00},
    {path_slot_heap, 14, 0x00},
    {path_slot_heap, 15, 0x00},
    {path_slot_heap, 8, 0xff},
    {path_slot_heap, 9, 0xff},
    {path_slot_heap, 10, 0xff},
    {path_slot_heap, 11, 0xff},
    {path_slot_heap, 8, 0x00},
};

// End of reference cases mzxgqnspyr.
// Reference cases, generated: set mmjvrgthpw, 6 cases. Do not edit by hand.
enum SquadBuffer : int8_t { squad_members };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadCase {
    SquadRef object{};
    uint32_t members_start{};
    uint32_t members_used{};
    uint32_t members_limit{};
    int32_t result{};
};

inline constexpr SquadCase squad_cases[] = {
    {{squad_members, 0}, 0u, 12u, 80u, 0},
    {{squad_members, 0}, 8u, 12u, 8u, 0},
    {{squad_members, 0}, 8u, 12u, 48u, 10},
    {{squad_members, 0}, 12u, 12u, 7u, -2},
    {{squad_members, 0}, 4294967292u, 12u, 8u, 3},
    {{squad_members, 0}, 8u, 12u, 11u, 0},
};
// End of reference cases mmjvrgthpw.

struct Node {
    uint32_t score{};
    int32_t link{};
};

struct Heap {
    uint32_t count{};
    Node nodes[3]{};
    int32_t head{};

    int32_t free_head() const { return head; }
};

void check_slots() {
    for (const auto& c : path_slot_cases) {
        Heap heap{c.heap_count, {{1, c.nodes_first}, {2, 1}, {3, c.nodes_third}}, c.heap_head};
        auto slot = allocate_slot(
            heap,
            [](Heap& h, uint32_t i) {
                OA_CHECK(i < 3);
                if (i < 3)
                    h.head = h.nodes[i].link;
            },
            [](Heap& h) { return h.count++; }
        );
        OA_CHECK(slot == c.result);
        uint32_t head = static_cast<uint32_t>(c.heap_head);
        uint32_t count = c.heap_count;
        constexpr unsigned head_start = 8, count_start = 12;
        for (unsigned i = 0; i < c.change_count; ++i) {
            const auto change = path_slot_changes[c.first_change + i];
            OA_CHECK(change.buffer == path_slot_heap);
            const bool is_head = change.offset < count_start;
            auto& word = is_head ? head : count;
            const unsigned shift = 8 * (change.offset - (is_head ? head_start : count_start));
            word = (word & ~(255u << shift)) | (uint32_t(change.value) << shift);
        }
        OA_CHECK(heap.count == count);
        OA_CHECK(static_cast<uint32_t>(heap.head) == head);
        OA_CHECK(heap.nodes[0].link == c.nodes_first && heap.nodes[2].link == c.nodes_third);
    }
}

struct Squad {
    uint32_t capacity_end{};
    uint32_t used_end{};
    uint32_t owner{};
    uint32_t begin{};
};

void check_squads() {
    for (const auto& c : squad_cases) {
        const Squad squad{c.members_limit, c.members_used, 5, c.members_start};
        OA_CHECK(
            squad_size(
                squad, [](auto s) { return s.begin; }, [](auto s) { return s.capacity_end; }, 2
            ) == c.result
        );
    }
}

} // namespace

int main() {
    check_slots();
    check_squads();
    return oa::test::check_exit_status();
}
