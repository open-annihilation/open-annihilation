// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the projection list and the last slot of the display timer table.
#include "oa/kingdoms/present/view/projection.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/services/timers.hpp"

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace {
namespace services = oa::ui::services;

// Reference cases, generated: set xgyzzyvqpg, 2 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddTimerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AddTimerCase {
    const char* name{};
    int32_t interval{};
    int32_t argument{};
    int32_t callback{};
    int32_t last_interval{};
    int32_t last_remaining{};
    int32_t added{};
    int32_t delay0{};
    int32_t delay1{};
    int32_t delay2{};
    int32_t delay3{};
    int32_t delay4{};
    int32_t delay5{};
    int32_t delay6{};
    int32_t delay7{};
    int32_t delay8{};
    int32_t result{};
    bool last_interval_written{};
    int32_t last_interval_after{};
    bool last_remaining_written{};
    int32_t last_remaining_after{};
    bool added_written{};
    int32_t added_after{};
    /// Index into add_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AddTimerCase add_timer_cases[] = {
    {"last free", 13, 0, 0, -1,   0,  9,    1,  2,    3,  4, 5, 6,
     7,           8,  9, 9, true, 13, true, 13, true, 10, 0, 2},
    {"full", 14, 0, 0,  13,    5, 10,    1, 2,     3, 4, 5, 6,
     7,      8,  9, -1, false, 0, false, 0, false, 0, 2, 2},
};

enum AddTimerCalled : uint8_t { add_timer_calls_clock };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AddTimerCall {
    AddTimerCalled called{};
    uint8_t argument_count{};
    AddTimerRef arguments[1]{};
    AddTimerRef result{};
};

inline constexpr AddTimerCall add_timer_calls[] = {
    {add_timer_calls_clock, 0, {}, {-1, 0}},
    {add_timer_calls_clock, 0, {}, {-1, 0}},
    {add_timer_calls_clock, 0, {}, {-1, 0}},
    {add_timer_calls_clock, 0, {}, {-1, 0}},
};
// End of reference cases xgyzzyvqpg.

// Reference cases, generated: set kjrzxshxxt, 3 cases. Do not edit by hand.
struct RemoveTimerCase {
    int32_t index{};
    int32_t last_interval{};
    int32_t added{};
    int32_t result{};
    bool last_interval_written{};
    int32_t last_interval_after{};
    bool added_written{};
    int32_t added_after{};
};

inline constexpr RemoveTimerCase remove_timer_cases[] = {
    {-1, 13, 10, 0, false, 0, false, 0},
    {9, 13, 10, 1, true, -1, false, 0},
    {10, 13, 10, 0, false, 0, false, 0},
};
// End of reference cases kjrzxshxxt.

/// Check the final allocation and the poll even when all slots are taken.
void check_add() {
    for (const auto& c : add_timer_cases) {
        services::TimerTable table{};
        table.added = c.added;
        const int32_t delays[] = {
            c.delay0, c.delay1, c.delay2, c.delay3, c.delay4, c.delay5, c.delay6, c.delay7, c.delay8
        };
        for (size_t i = 0; i < std::size(delays); ++i)
            table.slots[i].remaining = delays[i];
        auto& last = table.slots[9];
        last.interval = c.last_interval;
        last.remaining = c.last_remaining;
        auto next = c.first_call;
        services::EngineClock clock{};
        clock.rate = 1000;
        clock.clock.context = &next;
        clock.clock.tick_ms = [](void* context) -> uint32_t {
            const auto index = (*static_cast<uint32_t*>(context))++;
            if (index >= std::size(add_timer_calls)) {
                OA_CHECK(false);
                return 0;
            }
            const auto& call = add_timer_calls[index];
            OA_CHECK(call.called == add_timer_calls_clock && call.argument_count == 0);
            return static_cast<uint32_t>(call.result.offset);
        };
        OA_CHECK(c.argument == 0 && c.callback == 0);
        OA_CHECK(services::timers_add(&table, &clock, c.interval, nullptr, nullptr) == c.result);
        OA_CHECK(next == c.first_call + c.call_count);
        OA_CHECK(
            last.interval == (c.last_interval_written ? c.last_interval_after : c.last_interval)
        );
        OA_CHECK(
            last.remaining == (c.last_remaining_written ? c.last_remaining_after : c.last_remaining)
        );
        OA_CHECK(table.added == (c.added_written ? c.added_after : c.added));
    }
}

void check_remove() {
    for (const auto& c : remove_timer_cases) {
        services::TimerTable table{};
        table.added = c.added;
        table.slots[9].interval = c.last_interval;
        OA_CHECK(static_cast<int32_t>(services::timers_remove(&table, c.index)) == c.result);
        OA_CHECK(
            table.slots[9].interval ==
            (c.last_interval_written ? c.last_interval_after : c.last_interval)
        );
        OA_CHECK(table.added == (c.added_written ? c.added_after : c.added));
    }
}
} // namespace

int main() {
    constexpr std::string_view expected[] = {
        "render_point_batch_visible",
        "render_spray_point_visible",
        "render_particle_point_visible",
        "render_blit_world_sprite",
        "render_blit_keyed_sprite",
        "render_blit_timed_sprite",
        "render_project_unit_quad",
        "render_write_tiled_bmp",
        "render_pick_hovered_feature",
        "render_draw_due_sprite",
    };
    OA_CHECK(
        std::ranges::equal(oa::kingdoms::present::view::projection_not_implemented(), expected)
    );
    OA_CHECK(services::timer_slot_count == 10);
    check_add();
    check_remove();
    return oa::test::check_exit_status();
}
