// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path slots and squad ranges with different record strides and field positions.
#include "oa/sim/ai_shared/slots.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace {
using namespace oa::sim::ai_shared;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/sim/ai-shared/tests/cases/slots_test.txt"
};

enum PathSlotBuffer : int8_t { path_slot_heap, path_slot_nodes };

struct PathSlotCase {
    oa::test::Ref object{};
    oa::test::Ref heap_store{};
    int32_t heap_head{};
    uint32_t heap_count{};
    int32_t nodes_first{};
    int32_t nodes_third{};
    uint32_t result{};
    /// Index into path_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_slot_cases = reference_file.cases<PathSlotCase, 5>("path_slot");
inline const auto& path_slot_changes = reference_file.changes<12>("path_slot");

enum SquadBuffer : int8_t { squad_members };

struct SquadCase {
    oa::test::Ref object{};
    uint32_t members_start{};
    uint32_t members_used{};
    uint32_t members_limit{};
    int32_t result{};
};

inline const auto& squad_cases = reference_file.cases<SquadCase, 6>("squad");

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
