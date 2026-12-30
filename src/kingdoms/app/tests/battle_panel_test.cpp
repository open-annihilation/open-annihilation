// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The side panel and the pointer of a battle: a lamp lights at its press while
// the battle is paused, the help box keeps the mana but over the leader board,
// and the pointer over the small map is that of the order a press there gives.
// The panel and the battle's menu answer the right button as the left one, F1 leaves
// an open menu as it is, each box of the menu goes back where the original's does, and
// the Game Speed slider writes the speed over the battle at each step. The buttons of
// the plain orders sound at a press on every side. A page or a box over the battle
// blanks the help box and leaves no second pointer behind it, the word "Paused" keeps
// the pointer that comes over it, Pause holds "Victory", the card follows the pointer
// under it, and a unit without a portrait leaves its place on the bar bare. A chosen
// unit that dies leaves the panel as it was until the player chooses again or none of
// the units is left.
#include "game_sound.hpp"
#include "match_setup.hpp"
#include "menu_play.hpp"
#include "skirmish.hpp"

#include "oa/audio/software_mixer.hpp"
#include "oa/audio/sound_output.hpp"
#include "oa/base/rand15.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/hand_mixed_output.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;

/// A battle of the first side with its monarch, who stands in the first view.
struct PanelPlay : MenuPlay {
    static constexpr int32_t monarch_x = 256, monarch_y = 185;

    /// Returns whether the battle shows with the monarch selected.
    bool open() {
        const bool opened = start() && run.frame;
        OA_CHECK(opened);
        if (!opened)
            return false;
        steps(2);
        select();
        return true;
    }

    Setup& match() { return *run.battle->state; }

    void send(MenuEvent::Kind kind, int32_t x, int32_t y, bool right = false) {
        MenuEvent event{kind, x, y};
        event.right = right;
        run.cinema.input.push_back(event);
        OA_CHECK(hooks.receive_input(&run));
    }

    void point(int32_t x, int32_t y) {
        send(MenuEvent::Kind::move, x, y);
        steps(2);
    }

    void select() {
        click(monarch_x, monarch_y);
        steps(2);
        OA_CHECK(match().panel_selection.count == 1);
    }

    /// Presses the key the installed table gives a command.
    void command(const char* name) {
        const int32_t code = installed_key_for_command(*run.battle, name);
        OA_CHECK(code != 0);
        key(code);
        steps(2);
    }

    /// Presses the key of a command that gives the chosen monarch an order at once. The
    /// order takes one draw from the battle's own chance, which stands while it is paused.
    void order(const char* name) {
        uint32_t chance = match().runtime_seed;
        command(name);
        oa::base::rand15::step(chance);
        OA_CHECK(match().runtime_seed == chance);
    }

    bool paused() { return (match().game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0; }

    /// Tells whether the side panel last drew this lamp lit.
    bool lit(std::string_view name) {
        constexpr int32_t lit_state = 1;
        for (auto& panel : match().drawn_panels) {
            const auto* lamp = ui::gui::panel::find_deep(panel, name);
            if (lamp != nullptr)
                return lamp->enabled && lamp->state == lit_state;
        }
        std::fprintf(stderr, "%s was not drawn\n", std::string(name).c_str());
        OA_CHECK(false);
        return false;
    }

    std::vector<uint16_t> part(int32_t x, int32_t y, int32_t width, int32_t height) const {
        std::vector<uint16_t> pixels;
        for (int32_t row = y; row < y + height; ++row) {
            const auto* line =
                run.frame->pixels() + static_cast<std::ptrdiff_t>(row) * run.frame->stride();
            pixels.insert(pixels.end(), line + x, line + x + width);
        }
        return pixels;
    }

    /// Tells whether both lines of the help box hold words: the mana does.
    bool two_lines_of_help() const {
        const auto written = [&](int32_t y) {
            for (const auto pixel : part(534, y, 88, 13))
                if ((pixel & 0x7fff) != 0)
                    return true;
            return false;
        };
        const bool first = written(400), second = written(414);
        OA_CHECK(first == second);
        return first;
    }
};

/// Every stance lights at its press in a paused battle, looks as it does once
/// the unit has taken it, and is the unit's own again when it is selected anew.
void stances_light_while_paused() {
    PanelPlay play;
    if (!play.open())
        return;
    const auto lamps = [&] { return play.part(529, 349, 99, 29); };
    OA_CHECK(play.lit("Defensive"));
    const auto defensive = lamps();
    play.command("TogglePause");
    OA_CHECK(play.paused());
    const auto tick = play.match().game.sim_tick;

    play.click(545, 362);
    play.point(300, 60);
    OA_CHECK(play.lit("Offensive") && !play.lit("Defensive") && !play.lit("Passive"));
    const auto offensive = lamps();
    OA_CHECK(offensive != defensive);
    play.click(613, 362);
    play.point(300, 60);
    OA_CHECK(play.lit("Passive") && !play.lit("Defensive") && !play.lit("Offensive"));
    const auto passive = lamps();
    OA_CHECK(passive != defensive && passive != offensive);
    OA_CHECK(play.match().game.sim_tick == tick);

    // A new selection shows what its units hold, which is not yet a press.
    play.select();
    OA_CHECK(lamps() == defensive);

    // Both orders run once time goes on, the later one first.
    play.command("TogglePause");
    OA_CHECK(!play.paused());
    play.steps(20);
    OA_CHECK(play.match().game.sim_tick > tick);
    OA_CHECK(lamps() == offensive);

    // A single press lights its lamp, which stays when the unit takes the order.
    play.command("TogglePause");
    play.click(613, 362);
    play.point(300, 60);
    OA_CHECK(lamps() == passive);
    play.command("TogglePause");
    play.steps(20);
    OA_CHECK(lamps() == passive);
    play.select();
    OA_CHECK(lamps() == passive);
}

/// The lamps of a gate and of a cloak change at each press and key while paused.
/// The monarch's type is given both here, as no unit of the first view has them.
void switches_light_while_paused() {
    PanelPlay play;
    if (!play.open())
        return;
    auto& match = play.match();
    auto& unit = match.slots.at(match.panel_selection.last_slot);
    auto& type = match.definitions.at(unit.type_index);

    struct Switch {
        const char* on;
        const char* off;
        const char* command;
    };

    const auto follow = [&](const Switch& lamps) {
        play.steps(2);
        const bool began = play.lit(lamps.on);
        OA_CHECK(play.lit(lamps.off) != began);
        play.command("TogglePause");
        OA_CHECK(play.paused());
        for (const bool on : {!began, began, !began}) {
            play.order(lamps.command);
            OA_CHECK(play.lit(lamps.on) == on && play.lit(lamps.off) != on);
        }
        play.order("UnitCommand Stop");
        play.command("TogglePause");
        play.steps(20);
        OA_CHECK(play.lit(lamps.on) != began && play.lit(lamps.off) == began);
    };
    type.capability_flags |= OA_KINGDOMS_CAP_ON_OFF;
    follow({"Active", "Inactive", "UnitCommand ToggleGateOpen"});
    type.capability_flags &= ~static_cast<uint32_t>(OA_KINGDOMS_CAP_ON_OFF);
    type.cloak_cost = 1.0F;
    follow({"Cloaked", "Uncloaked", "UnitCommand ToggleCloak"});
}

/// The help box shows the mana over the field and the small map, running and
/// paused, and nothing over the leader board, which stands on the field.
void help_box_follows_the_pointer() {
    PanelPlay play;
    if (!play.open())
        return;
    const auto look = [&](bool board) {
        play.point(100, 300);
        OA_CHECK(play.two_lines_of_help());
        play.point(551, 60);
        OA_CHECK(play.two_lines_of_help());
        play.point(400, 34);
        OA_CHECK(play.two_lines_of_help() != board);
    };
    look(false);
    play.command("NetScorecard");
    look(true);
    play.command("TogglePause");
    OA_CHECK(play.paused());
    look(true);
    play.command("NetScorecard");
    look(false);
}

/// The pointer over the small map and the whole-screen map is the one of the
/// order a press there gives, also while a right press moves the view.
void pointer_over_the_maps_is_the_orders() {
    PanelPlay play;
    if (!play.open())
        return;
    const auto shown = [&] { return std::string(battle_cursor(*play.run.battle)); };
    // Moving onto the side panel clears the monarch's highlight on the small map.
    play.point(PanelPlay::monarch_x, PanelPlay::monarch_y);
    OA_CHECK(play.match().game.hover_unit == play.match().panel_selection.last_slot);
    play.point(576, 300);
    OA_CHECK(play.match().game.hover_unit == 0);
    play.point(320, 185);
    const auto move = shown();
    play.point(581, 301);
    const auto plain = shown();
    OA_CHECK(move != plain);

    const auto drag = [&](int32_t x, int32_t y) {
        play.point(x, y);
        OA_CHECK(shown() == move);
        play.send(MenuEvent::Kind::press, x, y, true);
        play.steps(1);
        OA_CHECK(shown() == move);
        play.point(x + 5, y);
        OA_CHECK(shown() == move);
        const auto view = play.match().game.view_x;
        play.point(x + 20, y);
        OA_CHECK(shown() == move);
        OA_CHECK(play.match().game.view_x > view);
        play.send(MenuEvent::Kind::release, x + 20, y, true);
        play.steps(1);
        OA_CHECK(shown() == move);
        play.steps(2);
        OA_CHECK(shown() == move);
    };
    drag(560, 60);
    play.key(menu_keys::tab);
    play.steps(2);
    OA_CHECK(play.match().battle_map->expanded);
    drag(200, 200);
    play.key(menu_keys::tab);
    play.steps(2);
    OA_CHECK(!play.match().battle_map->expanded);

    // A drag let go over the stone of the panel leaves the plain arrow there.
    play.point(560, 60);
    play.send(MenuEvent::Kind::press, 560, 60, true);
    play.steps(1);
    play.point(581, 301);
    play.send(MenuEvent::Kind::release, 581, 301, true);
    play.steps(2);
    OA_CHECK(shown() == plain);

    // With nothing selected the plain arrow stays over the small map.
    play.send(MenuEvent::Kind::press, 100, 60, true);
    play.send(MenuEvent::Kind::release, 100, 60, true);
    play.steps(2);
    OA_CHECK(play.match().panel_selection.count == 0);
    play.point(560, 60);
    OA_CHECK(shown() == plain);
}

/// A battle whose menu is worked with one of the two mouse buttons.
struct MenuButtons : PanelPlay {
    static constexpr const char* menu = "f2menuskirmish";
    static constexpr const char* leave = "singleplayerexitmenu";
    bool right{};

    explicit MenuButtons(bool right_button) : right(right_button) {}

    void press(int32_t x, int32_t y) {
        send(MenuEvent::Kind::move, x, y);
        send(MenuEvent::Kind::press, x, y, right);
        send(MenuEvent::Kind::release, x, y, right);
        steps(2);
    }

    /// Presses a button of the menu or of its exit box where the installed file has it.
    void press(const char* panel, const char* button) {
        oa::formats::gui::Widget root;
        OA_CHECK(read_panel(*run.store, panel, root).empty());
        const auto* control = ui::gui::panel::find(root, button);
        OA_CHECK(control != nullptr);
        if (control == nullptr)
            return;
        const auto [dx, dy] = battle_menu_shift(*run.battle);
        press(control->x + control->width / 2 + dx, control->y + control->height / 2 + dy);
    }

    void tap(int32_t code) {
        key(code);
        run.cinema.input.push_back({MenuEvent::Kind::key_up, 0, 0, code});
        OA_CHECK(hooks.receive_input(&run));
        steps(2);
    }

    bool menu_open() { return run.showing_battle && battle_menu_open(*run.battle); }

    /// Tells whether the battle is back: no menu, no box, and time goes on.
    bool playing() {
        const auto tick = match().game.sim_tick;
        steps(4);
        return run.showing_battle && !battle_menu_open(*run.battle) && !run.chooser &&
               !run.options_dialog && match().game.sim_tick > tick;
    }
};

/// Tells whether the game has reported these words since its reports were last cleared.
bool reported(const MenuPlay& play, std::string_view words) {
    return std::ranges::any_of(play.run.pending, [&](const std::string& line) {
        return line.find(words) != std::string::npos;
    });
}

/// Game Information, Save, Load and the exit box go back to the battle, answered or
/// not. Options and the box that finds no saved games go back to the menu, and F1 leaves
/// the menu and the exit box as they are. Both mouse buttons do all of it.
void each_box_goes_back_where_it_should() {
    namespace prefs = oa::platform::preferences;
    for (const bool right : {false, true}) {
        // No game is saved at first, and the game saved here is gone afterwards.
        const auto root = oa::test::make_scratch_directory("battle-panel");
        prefs::use_location_roots(
            prefs::LocationLayout::linux, {.config_home = root / "config", .home = root}
        );
        MenuButtons play(right);
        if (!play.open())
            return;
        auto& run = play.run;
        play.tap(menu_keys::f1);
        OA_CHECK(play.menu_open());
        play.tap(menu_keys::f1);
        OA_CHECK(play.menu_open());

        // Options' axe stands at its lower left, and so does the save box's.
        play.press(MenuButtons::menu, "Options");
        OA_CHECK(run.options_dialog != nullptr);
        play.press(76, 350);
        OA_CHECK(!run.options_dialog && play.menu_open());
        play.press(MenuButtons::menu, "LoadGame");
        OA_CHECK(run.requester != nullptr);
        play.press(425, 285);
        OA_CHECK(!run.requester && play.menu_open());

        play.press(MenuButtons::menu, "GameInfo");
        OA_CHECK(run.options_dialog != nullptr);
        play.press(436, 350);
        OA_CHECK(play.playing());

        play.tap(menu_keys::f1);
        play.press(MenuButtons::menu, "SaveGame");
        OA_CHECK(run.chooser != nullptr);
        play.press(76, 350);
        OA_CHECK(play.playing());
        play.tap(menu_keys::f1);
        play.press(MenuButtons::menu, "SaveGame");
        run.pending.clear();
        // The battle's message names the save whole, in any language's letters.
        const std::string name = right ? "\u041c\u043e\u044f \u0438\u0433\u0440\u0430" : "r";
        for (const auto letter : ui::gui::letter_keys(name))
            play.tap(letter);
        play.tap(menu_keys::enter);
        OA_CHECK(reported(play, "Saved "));
        OA_CHECK(std::ranges::any_of(play.match().game.messages, [&](const auto& message) {
            return message.text == "Saved " + name + ".tak";
        }));
        OA_CHECK(play.playing());
        play.tap(menu_keys::f1);
        play.press(MenuButtons::menu, "LoadGame");
        OA_CHECK(run.chooser != nullptr);
        play.press(76, 350);
        OA_CHECK(play.playing());

        play.tap(menu_keys::f1);
        play.press(MenuButtons::menu, "Exit");
        OA_CHECK(play.match().exit_menu != nullptr);
        play.tap(menu_keys::f1);
        OA_CHECK(play.match().exit_menu != nullptr);
        play.press(MenuButtons::leave, "Cancel");
        OA_CHECK(play.playing());
        play.tap(menu_keys::f1);
        play.press(MenuButtons::menu, "Exit");
        play.tap(menu_keys::escape);
        OA_CHECK(play.playing());

        play.tap(menu_keys::f1);
        play.press(MenuButtons::menu, "Resume");
        OA_CHECK(play.playing());
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    prefs::use_location_roots(prefs::LocationLayout::host);
}

/// The right button presses the side panel's buttons and lamps as the left one does.
void the_right_button_presses_the_panel() {
    PanelPlay play;
    if (!play.open())
        return;
    const auto press = [&](int32_t x, int32_t y) {
        play.send(MenuEvent::Kind::press, x, y, true);
        play.send(MenuEvent::Kind::release, x, y, true);
        play.steps(2);
        OA_CHECK(play.match().panel_selection.count == 1);
    };
    const auto middle = [&](std::string_view name) {
        for (auto& panel : play.match().drawn_panels)
            if (const auto* button = ui::gui::panel::find_deep(panel, name))
                return std::pair(button->x + button->width / 2, button->y + button->height / 2);
        OA_CHECK(false);
        return std::pair(0, 0);
    };
    const auto [move_x, move_y] = middle("MOVE");
    const auto idle = play.match().game.order_mode;
    press(move_x, move_y);
    const auto armed = play.match().game.order_mode;
    OA_CHECK(armed != idle);
    const auto [stop_x, stop_y] = middle("STOP");
    press(stop_x, stop_y);
    OA_CHECK(play.match().game.order_mode == idle);
    OA_CHECK(play.lit("Defensive"));
    press(613, 362);
    OA_CHECK(play.lit("Passive") && !play.lit("Defensive"));
}

/// A battle of its own folder for saved games, paused, with none saved.
struct PagePlay : MenuButtons {
    std::filesystem::path root = oa::test::make_scratch_directory("battle-pages");

    PagePlay() : MenuButtons(false) {
        namespace prefs = oa::platform::preferences;
        prefs::use_location_roots(
            prefs::LocationLayout::linux, {.config_home = root / "config", .home = root}
        );
    }

    ~PagePlay() {
        oa::platform::preferences::use_location_roots(
            oa::platform::preferences::LocationLayout::host
        );
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }

    /// Draws one frame with the pointer in it, as only a game with a window does.
    void show_pointer() {
        run.window = std::make_unique<Window>();
        steps(1);
        run.window.reset();
    }

    /// Everything right of the pages, from under the small map to the bottom bar's end.
    std::vector<uint16_t> side() const { return part(512, 130, 128, 350); }

    /// The bottom bar, with the unit's card.
    std::vector<uint16_t> bar() const { return part(0, 432, 500, 48); }
};

/// Game information and the save box leave the panel as the battle's menu does: nothing
/// selected, and nothing in the help box. The box that finds no saved games takes the card
/// and the hint and leaves the buttons. All is back once they close.
void pages_blank_the_help_box() {
    PagePlay play;
    if (!play.open())
        return;
    play.command("TogglePause");
    play.point(100, 60);
    OA_CHECK(play.two_lines_of_help());
    const auto side = play.side(), bar = play.bar();
    const auto back = [&] {
        play.tap(menu_keys::escape);
        play.point(100, 60);
        OA_CHECK(play.two_lines_of_help());
        OA_CHECK(play.match().panel_selection.count == 1);
        OA_CHECK(play.side() == side && play.bar() == bar);
    };

    play.tap(menu_keys::f1);
    OA_CHECK(play.menu_open() && !play.two_lines_of_help());
    const auto menu_side = play.side(), menu_bar = play.bar();
    OA_CHECK(menu_side != side && menu_bar != bar);
    back();

    play.command("Briefing");
    OA_CHECK(play.run.information && !play.two_lines_of_help());
    OA_CHECK(play.side() == menu_side && play.bar() == menu_bar);
    back();
    play.command("SaveGame");
    OA_CHECK(play.run.chooser != nullptr && !play.two_lines_of_help());
    OA_CHECK(play.side() == menu_side && play.bar() == menu_bar);
    back();

    play.command("LoadGame");
    OA_CHECK(play.run.requester != nullptr && !play.two_lines_of_help());
    OA_CHECK(play.side() != menu_side);
    OA_CHECK(play.bar() != menu_bar || play.match().build_buttons != nullptr);
    back();
}

/// A message box shows the battle behind it without the pointer that stood there, over
/// the battle itself and over the save box.
void boxes_leave_no_second_pointer() {
    PagePlay play;
    if (!play.open())
        return;
    play.command("TogglePause");
    const auto behind = [&](int32_t from, auto&& open) {
        play.point(from, 20);
        const auto bare = play.part(0, 0, 420, 55);
        play.show_pointer();
        OA_CHECK(play.part(0, 0, 420, 55) != bare);
        open();
        OA_CHECK(play.run.requester != nullptr);
        play.point(480, 400);
        const auto field = play.part(0, 0, 420, 55);
        play.tap(menu_keys::escape);
        play.tap(menu_keys::escape);
        play.tap(menu_keys::escape);
        OA_CHECK(!play.run.requester && !play.run.chooser);
        if (play.menu_open())
            play.tap(menu_keys::escape);
        return field;
    };
    const auto same = [&](auto&& open) { OA_CHECK(behind(100, open) == behind(300, open)); };
    same([&] { play.command("LoadGame"); });
    same([&] {
        play.command("SaveGame");
        play.point(play.run.battle_x + 1, 20);
        play.show_pointer();
        play.tap(menu_keys::enter);
    });
}

/// The word "Paused" stands in a box as wide as the field. The pointer that comes over it
/// keeps its look, while a press there still picks and orders.
void the_word_paused_keeps_the_pointer() {
    PanelPlay play;
    if (!play.open())
        return;
    constexpr int32_t top = 180, bottom = 251;
    const auto shown = [&] { return std::string(battle_cursor(*play.run.battle)); };
    play.point(581, 301);
    const auto plain = shown();
    play.point(330, 215);
    const auto move = shown();
    OA_CHECK(move != plain);

    play.command("TogglePause");
    play.point(581, 301);
    OA_CHECK(shown() == plain);
    for (const int32_t y : {bottom, 215, top}) {
        play.point(330, y);
        OA_CHECK(shown() == plain);
    }
    play.point(330, top - 1);
    OA_CHECK(shown() == move);
    play.point(330, top);
    OA_CHECK(shown() == move);
    play.point(581, 301);
    play.point(330, bottom + 1);
    OA_CHECK(shown() == move);

    // The monarch stands under the box: a press beside them clears, one on them selects.
    play.send(MenuEvent::Kind::press, 100, 60, true);
    play.send(MenuEvent::Kind::release, 100, 60, true);
    play.steps(2);
    OA_CHECK(play.match().panel_selection.count == 0);
    play.select();

    play.point(581, 301);
    play.command("TogglePause");
    play.point(330, 215);
    OA_CHECK(shown() == move);
}

/// Pause stops a battle under "Victory", and the statistics wait until it goes on.
void pause_holds_the_result() {
    PanelPlay play;
    if (!play.open())
        return;
    // A result whose time is already up: the next tick opens the statistics.
    OA_CHECK(arm_campaign_result(*play.run.battle, true));
    play.match().game.finish_clock = 1;
    play.command("TogglePause");
    OA_CHECK(play.run.showing_battle && play.paused());
    if (!play.run.showing_battle)
        return;
    const auto tick = play.match().game.sim_tick;
    play.steps(60);
    OA_CHECK(play.run.showing_battle);
    if (!play.run.showing_battle)
        return;
    OA_CHECK(play.paused() && play.match().game.sim_tick == tick);
    play.key(installed_key_for_command(*play.run.battle, "TogglePause"));
    for (int i = 0; i < 60 && play.run.showing_battle; ++i)
        play.steps(1);
    OA_CHECK(!play.run.showing_battle);
}

/// Under "Victory" the unit card still follows the pointer: it names the monarch under it
/// and is empty once the pointer has left them.
void the_card_follows_the_pointer_under_a_result() {
    PanelPlay play;
    if (!play.open())
        return;
    const auto card = [&] { return play.part(0, 432, 500, 48); };
    play.command("TogglePause");
    play.send(MenuEvent::Kind::press, 100, 60, true);
    play.send(MenuEvent::Kind::release, 100, 60, true);
    play.steps(2);
    OA_CHECK(play.match().panel_selection.count == 0);
    const auto empty = card();
    play.point(PanelPlay::monarch_x, PanelPlay::monarch_y);
    const auto monarch = card();
    OA_CHECK(monarch != empty);

    // Without a finish time of its own the result stands as long as the battle does.
    OA_CHECK(arm_campaign_result(*play.run.battle, true));
    play.steps(2);
    OA_CHECK(play.run.showing_battle && card() == monarch);
    play.point(100, 60);
    OA_CHECK(card() == empty);
    play.point(PanelPlay::monarch_x, PanelPlay::monarch_y);
    OA_CHECK(card() == monarch);
    play.point(581, 301);
    OA_CHECK(card() == empty);
}

/// The Trapdoor Spider has no portrait in the installed files. Its place on the bottom bar
/// shows the bar's own stone, as with nothing selected.
void a_unit_without_a_portrait_leaves_the_stone() {
    PanelPlay play;
    if (!play.open())
        return;
    auto& match = play.match();
    oa::formats::gui::Widget place;
    for (auto& panel : match.drawn_panels)
        if (const auto* picture = ui::gui::panel::find_deep(panel, "UnitImage"))
            place = *picture;
    OA_CHECK(place.enabled && place.width > 8 && place.height > 8);
    const auto middle = [&] {
        return play.part(place.x + 4, place.y + 4, place.width - 8, place.height - 8);
    };
    const auto portrait = middle();
    auto& unit = match.slots.at(match.panel_selection.last_slot);
    const auto spider = std::ranges::find_if(match.definitions, [](const auto& type) {
        return same_name(static_cast<const char*>(type.unitname), "zonspide");
    });
    OA_CHECK(spider != match.definitions.end());
    if (spider == match.definitions.end())
        return;
    play.command("TogglePause");
    const auto own_type = unit.type_index;
    unit.type_index = static_cast<uint16_t>(spider - match.definitions.begin());
    play.steps(2);
    const auto without = middle();
    unit.type_index = own_type;
    play.steps(2);
    OA_CHECK(middle() == portrait);
    play.send(MenuEvent::Kind::press, 100, 60, true);
    play.send(MenuEvent::Kind::release, 100, 60, true);
    play.steps(2);
    OA_CHECK(match.panel_selection.count == 0);
    OA_CHECK(without != portrait && without == middle());
}

/// Each step of Game Speed writes the speed at once, over a battle that keeps its own
/// until the player presses OK. The slider opens where the battle's speed stands.
void game_speed_is_written_at_each_step() {
    MenuButtons play(false);
    if (!play.open())
        return;
    auto& match = play.match();
    const auto said = [&](std::string_view line) {
        int32_t count = 0;
        for (int32_t i = match.game.ring_read; i != match.game.ring_write;
             i = (i + 1) % OA_KINGDOMS_MESSAGE_COUNT)
            count += line == static_cast<const char*>(match.game.messages[i].text) ? 1 : 0;
        return count;
    };
    // The battle is paused throughout, so that nothing else is written over it.
    play.command("TogglePause");
    OA_CHECK(match.speed.target == 10);
    play.command("IncreaseSpeed");
    OA_CHECK(match.speed.target == 11 && said("Game Speed  +1\n") == 1);

    play.tap(menu_keys::f1);
    const auto open = [&] {
        play.press(MenuButtons::menu, "Options");
        OA_CHECK(play.run.options_dialog != nullptr);
    };
    // The arrow at the slider's right end, and the box's axe and sword.
    const auto faster = [&] { play.press(351, 181); };
    open();
    faster();
    OA_CHECK(said("Game Speed  +2\n") == 1);
    OA_CHECK(play.run.options_dialog && match.speed.target == 11);
    faster();
    OA_CHECK(said("Game Speed  +3\n") == 1 && match.speed.target == 11);
    play.press(76, 350);
    OA_CHECK(play.menu_open() && match.speed.target == 11);

    // Cancel left the battle's speed, and the slider, where they were.
    open();
    faster();
    OA_CHECK(said("Game Speed  +2\n") == 2);
    play.press(436, 350);
    OA_CHECK(play.menu_open() && !play.run.options_dialog);
    OA_CHECK(match.speed.target == 12 && match.speed.live == 12);
}

/// Stop, Move, Attack, Patrol and Guard play the wave their side's layout names, once,
/// at a press of either mouse button and of their key, while the battle runs and while it
/// is paused. A stance beside them stays silent.
void the_order_buttons_sound() {
    struct Order {
        const char* button;
        const char* command;
        const char* wave;
    };

    constexpr Order orders[] = {
        {"STOP", "UnitCommand Stop", "stop.wav"},
        {"MOVE", "UnitCommand Move", "move.wav"},
        {"ATTACK", "UnitCommand Attack", "attack.wav"},
        {"PATROL", "UnitCommand Patrol", "patrol.wav"},
        {"GUARD", "UnitCommand Guard", "guard.wav"},
    };
    // In the order a click on the room's side goes through them.
    constexpr const char* sides[] = {
        "araingame", "taringame", "veringame", "zoningame", "creingame"
    };
    const auto scratch = oa::test::make_scratch_directory("battle-panel-sound");
    platform::Options options;
    options.set_flag("MusicOptions", "MusicOn", false);
    oa::platform::preferences::save(scratch / "sound.conf", options.preference_entries());
    oa::test::HandMixedOutput output;
    oa::audio::set_sound_output(&output);

    for (size_t side = 0; side < std::size(sides); ++side) {
        PanelPlay play;
        play.run.cinema.muted = false;
        play.run.preferences_file = scratch / "sound.conf";
        const bool room = play.open_room();
        OA_CHECK(room);
        if (!room)
            break;
        // Each press on the player's side takes the next one.
        for (size_t i = 0; i < side; ++i)
            play.click(234, first_seat_y);
        const bool began = play.begin() && play.run.sound->is_open();
        OA_CHECK(began);
        if (!began)
            break;
        auto& match = play.match();
        OA_CHECK(same_name(match.faction_screen, sides[side]));
        play.steps(2);
        play.command("SelectAllUnits");
        OA_CHECK(match.panel_selection.count == 1);

        // The orders' waves last less than a tenth of a second.
        const auto heard = [&] {
            play.run.sound->update();
            return output.mix(oa::audio::mixer_output_rate / 4);
        };
        const auto silent = [](const std::vector<int16_t>& mix) {
            return std::ranges::all_of(mix, [](int16_t value) { return value == 0; });
        };
        const auto quiet = [&] {
            for (int i = 0; i < 40; ++i)
                if (silent(heard()))
                    return true;
            return false;
        };
        const auto middle = [&](std::string_view name) {
            for (auto& panel : match.drawn_panels)
                if (const auto* button = ui::gui::panel::find_deep(panel, name))
                    return std::pair(button->x + button->width / 2, button->y + button->height / 2);
            OA_CHECK(false);
            return std::pair(0, 0);
        };
        const auto press = [&](std::string_view name, bool right) {
            const auto [x, y] = middle(name);
            play.send(MenuEvent::Kind::press, x, y, right);
            play.send(MenuEvent::Kind::release, x, y, right);
        };
        const auto same =
            [&](const std::vector<int16_t>& wave, const Order& order, const char* how) {
                const bool matched = heard() == wave;
                if (!matched)
                    std::fprintf(
                        stderr, "%s %s by %s\n", match.faction_screen.c_str(), order.button, how
                    );
                OA_CHECK(matched);
                play.steps(1);
            };
        for (const bool paused : {false, true}) {
            if (paused)
                play.command("TogglePause");
            OA_CHECK(play.paused() == paused);
            OA_CHECK(quiet());
            for (const auto& order : orders) {
                play.run.sound->button(order.wave);
                const auto wave = heard();
                OA_CHECK(!silent(wave));
                press(order.button, false);
                same(wave, order, "the left button");
                press(order.button, true);
                same(wave, order, "the right button");
                const int32_t code = installed_key_for_command(*play.run.battle, order.command);
                OA_CHECK(code != 0);
                play.key(code);
                same(wave, order, "its key");
            }
            press("Passive", false);
            OA_CHECK(silent(heard()));
        }
        play.hooks.shutdown(&play.run);
    }
    oa::audio::set_sound_output(nullptr);
    std::error_code ignored;
    std::filesystem::remove_all(scratch, ignored);
}

/// A battle in which the test adds units beside the monarch and kills them.
struct Mortals : PanelPlay {
    /// Places a finished unit of the player's this many pixels right of the monarch.
    KingdomsUnit& place(std::string_view name, int32_t right) {
        constexpr int32_t pixel = 1 << 16;
        auto& state = match();
        const auto type = std::ranges::find_if(state.definitions, [&](const auto& each) {
            return same_name(static_cast<const char*>(each.unitname), name);
        });
        OA_CHECK(type != state.definitions.end());
        const auto monarch = *std::ranges::find_if(state.slots, [&](const auto& unit) {
            return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
                   unit.seat_byte == state.game.local_seat;
        });
        auto* placed = sim::core::units::sim_place_unit(
            state.env,
            state.game.local_seat,
            static_cast<uint32_t>(type - state.definitions.begin()),
            monarch.pos_x + right * pixel,
            monarch.pos_y,
            monarch.pos_z,
            1,
            1,
            0,
            0,
            0
        );
        OA_CHECK(placed != nullptr);
        return *placed;
    }

    void kill(KingdomsUnit& unit) {
        sim::combat::net_send_unit_death(match().announcements, unit, 0);
    }

    /// Orders a unit to destroy itself, which it does some steps later.
    void destroy(KingdomsUnit& unit) {
        std::ostringstream said;
        OA_CHECK(
            match_calls::issue_ground_order(match(), unit.slot_index, {}, said, {}, "SelfDestruct")
        );
    }

    /// Chooses these units and no others.
    void choose(std::initializer_list<KingdomsUnit*> units) {
        for (auto& unit : match().slots)
            unit.flags &= ~sim::orders::k_order_selected;
        for (auto* unit : units)
            unit->flags |= sim::orders::k_order_selected;
        match_calls::refresh_unit_panel(&match());
        steps(1);
    }

    /// The side panel's buttons and lamps, without the small map and the mana.
    std::vector<uint16_t> orders() const { return part(512, 140, 128, 240); }
};

/// The orders of a dead unit stay on the panel while another chosen unit lives, a spell
/// pressed meanwhile is lit, and choosing again shows only the orders of the living.
void a_dead_units_orders_stay() {
    Mortals play;
    if (!play.open())
        return;
    auto& soldier = play.place("ARASWORD", 60);
    auto& builder = play.place("ARABUILD", 120);
    play.steps(2);
    play.choose({&soldier});
    const auto of_soldier = play.orders();
    play.choose({&soldier, &builder});
    const auto of_both = play.orders();
    OA_CHECK(of_both != of_soldier);

    play.kill(builder);
    for (int i = 0; i < 60; ++i) {
        play.steps(1);
        OA_CHECK(play.orders() == of_both);
    }
    OA_CHECK(!match_calls::unit_chosen(builder) && match_calls::unit_chosen(soldier));
    play.choose({&soldier});
    OA_CHECK(play.orders() == of_soldier);

    auto& priest = play.place("ARAPRIES", 120);
    auto& other = play.place("ARAPRIES", 180);
    play.steps(2);
    play.choose({&priest, &other});
    OA_CHECK(play.lit("PrimaryWeapon"));
    play.kill(other);
    play.steps(2);
    OA_CHECK(play.lit("PrimaryWeapon"));
    play.command("UnitCommand SecondaryWeapon");
    OA_CHECK(!play.lit("PrimaryWeapon") && play.lit("SecondaryWeapon"));
}

/// The panel empties in the picture of the very step that takes its last unit.
void the_panel_empties_with_its_last_unit() {
    Mortals play;
    if (!play.open())
        return;
    auto& first = play.place("ARASWORD", 60);
    auto& second = play.place("ARABUILD", 120);
    play.steps(2);
    play.choose({});
    const auto empty = play.orders();
    play.choose({&first, &second});
    const auto of_both = play.orders();
    OA_CHECK(of_both != empty);
    play.kill(first);
    play.steps(2);
    OA_CHECK(play.orders() == of_both);
    // The order's count runs out in a step, so the unit goes between a frame's start and
    // its picture.
    play.destroy(second);
    for (int i = 0; i < 600 && match_calls::unit_chosen(second); ++i) {
        OA_CHECK(play.match().panel_selection.count == 2);
        play.steps(1);
    }
    OA_CHECK(!match_calls::unit_chosen(second));
    OA_CHECK(play.orders() == empty);
    OA_CHECK(play.match().panel_selection.count == 0);
}

/// A chosen unit that boards another leaves the selection, and the panel shows the rest.
void boarding_takes_a_units_orders() {
    Mortals play;
    if (!play.open())
        return;
    auto& soldier = play.place("ARASWORD", 60);
    auto& builder = play.place("ARABUILD", 120);
    play.steps(2);
    play.choose({&soldier});
    const auto of_soldier = play.orders();
    play.choose({&soldier, &builder});
    OA_CHECK(play.orders() != of_soldier);
    auto& ground = play.match().walk.world.ground;
    ground.send_carry_link(ground.carry, builder, &soldier, 0, 0, 0);
    OA_CHECK(builder.carrier != 0 && !match_calls::unit_chosen(builder));
    play.steps(1);
    OA_CHECK(play.orders() == of_soldier);
}

} // namespace

int main() {
    a_dead_units_orders_stay();
    the_panel_empties_with_its_last_unit();
    boarding_takes_a_units_orders();
    each_box_goes_back_where_it_should();
    the_right_button_presses_the_panel();
    the_order_buttons_sound();
    game_speed_is_written_at_each_step();
    stances_light_while_paused();
    switches_light_while_paused();
    help_box_follows_the_pointer();
    pointer_over_the_maps_is_the_orders();
    pages_blank_the_help_box();
    boxes_leave_no_second_pointer();
    the_word_paused_keeps_the_pointer();
    pause_holds_the_result();
    the_card_follows_the_pointer_under_a_result();
    a_unit_without_a_portrait_leaves_the_stone();
    return oa::test::check_exit_status();
}
