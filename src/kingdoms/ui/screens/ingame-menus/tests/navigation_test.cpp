// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle menu choices and the installed controls through the headless desktop.
#include "oa/kingdoms/ui/screens_ingame_menus.hpp"

#include "battle_fixture.hpp"
#include "saved_bank.hpp"
#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/engine_settings/menu_places.hpp"
#include "oa/ui/settings/settings.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace oa::kingdoms::ui::screens_ingame_menus;
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace std::string_view_literals;
namespace battle = oa::kingdoms::ui::ingame_menus;
using D = Destination;

// Reference cases, generated: set hxxrxvmpnn, 10 cases. Do not edit by hand.
enum PauseActionBuffer : int8_t {
    pause_action_dialog,
    pause_action_click,
    pause_action_button,
    pause_action_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PauseActionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PauseActionCase {
    const char* name{};
    PauseActionRef target{};
    PauseActionRef event{};
    PauseActionRef click_source{};
    PauseActionRef button_caption{};
    /// Index into pause_action_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pause_action_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PauseActionCase pause_action_cases[] = {
    {"Control",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     0,
     0,
     0,
     2},
    {"Diplomacy",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     0,
     0,
     2,
     2},
    {"LoadGame",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     0,
     0,
     4,
     1},
    {"SaveGame",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     0,
     0,
     5,
     1},
    {"Options",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     0,
     0,
     6,
     2},
    {"GameInfo",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     0,
     0,
     8,
     1},
    {"Exit",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     0,
     0,
     9,
     2},
    {"Resume",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     0,
     1,
     11,
     1},
    {"HelpText",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     1,
     0,
     12,
     0},
    {"resume",
     {pause_action_dialog, 0},
     {pause_action_click, 0},
     {pause_action_button, 0},
     {pause_action_label, 0},
     1,
     0,
     12,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PauseActionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PauseActionChange pause_action_changes[] = {
    {pause_action_dialog, 23, 0x01},
};

enum PauseActionCalled : uint8_t {
    pause_action_calls_allocate,
    pause_action_calls_control,
    pause_action_calls_diplomacy,
    pause_action_calls_choose_save,
    pause_action_calls_options,
    pause_action_calls_information,
    pause_action_calls_exit,
    pause_action_calls_resume
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PauseActionCall {
    PauseActionCalled called{};
    uint8_t argument_count{};
    PauseActionRef arguments[1]{};
    PauseActionRef result{};
};

inline constexpr PauseActionCall pause_action_calls[] = {
    {pause_action_calls_allocate, 1, {{-1, 166}}, {-1, 87}},
    {pause_action_calls_control, 1, {{-1, 87}}, {-1, 0}},
    {pause_action_calls_allocate, 1, {{-1, 180}}, {-1, 87}},
    {pause_action_calls_diplomacy, 1, {{-1, 87}}, {-1, 0}},
    {pause_action_calls_choose_save, 1, {{-1, 1}}, {-1, 0}},
    {pause_action_calls_choose_save, 1, {{-1, 0}}, {-1, 0}},
    {pause_action_calls_allocate, 1, {{-1, 193}}, {-1, 87}},
    {pause_action_calls_options, 1, {{-1, 87}}, {-1, 0}},
    {pause_action_calls_information, 0, {}, {-1, 0}},
    {pause_action_calls_allocate, 1, {{-1, 165}}, {-1, 87}},
    {pause_action_calls_exit, 1, {{-1, 87}}, {-1, 0}},
    {pause_action_calls_resume, 0, {}, {-1, 0}},
};

// End of reference cases hxxrxvmpnn.
// Reference cases, generated: set rgmwswrxgv, 8 cases. Do not edit by hand.
enum ExitActionBuffer : int8_t {
    exit_action_dialog,
    exit_action_click,
    exit_action_button,
    exit_action_label,
    exit_action_game,
    exit_action_panel,
    exit_action_session
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExitActionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExitActionCase {
    const char* name{};
    ExitActionRef target{};
    ExitActionRef event{};
    uint32_t dialog_held{};
    ExitActionRef click_source{};
    ExitActionRef button_caption{};
    uint16_t game_link_flags{};
    uint8_t game_restart{};
    uint8_t session_side{};
    uint8_t session_active{};
    int32_t session_kind{};
    uint32_t session_token{};
    ExitActionRef battle{};
    uint32_t online{};
    ExitActionRef service{};
    uint32_t service_flags{};
    bool online_written{};
    uint32_t online_after{};
    bool service_flags_written{};
    uint32_t service_flags_after{};
    /// Index into exit_action_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into exit_action_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ExitActionCase exit_action_cases[] = {
    {"ExitToWindows",
     {exit_action_dialog, 0},
     {exit_action_click, 0},
     9u,
     {exit_action_button, 0},
     {exit_action_label, 0},
     42321u,
     0u,
     0u,
     0u,
     0,
     0u,
     {exit_action_game, 0},
     0u,
     {exit_action_session, 0},
     0u,
     false,
     0,
     false,
     0,
     0,
     3,
     0,
     5},
    {"ExitToMainMenu",
     {exit_action_dialog, 0},
     {exit_action_click, 0},
     9u,
     {exit_action_button, 0},
     {exit_action_label, 0},
     42321u,
     0u,
     0u,
     0u,
     0,
     0u,
     {exit_action_game, 0},
     0u,
     {exit_action_session, 0},
     0u,
     false,
     0,
     false,
     0,
     3,
     3,
     5,
     8},
    {"Cancel",
     {exit_action_dialog, 0},
     {exit_action_click, 0},
     9u,
     {exit_action_button, 0},
     {exit_action_label, 0},
     42321u,
     0u,
     0u,
     0u,
     0,
     0u,
     {exit_action_game, 0},
     0u,
     {exit_action_session, 0},
     0u,
     false,
     0,
     false,
     0,
     6,
     1,
     13,
     0},
    {"Restart",
     {exit_action_dialog, 0},
     {exit_action_click, 0},
     9u,
     {exit_action_button, 0},
     {exit_action_label, 0},
     42321u,
     0u,
     0u,
     0u,
     0,
     0u,
     {exit_action_game, 0},
     0u,
     {exit_action_session, 0},
     0u,
     false,
     0,
     false,
     0,
     7,
     2,
     13,
     2},
    {"HelpText",
     {exit_action_dialog, 0},
     {exit_action_click, 0},
     9u,
     {exit_action_button, 0},
     {exit_action_label, 0},
     42321u,
     0u,
     0u,
     0u,
     0,
     0u,
     {exit_action_game, 0},
     0u,
     {exit_action_session, 0},
     0u,
     false,
     0,
     false,
     0,
     9,
     0,
     15,
     0},
    {"ExitToMainMenu",
     {exit_action_dialog, 0},
     {exit_action_click, 0},
     9u,
     {exit_action_button, 0},
     {exit_action_label, 0},
     42321u,
     0u,
     7u,
     1u,
     3,
     99u,
     {exit_action_game, 0},
     1u,
     {exit_action_session, 0},
     0u,
     false,
     0,
     false,
     0,
     9,
     4,
     15,
     10},
    {"ExitToMainMenu",
     {exit_action_dialog, 0},
     {exit_action_click, 0},
     9u,
     {exit_action_button, 0},
     {exit_action_label, 0},
     42321u,
     0u,
     7u,
     1u,
     2,
     99u,
     {exit_action_game, 0},
     1u,
     {exit_action_session, 0},
     515u,
     false,
     0,
     false,
     0,
     13,
     4,
     25,
     10},
    {"ExitToMainMenu",
     {exit_action_dialog, 0},
     {exit_action_click, 0},
     9u,
     {exit_action_button, 0},
     {exit_action_label, 0},
     42321u,
     0u,
     7u,
     1u,
     2,
     99u,
     {exit_action_game, 0},
     1u,
     {exit_action_session, 0},
     512u,
     false,
     0,
     false,
     0,
     17,
     4,
     35,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExitActionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExitActionChange exit_action_changes[] = {
    {exit_action_dialog, 23, 0x01},   {exit_action_dialog, 161, 0x00},
    {exit_action_game, 106388, 0x53}, {exit_action_dialog, 23, 0x01},
    {exit_action_dialog, 161, 0x00},  {exit_action_game, 106388, 0x53},
    {exit_action_dialog, 23, 0x01},   {exit_action_dialog, 23, 0x01},
    {exit_action_game, 106390, 0x01}, {exit_action_dialog, 23, 0x01},
    {exit_action_dialog, 161, 0x00},  {exit_action_game, 106388, 0x53},
    {exit_action_session, 61, 0x00},  {exit_action_dialog, 23, 0x01},
    {exit_action_dialog, 161, 0x00},  {exit_action_game, 106388, 0x53},
    {exit_action_session, 61, 0x00},  {exit_action_dialog, 23, 0x01},
    {exit_action_dialog, 161, 0x00},  {exit_action_game, 106388, 0x53},
    {exit_action_session, 61, 0x00},
};

enum ExitActionCalled : uint8_t {
    exit_action_calls_hold,
    exit_action_calls_restore,
    exit_action_calls_leave,
    exit_action_calls_apply,
    exit_action_calls_allocate,
    exit_action_calls_release,
    exit_action_calls_free,
    exit_action_calls_make_menu,
    exit_action_calls_choose_skirmish,
    exit_action_calls_launched,
    exit_action_calls_prepare,
    exit_action_calls_post,
    exit_action_calls_logout,
    exit_action_calls_update,
    exit_action_calls_shields,
    exit_action_calls_war
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExitActionCall {
    ExitActionCalled called{};
    uint8_t argument_count{};
    ExitActionRef arguments[3]{};
    ExitActionRef result{};
};

inline constexpr ExitActionCall exit_action_calls[] = {
    {exit_action_calls_hold, 2, {{-2, 0}, {-1, 20}}, {-1, 0}},
    {exit_action_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_free, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_leave, 0, {}, {-1, 0}},
    {exit_action_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {exit_action_calls_hold, 2, {{-2, 0}, {-1, 20}}, {-1, 0}},
    {exit_action_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_free, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_restore, 0, {}, {-1, 0}},
    {exit_action_calls_allocate, 1, {{-1, 153}}, {exit_action_panel, 0}},
    {exit_action_calls_make_menu,
     3,
     {{exit_action_panel, 0}, {-3, 0}, {-1, 1}},
     {exit_action_panel, 0}},
    {exit_action_calls_choose_skirmish, 1, {{exit_action_panel, 0}}, {-1, 0}},
    {exit_action_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {exit_action_calls_hold, 2, {{-2, 0}, {-1, 20}}, {-1, 0}},
    {exit_action_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {exit_action_calls_hold, 2, {{-2, 0}, {-1, 20}}, {-1, 0}},
    {exit_action_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_free, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_restore, 0, {}, {-1, 0}},
    {exit_action_calls_launched, 0, {}, {-1, 1}},
    {exit_action_calls_prepare, 0, {}, {-1, 0}},
    {exit_action_calls_post, 2, {{-1, 99}, {-2, 0}}, {-1, 0}},
    {exit_action_calls_logout, 1, {{exit_action_session, 0}}, {-1, 0}},
    {exit_action_calls_update, 0, {}, {-1, 0}},
    {exit_action_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {exit_action_calls_hold, 2, {{-2, 0}, {-1, 20}}, {-1, 0}},
    {exit_action_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_free, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_restore, 0, {}, {-1, 0}},
    {exit_action_calls_launched, 0, {}, {-1, 1}},
    {exit_action_calls_prepare, 0, {}, {-1, 0}},
    {exit_action_calls_post, 2, {{-1, 99}, {-2, 0}}, {-1, 0}},
    {exit_action_calls_allocate, 1, {{-1, 288}}, {exit_action_panel, 0}},
    {exit_action_calls_shields, 2, {{exit_action_panel, 0}, {-1, 257}}, {exit_action_panel, 0}},
    {exit_action_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {exit_action_calls_hold, 2, {{-2, 0}, {-1, 20}}, {-1, 0}},
    {exit_action_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_free, 1, {{-1, 9}}, {-1, 0}},
    {exit_action_calls_restore, 0, {}, {-1, 0}},
    {exit_action_calls_launched, 0, {}, {-1, 1}},
    {exit_action_calls_prepare, 0, {}, {-1, 0}},
    {exit_action_calls_post, 2, {{-1, 99}, {-2, 0}}, {-1, 0}},
    {exit_action_calls_allocate, 1, {{-1, 537}}, {exit_action_panel, 0}},
    {exit_action_calls_war,
     3,
     {{exit_action_panel, 0}, {exit_action_session, 7}, {-1, 1}},
     {exit_action_panel, 0}},
    {exit_action_calls_apply, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases rgmwswrxgv.

/// Captures the mark alone, in menu coordinates, with its soft edges.
std::map<std::pair<int, int>, uint32_t> mark_pixels(const oa::ui::settings::Overlay& overlay) {
    std::map<std::pair<int, int>, uint32_t> pixels;
    overlay.draw(
        &pixels,
        [](void* context, int x, int y, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) {
            auto& out = *static_cast<std::map<std::pair<int, int>, uint32_t>*>(context);
            OA_CHECK(x >= 70 && x < 118 && y >= 188 && y < 236);
            out[{x, y}] =
                (uint32_t{alpha} << 24) | (uint32_t{red} << 16) | (uint32_t{green} << 8) | blue;
        }
    );
    OA_CHECK(!pixels.empty());
    return pixels;
}

void settings_marks() {
    for (auto battle : {SaveMode::campaign, SaveMode::skirmish, SaveMode::multiplayer}) {
        oa::ui::settings::Overlay overlay;
        overlay.open_menu(resource(battle, D::pause), {480, 324});
        OA_CHECK(overlay.help_text("Resume") == "Resume");
        const auto idle = mark_pixels(overlay);
        OA_CHECK(!overlay.touch(436, 220));
        OA_CHECK(overlay.hover(94, 212));
        OA_CHECK(overlay.help_text() == "Open Annihilation settings");
        const auto hover = mark_pixels(overlay);
        OA_CHECK(hover != idle);
        OA_CHECK(overlay.touch(94, 212));
        const auto pressed = mark_pixels(overlay);
        OA_CHECK(pressed != hover && pressed != idle);
        OA_CHECK(overlay.release(450, 212));
        OA_CHECK(!overlay.modal() && mark_pixels(overlay) == idle);
        OA_CHECK(overlay.touch(94, 212));
        OA_CHECK(overlay.release(94, 212));
        const auto check_settings = [&](std::string_view panel) {
            OA_CHECK(overlay.modal() && std::string_view(overlay.screen().id) == "oa_settings");
            OA_CHECK(!overlay.settings_shortcut());
            const bool shared = battle == SaveMode::multiplayer;
            const bool running =
                std::ranges::any_of(overlay.controls().items, [](const auto& item) {
                    const auto* header = std::get_if<oa::ui::kit::HeaderLook>(&item.look);
                    return header && header->note == "Shared game - still running";
                });
            OA_CHECK(running == shared);

            // At the compact dialog's own size its local points are menu points.
            const auto& controls = overlay.controls().controls;
            const auto limits = std::ranges::find(
                controls, "settings.nav.engine-limits", &oa::ui::kit::Control::name
            );
            OA_CHECK(limits != controls.end());
            if (limits != controls.end() && !limits->checked) {
                const auto rect = limits->rect;
                const int x = rect.x + rect.width / 2;
                const int y = rect.y + rect.height / 2;
                OA_CHECK(overlay.touch(x, y));
                OA_CHECK(overlay.release(x, y));
            }
            OA_CHECK(std::ranges::any_of(overlay.controls().controls, [shared](const auto& row) {
                return row.name == "settings.unit-limit" && !row.enabled && !row.focusable &&
                       row.description == (shared ? "Set by the host" : "Locked during a game");
            }));
            OA_CHECK(overlay.key(oa::ui::settings::Key::escape));
            OA_CHECK(!overlay.modal() && !overlay.switching());
            OA_CHECK(std::string_view(overlay.screen().id) == panel);
        };
        check_settings(resource(battle, D::pause));
        overlay.open_menu(resource(battle, D::exit), {480, 324});
        OA_CHECK(!overlay.key(oa::ui::settings::Key::right));
        OA_CHECK(!overlay.touch(94, 212));
        OA_CHECK(overlay.settings_shortcut());
        check_settings(resource(battle, D::exit));
    }
}

/// A step occupies its own frame, so each destination must also draw.
struct Journey {
    decltype(app::Launch::live_menus) live_menus{};
    std::optional<SaveMode> profile{};
    std::vector<screens_loadsave::SaveRequest> requests{};
    std::ostringstream steps{};
    int frame{1};
    std::vector<std::string> screens{};

    void step(std::string events, std::string id = {}) {
        if (frame > 1)
            steps << ',';
        steps << R"({"frame":)" << ++frame << R"(,"events":[)" << events << "]}";
        if (!id.empty())
            screens.push_back(id);
    }

    static std::string point(int x, int y) {
        return R"(,"x":)" + std::to_string(x) + R"(,"y":)" + std::to_string(y) + "}";
    }

    void open(int x, std::string id) {
        step(
            R"({"kind":"pointer_move")" + point(x, 300) +
                R"(,{"kind":"key_down","scancode":59,"keycode":1073741883})",
            id
        );
    }

    /// F1, the installed battle menu key: F2 is the briefing key in a battle.
    void battle_menu(int x, std::string id) {
        step(
            R"({"kind":"pointer_move")" + point(x, 300) +
                R"(,{"kind":"key_down","scancode":58,"keycode":1073741882})",
            id
        );
    }

    void click(int x, int y, std::string id = {}) {
        const auto at = point(x, y);
        step(
            R"({"kind":"pointer_move")" + at + R"(,{"kind":"finger_down")" + at +
                R"(,{"kind":"finger_up")" + at,
            id
        );
    }

    /// A press of the primary button where the pointer moves.
    void press(int x, int y, std::string id = {}) {
        const auto at = point(x, y);
        step(
            R"({"kind":"pointer_move")" + at + R"(,{"kind":"button_down")" + at +
                R"(,{"kind":"button_up")" + at,
            id
        );
    }

    /// A press and release: a second press while Escape is held is its repeat.
    void escape(std::string id) {
        step(
            R"({"kind":"key_down","scancode":41,"keycode":27},)"
            R"({"kind":"key_up","scancode":41,"keycode":27})",
            id
        );
    }

    void shortcuts(const std::string& panel) {
        const auto modifier = [](int scan, bool down) {
            return std::string(down ? R"({"kind":"key_down")" : R"({"kind":"key_up")") +
                   R"(,"scancode":)" + std::to_string(scan) + R"(,"keycode":)" +
                   std::to_string(1073741824 + scan) + "}";
        };
        const std::string comma = R"({"kind":"key_down","scancode":54,"keycode":44})";
        const auto pair = [&](int left, int right) {
            step(modifier(left, true) + "," + comma + "," + modifier(left, false), "oa_settings");
            escape(panel);
            step(comma);
            // Releasing the left key leaves the right key held across frames.
            step(modifier(right, true) + "," + modifier(left, true) + "," + modifier(left, false));
            step(comma, "oa_settings");
            escape(panel);
            step(modifier(right, false) + "," + comma);
        };
        pair(224, 228); // Control
        pair(227, 231); // Command
    }

    // Settings would appear if the previous panel kept receiving input.
    void after_handoff() {
        step(
            R"({"kind":"key_down","scancode":224,"keycode":1073742048},{"kind":"key_down","scancode":54,"keycode":44})"
        );
    }

    std::string
    run(battle::Menus* menus = nullptr,
        std::string* picture = nullptr,
        std::string_view expected_error = {}) {
        const auto folder = oa::test::make_scratch_directory("battle-menus");
        oa::kingdoms::app::Launch launch;
        launch.folder = oa::test::require_kingdoms_game_directory("battle menus");
        launch.battle_menus = menus;
        launch.live_menus = live_menus;
        screens_loadsave::SaveSession session;
        if (profile) {
            session.folder = folder;
            // In a running match the mission takes priority over the profile's preview.
            session.mode = *profile;
            session.player = "Marin";
            session.accept = [&](const auto& request) { requests.push_back(request); };
            screens_loadsave::test::write_bank(
                folder / "one.tak", "Aramon", "Terrace", "Abnar's Terrace.ota", 1
            );
            launch.saves = &session;
        }
        launch.headless = true;
        launch.skip_intro = true;
        launch.mute = true;
        if (picture)
            launch.snapshot = folder / "screen.ppm";
        launch.frame_limit = frame + 1;
        launch.input_events = folder / "actions.json";
        std::ofstream(launch.input_events) << R"({"steps":[)" << steps.str() << "]}";
        std::ostringstream report;
        auto* previous = std::cout.rdbuf(report.rdbuf());
        std::ostringstream errors;
        auto* diagnostics = std::cerr.rdbuf(errors.rdbuf());
        const int status = oa::kingdoms::app::run(launch);
        std::cerr.rdbuf(diagnostics);
        std::cout.rdbuf(previous);
        if (errors.str() != expected_error)
            std::cerr << errors.str();
        OA_CHECK(errors.str() == expected_error);
        OA_CHECK(status == (expected_error.empty() ? 0 : 1));
        if (picture) {
            std::ifstream file(launch.snapshot, std::ios::binary);
            std::ostringstream data;
            data << file.rdbuf();
            *picture = data.str();
            OA_CHECK(!picture->empty());
        }
        std::filesystem::remove_all(folder);
        std::vector<std::string> actual;
        std::istringstream lines(report.str());
        std::string line;
        while (std::getline(lines, line))
            if (line.starts_with("OA screen "))
                actual.push_back(line.substr(10));
        if (actual != screens)
            std::cerr << report.str();
        OA_CHECK(actual == screens);
        const auto first_report = report.str().find("Archives mounted: ");
        OA_CHECK(first_report != std::string::npos);
        OA_CHECK(report.str().rfind("Archives mounted: ") == first_report);
        return report.str();
    }
};

/// The battle supplies the button objects in its own desktop, with a different
/// reference for each one. The input driver still reads the installed files.
struct Match : battle::Fixture {
    battle::BattleMenu* f2{};
    battle::BattleMenu* leave{};
    frontend::screens::WindowStack stack{};
    std::array<KingdomsWindow, 11> buttons{};

    static Match& match(void* p) { return static_cast<Match&>(get(p)); }

    Match() {
        game->local_seat = 2;
        game->players[2].occupied = 1;
        game->players[2].player_info = 26;
        player.host = 1;
        const char* labels[] = {
            "Options",
            "GameInfo",
            "Exit",
            "LoadGame",
            "SaveGame",
            "Diplomacy",
            "Resume",
            "ExitToWindows",
            "ExitToMainMenu",
            "Restart",
            "Cancel"
        };
        for (uint32_t i = 0; i < buttons.size(); ++i)
            widget(50 + i, buttons[i], labels[i], "Button");
        s.widget_named = [](void* p, oa_ref32 id, const char* name) -> uint8_t {
            return get(p).names.at(id) == name;
        };
        s.load_dialog = [](void* p, KingdomsWindow& w, oa_ref32) {
            auto& f = match(p);
            if (w.calls == f.menus.f2_calls) {
                f.f2 = reinterpret_cast<battle::BattleMenu*>(&w);
                if (f.kind == 3)
                    f.children(w, {50, 51, 52, 55, 22, 56});
                else
                    f.children(w, {50, 51, 52, 53, 54, 56});
            } else if (w.calls == f.menus.exit_calls) {
                f.leave = reinterpret_cast<battle::BattleMenu*>(&w);
                if (f.kind == 3)
                    f.children(w, {57, 58, 60});
                else
                    f.children(w, {57, 58, 59, 60});
            } else {
                f.load(w);
            }
        };
        s.query_desktop = [](void* p, oa_ref32, int32_t show, int32_t hide, int32_t c, int32_t d) {
            get(p).holds.push_back({show, hide, c, d});
            return !show ? 9u : hide ? 10u : 8u;
        };
        s.window_stack = [](void* p) { return &match(p).stack; };
        s.swap_focus = [](void*, frontend::screens::WindowStack&, oa_ref32 focus) {
            OA_CHECK(focus == 0);
        };
        dialogs.open_briefing = [](void* p,
                                   frontend::screens::HelpPrefix* target,
                                   frontend::GameInformation* owner) {
            auto& f = get(p);
            OA_CHECK(f.records.at(123) == target && owner->window.calls == f.dialogs.info_calls);
            ++f.bound;
            return 123u;
        };
    }
};

/// The frontend owns the close and match flags. Observe its requests to the
/// desktop, the menu loader and the session in the order the game makes them.
struct ExitMatch : Match {
    const ExitActionCase& recording;
    frontend::screens::HelpPrefix main_panel{};
    frontend::screens::SessionView service{};
    unsigned seen{};
    bool acting{};
    int surrendered{};
    oa_ref32 held_after{};
    unsigned released_exit{}, released_pause{};

    static ExitMatch& self(void* p) { return static_cast<ExitMatch&>(Match::match(p)); }

    ExitActionCall observe(ExitActionCalled action) {
        OA_CHECK(seen < recording.call_count);
        if (seen >= recording.call_count)
            return {};
        const auto& entry = exit_action_calls[recording.first_call + seen++];
        OA_CHECK(entry.called == action);
        return entry;
    }

    explicit ExitMatch(const ExitActionCase& c) : recording(c) {
        game->link_flags = c.game_link_flags;
        game->restart = c.game_restart;
        counts.lobbied = static_cast<int32_t>(c.online);
        counts.service_flags = c.service_flags;
        counts.service = 71;
        service.side = c.session_side;
        service.active = c.session_active;
        service.kind = c.session_kind;
        service.token = c.session_token;
        for (unsigned i = 0; i < sizeof service.identity; ++i)
            service.identity[i] = static_cast<uint8_t>(i + 1);
        s.cursor.select = [](void* p, oa_ref32 cursor) {
            auto& f = self(p);
            // Each dialog loads with a busy cursor before taking its desktop hold.
            if (!f.leave || !f.leave->held)
                return;
            OA_CHECK(f.leave->held == f.recording.dialog_held);
            const auto slot = f.observe(exit_action_calls_hold).arguments[1].offset;
            OA_CHECK(cursor == f.cursors.at(static_cast<size_t>(slot)));
            f.acting = true;
        };
        s.apply_cursor = [](void* p, oa_ref32 ref) {
            auto& f = self(p);
            if (f.acting && ref == 0) {
                f.observe(exit_action_calls_apply);
                OA_CHECK(f.leave->dialog.help.window.close == 1);
                f.held_after = f.leave->held;
                f.acting = false;
            }
        };
        s.release_desktop = [](void* p, oa_ref32 ref) {
            auto& f = self(p);
            if (ref == f.recording.dialog_held) {
                ++f.released_exit;
                if (f.acting) {
                    const auto entry = f.observe(exit_action_calls_release);
                    OA_CHECK(ref == entry.arguments[0].offset);
                    OA_CHECK(f.leave->dialog.help.window.close == 0);
                }
            } else {
                OA_CHECK(ref == 8 && !f.menus.f2_open);
                ++f.released_pause;
            }
        };
        s.free_object = [](void* p, oa_ref32 ref) {
            const auto entry = self(p).observe(exit_action_calls_free);
            OA_CHECK(ref == entry.arguments[0].offset);
        };
        game->mission_object = 81;
        s.dismiss_view = [](void* p, oa_ref32 mission) {
            auto& f = self(p);
            OA_CHECK(
                mission == 81 && f.seen == 0 && f.game->link_flags == f.recording.game_link_flags
            );
            ++f.surrendered;
        };
        s.leave_windows = [](void* p) {
            OA_CHECK(self(p).surrendered == 1);
            self(p).observe(exit_action_calls_leave);
        };
        s.restore_display = [](void* p) { self(p).observe(exit_action_calls_restore); };
        s.menu_calls = 95;
        s.make_menu = [](void* p, uint32_t size) {
            auto& f = self(p);
            const auto entry = f.observe(exit_action_calls_allocate);
            OA_CHECK(size == entry.arguments[0].offset);
            return &f.main_panel;
        };
        s.load_panel = [](void* p, KingdomsWindow& w, oa_ref32) {
            auto& f = self(p);
            f.observe(exit_action_calls_make_menu);
            OA_CHECK(&w == &f.main_panel.window);
            OA_CHECK(f.paths.back() == "guis\\MainMenu1.gui");
        };
        s.choose_skirmish = [](void* p, frontend::screens::HelpPrefix& panel) {
            auto& f = self(p);
            f.observe(exit_action_calls_choose_skirmish);
            OA_CHECK(&panel == &f.main_panel);
            OA_CHECK(panel.window.calls == 95 && panel.window.enabled == 1);
        };
        s.launched_online = [](void* p) {
            return static_cast<uint8_t>(self(p).observe(exit_action_calls_launched).result.offset);
        };
        s.prepare_online_exit = [](void* p) { self(p).observe(exit_action_calls_prepare); };
        s.session = [](void* p, oa_ref32 id) -> frontend::screens::SessionView& {
            OA_CHECK(id == 71);
            return self(p).service;
        };
        s.post_identity = [](void* p, uint32_t token, const uint8_t* identity) {
            auto& f = self(p);
            const auto entry = f.observe(exit_action_calls_post);
            OA_CHECK(token == entry.arguments[0].offset);
            OA_CHECK(f.service.active == 1);
            OA_CHECK(std::equal(identity, identity + 37, f.service.identity));
        };
        s.logout = [](void* p) { self(p).observe(exit_action_calls_logout); };
        s.open_update_console = [](void* p) { self(p).observe(exit_action_calls_update); };
        s.take_bytes = [](void* p, uint32_t size) -> oa_ref32 {
            // File reads and the optional menu cursor share this allocator.
            if (size == 1)
                return 88;
            if (size == 4)
                return 0;
            const auto entry = self(p).observe(exit_action_calls_allocate);
            OA_CHECK(size == entry.arguments[0].offset);
            return 72;
        };
        s.show_shields = [](void* p, oa_ref32 ref, uint32_t word) {
            const auto entry = self(p).observe(exit_action_calls_shields);
            OA_CHECK(ref == 72 && word == entry.arguments[1].offset);
        };
        s.war_console = [](
                            void* p, oa_ref32 ref, uint8_t selected_side, uint8_t top, int32_t flag
                        ) {
            const auto entry = self(p).observe(exit_action_calls_war);
            OA_CHECK(ref == 72 && selected_side == static_cast<uint8_t>(entry.arguments[1].offset));
            OA_CHECK(top == 0 && flag == entry.arguments[2].offset);
        };
    }

    void check_effects() const {
        OA_CHECK(seen == recording.call_count && !acting);
        OA_CHECK(leave != nullptr && f2 != nullptr);
        if (!leave || !f2)
            return;
        auto expected_game = std::make_unique<KingdomsGame>();
        expected_game->link_flags = recording.game_link_flags;
        expected_game->restart = recording.game_restart;
        battle::BattleMenu expected_dialog{};
        expected_dialog.held = recording.dialog_held;
        frontend::screens::SessionView expected_service{};
        expected_service.active = recording.session_active;
        for (unsigned i = 0; i < recording.change_count; ++i) {
            const auto& change = exit_action_changes[recording.first_change + i];
            const auto patch = [&](auto& record) {
                auto bytes = std::as_writable_bytes(std::span(&record, 1));
                OA_CHECK(change.offset < bytes.size());
                if (change.offset < bytes.size())
                    bytes[change.offset] = std::byte{change.value};
            };
            if (change.buffer == exit_action_dialog)
                patch(expected_dialog);
            else if (change.buffer == exit_action_game)
                patch(*expected_game);
            else if (change.buffer == exit_action_session)
                patch(expected_service);
            else
                OA_CHECK(false);
        }
        OA_CHECK(game->link_flags == expected_game->link_flags);
        OA_CHECK(game->restart == expected_game->restart);
        OA_CHECK(service.active == expected_service.active);
        OA_CHECK(leave->dialog.help.window.close == expected_dialog.dialog.help.window.close);
        OA_CHECK(released_exit == expected_dialog.dialog.help.window.close);
        // The frontend frees the hold on departure. For Cancel and Restart
        // the dialog still owns it when the recorded handler returns.
        OA_CHECK(
            std::count(released.begin(), released.end(), recording.dialog_held) ==
            (expected_dialog.dialog.help.window.close && expected_dialog.held ? 1 : 0)
        );
        if (recording.call_count != 0)
            OA_CHECK(held_after == expected_dialog.held);
        OA_CHECK(
            leave->held == (expected_dialog.dialog.help.window.close ? 0u : expected_dialog.held)
        );
        OA_CHECK(released_pause == (recording.call_count != 0 ? 1u : 0u));
        OA_CHECK(surrendered == (recording.name == "ExitToWindows"sv ? 1 : 0));
        OA_CHECK(resumed == 0);
    }
};

void installed_exits() {
    for (const auto& c : exit_action_cases) {
        const std::string_view button = c.name;
        for (int mode : {1, 2, 3}) {
            const bool shared = mode == 3;
            if ((c.online && !shared) || (shared && button == "Restart"))
                continue;
            ExitMatch f(c);
            f.kind = mode;
            const std::string pause = shared      ? "f2menumultiplayer"
                                      : mode == 2 ? "f2menuskirmish"
                                                  : "f2menusingleplayer";
            const std::string panel = shared ? "multiplayerexitmenu" : "singleplayerexitmenu";
            Journey j;
            j.open(320, pause);
            j.click(274, 139, panel);
            if (button == "ExitToWindows") {
                j.click(shared ? 212 : 187, 160, "yesno");
                j.click(455, 202);
                j.escape({});
            } else if (button == "ExitToMainMenu") {
                j.click(shared ? 301 : 256, 160);
                j.after_handoff();
            } else if (button == "Restart") {
                j.click(325, 160);
                j.after_handoff();
            } else if (button == "Cancel") {
                // Both ways of declining must leave the same exit dialog
                // alive. Cancel then returns to the still-paused game.
                j.click(shared ? 212 : 187, 160, "yesno");
                j.click(94, 202, panel);
                j.click(shared ? 212 : 187, 160, "yesno");
                j.escape(panel);
                j.click(172, 224, pause);
            } else {
                OA_CHECK(button == "HelpText");
                j.click(255, 245);
            }
            const auto report = j.run(&f.menus);
            if (button == "ExitToWindows" || button == "Cancel")
                OA_CHECK(
                    report.find("Surrender this battle and exit to the system?") !=
                    std::string::npos
                );
            f.check_effects();
        }
    }
}

/// Compare the observed allocation, handoff and close byte with each recording.
void pause_choices(bool installed_data) {
    for (const auto& c : pause_action_cases) {
        Match f;
        std::string_view name = c.name;
        f.kind = name == "Control" || name == "Diplomacy" ? 3 : name == "SaveGame" ? 2 : 1;
        if (installed_data) {
            if (name == "resume")
                continue; // There is no such button in the installed panel.
            Journey j;
            const std::string pause = f.kind == 3   ? "f2menumultiplayer"
                                      : f.kind == 2 ? "f2menuskirmish"
                                                    : "f2menusingleplayer";
            j.open(518, pause);
            if (name == "Options") {
                j.click(106, 139, "options");
                j.click(139, 375, pause);
            }
            if (name == "GameInfo") {
                j.click(190, 139, "gameinformation");
                j.click(475, 350, pause);
            }
            if (name == "Exit")
                j.click(274, 139, "singleplayerexitmenu");
            if (name == "LoadGame")
                j.click(358, 139, "loadgame");
            if (name == "SaveGame")
                j.click(442, 139, "savegame");
            if (name == "Diplomacy")
                j.click(358, 139, "diplomacy");
            if (name == "Control")
                j.click(442, 139, "multiplayercontrol");
            if (name == "LoadGame" || name == "SaveGame" || name == "Diplomacy" ||
                name == "Control")
                j.escape(pause);
            if (name == "Resume") {
                j.click(454, 212);
                j.after_handoff();
            }
            if (name == "HelpText")
                j.click(255, 225);
            j.run(&f.menus);
        } else {
            Binding binding(f.menus);
            SaveMode selected{};
            OA_CHECK(binding.open(selected));
            if (!f.f2)
                continue;
            const auto result = binding.activate(D::pause, name);
            OA_CHECK((result == D::pause) == !c.call_count);
            if (name == "Options" || name == "GameInfo") {
                OA_CHECK(binding.activate(result, "HelpText") == result);
                OA_CHECK(binding.activate(result, name == "Options" ? "Cancel" : "Ok") == D::pause);
            }
        }
        OA_CHECK(f.f2 && f.cancelled == 1);
        if (!f.f2)
            continue;
        OA_CHECK(!f.holds.empty() && (f.holds.front() == std::array<int32_t, 4>{1, 0, 1, 1}));
        uint8_t closed{};
        for (const auto& change :
             std::span(pause_action_changes).subspan(c.first_change, c.change_count))
            if (change.buffer == pause_action_dialog &&
                change.offset == offsetof(KingdomsWindow, close))
                closed = change.value;
        OA_CHECK(f.f2->dialog.help.window.close == closed);
        OA_CHECK(f.menus.f2_open == !closed);
        OA_CHECK(std::count(f.released.begin(), f.released.end(), 8u) == 2 * closed);
        OA_CHECK(f.resumed == closed);
        if (!c.call_count) {
            OA_CHECK(f.sizes.size() == 2 && f.chooser == -1);
            continue;
        }
        for (const auto& call : std::span(pause_action_calls).subspan(c.first_call, c.call_count)) {
            switch (call.called) {
            case pause_action_calls_allocate:
                OA_CHECK(f.sizes.size() > 2 && f.sizes[2] == call.arguments[0].offset);
                break;
            case pause_action_calls_control:
                OA_CHECK(
                    f.bound == 1 && f.menus.control_open &&
                    f.paths.back() == "guis\\MultiPlayerControl.gui"
                );
                break;
            case pause_action_calls_diplomacy:
                OA_CHECK(f.bound == 1 && f.paths.back() == "guis\\Diplomacy.gui");
                break;
            case pause_action_calls_choose_save:
                OA_CHECK(f.chooser == call.arguments[0].offset);
                break;
            case pause_action_calls_options:
                OA_CHECK(f.menus.options_saved == 6);
                break;
            case pause_action_calls_information:
                OA_CHECK(
                    f.menus.info_open && f.bound == 1 &&
                    f.paths.back() == "guis\\GameInformation.gui"
                );
                break;
            case pause_action_calls_exit:
                OA_CHECK(
                    f.leave && f.leave->held == 9 &&
                    f.paths.back() == "guis\\SinglePlayerExitMenu.gui"
                );
                break;
            case pause_action_calls_resume:
                OA_CHECK(f.resumed == 1);
                break;
            }
        }
    }
    if (installed_data) {
        // Control's disabled face changes while the neighbouring Diplomacy stays visible.
        auto picture = [](bool restricted) {
            Match f;
            f.kind = 3;
            f.menus.restrict_control = restricted;
            Journey j;
            j.open(121, "f2menumultiplayer");
            std::string image;
            j.run(&f.menus, &image);
            return image;
        };
        const auto host = picture(false), guest = picture(true);
        constexpr std::string_view header = "P6\n640 480\n255\n";
        OA_CHECK(host.starts_with(header) && guest.starts_with(header));
        const auto changed = [&](int x) {
            for (int y = 112; y < 166; ++y) {
                const auto offset = header.size() + 3 * (y * 640 + x);
                if (host.compare(offset, 50 * 3, guest, offset, 50 * 3) != 0)
                    return true;
            }
            return false;
        };
        OA_CHECK(changed(417) && !changed(333));
    }
    for (int reason = 0; reason < 3; ++reason) {
        Match f;
        f.game->players[2].occupied = reason != 0;
        f.player.host = reason != 1;
        f.menus.restrict_control = reason == 2;
        if (installed_data) {
            Journey j;
            j.open(320, "f2menumultiplayer");
            j.click(442, 139);
            j.click(454, 212);
            j.after_handoff();
            j.run(&f.menus);
            OA_CHECK(f.resumed == 1 && !f.menus.f2_open);
        } else {
            Binding binding(f.menus);
            SaveMode selected{};
            OA_CHECK(binding.open(selected));
            OA_CHECK(selected == SaveMode::multiplayer && !binding.control_enabled());
            OA_CHECK(binding.activate(D::pause, "Control") == D::pause);
        }
        OA_CHECK(!f.control.state_index && !f.menus.control_open && !f.bound);
    }
}

/// Use the running chapter or skirmish for the game, rules and mission.
/// Only the dialog services are supplied by the test desktop.
void live_pause(bool story, bool native) {
    struct Desktop : Match {
        std::optional<battle::Menus> active;
        uint32_t tick{};
        int32_t view_x{};
    } f;

    Journey j;
    f.kind = story ? 1 : 2;
    f.dialogs.mission_kind = [](void* p, oa_ref32 mission) {
        auto& desktop = static_cast<Desktop&>(Match::match(p));
        OA_CHECK(desktop.active->game.mission == mission);
        return desktop.kind;
    };
    f.hooks.cancel_command = [](void* p, KingdomsGame& game) {
        auto& desktop = static_cast<Desktop&>(Match::match(p));
        OA_CHECK(&game == &desktop.active->game);
        desktop.tick = game.sim_tick;
        ++desktop.cancelled;
    };
    f.hooks.resume = [](void* p) {
        auto& desktop = static_cast<Desktop&>(Match::match(p));
        OA_CHECK(desktop.active->game.sim_tick == desktop.tick);
        ++desktop.resumed;
    };
    j.live_menus =
        [&](KingdomsGame& game, KingdomsMatchSettings& rules, int32_t kind) -> battle::Menus& {
        OA_CHECK(kind == f.kind && game.players[game.local_seat].occupied);
        if (!f.active) {
            auto& menus = f.active.emplace(
                battle::Menus{game, rules, f.counts, f.s, f.dialogs, f.desk, f.hooks}
            );
            f.view_x = game.view_x;
            menus.f2_calls = f.menus.f2_calls;
            menus.exit_calls = f.menus.exit_calls;
        } else {
            OA_CHECK(&f.active->game == &game && &f.active->settings == &rules);
            OA_CHECK(game.sim_tick > f.tick);
            if (!story)
                OA_CHECK(game.view_x != f.view_x);
        }
        return *f.active;
    };
    const std::string previous = story ? "bod" : "battlemenusingle";
    const std::string pause = story ? "f2menusingleplayer" : "f2menuskirmish";
    if (story) {
        j.click(320, 300, "playerdialogue");
        j.click(199, 138);
        j.step(R"({"kind":"key_down","scancode":4,"keycode":97})");
        j.click(501, 374, previous);
        j.click(562, 431);
        // The first Enter ends the chapter movie; the loaded mission waits for the second.
        j.step(R"({"kind":"key_down","scancode":40,"keycode":13})");
        j.step(R"({"kind":"key_down","scancode":40,"keycode":13})");
    } else {
        j.click(121, 298, previous);
        j.click(563, 432);
    }
    if (native) {
        // Let the active HUD take the hold, centre the dialog and handle Resume.
        j.live_menus = {};
        j.profile = story ? SaveMode::skirmish : SaveMode::campaign;
        j.step(R"({"kind":"key_down","scancode":58,"keycode":1073741882})", pause);
        // Options opens the game's own dialog, which Escape leaves.
        j.click(88, 204);
        j.escape("");
        j.click(76, 278, "oa_settings");
        j.escape(pause);
        j.click(340, 204, "loadgame");
        j.step(R"({"kind":"key_down","scancode":40,"keycode":13})");
        j.click(424, 204, "savegame");
        j.step(
            R"({"kind":"key_down","scancode":9,"keycode":102},{"kind":"key_down","scancode":40,"keycode":13})"
        );
        j.click(436, 278, previous);
        j.battle_menu(518, pause);
        j.shortcuts(pause);
        const std::string exit = "singleplayerexitmenu";
        j.click(256, 204, exit);
        j.shortcuts(exit);
        j.click(187, 200, "yesno");
        j.click(94, 202, exit);
        j.click(187, 200, "yesno");
        j.escape(exit);
        j.click(175, 264, pause);
        j.escape(previous);
        j.battle_menu(518, pause);
        j.click(256, 204, exit);
        j.click(187, 200, "yesno");
        j.click(455, 202);
        j.after_handoff();
        const auto report = j.run();
        OA_CHECK(j.requests.size() == 2);
        if (j.requests.size() == 2) {
            const auto mission = story ? SaveMode::campaign : SaveMode::skirmish;
            const auto& load = j.requests.front();
            const auto& save = j.requests.back();
            OA_CHECK(load.loading && load.path.filename() == "one.tak" && load.mode == mission);
            OA_CHECK(!save.loading && save.path.filename() == "f.tak" && save.mode == mission);
        }
        OA_CHECK(
            report.find("Options page interfaceoptions\nOptions cancelled\n") != std::string::npos
        );
        OA_CHECK(report.find("Exit menu at ") != std::string::npos);
        const auto ended = report.find("Exit confirmed: the game ends.");
        OA_CHECK(
            ended != std::string::npos && ended == report.rfind("Exit confirmed: the game ends.")
        );
        OA_CHECK(report.find("F2Menu at 13,116 opened at tick ") != std::string::npos);
        const auto closed = report.rfind("F2Menu closed at tick ");
        OA_CHECK(closed > report.rfind("Exit menu at ") && closed < ended);
        return;
    }
    j.battle_menu(518, pause);
    j.click(94, 212, "oa_settings");
    j.escape(pause);
    j.click(454, 212, previous);
    if (!story) {
        // Resume also restores the arrow keys to the battle camera.
        j.step(R"({"kind":"key_down","scancode":79,"keycode":1073741903})");
    }
    j.battle_menu(518, pause);
    j.escape(previous);
    std::string returned;
    const auto rest = R"({"kind":"pointer_move","x":15,"y":15})";
    if (!story) {
        // Escape with the menus closed leaves the match running and opens no screen.
        j.escape({});
        j.step(rest);
        const auto report = j.run(nullptr, &returned);
        OA_CHECK(report.find("Skirmish battle at tick") != std::string::npos);
        OA_CHECK(report.find("Returned to the main menu.") == std::string::npos);
        OA_CHECK(f.cancelled == 2 && f.resumed == 2 && f.active && !f.active->f2_open);
        return;
    }
    j.battle_menu(518, pause);
    const auto report = j.run(nullptr, &returned);
    {
        // The snapshot must include the mark above the held battle picture.
        Journey preview;
        preview.open(320, pause);
        std::string panel;
        preview.run(nullptr, &panel);
        constexpr std::string_view header = "P6\n640 480\n255\n";
        OA_CHECK(returned.starts_with(header) && panel.starts_with(header));
        for (int y = 214; y < 238; ++y) {
            const auto offset = header.size() + 3 * (y * 640 + 404);
            OA_CHECK(returned.compare(offset, 24 * 3, panel, offset, 24 * 3) == 0);
        }
    }
    OA_CHECK(report.find("Campaign battle at tick") != std::string::npos);
    OA_CHECK(f.cancelled == 3 && f.resumed == 2 && f.active && f.active->f2_open);
}

void return_to_preview() {
    Journey j;
    const auto rest = R"({"kind":"pointer_move","x":15,"y":15})";
    j.click(121, 298, "battlemenusingle");
    j.click(563, 432);
    j.battle_menu(518, "f2menuskirmish");
    // The menu's Exit, then Main Menu, leaves the battle.
    j.press(256, 204, "singleplayerexitmenu");
    j.press(256, 200, "mainmenu1");
    std::string returned;

    // No reference to the previous game may override the title's preview.
    j.open(518, "f2menumultiplayer");
    j.escape("mainmenu1");
    j.step(rest);
    j.run(nullptr, &returned);
    Journey title;
    title.step(rest);
    std::string original;
    title.run(nullptr, &original);
    OA_CHECK(returned == original);
}

/// A failed allocation must not bring back a previously released F2 panel.
void no_storage(bool installed_data) {
    Match f;
    f.kind = 2;
    f.game->players[2].occupied = 0;
    f.player.host = 0;
    if (installed_data) {
        f.fail_size = 165;
        Journey j;
        j.open(320, {});
        j.run(&f.menus, nullptr, "The battle desktop could not open F2.\n");
        OA_CHECK(f.cancelled == 0 && f.resumed == 0 && f.holds.empty());
    } else {
        Binding binding(f.menus);
        SaveMode selected{};
        OA_CHECK(binding.open(selected));
        OA_CHECK(binding.activate(D::pause, "Resume") == D::resume);
        f.fail_size = 165;
        OA_CHECK(!binding.open(selected));
        OA_CHECK(f.cancelled == 1 && f.resumed == 1);
    }
    OA_CHECK(!f.menus.f2_open && !f.sizes.empty() && f.sizes.back() == 165);
}

/// If the desktop loses the target, the installed button must still paint
/// its released face. Compare with the same pointer position before pressing.
void missing_target() {
    const auto picture = [](bool press, bool release) {
        Match f;
        f.kind = 1;
        f.names[50] = "Unavailable";
        Journey j;
        j.open(320, "f2menusingleplayer");
        const auto at = Journey::point(106, 139);
        j.step(R"({"kind":"pointer_move")" + at);
        if (press)
            j.step(R"({"kind":"finger_down")" + at);
        if (release)
            j.step(R"({"kind":"finger_up")" + at);
        std::string pixels;
        j.run(&f.menus, &pixels);
        OA_CHECK(f.menus.options_saved == 0 && f.menus.f2_open == 1);
        return pixels;
    };
    const auto normal = picture(false, false);
    OA_CHECK(picture(true, false) != normal);
    OA_CHECK(picture(true, true) == normal);
}

void installed(int x, const std::string& pause, bool shared) {
    const std::string leave = shared ? "multiplayerexitmenu" : "singleplayerexitmenu";
    Journey j;
    j.open(x, pause);
    j.click(255, 225);
    j.click(94, 212, "oa_settings");
    j.escape(pause);
    j.shortcuts(pause);
    // From the title's preview these two buttons open the game's Options dialog.
    j.click(106, 139);
    j.click(139, 375);
    j.click(190, 139);
    j.click(475, 350);
    if (!shared)
        j.profile = x == 121 ? SaveMode::skirmish : SaveMode::campaign;
    j.click(358, 139, shared ? "diplomacy" : "loadgame");
    j.escape(shared ? pause : "");
    j.click(442, 139, shared ? "multiplayercontrol" : "savegame");
    j.escape(shared ? pause : "");
    j.click(454, 212, "mainmenu1");
    j.open(x, pause);
    j.click(274, 139, leave);
    j.shortcuts(leave);
    j.click(255, 245);
    j.click(172, 224, pause);
    j.click(274, 139, leave);
    if (!shared) {
        j.click(325, 160, "mainmenu1");
        j.open(x, pause);
        j.click(274, 139, leave);
    }
    j.click(shared ? 301 : 256, 160, "mainmenu1");
    j.open(x, pause);
    j.click(274, 139, leave);
    j.click(shared ? 212 : 187, 160, "yesno");
    j.click(94, 202, leave);
    j.click(shared ? 212 : 187, 160, "yesno");
    j.escape(leave);
    j.click(shared ? 212 : 187, 160, "yesno");
    j.click(455, 202);
    j.escape({}); // Confirming exit ends the run before this input.
    const auto report = j.run();
    OA_CHECK(
        report.find(
            "OA screen " + pause +
            "\nOptions page interfaceoptions\nOptions cancelled\n"
            "Game information preview page gamesettings\nGame information closed\n"
        ) != std::string::npos
    );
    OA_CHECK(report.find("Surrender this battle and exit to the system?") != std::string::npos);
    OA_CHECK(report.find("Exit confirmed: the game ends.") != std::string::npos);
    OA_CHECK((report.find("Restart requested.") != std::string::npos) == !shared);
}

using Rect = oa::ui::kit::Rect;

bool overlap(const Rect& a, const Rect& b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

/// The OA icons cover none of the installed buttons, on the main menus and on
/// the pause menus, where the icon stands across the panel from Resume.
void icons_clear_the_installed_buttons() {
    namespace game_switch = oa::ui::game_switch;
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("the OA icons' places"));
    store.discover(oa::kingdoms_discovery_plan());
    const auto check = [&](const char* stem, const char* menu) {
        const auto bytes = store.read(std::string("guis/") + stem + ".gui");
        const auto decoded =
            oa::formats::gui::parse(std::string(bytes.bytes.begin(), bytes.bytes.end()));
        OA_CHECK(decoded.ok() && decoded.value && !decoded.value->roots.empty());
        if (!decoded.ok() || !decoded.value || decoded.value->roots.empty())
            return;
        const auto& root = decoded.value->roots.front();
        const auto icons = game_switch::open_menu(menu, {.both_installed = true});
        const bool main_menu = icons.kingdoms_main_menu;
        OA_CHECK(icons.control_count == (main_menu ? 3 : 1));
        int buttons = 0;
        for (const auto& child : root.children) {
            const bool help = child.name.text == "HelpText";
            if (child.kind != oa::formats::gui::Kind::button && !help)
                continue;
            ++buttons;
            const Rect at{child.x, child.y, child.width, child.height};
            for (int index = 0; index < icons.control_count; ++index) {
                const auto& icon = icons.controls[index];
                const bool covers = overlap(at, {icon.x, icon.y, icon.width, icon.height});
                if (covers)
                    std::cerr << menu << ": " << icon.id << " covers " << child.name.text << '\n';
                OA_CHECK(!covers);
            }
            // The corner the other game uses is taken here.
            const auto theirs = oa::ui::engine_settings::menu_places(false, false);
            if (main_menu && child.name.text == "Options")
                OA_CHECK(overlap(at, theirs.library) && overlap(at, theirs.settings));
            if (!main_menu && child.name.text == "Resume") {
                const auto& icon = icons.controls[0];
                const int from_left = 2 * icon.x + icon.width - 2 * root.x;
                const int from_right = 2 * (root.x + root.width) - (2 * child.x + child.width);
                OA_CHECK(std::abs(from_left - from_right) <= 1);
                OA_CHECK(2 * icon.y + icon.height == 2 * child.y + child.height);
            }
        }
        OA_CHECK(buttons >= 6);
    };
    for (const char* menu :
         {"mainmenu", "mainmenu1", "f2menusingleplayer", "f2menuskirmish", "f2menumultiplayer"})
        check(menu, menu);
    // The playback menu is drawn on the network game's panel.
    check("f2menumultiplayer", "oa_f2menu_replay");
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        for (bool native : {false, true}) {
            live_pause(false, native);
            live_pause(true, native);
        }
        icons_clear_the_installed_buttons();
        return_to_preview();
        no_storage(true);
        missing_target();
        installed_exits();
        pause_choices(true);
        installed(320, "f2menusingleplayer", false);
        installed(121, "f2menuskirmish", false);
        installed(518, "f2menumultiplayer", true);
    } else {
        no_storage(false);
        pause_choices(false);
        settings_marks();
    }
    return oa::test::check_exit_status();
}
