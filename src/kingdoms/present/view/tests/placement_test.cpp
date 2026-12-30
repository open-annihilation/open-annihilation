// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the whole match before and after placement, including when the radar is updated.
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace {
using oa::kingdoms::KingdomsGame;
namespace view = oa::kingdoms::present::view;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/view/tests/cases/placement_test.txt"};

enum ViewPlaceBuffer : int8_t { view_place_game, view_place_widget };

struct ViewPlaceCase {
    int32_t x{};
    int32_t y{};
    int32_t glide{};
    int32_t game_origin_x{};
    int32_t game_origin_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_limit_x{};
    int32_t game_limit_y{};
    oa::test::Ref match{};
    /// Index into view_place_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into view_place_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ViewPlaceCalled : uint8_t { view_place_calls_radar, view_place_calls_refresh };

inline const auto& view_place_cases = reference_file.cases<ViewPlaceCase, 18>("view_place");
inline const auto& view_place_changes = reference_file.changes<148>("view_place");
inline const auto& view_place_calls = reference_file.calls<ViewPlaceCalled, 1, 18>("view_place");

enum ViewOriginBuffer : int8_t { view_origin_game, view_origin_widget };

struct ViewOriginCase {
    int32_t game_origin_x{};
    int32_t game_origin_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_limit_x{};
    int32_t game_limit_y{};
    oa::test::Ref match{};
    /// Index into view_origin_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into view_origin_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ViewOriginCalled : uint8_t { view_origin_calls_radar, view_origin_calls_refresh };

inline const auto& view_origin_cases = reference_file.cases<ViewOriginCase, 9>("view_origin");
inline const auto& view_origin_changes = reference_file.changes<35>("view_origin");
inline const auto& view_origin_calls = reference_file.calls<ViewOriginCalled, 1, 18>("view_origin");

enum ViewTargetBuffer : int8_t { view_target_game };

struct ViewTargetCase {
    int32_t game_origin_x{};
    int32_t game_origin_y{};
    int32_t game_target_x{};
    int32_t game_target_y{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_limit_x{};
    int32_t game_limit_y{};
    oa::test::Ref match{};
    /// Index into view_target_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& view_target_cases = reference_file.cases<ViewTargetCase, 9>("view_target");
inline const auto& view_target_changes = reference_file.changes<35>("view_target");

// clang-format on

/// The visible map has moved at this point, but the target has yet to catch up.
struct Refresh {
    int32_t x{};
    int32_t y{};
    int32_t target_x{};
    int32_t target_y{};
    unsigned count{};

    /// Checks the clamped origin and previous target as seen by the radar.
    static void project(void* context, const KingdomsGame& game) {
        auto& state = *static_cast<Refresh*>(context);
        ++state.count;
        OA_CHECK(game.view_x == state.x && game.view_y == state.y);
        OA_CHECK(game.view_target_x == state.target_x && game.view_target_y == state.target_y);
    }
};

/// Checks that each refresh obtains the widget before projecting onto that same widget.
template <class Case, class Calls, class Called>
void check_refresh(
    const Case& sample, const Calls& calls, Called radar, Called project, int widget, unsigned count
) {
    const auto steps = std::span{calls}.subspan(sample.first_call, sample.call_count);
    OA_CHECK(steps.size() == 2 * count);
    if (steps.empty())
        return;
    OA_CHECK(steps.size() == 2);
    OA_CHECK(steps[0].called == radar && steps[0].argument_count == 0);
    OA_CHECK(steps[0].result.buffer == widget && steps[0].result.offset == 0);
    OA_CHECK(steps[1].called == project && steps[1].argument_count == 1);
    OA_CHECK(steps[1].arguments[0].buffer == widget && steps[1].arguments[0].offset == 0);
}

/// Compares all bytes, including untouched camera state and neighbouring match fields.
template <class Case, class Changes, class Run>
void check_match(const Case& sample, const Changes& changes, Run run) {
    KingdomsGame actual{};
    std::memset(static_cast<void*>(&actual), 0x5a, sizeof actual);
    actual.view_x = sample.game_origin_x;
    actual.view_y = sample.game_origin_y;
    actual.view_target_x = sample.game_target_x;
    actual.view_target_y = sample.game_target_y;
    actual.map_x = std::bit_cast<float>(sample.game_width);
    actual.map_y = std::bit_cast<float>(sample.game_height);
    actual.screen_div_x = sample.game_limit_x;
    actual.screen_div_y = sample.game_limit_y;

    auto expected = actual;
    for (const auto& change :
         std::span{changes}.subspan(sample.first_change, sample.change_count)) {
        OA_CHECK(change.buffer == sample.match.buffer);
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }

    Refresh refresh{expected.view_x, expected.view_y, actual.view_target_x, actual.view_target_y};
    run(actual, refresh);
    OA_CHECK(std::memcmp(&actual, &expected, sizeof actual) == 0);
}

} // namespace

int main() {
    for (const auto& sample : view_place_cases) {
        check_match(sample, view_place_changes, [&](KingdomsGame& game, Refresh& refresh) {
            view::ViewRadarHooks hooks{};
            if (sample.call_count > 0)
                hooks = {&refresh, Refresh::project};
            view::render_set_view_or_target(game, sample.x, sample.y, sample.glide, hooks);
            check_refresh(
                sample,
                view_place_calls,
                view_place_calls_radar,
                view_place_calls_refresh,
                view_place_widget,
                refresh.count
            );
        });
    }
    for (const auto& sample : view_origin_cases) {
        check_match(sample, view_origin_changes, [&](KingdomsGame& game, Refresh& refresh) {
            view::render_clamp_view_origin(game, {&refresh, Refresh::project});
            check_refresh(
                sample,
                view_origin_calls,
                view_origin_calls_radar,
                view_origin_calls_refresh,
                view_origin_widget,
                refresh.count
            );
        });
    }
    for (const auto& sample : view_target_cases) {
        check_match(sample, view_target_changes, [](KingdomsGame& game, Refresh&) {
            view::render_clamp_view_target(game);
        });
    }
    return oa::test::check_exit_status();
}
