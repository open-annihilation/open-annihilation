// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Camera tracking, glide, shake and final radar position.
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace {
using namespace oa::kingdoms;
namespace view = oa::kingdoms::present::view;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/view/tests/cases/focus_test.txt"};

enum FocusClearBuffer : int8_t { focus_clear_game };

struct FocusClearCase {
    oa::test::Ref game_unit{};
    oa::test::Ref game_object{};
    int32_t game_x{};
    int32_t game_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    int32_t game_hold_x{};
    int32_t game_hold_y{};
    int32_t game_hold_z{};
    int16_t game_ticks{};
    uint8_t game_enabled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_max_x{};
    int32_t game_max_y{};
    oa::test::Ref match{};
    /// Index into focus_clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& focus_clear_cases = reference_file.cases<FocusClearCase, 2>("focus_clear");
inline const auto& focus_clear_changes = reference_file.changes<10>("focus_clear");

enum FocusCenterBuffer : int8_t { focus_center_game, focus_center_point, focus_center_widget };

struct FocusCenterCase {
    oa::test::Ref position{};
    int32_t glide{};
    oa::test::Ref game_unit{};
    oa::test::Ref game_object{};
    int32_t game_x{};
    int32_t game_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    int32_t game_hold_x{};
    int32_t game_hold_y{};
    int32_t game_hold_z{};
    int16_t game_ticks{};
    uint8_t game_enabled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_max_x{};
    int32_t game_max_y{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    oa::test::Ref match{};
    /// Index into focus_center_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into focus_center_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FocusCenterCalled : uint8_t { focus_center_calls_radar, focus_center_calls_refresh };

inline const auto& focus_center_cases = reference_file.cases<FocusCenterCase, 4>("focus_center");
inline const auto& focus_center_changes = reference_file.changes<23>("focus_center");
inline const auto& focus_center_calls = reference_file.calls<FocusCenterCalled, 1, 4>("focus_center");

enum FocusShakeBuffer : int8_t { focus_shake_game, focus_shake_stream };

struct FocusShakeCase {
    oa::test::Ref game_unit{};
    oa::test::Ref game_object{};
    int32_t game_x{};
    int32_t game_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    int32_t game_hold_x{};
    int32_t game_hold_y{};
    int32_t game_hold_z{};
    int16_t game_ticks{};
    uint8_t game_enabled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_max_x{};
    int32_t game_max_y{};
    uint32_t stream_seed{};
    oa::test::Ref match{};
    /// Index into focus_shake_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into focus_shake_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FocusShakeCalled : uint8_t { focus_shake_calls_draw };

inline const auto& focus_shake_cases = reference_file.cases<FocusShakeCase, 9>("focus_shake");
inline const auto& focus_shake_changes = reference_file.changes<56>("focus_shake");
inline const auto& focus_shake_calls = reference_file.calls<FocusShakeCalled, 1, 12>("focus_shake");

enum FocusChaseBuffer : int8_t { focus_chase_game, focus_chase_unit, focus_chase_shot, focus_chase_stream, focus_chase_widget };

struct FocusChaseCase {
    const char* name{};
    oa::test::Ref game_unit{};
    oa::test::Ref game_object{};
    int32_t game_x{};
    int32_t game_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    int32_t game_hold_x{};
    int32_t game_hold_y{};
    int32_t game_hold_z{};
    int16_t game_ticks{};
    uint8_t game_enabled{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_max_x{};
    int32_t game_max_y{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint32_t unit_flags{};
    int32_t shot_x{};
    int32_t shot_y{};
    int32_t shot_z{};
    uint32_t stream_seed{};
    oa::test::Ref match{};
    /// Index into focus_chase_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into focus_chase_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FocusChaseCalled : uint8_t { focus_chase_calls_draw, focus_chase_calls_radar, focus_chase_calls_refresh };

inline const auto& focus_chase_cases = reference_file.cases<FocusChaseCase, 17>("focus_chase");
inline const auto& focus_chase_changes = reference_file.changes<93>("focus_chase");
inline const auto& focus_chase_calls = reference_file.calls<FocusChaseCalled, 1, 38>("focus_chase");

// clang-format on

/// Converts a shot reference into a one-based slot, or keeps a plain value.
template <class Ref>
uint32_t shot_slot(Ref ref) {
    constexpr uint32_t stride = 220;
    if (ref.buffer < 0)
        return static_cast<uint32_t>(ref.offset);
    OA_CHECK(ref.offset % stride == 0);
    return static_cast<uint32_t>(ref.offset / stride) + 1;
}

/// Restores the camera fields, leaving the rest of the match zeroed.
template <class Case>
KingdomsGame start(const Case& row, uint32_t unit_base) {
    KingdomsGame game{};
    game.unit_array_begin = unit_base;
    game.focus_unit = static_cast<uint32_t>(row.game_unit.offset);
    if (row.game_unit.buffer >= 0)
        game.focus_unit += unit_base;
    game.focus_object = shot_slot(row.game_object);
    game.view_x = row.game_x;
    game.view_y = row.game_y;
    game.view_target_x = row.game_target_x;
    game.view_target_y = row.game_target_y;
    game.shake_duration = row.game_duration;
    game.shake_remaining = row.game_remaining;
    game.shake_amplitude = row.game_amplitude;
    game.hold_x = static_cast<uint32_t>(row.game_hold_x);
    game.hold_y = row.game_hold_y;
    game.hold_z = static_cast<uint32_t>(row.game_hold_z);
    game.view_hold = row.game_ticks;
    game.shake_enabled = row.game_enabled;
    game.map_x = std::bit_cast<float>(row.game_width);
    game.map_y = std::bit_cast<float>(row.game_height);
    game.screen_div_x = row.game_max_x;
    game.screen_div_y = row.game_max_y;
    return game;
}

/// Compares the entire match and the four bytes of the generator state.
struct Camera {
    KingdomsGame game{};
    KingdomsGame expected{};
    uint32_t seed{};
    uint32_t expected_seed{};
    int32_t target_x{};
    int32_t target_y{};
    int refreshes{};

    /// Replays changes to the match and the runtime's random state.
    template <class Case, class Changes>
    Camera(
        const Case& row,
        const Changes& changes,
        int stream = -1,
        uint32_t initial = 0,
        uint32_t unit_base = 0
    )
        : game(start(row, unit_base)), expected(game), seed(initial), expected_seed(initial) {
        OA_CHECK(row.match.offset == 0);
        for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
            if (change.buffer == row.match.buffer) {
                OA_CHECK(change.offset < sizeof expected);
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
            } else {
                OA_CHECK(change.buffer == stream && change.offset >= 20 && change.offset < 24);
                reinterpret_cast<uint8_t*>(&expected_seed)[change.offset - 20] = change.value;
            }
        }
        target_x = expected.view_target_x;
        target_y = expected.view_target_y;
    }

    /// Checks the clamped position, shake and target at the instant the radar sees them.
    static void refresh(void* context, const KingdomsGame& current) {
        auto& self = *static_cast<Camera*>(context);
        ++self.refreshes;
        OA_CHECK(&current == &self.game);
        OA_CHECK(self.seed == self.expected_seed);
        OA_CHECK(current.view_x == self.expected.view_x && current.view_y == self.expected.view_y);
        OA_CHECK(current.view_target_x == self.target_x && current.view_target_y == self.target_y);
    }

    /// Checks untouched fields too.
    void check() const {
        OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
        OA_CHECK(seed == expected_seed);
    }
};

/// Checks the two state lookups before radar acquisition, if shake was active.
template <class Calls, class Code>
void check_draws(Calls calls, Code draw, int stream, uint32_t initial, uint32_t final) {
    OA_CHECK(calls.size() == (initial == final ? 0u : 2u));
    for (const auto& call : calls) {
        OA_CHECK(call.called == draw && call.argument_count == 0);
        OA_CHECK(call.result.buffer == stream && call.result.offset == 0);
    }
}

/// Checks the lookup and projection served together by the radar callback.
template <class Calls, class Code>
void check_radar(Calls calls, Code radar, Code project, int widget, int count) {
    OA_CHECK(calls.size() == static_cast<std::size_t>(count) * 2);
    if (calls.empty())
        return;
    OA_CHECK(calls.size() == 2);
    OA_CHECK(calls[0].called == radar && calls[0].argument_count == 0);
    OA_CHECK(calls[0].result.buffer == widget && calls[0].result.offset == 0);
    OA_CHECK(calls[1].called == project && calls[1].argument_count == 1);
    OA_CHECK(calls[1].arguments[0].buffer == widget && calls[1].arguments[0].offset == 0);
}

/// Runs the full step with both kinds of tracked objects in the second slots.
void check_chase(const FocusChaseCase& row, uint32_t unit_base) {
    Camera state(row, focus_chase_changes, focus_chase_stream, row.stream_seed, unit_base);
    std::array<KingdomsUnit, 2> units{};
    std::array<KingdomsShot, 2> shots{};
    units[1].pos_x = row.unit_x;
    units[1].pos_y = row.unit_y;
    units[1].pos_z = row.unit_z;
    units[1].flags = row.unit_flags;
    shots[1].live_x = row.shot_x;
    shots[1].live_y = row.shot_y;
    shots[1].live_z = row.shot_z;
    view::render_chase_focus(state.game, units, shots, state.seed, {&state, Camera::refresh});
    state.check();
    const auto calls = std::span{focus_chase_calls}.subspan(row.first_call, row.call_count);
    OA_CHECK(calls.size() >= 2);
    check_draws(
        calls.first(calls.size() - 2),
        focus_chase_calls_draw,
        focus_chase_stream,
        row.stream_seed,
        state.seed
    );
    check_radar(
        calls.last(2),
        focus_chase_calls_radar,
        focus_chase_calls_refresh,
        focus_chase_widget,
        state.refreshes
    );
}

} // namespace

int main() {
    for (const auto& row : focus_clear_cases) {
        Camera state(row, focus_clear_changes);
        view::render_clear_view_focus(state.game);
        state.check();
    }
    for (const auto& row : focus_center_cases) {
        Camera state(row, focus_center_changes);
        state.target_x = state.game.view_target_x;
        state.target_y = state.game.view_target_y;
        OA_CHECK(row.position.buffer == focus_center_point && row.position.offset == 0);
        view::render_center_view_on_point(
            state.game,
            {row.point_x, row.point_y, row.point_z},
            row.glide,
            {&state, Camera::refresh}
        );
        state.check();
        check_radar(
            std::span{focus_center_calls}.subspan(row.first_call, row.call_count),
            focus_center_calls_radar,
            focus_center_calls_refresh,
            focus_center_widget,
            state.refreshes
        );
    }
    for (const auto& row : focus_shake_cases) {
        Camera state(row, focus_shake_changes, focus_shake_stream, row.stream_seed);
        view::render_shake_view(state.game, state.seed);
        state.check();
        check_draws(
            std::span{focus_shake_calls}.subspan(row.first_call, row.call_count),
            focus_shake_calls_draw,
            focus_shake_stream,
            row.stream_seed,
            state.seed
        );
    }
    for (const auto& row : focus_chase_cases) {
        check_chase(row, 1);
        check_chase(row, 4097);
    }
    return oa::test::check_exit_status();
}
