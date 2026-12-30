// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check camera reset, saved views, screenshot requests and clipped order rectangles.
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/present/drawing/lines.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <vector>
#include <memory>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string_view>

namespace {
using namespace oa::kingdoms;
namespace view = oa::kingdoms::present::view;
namespace bank = oa::data::save_bank;
using Vertex = present::core::HandlerVertex;
using Command = sim::ai::profile::ProfileTokens;
using Point = sim::map::CellPoint;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/view/tests/cases/camera_test.txt"
};

enum ResetBuffer : int8_t { reset_game };

struct ResetCase {
    oa::test::Ref match{};
    /// Index into reset_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& reset_cases = reference_file.cases<ResetCase, 1>("reset");
inline const auto& reset_changes = reference_file.changes<88>("reset");

enum LoadBuffer : int8_t { load_game, load_bank };

struct LoadCase {
    oa::test::Ref bank_ref{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    oa::test::Ref match{};
    /// Index into load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadCalled : uint8_t { load_calls_select, load_calls_read, load_calls_place };

inline const auto& load_cases = reference_file.cases<LoadCase, 3>("load");
inline const auto& load_changes = reference_file.changes<41>("load");
inline const auto& load_calls = reference_file.calls<LoadCalled, 3, 38>("load");

enum SaveBuffer : int8_t { save_game, save_bank };

struct SaveCase {
    oa::test::Ref bank_ref{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    oa::test::Ref match{};
    /// Index into save_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveCalled : uint8_t { save_calls_select, save_calls_write };

inline const auto& save_cases = reference_file.cases<SaveCase, 3>("save");
inline const auto& save_calls = reference_file.calls<SaveCalled, 3, 30>("save");

enum LargeScreenshotBuffer : int8_t {
    large_screenshot_game,
    large_screenshot_command,
    large_screenshot_text
};

struct LargeScreenshotCase {
    oa::test::Ref command_ref{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_columns{};
    int32_t game_rows{};
    int32_t command_count{};
    uint8_t text_first[16]{};
    oa::test::Ref match{};
    /// Index into large_screenshot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into large_screenshot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LargeScreenshotCalled : uint8_t {
    large_screenshot_calls_integer,
    large_screenshot_calls_text_arg,
    large_screenshot_calls_mkdir,
    large_screenshot_calls_write,
    large_screenshot_calls_stamp
};

using LargeScreenshotCall = oa::test::Call<LargeScreenshotCalled, 6>;

inline const auto& large_screenshot_cases =
    reference_file.cases<LargeScreenshotCase, 10>("large_screenshot");
inline const auto& large_screenshot_changes = reference_file.changes<20>("large_screenshot");
inline const auto& large_screenshot_calls =
    reference_file.calls<LargeScreenshotCalled, 6, 57>("large_screenshot");

enum OutlineBuffer : int8_t {
    outline_game,
    outline_frame,
    outline_order,
    outline_owner,
    outline_middle,
    outline_holder,
    outline_backend,
    outline_table,
    outline_unused
};

struct OutlineCase {
    oa::test::Ref frame_ref{};
    oa::test::Ref order_ref{};
    oa::test::Ref middle_ref{};
    oa::test::Ref unused_ref{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t frame_x{};
    int32_t frame_z{};
    oa::test::Ref order_bound{};
    int32_t order_points[6]{};
    uint32_t owner_flags{};
    oa::test::Ref match{};
    /// Index into outline_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into outline_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OutlineCalled : uint8_t {
    outline_calls_visible,
    outline_calls_holder,
    outline_calls_acquire,
    outline_calls_state,
    outline_calls_draw,
    outline_calls_leave,
    outline_calls_code
};

using OutlineCall = oa::test::Call<OutlineCalled, 4>;

inline const auto& outline_cases = reference_file.cases<OutlineCase, 12>("outline");
inline const auto& outline_changes = reference_file.changes<144>("outline");
inline const auto& outline_calls = reference_file.calls<OutlineCalled, 4, 123>("outline");

constexpr const char* load_keys[] = {
    "Camera",      "Z Position",  "X Position",  nullptr,       "PresetUsed0", "PresetUsed1",
    "PresetUsed2", "PresetUsed3", "Camera",      "Z Position",  "X Position",  nullptr,
    "PresetUsed0", "PresetX0",    "PresetZ0",    "PresetUsed1", "PresetUsed2", "PresetX2",
    "PresetZ2",    "PresetUsed3", "PresetX3",    "PresetZ3",    "Camera",      "Z Position",
    "X Position",  nullptr,       "PresetUsed0", "PresetX0",    "PresetZ0",    "PresetUsed1",
    "PresetX1",    "PresetZ1",    "PresetUsed2", "PresetX2",    "PresetZ2",    "PresetUsed3",
    "PresetX3",    "PresetZ3",
};
constexpr const char* save_keys[] = {
    "Camera",      "X Position", "Z Position", "PresetUsed0", "PresetX0",   "PresetZ0",
    "PresetUsed2", "PresetX2",   "PresetZ2",   "PresetUsed3", "PresetX3",   "PresetZ3",
    "Camera",      "X Position", "Z Position", "Camera",      "X Position", "Z Position",
    "PresetUsed0", "PresetX0",   "PresetZ0",   "PresetUsed1", "PresetX1",   "PresetZ1",
    "PresetUsed2", "PresetX2",   "PresetZ2",   "PresetUsed3", "PresetX3",   "PresetZ3",
};
constexpr Vertex submitted[] = {
    {5, 23, 0, 1, 0xffffff00u, 0, 0, 0},
    {66, 23, 0, 1, 0xffffff00u, 0, 0, 0},
    {6, 24, 0, 1, 0xffffff00u, 0, 0, 0},
    {65, 24, 0, 1, 0xffffff00u, 0, 0, 0},
    {66, 23, 0, 1, 0xffffff00u, 0, 0, 0},
    {66, 57, 0, 1, 0xffffff00u, 0, 0, 0},
    {65, 24, 0, 1, 0xffffff00u, 0, 0, 0},
    {65, 56, 0, 1, 0xffffff00u, 0, 0, 0},
    {5, 57, 0, 1, 0xffffff00u, 0, 0, 0},
    {66, 57, 0, 1, 0xffffff00u, 0, 0, 0},
    {6, 56, 0, 1, 0xffffff00u, 0, 0, 0},
    {65, 56, 0, 1, 0xffffff00u, 0, 0, 0},
    {5, 23, 0, 1, 0xffffff00u, 0, 0, 0},
    {5, 57, 0, 1, 0xffffff00u, 0, 0, 0},
    {6, 24, 0, 1, 0xffffff00u, 0, 0, 0},
    {6, 56, 0, 1, 0xffffff00u, 0, 0, 0},
    {10, 12, 0, 1, 0xffffffffu, 0, 0, 0},
    {86, 12, 0, 1, 0xffffffffu, 0, 0, 0},
    {11, 13, 0, 1, 0xffffffffu, 0, 0, 0},
    {85, 13, 0, 1, 0xffffffffu, 0, 0, 0},
    {86, 12, 0, 1, 0xffffffffu, 0, 0, 0},
    {86, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {85, 13, 0, 1, 0xffffffffu, 0, 0, 0},
    {85, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {10, 12, 0, 1, 0xffffffffu, 0, 0, 0},
    {10, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {11, 13, 0, 1, 0xffffffffu, 0, 0, 0},
    {11, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {91, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {91, 26, 0, 1, 0xffffffffu, 0, 0, 0},
    {90, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {90, 25, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 26, 0, 1, 0xffffffffu, 0, 0, 0},
    {91, 26, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 25, 0, 1, 0xffffffffu, 0, 0, 0},
    {90, 25, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 8, 0, 1, 0xffffff00u, 0, 0, 0},
    {100, 8, 0, 1, 0xffffff00u, 0, 0, 0},
    {20, 9, 0, 1, 0xffffff00u, 0, 0, 0},
    {99, 9, 0, 1, 0xffffff00u, 0, 0, 0},
    {19, 8, 0, 1, 0xffffff00u, 0, 0, 0},
    {19, 80, 0, 1, 0xffffff00u, 0, 0, 0},
    {20, 9, 0, 1, 0xffffff00u, 0, 0, 0},
    {20, 79, 0, 1, 0xffffff00u, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {21, 46, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 46, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 46, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 44, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {21, 44, 0, 1, 0xffffffffu, 0, 0, 0},
    {19, 44, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {20, 45, 0, 1, 0xffffffffu, 0, 0, 0},
    {21, 46, 0, 1, 0xffffffffu, 0, 0, 0},
    {21, 44, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {100, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {99, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {100, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {100, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {99, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {99, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {100, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {99, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 0, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 80, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 1, 0, 1, 0xffffffffu, 0, 0, 0},
    {1, 79, 0, 1, 0xffffffffu, 0, 0, 0},
    {0, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {-1, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {-2, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {-1, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {-2, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {-2147483648.0f, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {-2147483648.0f, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 15, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 16, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {0, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 31, 0, 1, 0xffffff00u, 0, 0, 0},
    {1, 30, 0, 1, 0xffffff00u, 0, 0, 0},
    {2147483648.0f, 30, 0, 1, 0xffffff00u, 0, 0, 0},
};

/// Apply only the bytes that changed, so a write to either neighbour fails too.
template <class Record, class Case, class Change, size_t N>
void check_changes(
    const Record& actual,
    Record expected,
    const Case& sample,
    const Change (&changes)[N],
    int buffer
) {
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (const auto& change :
         std::span(changes).subspan(sample.first_change, sample.change_count)) {
        OA_CHECK(change.buffer == buffer);
        bytes[change.offset] = std::byte{change.value};
    }
    OA_CHECK(std::memcmp(&actual, &expected, sizeof(Record)) == 0);
}

// clang-format off
enum StartShakeBuffer : int8_t { start_shake_game, start_shake_settings, start_shake_console };

struct StartShakeCase {
    const char* name{};
    int32_t magnitude{};
    int32_t duration{};
    int32_t game_duration{};
    int32_t game_remaining{};
    int32_t game_amplitude{};
    uint8_t game_enabled{};
    oa::test::Ref settings_console{};
    uint8_t console_off{};
    oa::test::Ref match{};
    oa::test::Ref options{};
    /// Index into start_shake_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& start_shake_cases = reference_file.cases<StartShakeCase, 9>("start_shake");
inline const auto& start_shake_changes = reference_file.changes<42>("start_shake");

// clang-format on

/// Replay fresh, overlapping and suppressed shakes against the entire camera record.
void check_start_shake() {
    for (const auto& sample : start_shake_cases) {
        KingdomsGame game{};
        game.shake_duration = sample.game_duration;
        game.shake_remaining = sample.game_remaining;
        game.shake_amplitude = sample.game_amplitude;
        game.shake_enabled = sample.game_enabled;
        const auto before = game;
        view::console_blend_saved_point(
            game, sample.console_off, sample.magnitude, sample.duration
        );
        check_changes(game, before, sample, start_shake_changes, start_shake_game);
    }
}

/// Fill the neighbours with the same marker as the region being cleared.
void check_reset() {
    for (const auto& sample : reset_cases) {
        KingdomsGame game{};
        std::memset(&game, 0xad, sizeof(game));
        const auto before = game;
        view::render_zero_camera_block(game);
        check_changes(game, before, sample, reset_changes, reset_game);
    }
}

/// Give the camera a mixture of occupied and stale coordinates.
template <class Case>
void set_camera(KingdomsGame& game, const Case& sample) {
    game.view_x = sample.game_x;
    game.view_y = sample.game_z;
    view::CameraPresets slots{};
    for (size_t i = 0; i < 4; ++i) {
        slots.camera_slot_x[i] = sample.game_px[i];
        slots.camera_slot_y[i] = sample.game_pz[i];
        slots.camera_slot_valid[i] = sample.game_used[i];
    }
    std::memcpy(game.block_after_focus_object, &slots, sizeof(slots));
}

// clang-format off
enum KeepViewBuffer : int8_t { keep_view_game };

struct KeepViewCase {
    int32_t slot{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    int32_t game_x{};
    int32_t game_z{};
    oa::test::Ref world{};
    /// Index into keep_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& keep_view_cases = reference_file.cases<KeepViewCase, 7>("keep_view");
inline const auto& keep_view_changes = reference_file.changes<44>("keep_view");

// clang-format on

void check_bookmarks() {
    for (const auto& sample : keep_view_cases) {
        KingdomsGame game{};
        set_camera(game, sample);
        const auto before = game;
        view::render_store_camera_preset(game, sample.slot);
        check_changes(game, before, sample, keep_view_changes, keep_view_game);
    }
}

// clang-format off
enum BindKeepViewBuffer : int8_t { bind_keep_view_game, bind_keep_view_command };

struct BindKeepViewCase {
    oa::test::Ref console{};
    int32_t game_px[4]{};
    int32_t game_pz[4]{};
    uint8_t game_used[4]{};
    int32_t game_x{};
    int32_t game_z{};
    oa::test::Ref world{};
    /// Index into bind_keep_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_keep_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BindKeepViewCalled : uint8_t { bind_keep_view_calls_token_int, bind_keep_view_calls_play };

inline const auto& bind_keep_view_cases = reference_file.cases<BindKeepViewCase, 9>("bind_keep_view");
inline const auto& bind_keep_view_changes = reference_file.changes<20>("bind_keep_view");
inline const auto& bind_keep_view_calls = reference_file.calls<BindKeepViewCalled, 4, 13>("bind_keep_view");

// clang-format on

/// Replay the token read, cue and radar services in order for each command.
template <class Case, class Call, size_t N>
void check_bookmark_command(const Case& sample, const Call (&calls)[N]) {
    KingdomsGame game{};
    set_camera(game, sample);
    const auto before = game;

    struct Run {
        std::span<const Call> pending;

        const Call& next() {
            if (pending.empty())
                throw std::logic_error("Unexpected camera service call");
            const auto& current = pending.front();
            pending = pending.subspan(1);
            return current;
        }
    } run{std::span(calls).subspan(sample.first_call, sample.call_count)};

    Command tokens{};
    sim::ai::knowledge::SquadCommandHooks hooks{};
    hooks.context = &run;
    hooks.token_int = [](void* owner, void* line, int32_t index, int32_t fallback) {
        auto& state = *static_cast<Run*>(owner);
        const auto& read = state.next();
        OA_CHECK(line != nullptr);
        OA_CHECK(read.called == bind_keep_view_calls_token_int);
        OA_CHECK(index == read.arguments[1].offset);
        OA_CHECK(fallback == read.arguments[2].offset);
        return static_cast<int32_t>(read.result.offset);
    };
    hooks.play_named_sound =
        [](void* owner, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            const auto& sound = static_cast<Run*>(owner)->next();
            OA_CHECK(sound.called == bind_keep_view_calls_play);
            OA_CHECK(std::string_view(name) == "SelectSquad");
            OA_CHECK(priority == sound.arguments[1].offset);
            OA_CHECK(repeat == sound.arguments[2].offset);
            OA_CHECK(volume == sound.arguments[3].offset);
        };
    view::sim_command_select_group(&tokens, game, hooks);
    check_changes(game, before, sample, bind_keep_view_changes, bind_keep_view_game);
    OA_CHECK(run.pending.empty());
}

/// Check the position request separately from the bank's writes to the bookmarks.
void check_load() {
    for (const auto& sample : load_cases) {
        KingdomsGame game{};
        set_camera(game, sample);
        const auto before = game;
        bank::Bank saved{};
        OA_CHECK(bank::bank_reset(&saved));
        bank::bank_open_account(&saved, load_keys[sample.first_call]);
        for (auto i = sample.first_call; i < sample.first_call + sample.call_count; ++i) {
            const auto& call = load_calls[i];
            if (call.called == load_calls_read && call.result.offset != call.arguments[2].offset)
                OA_CHECK(
                    bank::bank_set_int(
                        &saved, load_keys[i], static_cast<int32_t>(call.result.offset)
                    )
                );
        }
        bank::bank_open_account(&saved, "Units");

        struct Placement {
            const LoadCase& row;
            const KingdomsGame& before;
            int calls{};
        } placement{sample, before};

        sim::map::ViewShiftHooks hooks{};
        hooks.context = &placement;
        hooks.place_view =
            [](void* context, KingdomsGame& match, int32_t x, int32_t z, int32_t glide) {
                auto& p = *static_cast<Placement*>(context);
                ++p.calls;
                OA_CHECK(std::memcmp(&p.before, &match, sizeof(match)) == 0);
                const auto& call = load_calls[p.row.first_call + 3];
                OA_CHECK(call.called == load_calls_place);
                OA_CHECK(x == static_cast<int32_t>(call.arguments[0].offset));
                OA_CHECK(z == static_cast<int32_t>(call.arguments[1].offset));
                OA_CHECK(glide == call.arguments[2].offset);
            };
        view::render_load_camera_presets(game, saved, hooks);
        OA_CHECK(placement.calls == 1);
        OA_CHECK(saved.accounts->open == 0);
        check_changes(game, before, sample, load_changes, load_game);
        bank::bank_destroy(&saved);
    }
}

/// Inspect the fields in insertion order, including the unsigned used bytes.
void check_save() {
    for (const auto& sample : save_cases) {
        KingdomsGame game{};
        set_camera(game, sample);
        bank::Bank saved{};
        OA_CHECK(bank::bank_reset(&saved));
        view::render_save_camera_presets(game, saved);
        OA_CHECK(saved.accounts->open == 0);
        if (saved.accounts->open == 0) {
            const auto& account = saved.accounts->items[0];
            OA_CHECK(std::string_view(account.name) == save_keys[sample.first_call]);
            OA_CHECK(account.field_count == static_cast<int32_t>(sample.call_count) - 1);
            for (int32_t j = 0;
                 j < account.field_count && j + 1 < static_cast<int32_t>(sample.call_count);
                 ++j) {
                const auto i = sample.first_call + 1 + static_cast<uint32_t>(j);
                const auto& field = account.fields[j];
                OA_CHECK(save_calls[i].called == save_calls_write);
                OA_CHECK(std::string_view(field.name) == save_keys[i]);
                OA_CHECK(field.type == bank::BankFieldType::integer);
                OA_CHECK(field.integer == static_cast<int32_t>(save_calls[i].arguments[2].offset));
            }
        }
        bank::bank_destroy(&saved);
    }
}

/// Consume one expected operation, failing even when an extra call follows the last one.
template <class Call>
struct Calls {
    std::span<const Call> remaining{};

    const Call& take(int operation) {
        if (remaining.empty()) {
            OA_CHECK(false);
            static const Call empty{};
            return empty;
        }
        const auto& call = remaining.front();
        OA_CHECK(call.called == operation);
        remaining = remaining.subspan(1);
        return call;
    }
};

struct ShotRun {
    Calls<LargeScreenshotCall> calls;
    Command command{};
};

/// Check both command arguments, the bounded crop and the clock read after writing.
void check_screenshots() {
    for (const auto& sample : large_screenshot_cases) {
        KingdomsGame game{};
        game.view_x = sample.game_x;
        game.view_y = sample.game_z;
        game.screen_div_x = sample.game_width;
        game.screen_div_y = sample.game_height;
        std::memcpy(game.base_dir, "C:\\Test", 8);
        const auto before = game;
        ShotRun run{
            {std::span(large_screenshot_calls).subspan(sample.first_call, sample.call_count)}
        };
        run.command.count = sample.command_count;
        std::memcpy(run.command.text, sample.text_first, sizeof(sample.text_first));
        view::ScreenshotHooks hooks{};
        hooks.context = &run;
        hooks.integer = [](void* context, const Command& command, int32_t index, int32_t fallback) {
            auto& r = *static_cast<ShotRun*>(context);
            const auto& call = r.calls.take(large_screenshot_calls_integer);
            OA_CHECK(&command == &r.command);
            OA_CHECK(index == call.arguments[1].offset);
            OA_CHECK(fallback == call.arguments[2].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.word =
            [](void* context, const Command& command, int32_t index, const char* fallback) {
                auto& r = *static_cast<ShotRun*>(context);
                const auto& call = r.calls.take(large_screenshot_calls_text_arg);
                OA_CHECK(&command == &r.command);
                OA_CHECK(index == call.arguments[1].offset);
                OA_CHECK(std::string_view(fallback).empty());
                return command.count > index ? command.text : fallback;
            };
        hooks.create_directories = [](void* context, const char* path) {
            static_cast<ShotRun*>(context)->calls.take(large_screenshot_calls_mkdir);
            OA_CHECK(std::string_view(path) == "C:\\Test\\screenshots");
        };
        hooks.write_tiled_bmp = [](void* context,
                                   const char* path,
                                   const char* prefix,
                                   int32_t x,
                                   int32_t z,
                                   int32_t width,
                                   int32_t height) {
            const auto& call =
                static_cast<ShotRun*>(context)->calls.take(large_screenshot_calls_write);
            OA_CHECK(std::string_view(path) == "C:\\Test\\screenshots");
            OA_CHECK(std::string_view(prefix) == "BIGSHOT");
            OA_CHECK(x == call.arguments[2].offset);
            OA_CHECK(z == call.arguments[3].offset);
            OA_CHECK(width == call.arguments[4].offset);
            OA_CHECK(height == call.arguments[5].offset);
        };
        media::video::DisplayTables display{};
        display.time_scale = 1234;
        media::video::ClockHooks clock{};
        clock.context = &run;
        clock.seconds = [](void* context) {
            static_cast<ShotRun*>(context)->calls.take(large_screenshot_calls_stamp);
            return 2.0;
        };
        view::render_write_screenshot(
            game, run.command, sample.game_columns, sample.game_rows, display, clock, hooks
        );
        OA_CHECK(run.calls.remaining.empty());
        check_changes(game, before, sample, large_screenshot_changes, large_screenshot_game);
    }
}

struct OutlineRun {
    Calls<OutlineCall> calls;
    const OutlineCase& sample;
    const Point& middle;
    Point expected{};
    std::span<const Vertex> vertices;
    KingdomsDrawHolder holder{};
    KingdomsUnit owner{};
};

/// Compare the midpoint before the visibility check, then every corner and emitted line pair.
void check_outlines() {
    std::span<const Vertex> vertices = submitted;
    for (const auto& sample : outline_cases) {
        view::OrderFrame frame{};
        frame.x = sample.frame_x;
        frame.z = sample.frame_z;
        sim::orders::KingdomsOrder order{};
        order.bound = outline_owner;
        order.span_a = sample.order_points[0];
        order.span_b = sample.order_points[1];
        order.span_c = sample.order_points[2];
        order.span_d = sample.order_points[3];
        order.span_e = sample.order_points[4];
        order.span_f = sample.order_points[5];
        Point middle{0x66666666, 0x66666666, 0x66666666};
        OutlineRun run{
            {std::span(outline_calls).subspan(sample.first_call, sample.call_count)},
            sample,
            middle,
            middle,
            vertices
        };
        const auto before = middle;
        for (const auto& change :
             std::span(outline_changes).subspan(sample.first_change, sample.change_count))
            std::as_writable_bytes(std::span(&run.expected, 1))[change.offset] =
                std::byte{change.value};
        run.owner.flags = sample.owner_flags;
        run.holder.backend = outline_backend;
        view::OutlineHooks hooks{};
        hooks.context = &run;
        hooks.draw.context = &run;
        hooks.visible = [](void* context, const Point& point) {
            auto& r = *static_cast<OutlineRun*>(context);
            const auto& call = r.calls.take(outline_calls_visible);
            OA_CHECK(std::memcmp(&r.middle, &r.expected, sizeof(Point)) == 0);
            OA_CHECK(call.arguments[0].buffer == outline_order);
            const auto i = call.arguments[0].offset == 54 ? 0 : 3;
            OA_CHECK(point.x == r.sample.order_points[i]);
            OA_CHECK(point.y == r.sample.order_points[i + 1]);
            OA_CHECK(point.z == r.sample.order_points[i + 2]);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.unit = [](void* context, oa_ref32 ref) -> const KingdomsUnit& {
            auto& r = *static_cast<OutlineRun*>(context);
            OA_CHECK(ref == static_cast<uint32_t>(r.sample.order_bound.buffer));
            return r.owner;
        };
        hooks.draw.holder = [](void* context) -> KingdomsDrawHolder& {
            auto& r = *static_cast<OutlineRun*>(context);
            const auto& call = r.calls.take(outline_calls_holder);
            OA_CHECK(call.result.buffer == outline_holder);
            return r.holder;
        };
        hooks.draw.acquire = [](void* context, KingdomsDrawHolder& holder) {
            auto& r = *static_cast<OutlineRun*>(context);
            const auto& call = r.calls.take(outline_calls_acquire);
            OA_CHECK(&holder == &r.holder);
            OA_CHECK(holder.backend == static_cast<uint32_t>(call.result.buffer));
            if (!holder.use_count++)
                holder.flag = 1;
            return holder.backend;
        };
        hooks.state = [](void* context, oa_ref32 backend, uint32_t mode, uint32_t value) {
            auto& r = *static_cast<OutlineRun*>(context);
            const auto& call = r.calls.take(outline_calls_state);
            OA_CHECK(backend == static_cast<uint32_t>(call.arguments[0].buffer));
            OA_CHECK(mode == call.arguments[1].offset);
            OA_CHECK(value == call.arguments[2].offset);
            OA_CHECK(r.holder.use_count == 1);
            // The four corner codes are now computed inside the drawing operation.
            for (int i = 0; i < 4; ++i) {
                const auto& corner = r.calls.take(outline_calls_code);
                const auto code = oa::present::drawing::clip_outcode(
                    0,
                    0,
                    int64_t{r.sample.game_width} + 1,
                    int64_t{r.sample.game_height} + 1,
                    static_cast<int32_t>(corner.arguments[0].offset),
                    static_cast<int32_t>(corner.arguments[1].offset)
                );
                OA_CHECK(code == corner.result.offset);
            }
        };
        hooks.submit =
            [](void* context, oa_ref32 backend, uint32_t mode, std::span<const Vertex> points) {
                auto& r = *static_cast<OutlineRun*>(context);
                const auto& call = r.calls.take(outline_calls_draw);
                OA_CHECK(r.holder.flag == 1);
                OA_CHECK(backend == static_cast<uint32_t>(call.arguments[0].buffer));
                OA_CHECK(mode == call.arguments[1].offset);
                const auto count = static_cast<size_t>(call.arguments[3].offset);
                OA_CHECK(points.size() == count);
                OA_CHECK(r.vertices.size() >= count);
                if (count <= r.vertices.size()) {
                    if (points.size() == count)
                        OA_CHECK(
                            std::memcmp(points.data(), r.vertices.data(), points.size_bytes()) == 0
                        );
                    r.vertices = r.vertices.subspan(count);
                }
            };
        hooks.draw.leave = [](void* context, KingdomsDrawHolder& holder) {
            auto& r = *static_cast<OutlineRun*>(context);
            r.calls.take(outline_calls_leave);
            OA_CHECK(&holder == &r.holder);
            if (!--holder.use_count)
                holder.flag = 0;
        };
        view::render_draw_clipped_beam(
            frame, order, middle, sample.game_width, sample.game_height, hooks
        );
        check_changes(middle, before, sample, outline_changes, outline_middle);
        OA_CHECK(run.calls.remaining.empty());
        OA_CHECK(run.holder.use_count == 0 && run.holder.flag == 0);
        vertices = run.vertices;
    }
    OA_CHECK(vertices.empty());
}

// clang-format off
enum PointInViewBuffer : int8_t { point_in_view_game, point_in_view_point };

struct PointInViewCase {
    const char* name{};
    oa::test::Ref at{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t point_position[3]{};
    oa::test::Ref match{};
    uint32_t result{};
};

inline const auto& point_in_view_cases = reference_file.cases<PointInViewCase, 20>("point_in_view");

// clang-format on

void check_point_in_view() {
    KingdomsGame game{};
    for (const auto& row : point_in_view_cases) {
        game.view_x = row.game_left;
        game.view_y = row.game_top;
        game.map_x = std::bit_cast<float>(row.game_width);
        game.map_y = std::bit_cast<float>(row.game_height);
        const auto& p = row.point_position;
        const bool visible = view::console_test_point_in_view(game, {p[0], p[1], p[2]});
        OA_CHECK(static_cast<uint32_t>(visible) == row.result);
    }
}

// clang-format on

} // namespace

namespace {
namespace report_checks {
// clang-format off
enum MessageUnitBuffer : int8_t { message_unit_game, message_unit_units };

struct MessageUnitCase {
    const char* name{};
    uint16_t game_ring_write{};
    uint16_t game_ring_read{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    uint8_t game_tag0{};
    uint16_t game_code0{};
    uint8_t game_tag1{};
    uint16_t game_code1{};
    uint8_t game_tag2{};
    uint16_t game_code2{};
    uint8_t game_tag3{};
    uint16_t game_code3{};
    uint8_t game_tag4{};
    uint16_t game_code4{};
    uint8_t game_tag5{};
    uint16_t game_code5{};
    uint8_t game_tag6{};
    uint16_t game_code6{};
    uint8_t game_tag7{};
    uint16_t game_code7{};
    uint8_t game_tag8{};
    uint16_t game_code8{};
    uint8_t game_tag9{};
    uint16_t game_code9{};
    uint8_t game_tag10{};
    uint16_t game_code10{};
    uint8_t game_tag11{};
    uint16_t game_code11{};
    uint8_t game_tag12{};
    uint16_t game_code12{};
    uint8_t game_tag13{};
    uint16_t game_code13{};
    uint8_t game_tag14{};
    uint16_t game_code14{};
    uint8_t game_tag15{};
    uint16_t game_code15{};
    uint8_t game_tag16{};
    uint16_t game_code16{};
    uint8_t game_tag17{};
    uint16_t game_code17{};
    uint8_t game_tag18{};
    uint16_t game_code18{};
    uint8_t game_tag19{};
    uint16_t game_code19{};
    uint8_t game_tag20{};
    uint16_t game_code20{};
    uint8_t game_tag21{};
    uint16_t game_code21{};
    uint8_t game_tag22{};
    uint16_t game_code22{};
    uint8_t game_tag23{};
    uint16_t game_code23{};
    uint8_t game_tag24{};
    uint16_t game_code24{};
    uint8_t game_tag25{};
    uint16_t game_code25{};
    uint8_t game_tag26{};
    uint16_t game_code26{};
    uint8_t game_tag27{};
    uint16_t game_code27{};
    uint8_t game_tag28{};
    uint16_t game_code28{};
    uint8_t game_tag29{};
    uint16_t game_code29{};
    uint32_t units_flags0{};
    int16_t units_x0{};
    int16_t units_z0{};
    uint32_t units_flags1{};
    int16_t units_x1{};
    int16_t units_z1{};
    uint32_t units_flags2{};
    int16_t units_x2{};
    int16_t units_z2{};
    uint32_t units_flags3{};
    int16_t units_x3{};
    int16_t units_z3{};
    oa::test::Ref game_pointer{};
    uint32_t result{};
    /// Index into message_unit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into message_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MessageUnitCalled : uint8_t { message_unit_calls_shift };

inline const auto& message_unit_cases = reference_file.cases<MessageUnitCase, 9>("message_unit");
inline const auto& message_unit_changes = reference_file.changes<6>("message_unit");
inline const auto& message_unit_calls = reference_file.calls<MessageUnitCalled, 3, 6>("message_unit");

// clang-format on

// clang-format off
enum LastReportBuffer : int8_t { last_report_game, last_report_units };

struct LastReportCase {
    const char* name{};
    uint16_t game_ring_write{};
    uint16_t game_ring_read{};
    oa::test::Ref game_unit_begin{};
    oa::test::Ref game_unit_end{};
    uint8_t game_tag0{};
    uint16_t game_code0{};
    uint8_t game_tag1{};
    uint16_t game_code1{};
    uint8_t game_tag2{};
    uint16_t game_code2{};
    uint8_t game_tag3{};
    uint16_t game_code3{};
    uint8_t game_tag4{};
    uint16_t game_code4{};
    uint8_t game_tag5{};
    uint16_t game_code5{};
    uint8_t game_tag6{};
    uint16_t game_code6{};
    uint8_t game_tag7{};
    uint16_t game_code7{};
    uint8_t game_tag8{};
    uint16_t game_code8{};
    uint8_t game_tag9{};
    uint16_t game_code9{};
    uint8_t game_tag10{};
    uint16_t game_code10{};
    uint8_t game_tag11{};
    uint16_t game_code11{};
    uint8_t game_tag12{};
    uint16_t game_code12{};
    uint8_t game_tag13{};
    uint16_t game_code13{};
    uint8_t game_tag14{};
    uint16_t game_code14{};
    uint8_t game_tag15{};
    uint16_t game_code15{};
    uint8_t game_tag16{};
    uint16_t game_code16{};
    uint8_t game_tag17{};
    uint16_t game_code17{};
    uint8_t game_tag18{};
    uint16_t game_code18{};
    uint8_t game_tag19{};
    uint16_t game_code19{};
    uint8_t game_tag20{};
    uint16_t game_code20{};
    uint8_t game_tag21{};
    uint16_t game_code21{};
    uint8_t game_tag22{};
    uint16_t game_code22{};
    uint8_t game_tag23{};
    uint16_t game_code23{};
    uint8_t game_tag24{};
    uint16_t game_code24{};
    uint8_t game_tag25{};
    uint16_t game_code25{};
    uint8_t game_tag26{};
    uint16_t game_code26{};
    uint8_t game_tag27{};
    uint16_t game_code27{};
    uint8_t game_tag28{};
    uint16_t game_code28{};
    uint8_t game_tag29{};
    uint16_t game_code29{};
    uint32_t units_flags0{};
    int16_t units_x0{};
    int16_t units_z0{};
    uint32_t units_flags1{};
    int16_t units_x1{};
    int16_t units_z1{};
    uint32_t units_flags2{};
    int16_t units_x2{};
    int16_t units_z2{};
    uint32_t units_flags3{};
    int16_t units_x3{};
    int16_t units_z3{};
    oa::test::Ref game_pointer{};
    /// Index into last_report_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into last_report_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LastReportCalled : uint8_t { last_report_calls_shift };

inline const auto& last_report_cases = reference_file.cases<LastReportCase, 9>("last_report");
inline const auto& last_report_changes = reference_file.changes<11>("last_report");
inline const auto& last_report_calls = reference_file.calls<LastReportCalled, 3, 7>("last_report");

// clang-format on

/// The first unit's reference; a case's unit offsets are added to it.
constexpr uint32_t first_unit_ref = 0x10000;

/// The view moves the routine asked for: column, row and glide.
std::vector<std::array<int32_t, 3>> shifts;

/// Keeps the requested move instead of moving a view.
void record_shift(
    KingdomsGame&, int32_t x, int32_t y, int32_t aim, const sim::map::ViewShiftHooks&
) {
    shifts.push_back({x, y, aim});
}

/// Lays out one case's reports and units as the description did.
template <class Case>
void load(const Case& c, KingdomsGame& game, std::array<KingdomsUnit, 4>& units) {
    game.ring_write = c.game_ring_write;
    game.ring_read = c.game_ring_read;
    game.unit_array_begin = first_unit_ref + static_cast<uint32_t>(c.game_unit_begin.offset);
    game.unit_array_end = first_unit_ref + static_cast<uint32_t>(c.game_unit_end.offset);
    game.messages[0].tag = c.game_tag0;
    game.messages[0].code = c.game_code0;
    game.messages[1].tag = c.game_tag1;
    game.messages[1].code = c.game_code1;
    game.messages[2].tag = c.game_tag2;
    game.messages[2].code = c.game_code2;
    game.messages[3].tag = c.game_tag3;
    game.messages[3].code = c.game_code3;
    game.messages[4].tag = c.game_tag4;
    game.messages[4].code = c.game_code4;
    game.messages[5].tag = c.game_tag5;
    game.messages[5].code = c.game_code5;
    game.messages[6].tag = c.game_tag6;
    game.messages[6].code = c.game_code6;
    game.messages[7].tag = c.game_tag7;
    game.messages[7].code = c.game_code7;
    game.messages[8].tag = c.game_tag8;
    game.messages[8].code = c.game_code8;
    game.messages[9].tag = c.game_tag9;
    game.messages[9].code = c.game_code9;
    game.messages[10].tag = c.game_tag10;
    game.messages[10].code = c.game_code10;
    game.messages[11].tag = c.game_tag11;
    game.messages[11].code = c.game_code11;
    game.messages[12].tag = c.game_tag12;
    game.messages[12].code = c.game_code12;
    game.messages[13].tag = c.game_tag13;
    game.messages[13].code = c.game_code13;
    game.messages[14].tag = c.game_tag14;
    game.messages[14].code = c.game_code14;
    game.messages[15].tag = c.game_tag15;
    game.messages[15].code = c.game_code15;
    game.messages[16].tag = c.game_tag16;
    game.messages[16].code = c.game_code16;
    game.messages[17].tag = c.game_tag17;
    game.messages[17].code = c.game_code17;
    game.messages[18].tag = c.game_tag18;
    game.messages[18].code = c.game_code18;
    game.messages[19].tag = c.game_tag19;
    game.messages[19].code = c.game_code19;
    game.messages[20].tag = c.game_tag20;
    game.messages[20].code = c.game_code20;
    game.messages[21].tag = c.game_tag21;
    game.messages[21].code = c.game_code21;
    game.messages[22].tag = c.game_tag22;
    game.messages[22].code = c.game_code22;
    game.messages[23].tag = c.game_tag23;
    game.messages[23].code = c.game_code23;
    game.messages[24].tag = c.game_tag24;
    game.messages[24].code = c.game_code24;
    game.messages[25].tag = c.game_tag25;
    game.messages[25].code = c.game_code25;
    game.messages[26].tag = c.game_tag26;
    game.messages[26].code = c.game_code26;
    game.messages[27].tag = c.game_tag27;
    game.messages[27].code = c.game_code27;
    game.messages[28].tag = c.game_tag28;
    game.messages[28].code = c.game_code28;
    game.messages[29].tag = c.game_tag29;
    game.messages[29].code = c.game_code29;
    units[0].flags = c.units_flags0;
    units[0].pos_x =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_x0)) << 16);
    units[0].pos_z =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_z0)) << 16);
    units[1].flags = c.units_flags1;
    units[1].pos_x =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_x1)) << 16);
    units[1].pos_z =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_z1)) << 16);
    units[2].flags = c.units_flags2;
    units[2].pos_x =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_x2)) << 16);
    units[2].pos_z =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_z2)) << 16);
    units[3].flags = c.units_flags3;
    units[3].pos_x =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_x3)) << 16);
    units[3].pos_z =
        static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(c.units_z3)) << 16);
}

/// Runs a report routine on each case and compares every byte of the match and each move.
template <class Cases, class Changes, class Calls, class Run>
void check(const Cases& cases, const Changes& all_changes, const Calls& all_calls, Run run) {
    const auto changes = std::span(all_changes);
    const auto calls = std::span(all_calls);
    for (const auto& c : cases) {
        auto game = std::make_unique<KingdomsGame>();
        std::array<KingdomsUnit, 4> units{};
        load(c, *game, units);
        auto expected = std::make_unique<KingdomsGame>(*game);
        auto* bytes = reinterpret_cast<uint8_t*>(expected.get());
        for (const auto& change : changes.subspan(c.first_change, c.change_count))
            bytes[change.offset] = change.value;
        shifts.clear();
        view::ReportViewHooks hooks{};
        hooks.shift = record_shift;
        run(c, *game, std::span<const KingdomsUnit>(units), hooks);
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof *game) == 0);
        const auto made = calls.subspan(c.first_call, c.call_count);
        OA_CHECK(shifts.size() == made.size());
        for (std::size_t i = 0; i < std::min(shifts.size(), made.size()); ++i)
            for (std::size_t a = 0; a < 3; ++a)
                OA_CHECK(
                    static_cast<uint32_t>(shifts[i][a]) ==
                    static_cast<uint32_t>(made[i].arguments[a].offset)
                );
    }
}

/// The oldest unvisited live report's unit, and the second search after all are visited.
void check_reports() {
    check(
        message_unit_cases,
        message_unit_changes,
        message_unit_calls,
        [](const MessageUnitCase& c,
           KingdomsGame& game,
           std::span<const KingdomsUnit> units,
           const view::ReportViewHooks& hooks) {
            OA_CHECK(view::render_center_view_on_message_unit(game, units, hooks) == c.result);
        }
    );
    check(
        last_report_cases,
        last_report_changes,
        last_report_calls,
        [](const LastReportCase&,
           KingdomsGame& game,
           std::span<const KingdomsUnit> units,
           const view::ReportViewHooks& hooks) {
            view::render_center_view_on_last_report(game, units, hooks);
        }
    );
}
} // namespace report_checks
} // namespace

int main() {
    OA_CHECK(OA_KINGDOMS_VIEW_LIMIT == 320);
    check_start_shake();
    check_point_in_view();
    check_reset();
    check_bookmarks();
    for (const auto& sample : bind_keep_view_cases)
        check_bookmark_command(sample, bind_keep_view_calls);
    check_load();
    check_save();
    check_screenshots();
    check_outlines();
    report_checks::check_reports();
    return oa::test::check_exit_status();
}
