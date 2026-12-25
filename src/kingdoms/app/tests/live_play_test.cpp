// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A game played in a window: what is pressed while a battle loads, and the
// computers' names, which differ from one start of the game to the next.
#include "match_setup.hpp"
#include "menu_play.hpp"
#include "window.hpp"

#include "input_events.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <ctime>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms::app;
namespace automation = oa::app::automation;

using Presses = std::vector<automation::InputEvent>;

/// Where the player's monarch stands in the first view of a battle.
constexpr int32_t monarch_x = 256, monarch_y = 185;

/// A pointer button pressed and let go on the monarch.
Presses click_on_monarch() {
    automation::InputEvent event;
    event.has_point = true;
    event.x = monarch_x;
    event.y = monarch_y;
    Presses made;
    for (const auto kind :
         {automation::InputKind::pointer_move,
          automation::InputKind::button_down,
          automation::InputKind::button_up}) {
        event.kind = kind;
        made.push_back(event);
    }
    return made;
}

/// A finger put down and lifted there.
Presses tap_on_monarch() {
    Presses made = click_on_monarch();
    made.erase(made.begin());
    made.front().kind = automation::InputKind::finger_down;
    made.back().kind = automation::InputKind::finger_up;
    return made;
}

/// The pointer moved there and the gamepad button that chooses what it is on.
Presses press_pad() {
    Presses made = click_on_monarch();
    made[1] = made[2] = {};
    made[1].kind = automation::InputKind::pad_down;
    made[2].kind = automation::InputKind::pad_up;
    return made;
}

/// The installed key of the battle's menu.
Presses press_f1() {
    constexpr uint32_t f1 = 58;
    Presses made(2);
    made.front().kind = automation::InputKind::key_down;
    made.back().kind = automation::InputKind::key_up;
    made.front().scancode = made.back().scancode = f1;
    return made;
}

/// A battle whose loading screen is up while the player's hands are at work.
struct LivePlay : MenuPlay {
    LivePlay() { run.headless = false; }

    /// Takes the events that wait, as each frame does.
    void take_events() { OA_CHECK(hooks.receive_input(&run)); }

    void push(const Presses& presses) { OA_CHECK(run.window->push(presses).empty()); }

    /// Starts a battle and makes the presses once its loading screen shows.
    /// Returns whether they were made there and the battle opened.
    bool start_while(const Presses& presses) {
        if (!open_room() || !run.window)
            return false;
        // The window's own first events are not the loading screen's.
        take_events();
        const auto present = run.ground.present_loading;
        bool made = false;
        run.ground.present_loading = [&](const auto& frame) {
            present(frame);
            OA_CHECK(!run.showing_battle);
            if (!std::exchange(made, true))
                push(presses);
        };
        const bool open = begin() && run.battle->state;
        run.ground.present_loading = present;
        if (!open)
            return false;
        // The frame that started the battle goes on to its first step.
        steps(1);
        take_events();
        steps(2);
        return made;
    }

    [[nodiscard]] int selected() const { return run.battle->state->panel_selection.count; }
};

/// A press made during the loading screen chooses nobody. The same press on the battle does.
void a_press_while_loading_is_lost(const Presses& press) {
    LivePlay play;
    const bool started = play.start_while(press);
    OA_CHECK(started);
    if (!started)
        return;
    OA_CHECK(play.selected() == 0);
    play.push(press);
    play.take_events();
    play.steps(2);
    OA_CHECK(play.selected() == 1);
}

/// A key pressed during the loading screen reaches the battle.
void a_key_while_loading_is_kept() {
    LivePlay play;
    const bool started = play.start_while(press_f1());
    OA_CHECK(started);
    if (started)
        OA_CHECK(battle_menu_open(*play.run.battle));
}

/// The names follow the clock in a game someone plays, and stay the same without a window.
void the_clock_shuffles_the_names() {
    const auto now = [] { return static_cast<uint32_t>(std::time(nullptr)); };
    LivePlay live;
    const uint32_t before = now();
    OA_CHECK(live.hooks.create(&live.run));
    const uint32_t seed = live.run.setup_battle->seed;
    OA_CHECK(seed >= before && seed <= now());
    MenuPlay scripted;
    OA_CHECK(scripted.hooks.create(&scripted.run));
    OA_CHECK(scripted.run.setup_battle->seed == oa::kingdoms::ui::screens_skirmish::Battle{}.seed);
}

} // namespace

int main() {
    a_press_while_loading_is_lost(click_on_monarch());
    a_press_while_loading_is_lost(tap_on_monarch());
    a_press_while_loading_is_lost(press_pad());
    a_key_while_loading_is_kept();
    the_clock_shuffles_the_names();
    return oa::test::check_exit_status();
}
