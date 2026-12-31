// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Entering and leaving a battle from the menus: the pointer the battle takes
// from the menu, entering the battle, releasing it and returning to the menu
// under it.

#include "runtime_brain_lab.hpp"
#include "runtime_calls.hpp"

#include "oa/kingdoms/app/hook_call.hpp"

#include <tuple>

namespace oa::kingdoms::app {

namespace runtime_calls {

void take_menu_pointer(Runtime& runtime) {
    runtime.battle_x = runtime.menu->pointer_x();
    runtime.battle_y = runtime.menu->pointer_y();
}

void take_loading_input(Runtime& runtime) {
    if (!runtime.window)
        return;
    auto& waiting = runtime.loading_input;
    if (!runtime.window->pump(0, waiting, &runtime.close_requested))
        runtime.cinema.quit = true;
    std::erase_if(waiting, [](const MenuEvent& event) {
        constexpr auto start = static_cast<int32_t>(oa::app::automation::PadButton::start);
        const bool pad = event.kind == MenuEvent::Kind::pad && !event.released;
        return event.kind == MenuEvent::Kind::press || (pad && event.key != start);
    });
}

void enter_battle(Runtime& runtime, std::shared_ptr<LiveBattle> battle) {
    take_loading_input(runtime);
    runtime.battle = std::move(battle);
    take_menu_pointer(runtime);
    // Show help at the inherited position, but wait for a focused pointer
    // event in the battle before allowing edge scrolling.
    track_menu_pointer(*runtime.battle, runtime.battle_x, runtime.battle_y, false);
    runtime.showing_battle = true;
    runtime.recording_lost = false;
}

void drop_battle(Runtime& runtime) {
    end_recording(runtime);
    // The lab reads the match, so it lets go of it first.
    forget_brain_lab(runtime);
    runtime.battle.reset();
    if (!runtime.store)
        return;
    // A campaign's files stay while its book is open.
    if (!runtime.story && runtime.store->pack_layer_mounted())
        std::ignore = runtime.store->unmount_pack_layer();
    if (runtime.store->mutator_layer_mounted())
        std::ignore = runtime.store->unmount_mutator_layer();
}

void keep_battle_speed(Runtime& runtime) {
    constexpr uint32_t fastest = 20;
    if (watched_place(*runtime.battle) || battle_has_watcher(*runtime.battle))
        return;
    const auto speed = static_cast<uint32_t>(battle_speed(*runtime.battle));
    if (speed != runtime.options.clamped_dword(
                     "InterfaceOptions", "GameSpeed", 0, fastest, platform::default_game_speed
                 ))
        runtime.options.set_dword("InterfaceOptions", "GameSpeed", speed);
}

void release_battle(Runtime& runtime) {
    runtime.showing_battle = false;
    if (runtime.story && runtime.battle)
        runtime.story->victory = battle_result(*runtime.battle);
    drop_battle(runtime);
    runtime.options_dialog.reset();
    runtime.information = false;
    runtime.sound->prepare_menu();
    runtime.sound->menu();
    runtime.ground.pixels.clear();
}

std::optional<Runtime::WarRoomScoreHandoff> read_launch_scores(const Runtime& runtime) {
    if (!runtime.war_room_launch_active || !runtime.launch_plan)
        return std::nullopt;
    Runtime::WarRoomScoreHandoff scores{};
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
        // A scripted match has already ended, so its seats are the ones stored
        // when its last tick was checked.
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
    return scores;
}

void report_running_scores(Runtime& runtime) {
    if (!runtime.lan || !runtime.battle || !runtime.lan->take_scores_due())
        return;
    if (const auto scores = read_launch_scores(runtime); scores && runtime.launch_plan->hosting)
        call_hook_or_raise<&WarRoomHooks::battle_scores>(runtime.war_room, launch_scores(*scores));
}

void return_to_war_room(Runtime& runtime) {
    show_war_room(runtime);
    std::cout << "Kingdoms war room launch: returned to the War Room\n"
              << "Kingdoms war room launch: passed\n"
              << std::flush;
}

bool return_from_battle(Runtime& runtime) {
    // Read the seats before release_battle drops the match that holds them.
    const auto scores = read_launch_scores(runtime);
    const bool watched = runtime.battle && battle_has_watcher(*runtime.battle);
    release_battle(runtime);
    if (watched)
        return open_main_menu(runtime, false);
    if (runtime.in_room) {
        if (runtime.war_room_launch_active) {
            const auto end = end_launch(runtime, scores ? &*scores : nullptr);
            std::cout << "Kingdoms war room launch: direct packets " << end.direct_packets << '\n';
            return_to_war_room(runtime);
            return true;
        }
        end_room(runtime);
        runtime.in_room = false;
        return open_game_list(runtime);
    }
    if (!runtime.story) {
        runtime.oa_screens->open_menu("battlemenusingle");
        return true;
    }
    auto& story = *runtime.story;
    std::string closing = campaign_closing(runtime);
    story.loading_picture.reset();
    story.journal.finish(story.victory.value_or(false));
    story.victory.reset();
    if (!show_chapter(runtime))
        return false;
    bind_adventure(runtime);
    if (closing.empty() || !runtime.menu)
        return true;
    return compose_menu(runtime) &&
           show_message(runtime, {"ok", std::move(closing), runtime.options.language()});
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
