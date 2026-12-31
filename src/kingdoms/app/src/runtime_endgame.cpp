// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The end of a battle: beginning the finish a match reports, and resuming
// the menu a skirmish finish returns to.

#include "runtime_calls.hpp"

#include <filesystem>

namespace oa::kingdoms::app {

namespace runtime_calls {

void begin_finish(Runtime& runtime, const MatchFinish& finish) {
    if (runtime.skirmish)
        runtime.behind_dialog.reset();
    runtime.skirmish.reset();
    runtime.caller.reset();
    runtime.menu = finish.desktop;
    if (finish.game.finish_clock < 0)
        runtime.frozen = finish.picture;
    ++runtime.match_opens;
    runtime.match = std::make_unique<MatchEnd>(
        finish,
        *runtime.store,
        runtime.pending,
        runtime.story.get(),
        campaign_players_folder(runtime),
        [&runtime](const char* path) { return play_campaign_film(runtime, path); }
    );
}

void finish_battle(Runtime& runtime) {
    const auto scores = read_launch_scores(runtime);
    auto finish = take_battle_finish(*runtime.battle);
    const bool online = runtime.war_room_launch_active;
    std::filesystem::path kept;
    finish.launched_online = runtime.war_room_launch_active;
    finish.desktop->move_pointer(runtime.battle_x, runtime.battle_y);
    if (runtime.in_room) {
        runtime.lan->leave();
        kept = runtime.lan->kept_recording();
        keep_lost_recording(runtime, runtime.lan->recording_problem());
        runtime.finished_room = std::move(runtime.lan);
        if (runtime.war_room_launch_active) {
            // The scores go to the service now, and not when the player has read them.
            const auto end = close_launch(runtime, scores ? &*scores : nullptr);
            std::cout << "Kingdoms war room launch: direct packets " << end.direct_packets << '\n'
                      << std::flush;
        }
        runtime.in_room = false;
        runtime.in_multiplayer = false;
        // A network battle can end behind a page that is still open.
        runtime.options_dialog.reset();
        runtime.information = false;
    }
    runtime.showing_battle = false;
    runtime.in_setup = false;
    runtime.sound->menu();
    runtime.ground.pixels.clear();
    runtime.covered_menu.reset();
    begin_finish(runtime, finish);
    // The results stay up. Share… opens the Library on the recording; Not now
    // leaves the question and the results.
    if (online && runtime.oa_screens)
        runtime.oa_screens->tell_recorded_battle(kept);
}

void resume_finish(Runtime& runtime, const SkirmishFinish& position) {
    auto& store = *runtime.store;
    runtime.position = std::make_unique<SkirmishMatch>();
    auto& battle = *runtime.position;
    battle.resume(store, position);
    auto desktop = open_battle_desktop(store, position.side);
    std::optional<Frame> terrain;
    std::string report;
    const auto problem = check_terrain(
        runtime.keyboard,
        store,
        position.map,
        true,
        {},
        terrain,
        report,
        runtime.match_completed,
        {},
        {},
        nullptr,
        false,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        {},
        nullptr,
        runtime.played_profile.get(),
        runtime.mutators,
        runtime.mutators_folder,
        runtime.no_mutators,
        {},
        {},
        {},
        {},
        nullptr,
        {},
        nullptr,
        packages_folder(runtime)
    );
    if (!problem.empty())
        throw std::runtime_error(problem);
    Frame view(runtime.screen.width, runtime.screen.height);
    output::draw_picture(
        view,
        *terrain,
        (view.width() - terrain->width()) / 2,
        (view.height() - terrain->height()) / 2
    );
    // A counts-only position carries an outcome but no score rows.
    const auto& game = battle.game;
    const bool victory = position.players ? sim::core::session::sim_local_has_no_enemy(game) != 0
                                          : position.local_units != 0;
    if (position.players && !victory && !sim::core::session::sim_local_unit_limit_zero(game))
        throw std::runtime_error("The supplied skirmish has no result.");
    const MatchFinish finish{
        battle.game,
        battle.mission,
        battle.rules,
        &battle,
        [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            const auto& owner = *static_cast<SkirmishMatch*>(context);
            if (!ref || ref > std::size(owner.info))
                throw std::runtime_error("Unknown skirmish player.");
            return owner.info[ref - 1];
        },
        desktop,
        view,
        position.map,
        victory
    };
    begin_finish(runtime, finish);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
