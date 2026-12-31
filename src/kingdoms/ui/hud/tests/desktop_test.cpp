// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selection, pointer events, display layout, loading and battle cleanup.
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstring>
#include <memory>
#include <span>
#include <stdint.h>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/hud/tests/cases/desktop_test.txt"
};

enum HoverPickBuffer : int8_t { hover_pick_game, hover_pick_units };

struct HoverPickCase {
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint16_t game_hover{};
    uint32_t units_zero{};
    uint32_t units_flags{};
    uint32_t units_other{};
    oa::test::Ref match{};
    oa::test::Ref result{};
};

inline const auto& hover_pick_cases = reference_file.cases<HoverPickCase, 7>("hover_pick");

enum OrderResetBuffer : int8_t { order_reset_game };

struct OrderResetCase {
    uint8_t game_mode{};
    uint32_t game_model{};
    uint32_t game_flags{};
    oa::test::Ref match{};
    /// Index into order_reset_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderResetCalled : uint8_t { order_reset_calls_release };

inline const auto& order_reset_cases = reference_file.cases<OrderResetCase, 4>("order_reset");
inline const auto& order_reset_changes = reference_file.changes<10>("order_reset");
inline const auto& order_reset_calls = reference_file.calls<OrderResetCalled, 1, 2>("order_reset");

struct RootResetCase {
    /// Index into root_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RootResetCalled : uint8_t {
    root_reset_calls_lock,
    root_reset_calls_enter,
    root_reset_calls_leave,
    root_reset_calls_find,
    root_reset_calls_cast_panel,
    root_reset_calls_reset
};

inline const auto& root_reset_cases = reference_file.cases<RootResetCase, 3>("root_reset");
inline const auto& root_reset_calls = reference_file.calls<RootResetCalled, 5, 19>("root_reset");

enum ClickUnitBuffer : int8_t {
    click_unit_game,
    click_unit_units,
    click_unit_ids,
    click_unit_mouse
};

struct ClickUnitCase {
    oa::test::Ref sample{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint16_t game_hover{};
    uint8_t game_seat{};
    oa::test::Ref game_visible{};
    uint32_t game_count{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    /// Bit pattern.
    uint32_t units_build{};
    uint32_t units_hold{};
    oa::test::Ref units_carrier{};
    uint32_t units_other{};
    uint16_t ids_id{};
    uint32_t mouse_keys{};
    oa::test::Ref match{};
    /// Index into click_unit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into click_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClickUnitCalled : uint8_t { click_unit_calls_sound, click_unit_calls_refresh };

inline const auto& click_unit_cases = reference_file.cases<ClickUnitCase, 18>("click_unit");
inline const auto& click_unit_changes = reference_file.changes<12>("click_unit");
inline const auto& click_unit_calls = reference_file.calls<ClickUnitCalled, 2, 16>("click_unit");

enum RightPressBuffer : int8_t {
    right_press_game,
    right_press_units,
    right_press_prefs,
    right_press_controls,
    right_press_mouse
};

struct RightPressCase {
    oa::test::Ref sample{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint16_t game_hover{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint32_t game_cursor{};
    uint32_t units_flags{};
    oa::test::Ref prefs_controls{};
    uint8_t controls_enabled{};
    uint32_t mouse_keys{};
    oa::test::Ref match{};
    oa::test::Ref settings{};
    int32_t result{};
    /// Index into right_press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into right_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RightPressCalled : uint8_t {
    right_press_calls_lock,
    right_press_calls_enter,
    right_press_calls_leave,
    right_press_calls_find,
    right_press_calls_cast_panel,
    right_press_calls_reset,
    right_press_calls_show,
    right_press_calls_look
};

inline const auto& right_press_cases = reference_file.cases<RightPressCase, 18>("right_press");
inline const auto& right_press_changes = reference_file.changes<7>("right_press");
inline const auto& right_press_calls = reference_file.calls<RightPressCalled, 5, 37>("right_press");

/// Keeps the battle and simulation looking at the same unit pool.
struct PointerFixture {
    static constexpr oa_ref32 pool_base = 100;
    static inline KingdomsUnit* current{};
    KingdomsGame game{};
    std::array<KingdomsUnit, 3> units{};
    KingdomsUnitDef definitions[2]{};
    uint16_t visible[1]{};
    Desktop desktop{game, units, visible, definitions};
    sim::orders::OrderGesture mouse{};
    std::vector<ClickUnitCalled> click_calls{};
    std::string cue{};

    explicit PointerFixture(const auto& row) {
        current = units.data();
        game.unit_array_begin = pool_base + static_cast<uint32_t>(row.game_first.offset);
        game.unit_array_end = pool_base + static_cast<uint32_t>(row.game_last.offset);
        game.hover_unit = row.game_hover;
        units[1].flags = row.units_flags;
        desktop.hooks.context = this;
        desktop.hooks.record_at = [](oa_ref32 slot) -> void* {
            return current + (slot - pool_base) / 312;
        };
        desktop.hooks.refresh_selection = [](void* p) {
            static_cast<PointerFixture*>(p)->click_calls.push_back(click_unit_calls_refresh);
        };
    }

    ~PointerFixture() { current = nullptr; }
};

/// Records which window services ran and the references they received.
struct PanelFixture {
    DesktopHooks hooks{};
    DesktopPanel panel{};

    struct Event {
        RightPressCalled action{};
        oa_ref32 value{};
    };

    std::vector<Event> events{};

    explicit PanelFixture(auto calls) {
        for (const auto& call : calls) {
            if (static_cast<int>(call.called) == right_press_calls_find)
                panel.window = static_cast<oa_ref32>(call.result.offset);
            if (static_cast<int>(call.called) == right_press_calls_cast_panel) {
                OA_CHECK(call.arguments[0].offset == panel.window);
                panel.in_game = call.result.offset != 0;
            }
        }
        hooks.context = this;
        hooks.gui_lock = [](void* p) -> oa_ref32 {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_lock});
            return 37;
        };
        hooks.enter = [](void* p, oa_ref32 id) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_enter, id});
        };
        hooks.leave = [](void* p, oa_ref32 id) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_leave, id});
        };
        hooks.find_panel = [](void* p, const char* title, const char* kind) {
            auto& self = *static_cast<PanelFixture*>(p);
            OA_CHECK(std::string_view(title) == "InGameDesktop");
            OA_CHECK(std::string_view(kind) == "Panel");
            self.events.push_back({right_press_calls_find});
            return self.panel;
        };
        hooks.reset_panel = [](void* p, oa_ref32 id) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_reset, id});
        };
        hooks.show_cursor = [](void* p, oa_ref32 id) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_show, id});
        };
        hooks.begin_mouse_look = [](void* p) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_look});
        };
    }

    void check(auto calls) const {
        size_t n = 0;
        for (const auto& call : calls) {
            const auto action = static_cast<RightPressCalled>(call.called);
            if (action == right_press_calls_cast_panel)
                continue;
            OA_CHECK(n < events.size());
            if (n >= events.size())
                return;
            OA_CHECK(events[n].action == action);
            if (call.argument_count == 1)
                OA_CHECK(events[n].value == call.arguments[0].offset);
            if (action == right_press_calls_lock)
                OA_CHECK(call.result.offset == 37);
            ++n;
        }
        OA_CHECK(n == events.size());
    }
};

/// Applies one recorded byte to an independent copy of the expected record.
void expect_change(auto& expected, const auto& change) {
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    OA_CHECK(change.offset < bytes.size());
    if (change.offset < bytes.size())
        bytes[change.offset] = static_cast<std::byte>(change.value);
}

enum ConfirmSiteBuffer : int8_t {
    confirm_site_game,
    confirm_site_unit,
    confirm_site_defs,
    confirm_site_prefs,
    confirm_site_controls,
    confirm_site_mouse,
    confirm_site_scripts
};

struct ConfirmSiteCase {
    const char* name{};
    oa::test::Ref sample{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint32_t game_cursor{};
    int32_t game_sounds{};
    uint8_t game_refused[13]{};
    uint8_t game_accepted[10]{};
    oa::test::Ref game_types{};
    uint16_t game_product{};
    oa::test::Ref unit_defp{};
    uint32_t unit_flags{};
    uint32_t defs_builder{};
    int16_t defs_width{};
    int16_t defs_depth{};
    oa::test::Ref prefs_controls{};
    uint8_t controls_enabled{};
    uint32_t mouse_keys{};
    oa::test::Ref scripts_reserve{};
    oa::test::Ref scripts_build{};
    uint8_t scripts_name[12]{};
    oa::test::Ref match{};
    oa::test::Ref settings{};
    oa::test::Ref first_kind{};
    oa::test::Ref last_kind{};
    int32_t result{};
    /// Index into confirm_site_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into confirm_site_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ConfirmSiteCalled : uint8_t {
    confirm_site_calls_lock,
    confirm_site_calls_enter,
    confirm_site_calls_leave,
    confirm_site_calls_show,
    confirm_site_calls_issue,
    confirm_site_calls_play
};

using ConfirmSiteCall = oa::test::Call<ConfirmSiteCalled, 10>;

inline const auto& confirm_site_cases = reference_file.cases<ConfirmSiteCase, 10>("confirm_site");
inline const auto& confirm_site_changes = reference_file.changes<8>("confirm_site");
inline const auto& confirm_site_calls =
    reference_file.calls<ConfirmSiteCalled, 10, 16>("confirm_site");

/// Verifies the order and arguments of the desktop, builder and sound calls.
struct SiteReplay {
    const ConfirmSiteCase& sample;
    std::span<const ConfirmSiteCall> calls;
    KingdomsUnit builder{};
    KingdomsUnitDef types[2]{};
    KingdomsGame game{};

    static SiteReplay& from(void* context) { return *static_cast<SiteReplay*>(context); }

    const ConfirmSiteCall& take(ConfirmSiteCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty()) {
            static constexpr ConfirmSiteCall missing{};
            return missing;
        }
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    DesktopHooks cursor() {
        DesktopHooks hooks{};
        hooks.context = this;
        hooks.gui_lock = [](void* ctx) {
            return static_cast<oa_ref32>(from(ctx).take(confirm_site_calls_lock).result.offset);
        };
        hooks.enter = [](void* ctx, oa_ref32 lock) {
            OA_CHECK(lock == from(ctx).take(confirm_site_calls_enter).arguments[0].offset);
        };
        hooks.leave = [](void* ctx, oa_ref32 lock) {
            OA_CHECK(lock == from(ctx).take(confirm_site_calls_leave).arguments[0].offset);
        };
        hooks.show_cursor = [](void* ctx, oa_ref32 value) {
            OA_CHECK(value == from(ctx).take(confirm_site_calls_show).arguments[0].offset);
        };
        return hooks;
    }

    sim::orders::VtolBuildHooks orders() {
        sim::orders::VtolBuildHooks hooks{};
        hooks.context = this;
        hooks.seat_units = [](void* ctx, const KingdomsPlayer& player) {
            auto& f = from(ctx);
            OA_CHECK(&player == &f.game.players[0]);
            return sim::map::UnitWindow{&f.builder, &f.builder};
        };
        hooks.unit_definition = [](void* ctx, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
            auto& f = from(ctx);
            OA_CHECK(&unit == &f.builder);
            return &f.types[0];
        };
        hooks.find_named_index = [](void* ctx, const char* name) -> uint8_t {
            const auto& row = from(ctx).sample;
            OA_CHECK(std::strcmp(name, reinterpret_cast<const char*>(row.scripts_name)) == 0);
            return 1;
        };
        hooks.issue_mobile = [](void* ctx, const sim::orders::IssueCall& issue) {
            auto& f = from(ctx);
            const auto& call = f.take(confirm_site_calls_issue);
            const auto& args = call.arguments;
            OA_CHECK(call.argument_count == 10);
            OA_CHECK(issue.index == 1 && issue.select_wide == args[1].offset);
            OA_CHECK(issue.select_bit == args[2].offset);
            OA_CHECK(args[3].buffer == confirm_site_unit && issue.unit == &f.builder);
            OA_CHECK(issue.zero == args[4].offset);
            OA_CHECK(args[5].buffer == -2 && issue.position != nullptr);
            if (issue.position)
                OA_CHECK(
                    issue.position->x == 0 && issue.position->y == 0 && issue.position->z == 0
                );
            OA_CHECK(issue.order_def == args[6].offset && issue.priority == args[7].offset);
            OA_CHECK(issue.argument == args[8].offset && issue.one == args[9].offset);
            return static_cast<uint8_t>(call.result.offset);
        };
        hooks.play_build_sound =
            [](void* ctx, const char* name, int32_t group, int32_t repeat, int32_t volume) {
                auto& f = from(ctx);
                const auto& call = f.take(confirm_site_calls_play);
                const auto index = call.arguments[0].offset;
                OA_CHECK(call.argument_count == 4 && index >= 0 && index < f.game.sound_count);
                if (index >= 0 && index < f.game.sound_count)
                    OA_CHECK(std::strcmp(name, f.game.sound_key[index]) == 0);
                OA_CHECK(group == call.arguments[1].offset);
                OA_CHECK(repeat == call.arguments[2].offset);
                OA_CHECK(volume == call.arguments[3].offset);
            };
        return hooks;
    }
};

void check_build_press() {
    for (const auto& row : confirm_site_cases) {
        SiteReplay f{row, std::span(confirm_site_calls).subspan(row.first_call, row.call_count)};
        f.game.order_mode = row.game_mode;
        f.game.command_flags = row.game_flags;
        f.game.order_def = row.game_product;
        f.game.sound_count = row.game_sounds;
        std::memcpy(f.game.sound_key[0], row.game_refused, sizeof row.game_refused);
        std::memcpy(f.game.sound_key[1], row.game_accepted, sizeof row.game_accepted);
        f.builder.flags = row.unit_flags;
        f.types[0].trait_flags = row.defs_builder;
        f.types[1].footprint_x = row.defs_width;
        f.types[1].footprint_z = row.defs_depth;
        Desktop desktop{f.game, {&f.builder, 1}, {}, f.types, f.cursor()};
        std::array<oa_ref32, 22> cursors{};
        cursors[19] = row.game_cursor;
        sim::orders::OrderQueueEnv queue{};
        const sim::orders::OrderGesture gesture{.flags = row.mouse_keys};
        auto expected = std::make_unique<KingdomsGame>(f.game);
        const auto saved = f.builder;
        const bool consumed = sim_confirm_build(
            desktop, gesture, row.controls_enabled != 0, cursors, queue, f.orders()
        );
        OA_CHECK(static_cast<int32_t>(consumed) == row.result);
        OA_CHECK(f.calls.empty());
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = confirm_site_changes[row.first_change + i];
            OA_CHECK(change.buffer == confirm_site_game);
            expect_change(*expected, change);
        }
        OA_CHECK(std::memcmp(expected.get(), &f.game, sizeof f.game) == 0);
        OA_CHECK(std::memcmp(&saved, &f.builder, sizeof saved) == 0);
    }
}

void check_desktop() {
    for (const auto& row : hover_pick_cases) {
        PointerFixture fixture(row);
        fixture.units[0].flags = row.units_zero;
        fixture.units[2].flags = row.units_other;
        const auto* actual = hovered_unit(fixture.desktop);
        const auto* expected = row.result.buffer == hover_pick_units
                                   ? &fixture.units[static_cast<size_t>(row.result.offset) / 312]
                                   : nullptr;
        OA_CHECK(actual == expected);
    }
    for (const auto& row : order_reset_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->order_mode = row.game_mode;
        game->command_flags = row.game_flags;
        auto expected = std::make_unique<KingdomsGame>(*game);
        Desktop desktop{*game};
        desktop.order_object = row.game_model;
        std::vector<oa_ref32> released;
        desktop.hooks.context = &released;
        desktop.hooks.release_order = [](void* p, oa_ref32 id) {
            static_cast<std::vector<oa_ref32>*>(p)->push_back(id);
        };
        reset_order(desktop);
        OA_CHECK(released.size() == row.call_count);
        for (size_t i = 0; i < row.call_count && i < released.size(); ++i)
            OA_CHECK(released[i] == order_reset_calls[row.first_call + i].arguments[0].offset);
        auto model = row.game_model;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            auto change = order_reset_changes[row.first_change + i];
            constexpr size_t model_start = offsetof(KingdomsGame, command_flags) - sizeof(oa_ref32);
            if (change.offset >= model_start && change.offset < model_start + sizeof(oa_ref32)) {
                change.offset -= model_start;
                expect_change(model, change);
            } else
                expect_change(*expected, change);
        }
        OA_CHECK(desktop.order_object == model);
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
    }
    for (const auto& row : root_reset_cases) {
        auto calls = std::span(root_reset_calls).subspan(row.first_call, row.call_count);
        PanelFixture panel(calls);
        ui_hud_query_desktop_root(panel.hooks);
        panel.check(calls);
    }
    for (const auto& row : click_unit_cases) {
        PointerFixture f(row);
        f.game.local_seat = row.game_seat;
        f.game.hot_index = static_cast<int32_t>(row.game_count);
        f.visible[0] = row.ids_id;
        f.mouse.flags = row.mouse_keys;
        auto& unit = f.units[1];
        unit.seat_byte = row.units_seat;
        unit.build_remaining = std::bit_cast<float>(row.units_build);
        unit.occupy_follow = row.units_hold;
        if (row.units_carrier.buffer == click_unit_units)
            unit.carrier =
                PointerFixture::pool_base + static_cast<uint32_t>(row.units_carrier.offset);
        f.units[2].flags = row.units_other;
        unit.def = 1;
        f.definitions[1].sound_class = 17;
        auto expected = f.units;
        const auto before = f.game;
        sim::orders::OrderSoundHooks sound;
        sound.context = &f;
        sound.play_named_sound =
            [](void* p, int32_t id, const char* cue, int32_t mode, int32_t volume) {
                auto& fixture = *static_cast<PointerFixture*>(p);
                fixture.click_calls.push_back(click_unit_calls_sound);
                fixture.cue = cue;
                OA_CHECK(id == 17 && mode == 7 && volume == 127);
                constexpr uint32_t selected = 0x10;
                OA_CHECK((fixture.units[1].flags & selected) != 0);
            };
        select_hovered_unit(f.desktop, f.mouse, -1, 1, sound);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = click_unit_changes[row.first_change + i];
            OA_CHECK(change.buffer == click_unit_units);
            expect_change(expected, change);
        }
        OA_CHECK(std::memcmp(&before, &f.game, sizeof(before)) == 0);
        OA_CHECK(std::memcmp(&expected, &f.units, sizeof(expected)) == 0);
        OA_CHECK(row.call_count == f.click_calls.size());
        for (uint32_t i = 0; i < row.call_count && i < f.click_calls.size(); ++i) {
            const auto& call = click_unit_calls[row.first_call + i];
            OA_CHECK(f.click_calls[i] == call.called);
            if (call.called == click_unit_calls_sound) {
                OA_CHECK(
                    call.arguments[0].buffer == click_unit_units && call.arguments[0].offset == 312
                );
                OA_CHECK(call.arguments[1].offset == 15 && f.cue == "select");
            }
        }
    }
    for (const auto& row : right_press_cases) {
        PointerFixture f(row);
        f.game.players[0].units_begin =
            PointerFixture::pool_base + static_cast<uint32_t>(row.game_begin.offset);
        f.game.players[0].units_end =
            PointerFixture::pool_base + static_cast<uint32_t>(row.game_end.offset);
        f.game.order_mode = row.game_mode;
        f.game.command_flags = row.game_flags;
        f.mouse.flags = row.mouse_keys;
        std::array<oa_ref32, 22> cursors{};
        cursors[19] = row.game_cursor;
        const auto calls = std::span(right_press_calls).subspan(row.first_call, row.call_count);
        PanelFixture panel(calls);
        panel.hooks.record_at = f.desktop.hooks.record_at;
        f.desktop.hooks = panel.hooks;
        auto expected_game = f.game;
        auto expected_units = f.units;
        const bool handled =
            handle_right_press(f.desktop, f.mouse, row.controls_enabled != 0, cursors);
        OA_CHECK(static_cast<int32_t>(handled) == row.result);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = right_press_changes[row.first_change + i];
            if (change.buffer == right_press_game)
                expect_change(expected_game, change);
            else {
                OA_CHECK(change.buffer == right_press_units);
                expect_change(expected_units, change);
            }
        }
        OA_CHECK(std::memcmp(&expected_game, &f.game, sizeof(f.game)) == 0);
        OA_CHECK(std::memcmp(&expected_units, &f.units, sizeof(f.units)) == 0);
        panel.check(calls);
    }
}

enum CancelHudDragBuffer : int8_t { cancel_hud_drag_command, cancel_hud_drag_state };

struct CancelHudDragCase {
    uint32_t command_flags{};
    uint32_t state_held{};
    oa::test::Ref match{};
    /// Index into cancel_hud_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cancel_hud_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CancelHudDragCalled : uint8_t { cancel_hud_drag_calls_release };

inline const auto& cancel_hud_drag_cases =
    reference_file.cases<CancelHudDragCase, 7>("cancel_hud_drag");
inline const auto& cancel_hud_drag_changes = reference_file.changes<7>("cancel_hud_drag");
inline const auto& cancel_hud_drag_calls =
    reference_file.calls<CancelHudDragCalled, 1, 3>("cancel_hud_drag");

enum HudDragActiveBuffer : int8_t { hud_drag_active_game };

struct HudDragActiveCase {
    uint32_t game_flags{};
    uint32_t game_click{};
    int32_t game_x0{};
    int32_t game_y0{};
    int32_t game_x1{};
    int32_t game_y1{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into hud_drag_active_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HudDragActiveCalled : uint8_t { hud_drag_active_calls_ticks };

inline const auto& hud_drag_active_cases =
    reference_file.cases<HudDragActiveCase, 13>("hud_drag_active");
inline const auto& hud_drag_active_calls =
    reference_file.calls<HudDragActiveCalled, 1, 12>("hud_drag_active");

enum HudLoadProgressBuffer : int8_t { hud_load_progress_load };

struct HudLoadProgressCase {
    uint8_t load_percent[9]{};
    oa::test::Ref match{};
    int32_t result{};
};

inline const auto& hud_load_progress_cases =
    reference_file.cases<HudLoadProgressCase, 15>("hud_load_progress");

enum ResetHudSizeBuffer : int8_t { reset_hud_size_size };

struct ResetHudSizeCase {
    uint32_t size_width{};
    uint32_t size_height{};
    oa::test::Ref match{};
    /// Index into reset_hud_size_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& reset_hud_size_cases =
    reference_file.cases<ResetHudSizeCase, 2>("reset_hud_size");
inline const auto& reset_hud_size_changes = reference_file.changes<12>("reset_hud_size");

enum SelectHudCursorBuffer : int8_t { select_hud_cursor_slots };

struct SelectHudCursorCase {
    uint32_t index{};
    uint32_t slots_first{};
    uint32_t slots_cancel{};
    uint32_t slots_last{};
    oa::test::Ref match{};
    /// Index into select_hud_cursor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectHudCursorCalled : uint8_t {
    select_hud_cursor_calls_lock,
    select_hud_cursor_calls_enter,
    select_hud_cursor_calls_show,
    select_hud_cursor_calls_leave
};

using SelectHudCursorCall = oa::test::Call<SelectHudCursorCalled, 1>;

inline const auto& select_hud_cursor_cases =
    reference_file.cases<SelectHudCursorCase, 4>("select_hud_cursor");
inline const auto& select_hud_cursor_calls =
    reference_file.calls<SelectHudCursorCalled, 1, 20>("select_hud_cursor");

enum SetHudBoundsBuffer : int8_t {
    set_hud_bounds_bounds,
    set_hud_bounds_settings,
    set_hud_bounds_display
};

struct SetHudBoundsCase {
    uint32_t bounds_left{};
    uint32_t bounds_top{};
    uint32_t bounds_right{};
    uint32_t bounds_bottom{};
    uint32_t bounds_width{};
    uint32_t bounds_height{};
    oa::test::Ref settings_display{};
    uint32_t display_width{};
    uint32_t display_height{};
    oa::test::Ref match{};
    oa::test::Ref configuration{};
    /// Index into set_hud_bounds_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_hud_bounds_cases =
    reference_file.cases<SetHudBoundsCase, 5>("set_hud_bounds");
inline const auto& set_hud_bounds_changes = reference_file.changes<66>("set_hud_bounds");

/// Checks every pixel dimension, including unchanged bytes of partial writes.
template <std::size_t N, class Case, class Change>
void check_view_words(
    const Case& item,
    const Change* changes,
    int8_t buffer,
    std::array<uint32_t, N> before,
    std::array<uint32_t, N> after
) {
    auto expected = std::bit_cast<std::array<uint8_t, N * 4>>(before);
    for (const auto& change : std::span(changes + item.first_change, item.change_count)) {
        OA_CHECK(change.buffer == buffer);
        expected[change.offset] = change.value;
    }
    OA_CHECK((after == std::bit_cast<std::array<uint32_t, N>>(expected)));
}

// clang-format off
enum FieldDragBuffer : int8_t { field_drag_game, field_drag_panel };

struct FieldDragCase {
    const char* name{};
    oa::test::Ref game_desktop{};
    uint32_t game_keys{};
    uint32_t game_msg{};
    int32_t game_start[3]{};
    int32_t game_stop[3]{};
    int32_t game_point[3]{};
    uint32_t game_clock{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    oa::test::Ref match{};
    /// Index into field_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into field_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FieldDragCalled : uint8_t { field_drag_calls_refresh, field_drag_calls_pick, field_drag_calls_hover, field_drag_calls_left, field_drag_calls_right, field_drag_calls_clock, field_drag_calls_reset };

inline const auto& field_drag_cases = reference_file.cases<FieldDragCase, 10>("field_drag");
inline const auto& field_drag_changes = reference_file.changes<57>("field_drag");
inline const auto& field_drag_calls = reference_file.calls<FieldDragCalled, 1, 36>("field_drag");


enum FieldReleaseBuffer : int8_t { field_release_game, field_release_panel };

struct FieldReleaseCase {
    const char* name{};
    oa::test::Ref game_desktop{};
    uint32_t game_keys{};
    uint32_t game_msg{};
    int32_t game_start[3]{};
    int32_t game_stop[3]{};
    int32_t game_point[3]{};
    uint32_t game_clock{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    oa::test::Ref match{};
    /// Index into field_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into field_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FieldReleaseCalled : uint8_t { field_release_calls_refresh, field_release_calls_pick, field_release_calls_hover, field_release_calls_left, field_release_calls_right, field_release_calls_clock, field_release_calls_reset, field_release_calls_active, field_release_calls_click, field_release_calls_stored, field_release_calls_box, field_release_calls_move };

inline const auto& field_release_cases = reference_file.cases<FieldReleaseCase, 7>("field_release");
inline const auto& field_release_changes = reference_file.changes<13>("field_release");
inline const auto& field_release_calls = reference_file.calls<FieldReleaseCalled, 1, 29>("field_release");

enum RadarPressBuffer : int8_t { radar_press_game, radar_press_panel, radar_press_radar };

struct RadarPressCase {
    const char* name{};
    oa::test::Ref game_desktop{};
    uint32_t game_keys{};
    uint32_t game_msg{};
    int32_t game_start[3]{};
    int32_t game_stop[3]{};
    int32_t game_point[3]{};
    uint32_t game_clock{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    uint8_t radar_expanded{};
    oa::test::Ref match{};
    /// Index into radar_press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadarPressCalled : uint8_t { radar_press_calls_refresh, radar_press_calls_pick, radar_press_calls_hover, radar_press_calls_left, radar_press_calls_right, radar_press_calls_clock, radar_press_calls_reset, radar_press_calls_active, radar_press_calls_click, radar_press_calls_stored, radar_press_calls_box, radar_press_calls_move, radar_press_calls_map, radar_press_calls_hit };

inline const auto& radar_press_cases = reference_file.cases<RadarPressCase, 10>("radar_press");
inline const auto& radar_press_changes = reference_file.changes<1>("radar_press");
inline const auto& radar_press_calls = reference_file.calls<RadarPressCalled, 3, 54>("radar_press");

// clang-format on

/// Compares all changed game bytes and capture state when the gesture issues an action.
template <class Case, class Changes>
void check_gesture(
    const Case& row,
    const Changes& changes,
    uint32_t sample,
    bool consumed,
    bool active,
    const FieldAction* action
) {
    auto game = std::make_unique<KingdomsGame>();
    game->mouse_keys = row.game_keys;
    game->mouse_msg = row.game_msg;
    game->drag_x0 = row.game_start[0];
    game->drag_z0 = row.game_start[1];
    game->drag_y0 = row.game_start[2];
    game->drag_x1 = row.game_stop[0];
    game->drag_z1 = row.game_stop[1];
    game->drag_y1 = row.game_stop[2];
    game->point_x = row.game_point[0];
    game->point_z = row.game_point[1];
    game->point_y = row.game_point[2];
    game->click_clock = row.game_clock;
    game->order_mode = row.game_mode;
    game->command_flags = row.game_flags;
    auto expected = std::make_unique<KingdomsGame>(*game);
    for (const auto& change : std::span(changes).subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == row.match.buffer);
        std::as_writable_bytes(std::span(expected.get(), 1))[change.offset] =
            std::byte{change.value};
    }
    Desktop desktop{*game};

    struct Seen {
        KingdomsGame& game;
        const FieldAction* expected{};
        uint32_t flags{};
        uint32_t calls{};
    } seen{*game, action, row.game_flags};

    desktop.hooks.context = &seen;
    desktop.hooks.field_action = [](void* owner, FieldAction actual) {
        auto& call = *static_cast<Seen*>(owner);
        OA_CHECK(call.expected && actual == *call.expected);
        OA_CHECK((call.game.command_flags & 8u) == (call.flags & 8u));
        ++call.calls;
    };
    render_dispatch_view_input(desktop, sample, consumed, active);
    OA_CHECK(seen.calls == (action ? 1u : 0u));
    OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
}

void check_field_drag() {
    for (const auto& row : field_drag_cases) {
        uint32_t sample = 0;
        bool consumed = false;
        for (const auto& call :
             std::span(field_drag_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == field_drag_calls_clock)
                sample = static_cast<uint32_t>(call.result.offset);
            if (call.called == field_drag_calls_left || call.called == field_drag_calls_right)
                consumed = call.result.offset != 0;
        }
        check_gesture(row, field_drag_changes, sample, consumed, false, nullptr);
    }
    for (const auto& row : radar_press_cases) {
        bool consumed = false;
        const FieldAction* expected = nullptr;
        constexpr FieldAction actions[] = {FieldAction::click, FieldAction::stored};
        for (const auto& call :
             std::span(radar_press_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == radar_press_calls_left || call.called == radar_press_calls_right)
                consumed = call.result.offset != 0;
            if (call.called == radar_press_calls_click || call.called == radar_press_calls_stored) {
                OA_CHECK(call.argument_count == 1 && call.arguments[0].buffer == -2);
                expected = &actions[call.called - radar_press_calls_click];
            }
        }
        check_gesture(row, radar_press_changes, 0, consumed, false, expected);
    }
    for (const auto& row : field_release_cases) {
        bool active = false;
        const FieldAction* expected = nullptr;
        constexpr FieldAction actions[] = {
            FieldAction::click, FieldAction::stored, FieldAction::box, FieldAction::move
        };
        for (const auto& call :
             std::span(field_release_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == field_release_calls_active)
                active = call.result.offset != 0;
            if (call.called >= field_release_calls_click) {
                OA_CHECK(call.argument_count == 1 && call.arguments[0].buffer == -2);
                expected = &actions[call.called - field_release_calls_click];
            }
        }
        check_gesture(row, field_release_changes, 0, false, active, expected);
    }
}

/// A press on the full map starts a drag, as on the playfield. One on the small radar acts at once.
void check_full_map_drag() {
    constexpr uint32_t over_radar = 5, held = 8, over_field = 2;
    constexpr uint32_t left_down = 0x201, left_up = 0x202, motion = 0x200, left = 1;

    struct Sent {
        std::vector<FieldAction> actions{};
    } sent{};

    auto game = std::make_unique<KingdomsGame>();
    Desktop desktop{*game};
    desktop.hooks.context = &sent;
    desktop.hooks.field_action = [](void* context, FieldAction action) {
        static_cast<Sent*>(context)->actions.push_back(action);
    };
    const auto send = [&](uint32_t message, uint32_t keys, int32_t place, bool dragging) {
        game->mouse_msg = message;
        game->mouse_keys = keys;
        game->point_x = game->point_y = place;
        render_dispatch_view_input(desktop, 7, false, dragging);
    };
    const auto gesture = [&](bool dragging) {
        game->command_flags = over_radar;
        sent.actions.clear();
        send(left_down, left, 100, false);
        const auto pressed = sent.actions;
        send(motion, left, 900, dragging);
        send(left_up, 0, 900, dragging);
        return pressed;
    };

    OA_CHECK(gesture(true) == std::vector{FieldAction::click});
    OA_CHECK(sent.actions == std::vector{FieldAction::click});

    desktop.full_map = true;
    OA_CHECK(gesture(true).empty());
    OA_CHECK(sent.actions == std::vector{FieldAction::box});
    OA_CHECK(game->drag_x0 == 100 && game->drag_y0 == 100);
    OA_CHECK(game->drag_x1 == 900 && game->drag_y1 == 900);
    OA_CHECK((game->command_flags & (held | over_field)) == 0);
    OA_CHECK(gesture(false).empty());
    OA_CHECK(sent.actions == std::vector{FieldAction::click});

    // A press that a command took starts nothing there either.
    game->command_flags = over_radar;
    sent.actions.clear();
    game->mouse_msg = left_down;
    game->mouse_keys = left;
    render_dispatch_view_input(desktop, 7, true, false);
    OA_CHECK(sent.actions.empty() && (game->command_flags & held) == 0);
}

void check_hud_dimensions() {
    for (const auto& item : reset_hud_size_cases) {
        HudSize size{item.size_width, item.size_height};
        reset_hud_size(size);
        check_view_words<2>(
            item,
            reset_hud_size_changes,
            reset_hud_size_size,
            {item.size_width, item.size_height},
            {size.width, size.height}
        );
    }
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    for (const auto& item : set_hud_bounds_cases) {
        oa::kingdoms::present::core::PictureRect bounds{
            static_cast<int32_t>(item.bounds_left),
            static_cast<int32_t>(item.bounds_top),
            static_cast<int32_t>(item.bounds_right),
            static_cast<int32_t>(item.bounds_bottom)
        };
        game->map_x = std::bit_cast<float>(item.bounds_width);
        game->map_y = std::bit_cast<float>(item.bounds_height);
        set_hud_bounds(*game, bounds, item.display_width, item.display_height);
        const float width = game->map_x;
        const float height = game->map_y;
        check_view_words<6>(
            item,
            set_hud_bounds_changes,
            set_hud_bounds_bounds,
            {item.bounds_left,
             item.bounds_top,
             item.bounds_right,
             item.bounds_bottom,
             item.bounds_width,
             item.bounds_height},
            {static_cast<uint32_t>(bounds.x1),
             static_cast<uint32_t>(bounds.y1),
             static_cast<uint32_t>(bounds.x2),
             static_cast<uint32_t>(bounds.y2),
             std::bit_cast<uint32_t>(width),
             std::bit_cast<uint32_t>(height)}
        );
    }
    for (const auto& item : hud_load_progress_cases) {
        const auto& [download, textures, setup, map, terrain, data, units, features, movement] =
            item.load_percent;
        game->start_percent = download;
        game->load_percent = setup;
        const HudLoadStages stages{map, terrain, data, units, features, movement};
        OA_CHECK(hud_load_progress(*game, textures, stages) == item.result);
    }
}

void check_hud_drag() {
    using oa::kingdoms::KingdomsGame;
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& item : hud_drag_active_cases) {
        game->command_flags = item.game_flags;
        game->click_clock = item.game_click;
        game->drag_x0 = item.game_x0;
        game->drag_y0 = item.game_y0;
        game->drag_x1 = item.game_x1;
        game->drag_y1 = item.game_y1;
        oa::kingdoms::media::video::DisplayTables display{};
        if (item.call_count) {
            const auto& sample = hud_drag_active_calls[item.first_call];
            OA_CHECK(sample.called == hud_drag_active_calls_ticks);
            OA_CHECK(sample.argument_count == 0);
            display.time_scale = static_cast<uint32_t>(sample.result.offset);
        }
        uint32_t samples = 0;
        oa::kingdoms::media::video::ClockHooks clock{};
        clock.context = &samples;
        clock.seconds = [](void* context) {
            ++*static_cast<uint32_t*>(context);
            return 1.0;
        };
        OA_CHECK(static_cast<uint32_t>(hud_drag_active(*game, display, clock)) == item.result);
        OA_CHECK(samples == item.call_count);
    }

    for (const auto& item : cancel_hud_drag_cases) {
        struct DragState {
            KingdomsGame& game;
            uint32_t held{};
            uint32_t calls{};
            uint32_t on_release{};
        };

        game->command_flags = item.command_flags;
        DragState state{*game, item.state_held};
        auto expected = std::make_unique<KingdomsGame>(*game);
        auto latch = std::bit_cast<std::array<uint8_t, 4>>(item.state_held);
        for (const auto& change :
             std::span(cancel_hud_drag_changes + item.first_change, item.change_count)) {
            if (change.buffer == cancel_hud_drag_state) {
                latch[change.offset] = change.value;
            } else {
                OA_CHECK(change.buffer == cancel_hud_drag_command);
                const auto offset = change.offset - static_cast<uint32_t>(item.match.offset);
                std::as_writable_bytes(std::span(expected.get(), 1))[offset] =
                    std::byte{change.value};
            }
        }
        DesktopHooks hooks{};
        hooks.context = &state;
        hooks.release_drag = [](void* context) {
            auto& drag = *static_cast<DragState*>(context);
            drag.on_release = drag.game.command_flags;
            drag.held = 0;
            ++drag.calls;
        };
        cancel_hud_drag(
            item.match.buffer == cancel_hud_drag_command ? game.get() : nullptr, state.held, hooks
        );
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
        OA_CHECK(state.calls == item.call_count);
        OA_CHECK(state.held == std::bit_cast<uint32_t>(latch));
        if (item.call_count) {
            const auto& call = cancel_hud_drag_calls[item.first_call];
            OA_CHECK(call.called == cancel_hud_drag_calls_release);
            OA_CHECK(call.argument_count == 0);
            OA_CHECK(state.on_release == expected->command_flags);
        }
    }
}

void check_hud_cursors() {
    for (const auto& item : select_hud_cursor_cases) {
        using oa::kingdoms::oa_ref32;

        struct CursorTrace {
            std::span<const SelectHudCursorCall> calls{};

            oa_ref32 take(SelectHudCursorCalled kind, uint8_t count, oa_ref32 argument = 0) {
                OA_CHECK(!calls.empty());
                if (calls.empty())
                    return {};
                const auto& call = calls.front();
                calls = calls.subspan(1);
                OA_CHECK(call.called == kind);
                OA_CHECK(call.argument_count == count);
                if (count) {
                    OA_CHECK(call.arguments[0].buffer == -1);
                    OA_CHECK(call.arguments[0].offset == argument);
                }
                return static_cast<oa_ref32>(call.result.offset);
            }
        };

        CursorTrace trace{std::span(select_hud_cursor_calls + item.first_call, item.call_count)};
        DesktopHooks hooks{};
        hooks.context = &trace;
        hooks.gui_lock = [](void* context) {
            return static_cast<CursorTrace*>(context)->take(select_hud_cursor_calls_lock, 0);
        };
        hooks.enter = [](void* context, oa_ref32 lock) {
            static_cast<CursorTrace*>(context)->take(select_hud_cursor_calls_enter, 1, lock);
        };
        hooks.show_cursor = [](void* context, oa_ref32 cursor) {
            static_cast<CursorTrace*>(context)->take(select_hud_cursor_calls_show, 1, cursor);
        };
        hooks.leave = [](void* context, oa_ref32 lock) {
            static_cast<CursorTrace*>(context)->take(select_hud_cursor_calls_leave, 1, lock);
        };
        std::array<oa_ref32, 22> slots{};
        slots.front() = item.slots_first;
        slots[19] = item.slots_cancel;
        slots.back() = item.slots_last;
        select_hud_cursor(hooks, slots, item.index);
        OA_CHECK(trace.calls.empty());
    }
}

void check_viewport() {
    check_hud_dimensions();
    check_field_drag();
    check_full_map_drag();
    check_hud_drag();
    check_hud_cursors();
}

enum UnitListedBuffer : int8_t {
    unit_listed_match,
    unit_listed_pool,
    unit_listed_list,
    unit_listed_defs
};

struct UnitListedCase {
    const char* name{};
    oa::test::Ref subject{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    uint32_t result{};
};

inline const auto& unit_listed_cases = reference_file.cases<UnitListedCase, 4>("unit_listed");

enum SelectMatchingTypesBuffer : int8_t {
    select_matching_types_match,
    select_matching_types_pool,
    select_matching_types_list,
    select_matching_types_defs
};

struct SelectMatchingTypesCase {
    const char* name{};
    uint32_t shown{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    /// Index into select_matching_types_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_matching_types_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectMatchingTypesCalled : uint8_t { select_matching_types_calls_refresh };

inline const auto& select_matching_types_cases =
    reference_file.cases<SelectMatchingTypesCase, 6>("select_matching_types");
inline const auto& select_matching_types_changes =
    reference_file.changes<15>("select_matching_types");
inline const auto& select_matching_types_calls =
    reference_file.calls<SelectMatchingTypesCalled, 1, 6>("select_matching_types");

enum SelectTypeMaskBuffer : int8_t {
    select_type_mask_match,
    select_type_mask_pool,
    select_type_mask_list,
    select_type_mask_defs,
    select_type_mask_bits
};

struct SelectTypeMaskCase {
    const char* name{};
    oa::test::Ref mask{};
    uint32_t additive{};
    uint32_t shown{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    uint32_t bits_first{};
    uint32_t bits_last{};
    oa::test::Ref game{};
    /// Index into select_type_mask_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_type_mask_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectTypeMaskCalled : uint8_t { select_type_mask_calls_refresh };

inline const auto& select_type_mask_cases =
    reference_file.cases<SelectTypeMaskCase, 14>("select_type_mask");
inline const auto& select_type_mask_changes = reference_file.changes<38>("select_type_mask");
inline const auto& select_type_mask_calls =
    reference_file.calls<SelectTypeMaskCalled, 1, 14>("select_type_mask");

enum SelectVisibleUnitsBuffer : int8_t {
    select_visible_units_match,
    select_visible_units_pool,
    select_visible_units_list,
    select_visible_units_defs
};

struct SelectVisibleUnitsCase {
    const char* name{};
    uint32_t additive{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    /// Index into select_visible_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_visible_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectVisibleUnitsCalled : uint8_t { select_visible_units_calls_refresh };

inline const auto& select_visible_units_cases =
    reference_file.cases<SelectVisibleUnitsCase, 7>("select_visible_units");
inline const auto& select_visible_units_changes =
    reference_file.changes<21>("select_visible_units");
inline const auto& select_visible_units_calls =
    reference_file.calls<SelectVisibleUnitsCalled, 1, 4>("select_visible_units");

enum ClearCycleMarksBuffer : int8_t {
    clear_cycle_marks_match,
    clear_cycle_marks_pool,
    clear_cycle_marks_list,
    clear_cycle_marks_defs
};

struct ClearCycleMarksCase {
    const char* name{};
    oa::test::Ref match_end{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    /// Index into clear_cycle_marks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_cycle_marks_cases =
    reference_file.cases<ClearCycleMarksCase, 4>("clear_cycle_marks");
inline const auto& clear_cycle_marks_changes = reference_file.changes<7>("clear_cycle_marks");

enum NextSelectedUnitBuffer : int8_t {
    next_selected_unit_match,
    next_selected_unit_pool,
    next_selected_unit_list,
    next_selected_unit_defs
};

struct NextSelectedUnitCase {
    const char* name{};
    oa::test::Ref start{};
    uint32_t backward{};
    uint16_t match_first_id{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint16_t pool_slot4{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    oa::test::Ref result{};
};

inline const auto& next_selected_unit_cases =
    reference_file.cases<NextSelectedUnitCase, 13>("next_selected_unit");

enum MarkVisibleBuffer : int8_t {
    mark_visible_match,
    mark_visible_pool,
    mark_visible_list,
    mark_visible_defs
};

struct MarkVisibleCase {
    const char* name{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint16_t list_ids[6]{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    /// Index into mark_visible_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mark_visible_cases = reference_file.cases<MarkVisibleCase, 6>("mark_visible");
inline const auto& mark_visible_changes = reference_file.changes<6>("mark_visible");

enum CountSelectedBuffer : int8_t {
    count_selected_match,
    count_selected_pool,
    count_selected_list,
    count_selected_defs
};

struct CountSelectedCase {
    const char* name{};
    oa::test::Ref match_last{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    int32_t result{};
};

inline const auto& count_selected_cases =
    reference_file.cases<CountSelectedCase, 6>("count_selected");

enum RecallSquadBuffer : int8_t {
    recall_squad_match,
    recall_squad_pool,
    recall_squad_list,
    recall_squad_defs
};

struct RecallSquadCase {
    const char* name{};
    uint32_t squad{};
    uint32_t additive{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    uint32_t result{};
    /// Index into recall_squad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into recall_squad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RecallSquadCalled : uint8_t { recall_squad_calls_refresh };

inline const auto& recall_squad_cases = reference_file.cases<RecallSquadCase, 7>("recall_squad");
inline const auto& recall_squad_changes = reference_file.changes<32>("recall_squad");
inline const auto& recall_squad_calls =
    reference_file.calls<RecallSquadCalled, 1, 7>("recall_squad");

enum SquadHasBuilderBuffer : int8_t {
    squad_has_builder_match,
    squad_has_builder_pool,
    squad_has_builder_list,
    squad_has_builder_defs
};

struct SquadHasBuilderCase {
    const char* name{};
    uint32_t squad{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    uint32_t result{};
};

inline const auto& squad_has_builder_cases =
    reference_file.cases<SquadHasBuilderCase, 5>("squad_has_builder");

enum SquadHasArmedUnitBuffer : int8_t {
    squad_has_armed_unit_match,
    squad_has_armed_unit_pool,
    squad_has_armed_unit_list,
    squad_has_armed_unit_defs
};

struct SquadHasArmedUnitCase {
    const char* name{};
    uint32_t squad{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    uint32_t result{};
};

inline const auto& squad_has_armed_unit_cases =
    reference_file.cases<SquadHasArmedUnitCase, 5>("squad_has_armed_unit");

/// Keeps record lookups in the current test's pool while the selection is cleared.
enum CarrySelectionBuffer : int8_t { carry_selection_unit, carry_selection_parent };

struct CarrySelectionCase {
    oa::test::Ref subject{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t unit_progress{};
    uint32_t unit_follow{};
    oa::test::Ref unit_carrier{};
    uint32_t parent_flags{};
    /// Index into carry_selection_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into carry_selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CarrySelectionCalled : uint8_t { carry_selection_calls_reload };

using CarrySelectionCall = oa::test::Call<CarrySelectionCalled, 1>;

inline const auto& carry_selection_cases =
    reference_file.cases<CarrySelectionCase, 22>("carry_selection");
inline const auto& carry_selection_changes = reference_file.changes<12>("carry_selection");
inline const auto& carry_selection_calls =
    reference_file.calls<CarrySelectionCalled, 1, 12>("carry_selection");

void check_carry_selection() {
    static KingdomsGame game{};
    game.unit_array_begin = 1000;
    game.unit_array_end = 1312;
    for (const auto& c : carry_selection_cases) {
        std::array<KingdomsUnit, 2> units{};
        auto& unit = units[0];
        unit.flags = c.unit_flags;
        unit.occupy_follow = c.unit_follow;
        unit.build_remaining = std::bit_cast<float>(c.unit_progress);
        if (c.unit_carrier.buffer == carry_selection_parent)
            unit.carrier = game.unit_array_end;
        units[1].flags = c.parent_flags;
        auto expected = units;
        auto bytes = std::as_writable_bytes(std::span{expected});
        for (const auto& change :
             std::span{carry_selection_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == carry_selection_unit);
            bytes[change.offset] = std::byte{change.value};
        }

        struct Refresh {
            const KingdomsUnit& unit;
            std::span<const CarrySelectionCall> calls;
        } observed{unit, std::span{carry_selection_calls}.subspan(c.first_call, c.call_count)};

        Desktop desktop{game, units};
        desktop.hooks.context = &observed;
        desktop.hooks.refresh_selection = [](void* context) {
            auto& log = *static_cast<Refresh*>(context);
            OA_CHECK((log.unit.flags & 16u) == 0);
            OA_CHECK(!log.calls.empty());
            if (!log.calls.empty()) {
                OA_CHECK(log.calls.front().called == carry_selection_calls_reload);
                log.calls = log.calls.subspan(1);
            }
        };
        recheck_unit_selection(desktop, unit);
        OA_CHECK(observed.calls.empty());
        OA_CHECK(std::memcmp(units.data(), expected.data(), sizeof(units)) == 0);
    }
}

// clang-format off
enum SelectRosterBuffer : int8_t { select_roster_match, select_roster_pool, select_roster_list, select_roster_defs };

struct SelectRosterCase {
    const char* name{};
    oa::test::Ref match_last{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    oa::test::Ref pool_carrier{};
    uint32_t defs_traits{};
    oa::test::Ref game{};
    /// Index into select_roster_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_roster_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectRosterCalled : uint8_t { select_roster_calls_refresh };

inline const auto& select_roster_cases = reference_file.cases<SelectRosterCase, 10>("select_roster");
inline const auto& select_roster_changes = reference_file.changes<31>("select_roster");
inline const auto& select_roster_calls = reference_file.calls<SelectRosterCalled, 1, 10>("select_roster");

// clang-format on

struct SelectionFixture {
    static constexpr uint32_t base = 1000;
    static inline KingdomsUnit* active_pool{};
    KingdomsGame game{};
    std::array<KingdomsUnit, 5> units{};
    std::array<KingdomsUnitDef, 2> definitions{};
    uint16_t visible[6] = {0, 7, 3, 2, 4, 1};
    uint32_t refreshes{};
    Desktop desktop{game, units, visible, definitions, {}};
    KingdomsGame expected_game{};
    std::array<KingdomsUnit, 5> expected_units{};

    explicit SelectionFixture(const auto& row) {
        game.local_seat = 2;
        game.unit_array_begin = base;
        game.unit_array_end = base + 1248;
        game.players[2].units_begin = base + 312;
        game.players[2].units_end = base + 1248;
        if constexpr (requires { row.match_end; })
            game.unit_array_end =
                row.match_end.buffer < 0 ? 0 : base + static_cast<uint32_t>(row.match_end.offset);
        if constexpr (requires { row.match_last; })
            game.players[2].units_end = base + static_cast<uint32_t>(row.match_last.offset);
        game.hot_index = row.match_count;
        game.order_mode = 2;
        game.command_flags = 0x47;
        definitions[0].trait_flags = row.defs_traits;
        for (uint16_t slot = 0; slot < 5; ++slot) {
            auto& unit = units[slot];
            unit.type_index = slot == 4 ? 31 : 511;
            unit.slot_index = slot;
            unit.squad_index = slot > 1 ? 77 : 8;
            unit.def = slot == 2 ? 0 : 1;
            unit.seat_byte = 2;
        }
        if constexpr (requires { row.list_ids; })
            std::memcpy(visible, row.list_ids, sizeof(visible));
        if constexpr (requires { row.pool_slot4; })
            units[4].slot_index = row.pool_slot4;
        units[0].flags = 0x10000f0;
        units[1].flags = row.pool_flags1;
        units[2].flags = row.pool_flags2;
        units[3].flags = row.pool_flags3;
        units[4].flags = row.pool_flags4;
        units[3].seat_byte = row.pool_seat3;
        units[3].build_remaining = std::bit_cast<float>(row.pool_remain);
        units[3].occupy_follow = row.pool_busy;
        if (row.pool_carrier.buffer >= 0)
            units[3].carrier = base + static_cast<uint32_t>(row.pool_carrier.offset);
        active_pool = units.data();
        desktop.hooks.record_at = [](oa_ref32 address) -> void* {
            return active_pool + (address - base) / 312;
        };
        desktop.hooks.context = this;
        desktop.hooks.refresh_selection = [](void* context) {
            auto& self = *static_cast<SelectionFixture*>(context);
            OA_CHECK(self.game.order_mode == 1);
            OA_CHECK(self.game.command_flags == 7);
            ++self.refreshes;
        };
        expected_game = game;
        expected_units = units;
    }

    ~SelectionFixture() { active_pool = nullptr; }

    KingdomsUnit* pointer(const auto& ref) {
        if (ref.buffer < 0)
            return nullptr;
        OA_CHECK(ref.buffer == 1);
        return &units[static_cast<size_t>(ref.offset) / 312];
    }

    void check_changes(const auto& row, const auto& changes) {
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            OA_CHECK(change.buffer == 0 || change.buffer == 1);
            auto* bytes = change.buffer == 0 ? reinterpret_cast<uint8_t*>(&expected_game)
                                             : reinterpret_cast<uint8_t*>(&expected_units);
            bytes[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(&game, &expected_game, sizeof(game)) == 0);
        OA_CHECK(std::memcmp(&units, &expected_units, sizeof(units)) == 0);
    }

    void check_display(const auto& row, const auto& changes, const auto& calls, auto refresh) {
        check_changes(row, changes);
        OA_CHECK(refreshes == row.call_count);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls[row.first_call + i];
            OA_CHECK(call.called == refresh);
            OA_CHECK(call.argument_count == 0);
        }
    }
};

void check_selection_storage();

void check_selection() {
    OA_CHECK(selection_type_count == 512);
    {
        SelectionFixture fixture(next_selected_unit_cases[0]);
        fixture.desktop.units = fixture.desktop.units.first(1);
        fixture.game.hover_unit = 1;
        OA_CHECK(hovered_unit(fixture.desktop) == nullptr);
    }
    check_selection_storage();
    for (const auto& row : unit_listed_cases) {
        SelectionFixture f(row);
        const bool listed = unit_listed(f.desktop, *f.pointer(row.subject));
        OA_CHECK(static_cast<uint32_t>(listed) == row.result);
    }
    for (const auto& row : select_roster_cases) {
        SelectionFixture f(row);
        SelectionFixture slots(row);
        slots.desktop.seat_slots = true;
        auto& seat = slots.game.players[slots.game.local_seat];
        const auto index = [&](uint32_t address) {
            return static_cast<uint32_t>(
                (address - slots.game.unit_array_begin) / sizeof(KingdomsUnit)
            );
        };
        seat.units_begin = index(seat.units_begin);
        seat.units_end = index(seat.units_end);
        auto& expected_seat = slots.expected_game.players[slots.game.local_seat];
        expected_seat.units_begin = index(expected_seat.units_begin);
        expected_seat.units_end = index(expected_seat.units_end);
        select_all_units(slots.desktop);
        slots.check_display(
            row, select_roster_changes, select_roster_calls, select_roster_calls_refresh
        );
        select_all_units(f.desktop);
        f.check_display(
            row, select_roster_changes, select_roster_calls, select_roster_calls_refresh
        );
    }
    for (const auto& row : select_matching_types_cases) {
        SelectionFixture f(row);
        select_matching_types(f.desktop, row.shown != 0);
        f.check_display(
            row,
            select_matching_types_changes,
            select_matching_types_calls,
            select_matching_types_calls_refresh
        );
    }
    for (const auto& row : select_type_mask_cases) {
        SelectionFixture f(row);
        std::array<uint32_t, 16> mask{};
        mask[0] = row.bits_first;
        mask[15] = row.bits_last;
        const auto before = mask;
        select_type_mask(f.desktop, mask, row.additive != 0, row.shown != 0);
        OA_CHECK(mask == before);
        f.check_display(
            row, select_type_mask_changes, select_type_mask_calls, select_type_mask_calls_refresh
        );
    }
    for (const auto& row : select_visible_units_cases) {
        SelectionFixture f(row);
        select_visible_units(f.desktop, row.additive != 0);
        f.check_display(
            row,
            select_visible_units_changes,
            select_visible_units_calls,
            select_visible_units_calls_refresh
        );
    }
    for (const auto& row : clear_cycle_marks_cases) {
        SelectionFixture f(row);
        clear_cycle_marks(f.desktop);
        f.check_changes(row, clear_cycle_marks_changes);
    }
    for (const auto& row : next_selected_unit_cases) {
        SelectionFixture f(row);
        OA_CHECK(
            next_selected_unit(
                f.desktop, row.match_first_id, 4, f.pointer(row.start), row.backward != 0
            ) == f.pointer(row.result)
        );
    }
    for (const auto& row : mark_visible_cases) {
        SelectionFixture f(row);
        mark_visible(f.desktop);
        f.check_changes(row, mark_visible_changes);
    }
    for (const auto& row : count_selected_cases) {
        SelectionFixture f(row);
        OA_CHECK(count_selected(f.desktop) == row.result);
    }
    for (const auto& row : recall_squad_cases) {
        SelectionFixture f(row);
        const bool recalled = recall_squad(f.desktop, row.squad, row.additive != 0);
        OA_CHECK(static_cast<uint32_t>(recalled) == row.result);
        f.check_display(row, recall_squad_changes, recall_squad_calls, recall_squad_calls_refresh);
    }
    for (const auto& row : squad_has_builder_cases) {
        SelectionFixture f(row);
        OA_CHECK(static_cast<uint32_t>(squad_has_builder(f.desktop, row.squad)) == row.result);
    }
    for (const auto& row : squad_has_armed_unit_cases) {
        SelectionFixture f(row);
        OA_CHECK(static_cast<uint32_t>(squad_has_armed_unit(f.desktop, row.squad)) == row.result);
    }
}

/// Checks the match owner's bounds contract separately from legal selections.
/// The idle cycle selects one idle builder after another, comes round, and
/// leaves the selection alone when there is none. Buildings have their own.
void check_idle_cycle() {
    SelectionFixture fixture(squad_has_builder_cases[0]);
    constexpr uint32_t ready = OA_KINGDOMS_UNIT_ALIVE | sim::core::walk::selectable_mark;
    fixture.definitions[1].trait_flags = OA_KINGDOMS_TRAIT_BUILDER;
    for (auto& unit : fixture.units) {
        unit.flags = ready;
        unit.def = 1;
        unit.build_remaining = 0;
        unit.occupy_follow = 0;
        unit.carrier = 0;
    }
    // Slots 1 to 4 are the player's. The third stands under orders, the fourth is a building.
    fixture.units[2].flags |= sim::core::walk::selected_mark;
    fixture.units[4].flags |= OA_KINGDOMS_UNIT_STRUCTURE;
    IdleWalk cycle{};
    cycle.idle = [](void*, const KingdomsUnit& unit) { return unit.slot_index != 3; };
    const auto next = [&](uint16_t after) {
        const auto* unit = select_next_idle(fixture.desktop, cycle, after);
        if (unit != nullptr)
            OA_CHECK(count_selected(fixture.desktop) == 1);
        return unit == nullptr ? 0 : unit->slot_index;
    };
    OA_CHECK(next(0) == 1);
    OA_CHECK(next(1) == 2);
    OA_CHECK(next(2) == 1);
    cycle.buildings = true;
    OA_CHECK(next(0) == 4);
    cycle.idle = [](void*, const KingdomsUnit&) { return false; };
    OA_CHECK(next(0) == 0);
    OA_CHECK((fixture.units[4].flags & sim::core::walk::selected_mark) != 0);
}

void check_selection_storage() {
    enum class Fault { seat, pool, definitions };
    for (const auto fault : {Fault::seat, Fault::pool, Fault::definitions}) {
        oa::test::expect_abort_with(
            fault == Fault::seat   ? "not implemented: local seat"
            : fault == Fault::pool ? "not implemented: local unit range"
                                   : "not implemented: unit definition",
            [&] {
                SelectionFixture fixture(squad_has_builder_cases[0]);
                if (fault == Fault::seat) {
                    fixture.game.local_seat = 11;
                    (void)count_selected(fixture.desktop);
                } else if (fault == Fault::pool) {
                    fixture.desktop.units = fixture.desktop.units.first(4);
                    (void)count_selected(fixture.desktop);
                } else {
                    fixture.desktop.definitions = fixture.desktop.definitions.first(1);
                    fixture.units[2].def = 1;
                    (void)squad_has_builder(fixture.desktop, 77);
                }
            }
        );
    }
}

} // namespace

int main() {
    check_desktop();
    check_build_press();
    check_viewport();
    check_selection();
    check_idle_cycle();
    check_carry_selection();
    return oa::test::check_exit_status();
}
