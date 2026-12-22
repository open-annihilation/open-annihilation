// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Entering and leaving a battle from the menus: the pointer the battle takes
// from the menu, entering the battle, releasing it and returning to the menu
// under it.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

void take_menu_pointer(Runtime& runtime) {
    runtime.battle_x = runtime.menu->pointer_x();
    runtime.battle_y = runtime.menu->pointer_y();
}

void enter_battle(Runtime& runtime, std::shared_ptr<LiveBattle> battle) {
    runtime.battle = std::move(battle);
    take_menu_pointer(runtime);
    runtime.showing_battle = true;
    // The overlay uses this frame until the battle draws its own, at the
    // battle's size. Only a phone battle is shorter than the menu's canvas.
    if (!runtime.ground.viewport || !runtime.frame)
        return;
    const int width = runtime.ground.viewport->first;
    const int height = runtime.ground.viewport->second;
    if (phone_battle_size(width, height) &&
        (runtime.frame->width() != width || runtime.frame->height() != height))
        runtime.frame.emplace(width, height);
}

void release_battle(Runtime& runtime) {
    runtime.showing_battle = false;
    if (runtime.story && runtime.battle)
        runtime.story->victory = battle_result(*runtime.battle);
    runtime.battle.reset();
    runtime.options_dialog.reset();
    runtime.sound->prepare_menu();
    runtime.sound->menu();
    runtime.ground.pixels.clear();
}

bool return_from_battle(Runtime& runtime) {
    // Read the seats before release_battle drops the match that holds them.
    // A scripted match has already ended, so its seats are the ones stored
    // when its last tick was checked.
    Runtime::WarRoomScoreHandoff scores{};
    const Runtime::WarRoomScoreHandoff* handed = nullptr;
    if (runtime.war_room_launch_active && runtime.launch_plan) {
        scores.game_id = runtime.launch_plan->game_id;
        scores.area_id = runtime.launch_plan->area_id;
        if (runtime.battle) {
            scores.seat_count = read_war_room_scores(
                *runtime.battle,
                scores.seats,
                war_room_score_seats,
                &scores.local_seat,
                &scores.link_flags,
                &scores.finish_clock
            );
        } else if (runtime.launch_scores) {
            const Runtime::HeldWarRoomScores& held = *runtime.launch_scores;
            scores.local_seat = held.local_seat;
            scores.link_flags = held.link_flags;
            scores.finish_clock = held.finish_clock;
            const int32_t count =
                held.seat_count < war_room_score_seats ? held.seat_count : war_room_score_seats;
            scores.seat_count = count;
            for (int32_t index = 0; index < count; ++index)
                scores.seats[index] = held.seats[index];
        }
        handed = &scores;
    }
    release_battle(runtime);
    if (runtime.in_room) {
        if (runtime.war_room_launch_active) {
            const auto end = end_launch(runtime, handed);
            if (!war_room_single_battle(runtime.online_table, false))
                show_war_room(runtime);
            std::cout << "Kingdoms war room launch: direct packets " << end.direct_packets << '\n'
                      << "Kingdoms war room launch: returned to the War Room\n"
                      << "Kingdoms war room launch: passed\n"
                      << std::flush;
            return true;
        }
        runtime.lan.reset();
        runtime.in_room = false;
        return open_panel(runtime, "selectgame");
    }
    if (!runtime.story) {
        runtime.overlay.open_menu(
            "battlemenusingle", {runtime.screen.width, runtime.screen.height}
        );
        return true;
    }
    auto& story = *runtime.story;
    story.loading_picture.reset();
    story.journal.finish(story.victory.value_or(false));
    story.victory.reset();
    if (!show_chapter(runtime))
        return false;
    bind_adventure(runtime);
    return true;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
