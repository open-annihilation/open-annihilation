// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The side panel and the pointer of a battle: a lamp lights at its press while
// the battle is paused, the help box keeps the mana but over the leader board,
// and the pointer over the small map is that of the order a press there gives.
#include "match_setup.hpp"
#include "menu_play.hpp"
#include "skirmish.hpp"

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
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
            play.command(lamps.command);
            OA_CHECK(play.lit(lamps.on) == on && play.lit(lamps.off) != on);
        }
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

} // namespace

int main() {
    stances_light_while_paused();
    switches_light_while_paused();
    help_box_follows_the_pointer();
    pointer_over_the_maps_is_the_orders();
    return oa::test::check_exit_status();
}
