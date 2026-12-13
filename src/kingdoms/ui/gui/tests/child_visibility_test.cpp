// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Show and hide a control's children, checked against the recorded results.

#include "oa/kingdoms/ui/gui/child_visibility.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

using oa::kingdoms::KingdomsWindow;

// The child list is a run of 32-bit slots. 0x1000 stands in for the address the
// recorded slot offsets are measured from, so a distance of 4 is one slot.
constexpr uint32_t k_slot_base = 0x1000;

// Reference cases, generated: set tnkrtpyhwk, 10 cases. Do not edit by hand.
enum ShowChildrenBuffer : int8_t {
    show_children_parent,
    show_children_slots,
    show_children_child_a,
    show_children_child_b,
    show_children_child_c
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShowChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShowChildrenCase {
    const char* name{};
    ShowChildrenRef window{};
    ShowChildrenRef parent_children_begin{};
    ShowChildrenRef parent_children_end{};
    ShowChildrenRef slots_child0{};
    ShowChildrenRef slots_child1{};
    ShowChildrenRef slots_child2{};
    ShowChildrenRef slots_child3{};
    uint8_t child_a_enabled{};
    uint8_t child_b_enabled{};
    uint8_t child_c_enabled{};
    /// Index into show_children_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ShowChildrenCase show_children_cases[] = {
    {"null begin writes nothing",
     {show_children_parent, 0},
     {-1, 0},
     {-1, 4},
     {show_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     0u,
     60u,
     60u,
     0,
     0},
    {"empty span at a live address writes nothing",
     {show_children_parent, 0},
     {show_children_slots, 4},
     {show_children_slots, 4},
     {-1, 1515870810},
     {show_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     0u,
     60u,
     60u,
     0,
     0},
    {"one byte apart writes nothing",
     {show_children_parent, 0},
     {show_children_slots, 0},
     {show_children_slots, 1},
     {show_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     0u,
     60u,
     60u,
     0,
     0},
    {"two bytes apart writes nothing",
     {show_children_parent, 0},
     {show_children_slots, 0},
     {show_children_slots, 2},
     {show_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     0u,
     60u,
     60u,
     0,
     0},
    {"three bytes apart writes nothing",
     {show_children_parent, 0},
     {show_children_slots, 0},
     {show_children_slots, 3},
     {show_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     0u,
     60u,
     60u,
     0,
     0},
    {"one child becomes enabled",
     {show_children_parent, 0},
     {show_children_slots, 0},
     {show_children_slots, 4},
     {show_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     0u,
     60u,
     60u,
     0,
     1},
    {"one child already enabled stays",
     {show_children_parent, 0},
     {show_children_slots, 0},
     {show_children_slots, 4},
     {show_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     1u,
     60u,
     60u,
     1,
     0},
    {"a null slot is skipped",
     {show_children_parent, 0},
     {show_children_slots, 0},
     {show_children_slots, 4},
     {-1, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     0u,
     60u,
     60u,
     1,
     0},
    {"two children and a null between them",
     {show_children_parent, 0},
     {show_children_slots, 0},
     {show_children_slots, 12},
     {show_children_child_a, 0},
     {-1, 0},
     {show_children_child_b, 0},
     {-1, 1515870810},
     9u,
     4u,
     60u,
     1,
     2},
    {"four children",
     {show_children_parent, 0},
     {show_children_slots, 0},
     {show_children_slots, 16},
     {show_children_child_a, 0},
     {show_children_child_b, 0},
     {-1, 0},
     {show_children_child_c, 0},
     2u,
     1u,
     255u,
     3,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShowChildrenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShowChildrenChange show_children_changes[] = {
    {show_children_child_a, 20, 0x01},
    {show_children_child_a, 20, 0x01},
    {show_children_child_b, 20, 0x01},
    {show_children_child_a, 20, 0x01},
    {show_children_child_c, 20, 0x01},
};
// End of reference cases tnkrtpyhwk.

// Reference cases, generated: set smngthtzqg, 10 cases. Do not edit by hand.
enum HideChildrenBuffer : int8_t {
    hide_children_parent,
    hide_children_slots,
    hide_children_child_a,
    hide_children_child_b,
    hide_children_child_c
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HideChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HideChildrenCase {
    const char* name{};
    HideChildrenRef window{};
    HideChildrenRef parent_children_begin{};
    HideChildrenRef parent_children_end{};
    HideChildrenRef slots_child0{};
    HideChildrenRef slots_child1{};
    HideChildrenRef slots_child2{};
    HideChildrenRef slots_child3{};
    uint8_t child_a_enabled{};
    uint8_t child_b_enabled{};
    uint8_t child_c_enabled{};
    /// Index into hide_children_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr HideChildrenCase hide_children_cases[] = {
    {"null begin writes nothing",
     {hide_children_parent, 0},
     {-1, 0},
     {-1, 4},
     {hide_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     1u,
     60u,
     60u,
     0,
     0},
    {"empty span at a live address writes nothing",
     {hide_children_parent, 0},
     {hide_children_slots, 4},
     {hide_children_slots, 4},
     {-1, 1515870810},
     {hide_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     1u,
     60u,
     60u,
     0,
     0},
    {"one byte apart writes nothing",
     {hide_children_parent, 0},
     {hide_children_slots, 0},
     {hide_children_slots, 1},
     {hide_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     1u,
     60u,
     60u,
     0,
     0},
    {"two bytes apart writes nothing",
     {hide_children_parent, 0},
     {hide_children_slots, 0},
     {hide_children_slots, 2},
     {hide_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     1u,
     60u,
     60u,
     0,
     0},
    {"three bytes apart writes nothing",
     {hide_children_parent, 0},
     {hide_children_slots, 0},
     {hide_children_slots, 3},
     {hide_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     1u,
     60u,
     60u,
     0,
     0},
    {"one child becomes disabled",
     {hide_children_parent, 0},
     {hide_children_slots, 0},
     {hide_children_slots, 4},
     {hide_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     1u,
     60u,
     60u,
     0,
     1},
    {"one child already disabled stays",
     {hide_children_parent, 0},
     {hide_children_slots, 0},
     {hide_children_slots, 4},
     {hide_children_child_a, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     0u,
     60u,
     60u,
     1,
     0},
    {"a null slot is skipped",
     {hide_children_parent, 0},
     {hide_children_slots, 0},
     {hide_children_slots, 4},
     {-1, 0},
     {-1, 1515870810},
     {-1, 1515870810},
     {-1, 1515870810},
     1u,
     60u,
     60u,
     1,
     0},
    {"two children and a null between them",
     {hide_children_parent, 0},
     {hide_children_slots, 0},
     {hide_children_slots, 12},
     {hide_children_child_a, 0},
     {-1, 0},
     {hide_children_child_b, 0},
     {-1, 1515870810},
     9u,
     4u,
     60u,
     1,
     2},
    {"four children",
     {hide_children_parent, 0},
     {hide_children_slots, 0},
     {hide_children_slots, 16},
     {hide_children_child_a, 0},
     {hide_children_child_b, 0},
     {-1, 0},
     {hide_children_child_c, 0},
     2u,
     0u,
     255u,
     3,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HideChildrenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HideChildrenChange hide_children_changes[] = {
    {hide_children_child_a, 20, 0x00},
    {hide_children_child_a, 20, 0x00},
    {hide_children_child_b, 20, 0x00},
    {hide_children_child_a, 20, 0x00},
    {hide_children_child_c, 20, 0x00},
};
// End of reference cases smngthtzqg.

uint32_t stored_address(int8_t buffer, int64_t offset, int8_t slots_id) {
    OA_CHECK(offset >= 0);
    if (buffer < 0) {
        return static_cast<uint32_t>(offset);
    }
    OA_CHECK(buffer == slots_id);
    return k_slot_base + static_cast<uint32_t>(offset);
}

KingdomsWindow* child_at(
    int8_t buffer,
    int64_t offset,
    int8_t child_a_id,
    int8_t child_b_id,
    int8_t child_c_id,
    KingdomsWindow& child_a,
    KingdomsWindow& child_b,
    KingdomsWindow& child_c
) {
    if (buffer < 0) {
        return nullptr;
    }
    OA_CHECK(offset == 0);
    if (buffer == child_a_id) {
        return &child_a;
    }
    if (buffer == child_b_id) {
        return &child_b;
    }
    if (buffer == child_c_id) {
        return &child_c;
    }
    OA_CHECK(false);
    return nullptr;
}

void paint(KingdomsWindow& window, int fill) {
    std::memset(&window, fill, sizeof window);
}

void apply_byte(KingdomsWindow& window, uint32_t offset, uint8_t value) {
    OA_CHECK(offset < sizeof window);
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(KingdomsWindow)>>(window);
    bytes.at(offset) = value;
    window = std::bit_cast<KingdomsWindow>(bytes);
}

template <typename Case, std::size_t CaseCount, typename Change, std::size_t ChangeCount>
void check_cases(
    const Case (&cases)[CaseCount],
    const Change (&changes)[ChangeCount],
    int8_t parent_id,
    int8_t slots_id,
    int8_t child_a_id,
    int8_t child_b_id,
    int8_t child_c_id,
    void (*call)(KingdomsWindow&, KingdomsWindow**)
) {
    for (const Case& item : cases) {
        OA_CHECK(item.name != nullptr);
        OA_CHECK(item.window.buffer == parent_id);
        OA_CHECK(item.window.offset == 0);

        KingdomsWindow parent{};
        KingdomsWindow child_a{};
        KingdomsWindow child_b{};
        KingdomsWindow child_c{};
        KingdomsWindow sentinel{};
        paint(parent, 0xa5);
        paint(child_a, 0x3c);
        paint(child_b, 0x3c);
        paint(child_c, 0x3c);
        paint(sentinel, 0xee);
        child_a.enabled = item.child_a_enabled;
        child_b.enabled = item.child_b_enabled;
        child_c.enabled = item.child_c_enabled;
        parent.children_begin = stored_address(
            item.parent_children_begin.buffer, item.parent_children_begin.offset, slots_id
        );
        parent.children_end = stored_address(
            item.parent_children_end.buffer, item.parent_children_end.offset, slots_id
        );

        std::array<KingdomsWindow*, 5> host{};
        host[4] = &sentinel;
        const auto slot_ref = [&](int8_t buffer, int64_t offset) {
            return child_at(
                buffer, offset, child_a_id, child_b_id, child_c_id, child_a, child_b, child_c
            );
        };
        host[0] = slot_ref(item.slots_child0.buffer, item.slots_child0.offset);
        host[1] = slot_ref(item.slots_child1.buffer, item.slots_child1.offset);
        host[2] = slot_ref(item.slots_child2.buffer, item.slots_child2.offset);
        host[3] = slot_ref(item.slots_child3.buffer, item.slots_child3.offset);
        if (item.parent_children_end.buffer == slots_id &&
            item.parent_children_end.offset % 4 == 0) {
            const auto end_index = static_cast<std::size_t>(item.parent_children_end.offset / 4);
            if (end_index < host.size() && host[end_index] == nullptr) {
                host[end_index] = &sentinel;
            }
        }

        KingdomsWindow** slots = host.data();
        if (item.parent_children_begin.buffer == slots_id) {
            OA_CHECK(item.parent_children_begin.offset % 4 == 0);
            const auto begin_index =
                static_cast<std::size_t>(item.parent_children_begin.offset / 4);
            OA_CHECK(begin_index < host.size());
            if (begin_index < host.size()) {
                slots = host.data() + begin_index;
            }
        }

        const KingdomsWindow parent_before = parent;
        const KingdomsWindow sentinel_before = sentinel;
        KingdomsWindow expect_a = child_a;
        KingdomsWindow expect_b = child_b;
        KingdomsWindow expect_c = child_c;
        const bool in_range =
            static_cast<std::size_t>(item.first_change) + item.change_count <= ChangeCount;
        OA_CHECK(in_range);
        if (in_range) {
            for (uint32_t n = 0; n < item.change_count; ++n) {
                const Change& change = changes[item.first_change + n];
                const bool known = change.buffer == child_a_id || change.buffer == child_b_id ||
                                   change.buffer == child_c_id;
                OA_CHECK(known);
                if (change.buffer == child_a_id) {
                    apply_byte(expect_a, change.offset, change.value);
                } else if (change.buffer == child_b_id) {
                    apply_byte(expect_b, change.offset, change.value);
                } else if (change.buffer == child_c_id) {
                    apply_byte(expect_c, change.offset, change.value);
                }
            }
        }

        call(parent, slots);
        OA_CHECK(std::memcmp(&parent, &parent_before, sizeof parent) == 0);
        OA_CHECK(std::memcmp(&child_a, &expect_a, sizeof child_a) == 0);
        OA_CHECK(std::memcmp(&child_b, &expect_b, sizeof child_b) == 0);
        OA_CHECK(std::memcmp(&child_c, &expect_c, sizeof child_c) == 0);
        OA_CHECK(std::memcmp(&sentinel, &sentinel_before, sizeof sentinel) == 0);
    }
}

} // namespace

void check_child_visibility() {
    OA_CHECK(oa::kingdoms::ui::gui::not_implemented_child_visibility().empty());
    check_cases(
        show_children_cases,
        show_children_changes,
        show_children_parent,
        show_children_slots,
        show_children_child_a,
        show_children_child_b,
        show_children_child_c,
        oa::kingdoms::ui::gui::gui_show_children
    );
    check_cases(
        hide_children_cases,
        hide_children_changes,
        hide_children_parent,
        hide_children_slots,
        hide_children_child_a,
        hide_children_child_b,
        hide_children_child_c,
        oa::kingdoms::ui::gui::gui_hide_children
    );
}
