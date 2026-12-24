// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The system's keyboard layout changed while a battle is played: the battle
// reads what the keys type again, once for each change.
#include "match_setup.hpp"
#include "menu_play.hpp"

#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <cstdint>

namespace {
using namespace oa::kingdoms::app;

void a_battle_reads_the_keyboard_again() {
    MenuPlay play;
    play.run.headless = false;
    OA_CHECK(play.start());
    if (!play.run.showing_battle || !play.run.battle || !play.run.battle->state)
        return;
    play.steps(2);
    const auto& keys = play.run.battle->state->battle_keys;
    OA_CHECK(keys.ready());
    // The window's own first events are taken before the count is read.
    const auto take_events = [&play] { OA_CHECK(play.hooks.receive_input(&play.run)); };
    take_events();
    const uint64_t before = keys.generation();
    take_events();
    OA_CHECK(keys.generation() == before);

    SDL_Event changed{};
    changed.type = SDL_EVENT_KEYMAP_CHANGED;
    OA_CHECK(SDL_PushEvent(&changed));
    take_events();
    take_events();
    OA_CHECK(keys.generation() == before + 1);
    OA_CHECK(play.run.showing_battle);
}

} // namespace

int main() {
    a_battle_reads_the_keyboard_again();
    return oa::test::check_exit_status();
}
