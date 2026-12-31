// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "runtime_brain_lab.hpp"

#include "package_checks.hpp"
#include "runtime_brain_lab_host.hpp"
#include "runtime_calls.hpp"
#include "runtime_game_surface.hpp"
#include "runtime_map_picture.hpp"
#include "terrain.hpp"
#include "oa/app/brain_lab_desk/start_words.hpp"
#include "oa/app/brain_match/brain_notice.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/platform/files.hpp"
#include "oa/ui/map_browser/model.hpp"
#include "oa/ui/oa_layer.hpp"
#include "oa/ui/oa_layer/key_services.hpp"
#include "oa/ui/oa_layer/setup_pickers.hpp"
#include "oa/ui/replay_viewer/replay_viewer.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

namespace desk_words = oa::app::brain_lab_start;
namespace room = ui::screens_skirmish;
using namespace runtime_calls;
using oa::app::brain_lab_word;

/// The most seats a battle takes.
constexpr std::size_t most_seats = 8;
/// The alliances a player may mark, and the mark of none.
constexpr uint8_t alliance_marks = 4;
/// World units of an attribute cell.
constexpr int32_t cell_units = 16;
/// The bits of a sight word that show the ground to every seat.
constexpr uint16_t seen_by_all = 0xffff;

/// Returns the host a hook was asked of.
///
/// @param context the host
BrainLabHost& of(void* context) {
    return *static_cast<BrainLabHost*>(context);
}

/// Returns the match on screen.
///
/// @param context the host, with a battle loaded
Setup& match_of(void* context) {
    return *of(context).runtime.battle->state;
}

/// Tells whether the game's own pause holds the match.
///
/// @param state the match
bool held(const Setup& state) {
    return (state.game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0;
}

/// Gives every seat's own sight back to the match.
///
/// @param[in,out] host the lab
/// @param[in,out] state the match
void put_sight_back(BrainLabHost& host, Setup& state) {
    if (!host.aside)
        return;
    const auto& kept = *host.aside;
    std::ranges::copy(kept.words, state.sight_words.begin());
    state.rules.los_on = kept.los_on;
    state.rules.mapping_on = kept.mapping_on;
    state.radar_device.reveal = kept.reveal;
    host.aside.reset();
}

/// Shows the whole map between two ticks, when that view was chosen.
///
/// @param[in,out] host the lab
/// @param[in,out] state the match
void show_whole_map(BrainLabHost& host, Setup& state) {
    if (host.viewed >= 0 || host.aside)
        return;
    host.aside.emplace(
        BrainLabHost::Sight{
            {state.sight_words.begin(), state.sight_words.end()},
            state.rules.los_on,
            state.rules.mapping_on,
            state.radar_device.reveal
        }
    );
    std::ranges::fill(state.sight_words, seen_by_all);
    state.rules.los_on = 0;
    state.rules.mapping_on = 0;
    state.radar_device.reveal = true;
}

/// Plays one tick at the match's own pace, whatever holds the clock, with
/// what the lab does before and after it.
///
/// @param[in,out] host the lab
/// @param[in,out] state the match
/// @return false when the match did not take it
bool play_tick(BrainLabHost& host, Setup& state) {
    put_sight_back(host, state);
    // The tick is a seat's own turn, whichever seat shows.
    auto& game = state.game;
    const uint8_t shown = std::exchange(game.periodic_seat, game.local_seat);
    host.desk.replay_reloads();
    const uint16_t kept = std::exchange(game.pause_bit, uint16_t{0});
    game.clock_accum = 0;
    const bool played = advance_match(state, 1, tick::ReplayOutput::simulation) != 0;
    game.pause_bit |= kept;
    game.periodic_seat = shown;
    if (!played)
        return false;
    // A slot that holds nothing holds no unit taken from a seat.
    std::erase_if(state.taken_units, [&](const auto& taken) {
        return (state.slots[taken.first].flags & OA_KINGDOMS_UNIT_ALIVE) == 0;
    });
    host.desk.sample_tick();
    host.desk.note_debts();
    host.desk.note_pauses();
    return true;
}

/// Plays ticks one after another, until a brain.debug.pause stops them.
///
/// @param context the host
/// @param ticks the most ticks to play
/// @param budget the real time they may take; 0 for no limit
/// @return the ticks played
uint32_t play(void* context, uint32_t ticks, std::chrono::milliseconds budget) {
    auto& host = of(context);
    auto& state = match_of(context);
    const auto began = std::chrono::steady_clock::now();
    uint32_t ran = 0;
    while (ran < ticks && play_tick(host, state)) {
        ++ran;
        if (host.desk.take_stop() ||
            (budget.count() > 0 && std::chrono::steady_clock::now() - began >= budget))
            break;
    }
    show_whole_map(host, state);
    return ran;
}

/// Spends a frame's time on ticks (LiveBattle::Watcher::step).
///
/// @param context the host
/// @param[in,out] battle the battle on screen
/// @param fixed one normal tick a frame
/// @return false when the match stopped
bool step(void* context, LiveBattle& battle, bool fixed) {
    constexpr double most_seconds = 0.1;
    auto& host = of(context);
    auto& state = *battle.state;
    auto& fraction = battle.watcher->fraction;
    const double now = elapsed(nullptr);
    const double span =
        fixed ? 1.0
        : host.last_frame == 0.0
            ? 0.0
            : std::clamp(now - host.last_frame, 0.0, most_seconds) * normal_clock_scale;
    host.last_frame = now;
    if (!held(state) && !state.pause_covered && !battle_menu_open(battle)) {
        fraction += span * state.speed.target / platform::default_game_speed;
        const auto count = static_cast<uint32_t>(fraction);
        fraction -= count;
        if (count != 0)
            play(context, count, {});
        if (held(state))
            fraction = 0;
    }
    show_whole_map(host, state);
    state.hooks.list_units(&state);
    state.hooks.refresh_desktop(&state, 1, 1);
    return state.load_failure.empty() && state.order_problem.empty();
}

// -- Starting and ending -----------------------------------------------------

/// Reads the sides a seat may play.
///
/// @param store the installation with its archives mounted
/// @param[out] game a match to note them in, or null
/// @return their names; empty when they cannot be read
std::vector<std::string> read_sides(const AssetStore& store, KingdomsGame* game) {
    const auto table = std::make_unique<data::defs_sides::SideTable>();
    std::vector<std::string> names;
    if (!read_table(store, "gamedata/sidedata.tdf", *table, data::defs_sides::load_text))
        return names;
    for (const auto& side : std::span(table->sides).first(static_cast<std::size_t>(table->count))) {
        if (side.commander[0] == '\0')
            break;
        names.emplace_back(side.name, strnlen(side.name, sizeof side.name));
    }
    if (game != nullptr)
        data::defs_sides::store(game, table.get());
    return names;
}

/// Lists the maps a battle on this machine may play.
///
/// @param runtime the run
/// @return their names, in the room's order
std::vector<std::string> playable_maps(const Runtime& runtime) {
    auto packs = pack_maps(packages_folder(runtime), iron_plague_installed(runtime));
    std::erase_if(packs, [](const auto& pack) { return pack.blocked; });
    return room::map_names(*runtime.store, true, runtime.played_side(), runtime.user_folder, packs);
}

/// Mounts a pack's map while it is read, and lets it go.
class MapInReach {
  public:

    /// Mounts the map when it is a pack's.
    MapInReach(Runtime& runtime, std::string_view map)
        : store_(*runtime.store),
          problem_(
              select_pack_map(store_, packages_folder(runtime), map, iron_plague_installed(runtime))
          ) {}

    ~MapInReach() {
        if (store_.pack_layer_mounted())
            std::ignore = store_.unmount_pack_layer();
    }

    MapInReach(const MapInReach&) = delete;
    MapInReach& operator=(const MapInReach&) = delete;

    /// @return why the map cannot be read; empty when it can
    [[nodiscard]] const std::string& problem() const { return problem_; }

  private:

    AssetStore& store_;
    std::string problem_;
};

/// Returns the name a seat's player has in the battle.
///
/// @param host the lab
/// @param seat the setup's seat
/// @param number the seat's number, from 1
/// @return the brain's name, or the computer player's
std::string player_name(const BrainLabHost& host, const oa::app::BrainLabSeat& seat, int number) {
    const auto& hooks = host.desk.hooks();
    if (oa::app::brain_lab_seat_folder(seat.brain)) {
        std::string error;
        if (const auto brain = read_seat_brain(oa::platform::path_from_utf8(seat.brain), error))
            return brain->manifest.name;
    } else if (!oa::app::brain_lab_seat_builtin(seat.brain)) {
        if (const auto named = hooks.brain_name(hooks.context, seat.brain, seat.level))
            return named->name;
    }
    return "Computer " + std::to_string(number);
}

/// Seats a setup's players in a room of their own.
///
/// @param[in,out] host the lab
/// @param setup the setup, already checked
/// @param seed the match's seed
/// @return the room
std::shared_ptr<room::Battle>
make_room(BrainLabHost& host, const oa::app::BrainLabSetup& setup, uint32_t seed) {
    auto& runtime = host.runtime;
    const auto& played = *runtime.setup_battle;
    auto seated = std::make_shared<room::Battle>();
    seated->map = setup.map;
    seated->seed = seed;
    seated->watched = true;
    seated->unit_ceiling = played.unit_ceiling;
    seated->unit_floor = played.unit_floor;
    seated->unit_start = played.unit_start;
    seated->suppress_expansion = played.suppress_expansion;
    // The rules the skirmish room was left with, or its first ones.
    seated->rules = played.rules.favorite_units > 0 ? played.rules : runtime.skirmish_rules;

    const auto game = std::make_unique<KingdomsGame>();
    std::ignore = read_sides(*runtime.store, &seated->game);
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info{};
    for (std::size_t index = 0; index < setup.seats.size(); ++index) {
        const auto& seat = setup.seats[index];
        auto& player = game->players[index];
        player.occupied = 1;
        player.index = static_cast<uint8_t>(index);
        player.status = tick::seat_mode_remote;
        player.player_info = static_cast<oa_ref32>(index + 1);
        const auto name = player_name(host, seat, static_cast<int>(index) + 1);
        name.copy(player.name, sizeof player.name - 1);
        info[index].side = static_cast<uint8_t>(seat.side);
        info[index].colour = static_cast<uint8_t>(index);
        sim::core::phases::info_alliance_mark(info[index]).mark =
            seat.team == 0 ? alliance_marks : static_cast<uint8_t>(seat.team - 1);
    }
    room::seat_players(*seated, *game, info);
    for (std::size_t index = 0; index < setup.seats.size(); ++index) {
        const auto& seat = setup.seats[index];
        if (oa::app::brain_lab_seat_builtin(seat.brain))
            continue;
        oa::ui::brain_picker::Choice choice{seat.brain, seat.level, seat.options};
        room::choose_brain(*seated, static_cast<int32_t>(index), choice, false);
    }
    return seated;
}

/// Says why a setup cannot be played before anything is loaded.
///
/// @param[in,out] host the lab, whose sides are read
/// @param setup the setup
/// @return the reason, or empty
std::string setup_problem(BrainLabHost& host, const oa::app::BrainLabSetup& setup) {
    auto& runtime = host.runtime;
    std::string problem;
    if (!oa::app::check_brain_lab_setup(setup, problem))
        return problem;
    host.sides = read_sides(*runtime.store, nullptr);
    const auto& hooks = host.desk.hooks();
    if (setup.seats.size() > most_seats)
        return brain_lab_word(
            desk_words::map_too_small,
            {{"map", setup.map},
             {"count", std::to_string(most_seats)},
             {"seats", std::to_string(setup.seats.size())}}
        );
    for (std::size_t index = 0; index < setup.seats.size(); ++index) {
        const auto& seat = setup.seats[index];
        const auto number = std::to_string(index + 1);
        if (std::cmp_greater_equal(seat.side, host.sides.size()))
            return brain_lab_word(
                desk_words::seat_side,
                {{"number", number},
                 {"side", std::to_string(seat.side)},
                 {"count", std::to_string(host.sides.size())}}
            );
        if (seat.team > alliance_marks)
            return brain_lab_word(
                desk_words::seat_team,
                {{"number", number},
                 {"team", std::to_string(seat.team)},
                 {"count", std::to_string(alliance_marks)}}
            );
        if (oa::app::brain_lab_seat_builtin(seat.brain))
            continue;
        std::filesystem::path folder;
        if (oa::app::brain_lab_seat_folder(seat.brain)) {
            folder = oa::platform::path_from_utf8(seat.brain);
        } else {
            const auto listing = seat_brains(packages_folder(runtime));
            const auto* found = oa::data::brain_library::find(listing, seat.brain);
            if (found != nullptr)
                folder = found->folder;
            else
                problem = "the brain is not installed";
        }
        // The shipped brain's folder is its archive, which the match reads.
        if (problem.empty() && std::filesystem::is_directory(folder)) {
            oa::app::ResolvedSeat resolved;
            const auto brain = read_seat_brain(folder, problem);
            if (brain)
                std::ignore = hooks.resolve(hooks.context, *brain, seat, resolved, problem);
        }
        if (!problem.empty())
            return brain_lab_word(
                desk_words::seat_not_seated,
                {{"number", number},
                 {"brain",
                  oa::app::brain_lab_seat_folder(seat.brain)
                      ? oa::platform::path_to_utf8(folder.filename())
                      : seat.brain},
                 {"reason", problem}}
            );
    }
    const auto maps = playable_maps(runtime);
    if (std::ranges::find(maps, setup.map) == maps.end())
        return brain_lab_word(desk_words::map_not_installed, {{"map", setup.map}});
    const MapInReach reach(runtime, setup.map);
    if (!reach.problem().empty())
        return reach.problem();
    MapMeasure measured;
    if (auto error = measure_map(*runtime.store, setup.map, false, runtime.played_side(), measured);
        !error.empty())
        return error;
    if (measured.starts < setup.seats.size())
        return brain_lab_word(
            desk_words::map_too_small,
            {{"map", setup.map},
             {"count", std::to_string(measured.starts)},
             {"seats", std::to_string(setup.seats.size())}}
        );
    return {};
}

/// Starts a setup's battle and shows it.
///
/// @param[in,out] host the lab, with no battle on screen
/// @param setup the setup, already checked
/// @param replay the seats play the code their last battle started with
/// @return why it did not start, or empty
std::string build(BrainLabHost& host, const oa::app::BrainLabSetup& setup, bool replay) {
    auto& runtime = host.runtime;
    auto& desk = host.desk;
    auto& state = desk.state();
    state.setup = setup;
    state.has_setup = true;
    const auto asked_seed = runtime.seed;
    host.seed = setup.seed.value_or(asked_seed.value_or(
        static_cast<uint32_t>(
            std::chrono::system_clock::now().time_since_epoch().count() & INT32_MAX
        )
    ));
    host.seating.packages = {};
    if (replay)
        std::ranges::copy_n(
            state.started_packages.begin(),
            static_cast<std::ptrdiff_t>(
                std::min(state.started_packages.size(), host.seating.packages.size())
            ),
            host.seating.packages.begin()
        );
    host.viewed = -1;
    host.last_frame = 0;
    host.aside.reset();
    // The seats' prints, stops and brain log go to the streams from the
    // first call.
    desk.start_streams(setup.seats.size());
    host.building = true;
    runtime.seed = host.seed;
    auto refused =
        start_watched_battle(runtime, make_room(host, setup, host.seed), step, &host, host.seating);
    runtime.seed = asked_seed;
    host.building = false;
    if (!lab_battle_loaded(runtime)) {
        state.collecting = false;
        return refused.empty() ? brain_lab_word(desk_words::match_not_built) : refused;
    }
    runtime.battle->state->watched_drawing = {&host, draw_brain_lab};
    desk.stamp_seats(replay);
    desk.match_started();
    show_whole_map(host, *runtime.battle->state);
    desk.open_panels();
    std::cerr << "brain lab: started " << setup.map << " with " << setup.seats.size()
              << " seats, seed " << host.seed << '\n';
    return {};
}

/// Starts a setup's battle from the main menu.
///
/// @param context the host
/// @param setup the setup
/// @return why it did not start, or empty
std::string start(void* context, const oa::app::BrainLabSetup& setup) {
    auto& host = of(context);
    if (auto problem = setup_problem(host, setup); !problem.empty())
        return problem;
    // Another setup's battle starts with the editor closed; a Restart keeps it.
    host.desk.close_editor();
    return build(host, setup, false);
}

/// Leaves the battle on screen and starts a setup's battle again.
///
/// @param context the host
/// @param setup the setup
/// @param replay the battle replays the one on screen
/// @return why it did not start, or empty
std::string start_again(void* context, const oa::app::BrainLabSetup& setup, bool replay) {
    auto& host = of(context);
    auto& runtime = host.runtime;
    std::optional<CameraStand> stood;
    if (replay && runtime.battle->state->camera)
        stood = runtime.battle->state->camera->stand();
    const int32_t viewed = host.viewed;
    release_battle(runtime);
    if (auto refused = build(host, setup, replay); !refused.empty() || !replay)
        return refused;
    host.desk.show_view(viewed);
    if (stood && runtime.battle->state->camera)
        runtime.battle->state->camera->take_stand(*stood);
    return {};
}

/// Goes to the main menu and tells why a battle did not start.
///
/// @param context the host
/// @param reason why
void refuse(void* context, std::string_view reason) {
    auto& runtime = of(context).runtime;
    std::cerr << "brain lab: cannot start: " << reason << '\n';
    if (!main_buttons_visible(runtime) || runtime.showing_battle)
        std::ignore = open_main_menu(runtime, false);
    runtime.oa_screens->notice_now(
        "brain-lab-refused",
        std::string(oa::data::languages::interface_text("Brain Lab")),
        brain_lab_word(desk_words::cannot_start, {{"reason", reason}})
    );
}

/// Ends the battle on screen and shows its results.
///
/// @param context the host
void end(void* context) {
    auto& host = of(context);
    auto& state = match_of(context);
    put_sight_back(host, state);
    state.game.link_flags |= OA_KINGDOMS_LINK_CLEARED | OA_KINGDOMS_LINK_LOCAL_LOST;
    state.game.finish_clock = 0;
    host.desk.forget_match();
    finish_battle(host.runtime);
}

// -- Seats -------------------------------------------------------------------

/// Returns how a seat is named and coloured.
///
/// @param context the host
/// @param seat the seat
oa::app::BrainLabSeatFace face(void* context, uint8_t seat) {
    oa::app::BrainLabSeatFace shown;
    if (!lab_battle_loaded(of(context).runtime) || seat >= OA_KINGDOMS_PLAYER_COUNT)
        return shown;
    auto& state = match_of(context);
    shown.name = brain_match_reading(state.brain_match.get(), seat).name;
    const auto ink =
        oa::ui::replay_viewer::player_ink(state.info[seat].colour).in(oa::ui::kit::olive_tones);
    shown.colour = {ink.r, ink.g, ink.b};
    return shown;
}

/// Reads every seat: its mana, its units and its brain's use.
///
/// @param context the host
/// @param[in,out] seats where the seats are read to, in player order
void read_seats(void* context, std::span<oa::app::BrainLabSeatReading> seats) {
    auto& state = match_of(context);
    const auto sources = brain_sources(state);
    for (const auto& unit : state.slots) {
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE) || unit.seat_byte >= seats.size())
            continue;
        auto& owner = seats[unit.seat_byte];
        ++owner.units;
        // A finished unit that moves counts toward the army, at its cost.
        const auto& type = state.definitions.at(unit.def);
        if (unit.build_remaining == 0.0F && type.max_velocity > 0)
            owner.army += oa::app::brain_match_whole(static_cast<double>(type.build_cost));
    }
    for (std::size_t seat = 0; seat < seats.size(); ++seat) {
        auto& read = seats[seat];
        const auto pool =
            seat < OA_KINGDOMS_PLAYER_COUNT ? state.game.players[seat].float_object : oa_ref32{};
        if (pool != 0 && std::cmp_less_equal(pool, sources.pool_count))
            read.stored[0] =
                oa::app::brain_match_whole(static_cast<double>(sources.pools[pool - 1].level));
        const auto brain = brain_match_reading(state.brain_match.get(), static_cast<uint8_t>(seat));
        read.instructions = brain.instructions;
        read.sandbox = brain.sandbox;
        read.refused = {
            brain.orders.not_own,
            brain.orders.dead,
            brain.orders.not_seen,
            brain.orders.not_buildable,
            brain.orders.over_limit,
            brain.orders.by_engine
        };
    }
}

/// Shows a seat's view, or the whole map.
///
/// @param context the host
/// @param seat the seat; -1 for the whole map
void view(void* context, int32_t seat) {
    auto& host = of(context);
    auto& state = match_of(context);
    put_sight_back(host, state);
    host.viewed = seat;
    const auto shown =
        seat < 0 ? static_cast<uint8_t>(state.game.local_seat) : static_cast<uint8_t>(seat);
    if (auto problem = show_seat_view(state, shown); !problem.empty())
        std::cerr << "open-annihilation: brain lab: " << problem << '\n';
    if (seat < 0) {
        show_whole_map(host, state);
        return;
    }
    const bool in_view = std::ranges::any_of(state.slots, [&](const KingdomsUnit& unit) {
        return unit.seat_byte == shown && (unit.flags & OA_KINGDOMS_UNIT_ALIVE) &&
               present::view::console_test_point_in_view(
                   state.game, {unit.pos_x, unit.pos_y, unit.pos_z}
               ) != 0;
    });
    if (!in_view)
        centre_on_seat(state, shown);
}

// -- Brains ------------------------------------------------------------------

/// Applies a seat's level and options to a brain.
///
/// @param installed the brain
/// @param seat the setup's seat
/// @param[out] resolved the seat as the brain plays it
/// @param[out] error why the brain does not offer them
/// @return false when it does not
bool resolve(
    void* /*context*/,
    const oa::app::InstalledBrain& installed,
    const oa::app::BrainLabSeat& seat,
    oa::app::ResolvedSeat& resolved,
    std::string& error
) {
    if (!oa::app::resolve_package_seat(installed, seat.level, seat.options, true, resolved, error))
        return false;
    resolved.difficulty = static_cast<int32_t>(resolved.manifest_difficulty);
    return true;
}

/// Seats new code in place of a seat's, with what the old code saved.
///
/// @param context the host
/// @param seat the seat
/// @param installed the new code
/// @param resolved its level and options
/// @param classic_calls the code is given Classic's calls
/// @return what came of it
oa::app::BrainLabReseated reseat(
    void* context,
    uint8_t seat,
    const oa::app::InstalledBrain& installed,
    const oa::app::ResolvedSeat& resolved,
    bool classic_calls
) {
    auto& host = of(context);
    auto& state = match_of(context);
    // The new code's `start` sees what its seat sees.
    put_sight_back(host, state);
    auto* brains = state.brain_match.get();
    const auto outcome = brain_match_reseat(brains, seat, installed, resolved, classic_calls);
    oa::app::BrainLabReseated result;
    result.saved = outcome.saved;
    result.saved_bytes = outcome.saved_bytes;
    result.error = outcome.seated.error;
    result.playing = brain_match_playing(brains, seat);
    if (outcome.seated.result != oa::sim::brains::SeatResult::seated) {
        const auto stop = brain_match_stopped(brains, seat);
        result.failure =
            stop.reason.empty() ? std::string(oa::app::brain_lab_not_seated) : stop.reason;
        // The original computer player takes the seat, as after a stop.
        state.game.players[seat].status = tick::seat_mode_remote;
        state.ai_hooks[seat].enabled = true;
        const auto line = oa::app::brain_notice(
            oa::app::brain_stopped_words, installed.manifest.name, result.failure
        );
        announce_battle_line(&state, line.c_str());
    }
    show_whole_map(host, state);
    return result;
}

// -- The setup screen --------------------------------------------------------

/// Returns the skirmish room's map, or the first one a battle can play.
///
/// @param context the host
/// @return the map; empty when none is installed
std::string first_map(void* context) {
    const auto& runtime = of(context).runtime;
    const auto maps = playable_maps(runtime);
    const auto& chosen = runtime.setup_battle->map;
    if (std::ranges::find(maps, chosen) != maps.end())
        return chosen;
    return maps.empty() ? std::string{} : maps.front();
}

/// Draws a picture into the setup screen's square, keeping its shape.
///
/// @param picture the picture
/// @return the square, four bytes a pixel; empty for no picture
std::vector<uint8_t> square_picture(const oa::ui::library::MapPicture& picture) {
    constexpr auto side = static_cast<std::size_t>(oa::app::brain_lab_preview_pixels);
    constexpr std::size_t channels = 4;
    if (picture.width == 0 || picture.height == 0 ||
        picture.rgba.size() < std::size_t{picture.width} * picture.height * channels)
        return {};
    const std::size_t longest = std::max(picture.width, picture.height);
    const std::size_t wide = picture.width * side / longest;
    const std::size_t high = picture.height * side / longest;
    const std::size_t left = (side - wide) / 2;
    const std::size_t top = (side - high) / 2;
    std::vector<uint8_t> square(side * side * channels);
    for (std::size_t y = 0; y < high; ++y) {
        for (std::size_t x = 0; x < wide; ++x) {
            const std::size_t from =
                (y * picture.height / high * picture.width + x * picture.width / wide) * channels;
            const std::size_t to = ((top + y) * side + left + x) * channels;
            std::copy_n(
                picture.rgba.begin() + static_cast<std::ptrdiff_t>(from),
                channels,
                square.begin() + static_cast<std::ptrdiff_t>(to)
            );
        }
    }
    return square;
}

/// Reads a map for the setup screen.
///
/// @param context the host
/// @param map the map, as the skirmish map list names it
/// @return what was read
oa::app::BrainLabMap read_map(void* context, const std::string& map) {
    auto& runtime = of(context).runtime;
    oa::app::BrainLabMap read;
    read.title = map;
    for (const auto& pack : pack_maps(packages_folder(runtime), iron_plague_installed(runtime)))
        if (pack.name == map)
            read.title = pack.caption;
    const MapInReach reach(runtime, map);
    if (!reach.problem().empty())
        return read;
    const auto& store = *runtime.store;
    const auto facts = map_file_facts(store, map, runtime.user_folder);
    read.size = facts.size;
    read.players = oa::ui::map_browser::base_map_players(facts.numplayers, facts.starts).players;
    MapMeasure measured;
    if (measure_map(store, map, false, runtime.played_side(), measured).empty()) {
        read.squares_wide = static_cast<int32_t>(measured.columns);
        read.squares_high = static_cast<int32_t>(measured.rows);
        std::vector<oa::app::brain_lab_setup::Start> places;
        for (const auto& [x, z] : measured.places)
            places.push_back({static_cast<int32_t>(places.size()), x * cell_units, z * cell_units});
        // One set of start positions serves every count of seats.
        read.starts.fill(places);
    }
    read.picture =
        square_picture(read_map_picture(store, map, runtime.played_side(), runtime.user_folder));
    return read;
}

/// Returns the name of an installed brain and of its level.
///
/// @param context the host
/// @param id the brain
/// @param level the level's id; empty for the first
/// @return the names; nothing when the brain is not installed
std::optional<oa::app::BrainLabBrainName>
brain_name(void* context, std::string_view id, std::string_view level) {
    const auto listing = seat_brains(packages_folder(of(context).runtime));
    const auto* found = oa::data::brain_library::find(listing, id);
    if (found == nullptr)
        return std::nullopt;
    oa::app::BrainLabBrainName name{found->manifest.name, {}};
    for (const auto& offered : found->manifest.levels) {
        if (level.empty() || offered.id == level) {
            name.level = offered.name;
            break;
        }
    }
    return name;
}

/// Fills what the lab asks about the match on screen, its clock and its end.
///
/// @param[in,out] hooks the lab's hooks
void bind_match(oa::app::BrainLabHooks& hooks) {
    hooks.loaded = [](void* context) { return lab_battle_loaded(of(context).runtime); };
    hooks.windowed = [](void* context) { return of(context).runtime.oa_screens != nullptr; };
    hooks.tick = [](void* context) { return match_of(context).game.sim_tick; };
    hooks.seed = [](void* context) { return of(context).seed; };
    hooks.speed = [](void* context) {
        const int32_t target = match_of(context).speed.target - platform::default_game_speed;
        return oa::app::BrainLabSpeed{target, target};
    };
    hooks.paused = [](void* context) { return held(match_of(context)); };
    hooks.pause = [](void* context, bool paused) {
        auto& bits = match_of(context).game.pause_bit;
        bits = static_cast<uint16_t>(
            paused ? bits | OA_KINGDOMS_PAUSE_BIT : bits & ~OA_KINGDOMS_PAUSE_BIT
        );
    };
    hooks.menu_open = [](void* context) {
        const auto& runtime = of(context).runtime;
        return runtime.options_dialog != nullptr || runtime.chooser != nullptr ||
               battle_menu_open(*runtime.battle);
    };
    hooks.covered = [](void* context) {
        const auto& runtime = of(context).runtime;
        return runtime.photo && runtime.photo->open();
    };
    hooks.finished = [](void* context) { return match_of(context).game.finish_clock >= 0; };
    // The lab's own end rule decides: the game's asks whether the person won.
    hooks.decided = hooks.finished;
    hooks.blocked = [](void* context) {
        const auto& state = match_of(context);
        return !state.load_failure.empty() || !state.order_problem.empty();
    };
    hooks.play = play;
    hooks.menu_free = [](void* context) {
        const auto& runtime = of(context).runtime;
        return main_buttons_visible(runtime) && !runtime.showing_battle && !runtime.match &&
               !runtime.story && !runtime.options_dialog &&
               runtime.destination == menu::Destination::none && !runtime.oa_screens->modal();
    };
    hooks.menu_shown = [](void* context) {
        const auto& runtime = of(context).runtime;
        return main_buttons_visible(runtime) && !runtime.showing_battle && !runtime.match;
    };
    hooks.start = start;
    hooks.start_again = start_again;
    hooks.refuse = refuse;
    hooks.end = end;
}

/// Fills what the lab asks about the seats and their brains.
///
/// @param[in,out] hooks the lab's hooks
void bind_seats(oa::app::BrainLabHooks& hooks) {
    hooks.face = face;
    hooks.read_seats = read_seats;
    hooks.debt = [](void* context, uint8_t seat) {
        return brain_match_reading(match_of(context).brain_match.get(), seat).debt;
    };
    hooks.post = [](void* context, const std::string& text) {
        announce_battle_line(&match_of(context), text.c_str());
    };
    hooks.viewed = [](void* context) { return of(context).viewed; };
    hooks.view = view;
    hooks.brains_folder = [](void* context) {
        return packages_folder(of(context).runtime) /
               std::string(oa::data::brain_library::brains_folder_name);
    };
    hooks.read_brain = [](void*, const std::filesystem::path& folder, std::string& error) {
        return read_seat_brain(folder, error);
    };
    hooks.resolve = resolve;
    hooks.package = [](void* context, uint8_t seat) {
        return brain_match_package(match_of(context).brain_match.get(), seat);
    };
    hooks.copy_files = [](void* context, std::string_view id) {
        return classic_kingdoms_files(packages_folder(of(context).runtime), id);
    };
    hooks.classic_copy = [](void* context, const std::filesystem::path& folder) {
        return classic_kingdoms_copy(packages_folder(of(context).runtime), folder);
    };
    hooks.reseat = reseat;
}

/// Fills what the lab's setup screen and the run's shell answer.
///
/// @param[in,out] hooks the lab's hooks
void bind_shell(oa::app::BrainLabHooks& hooks) {
    hooks.first_map = first_map;
    hooks.read_map = read_map;
    hooks.random_starts = [](void* context) {
        const auto& runtime = of(context).runtime;
        const auto& played = runtime.setup_battle->rules;
        return (played.favorite_units > 0 ? played : runtime.skirmish_rules)
                   .random_start_locations != 0;
    };
    hooks.sides = [](void* context) {
        auto& host = of(context);
        host.sides = read_sides(*host.runtime.store, nullptr);
        return host.sides;
    };
    hooks.seat_colour = [](void*, std::size_t seat) -> std::optional<oa::ui::kit::Colour> {
        return oa::ui::replay_viewer::player_ink(static_cast<int>(seat));
    };
    hooks.brain_name = brain_name;
    hooks.pick_brain = [](void* context, oa::app::BrainPickerRequest request) {
        auto& runtime = of(context).runtime;
        list_brains_again(runtime);
        std::ignore =
            oa::ui::oa_layer::open_brain_picker(runtime.oa_screens->layer(), std::move(request));
    };
    hooks.browse_maps = [](void* context, const std::string&) {
        of(context).runtime.oa_screens->open_map_browser();
    };
    hooks.layer = [](void* context) -> oa::ui::oa_layer::OaLayer& {
        return of(context).runtime.oa_screens->layer();
    };
    hooks.preference = [](void* context, std::string_view key) {
        return of(context).runtime.oa_screens->preference(key);
    };
    hooks.keep_preference = [](void* context, std::string_view key, const std::string& value) {
        of(context).runtime.oa_screens->keep_preference(key, value);
    };
    hooks.key_means =
        [](void* context, std::string_view action, uint32_t sdl_key, uint16_t modifiers) {
            return of(context).runtime.oa_screens->key_means(action, sdl_key, modifiers);
        };
    hooks.key_fired = [](void* context, std::string_view action) {
        return std::ranges::any_of(of(context).runtime.oa_screens->fired(), [&](const auto& fired) {
            return fired.action == action && fired.phase == oa::ui::key_bindings::Phase::pressed;
        });
    };
}

/// Makes the lab's hooks over a run.
///
/// @param host the lab, not yet made whole
/// @return the hooks
oa::app::BrainLabHooks make_hooks(BrainLabHost* host) {
    oa::app::BrainLabHooks hooks;
    hooks.context = host;
    hooks.game.resources = {"Mana", ""};
    hooks.game.most_seats = most_seats;
    hooks.game.built_in_levels = false;
    hooks.game.teams = alliance_marks;
    bind_match(hooks);
    bind_seats(hooks);
    bind_shell(hooks);
    bind_brain_lab_units(hooks);
    return hooks;
}

/// Returns the run's lab, making it at the first use.
///
/// @param[in,out] runtime the run
BrainLabHost& lab_of(Runtime& runtime) {
    if (!runtime.brain_lab)
        runtime.brain_lab = std::make_shared<BrainLabHost>(runtime);
    return *runtime.brain_lab;
}

} // namespace

BrainLabHost::BrainLabHost(Runtime& run) : runtime(run), desk(make_hooks(this)) {
    auto& watch = seating.watch;
    watch.context = this;
    watch.log.context = this;
    watch.log.lines = [](void* context, std::string_view text) { of(context).desk.take_log(text); };
    watch.prints.context = this;
    watch.prints.printed = [](void* context, uint8_t seat, uint32_t tick, std::string_view line) {
        of(context).desk.take_print(seat, tick, line);
    };
    watch.stopped = [](void* context,
                       uint8_t seat,
                       uint32_t tick,
                       const oa::data::script_host::ScriptError& error) {
        auto& lab = of(context).desk;
        lab.take_brain_stop(seat, tick, error);
        lab.pause_for_stop(seat, tick, error);
    };
    watch.cut = [](void* context,
                   uint8_t seat,
                   uint32_t tick,
                   const oa::data::script_host::ScriptError& error) {
        of(context).desk.take_cut(seat, tick, error);
    };
}

bool lab_battle_loaded(const Runtime& runtime) {
    return runtime.showing_battle && runtime.battle && runtime.battle->state &&
           runtime.battle->watcher;
}

namespace runtime_calls {

bool brain_lab_running(const Runtime& runtime) {
    return runtime.brain_lab && runtime.brain_lab->desk.running();
}

void advance_brain_lab(Runtime& runtime) {
    if (!runtime.brain_lab)
        return;
    auto& desk = runtime.brain_lab->desk;
    if (lab_battle_loaded(runtime)) {
        if (const auto pressed = std::exchange(runtime.battle->state->watched_press, {});
            pressed && *pressed != 0 && *pressed != desk.inspected())
            desk.inspect(*pressed);
    }
    desk.advance();
}

bool open_brain_lab(Runtime& runtime, std::string_view first_brain) {
    list_brains_again(runtime);
    return lab_of(runtime).desk.open_setup(first_brain);
}

void forget_brain_lab(Runtime& runtime) {
    if (!runtime.brain_lab || runtime.brain_lab->building)
        return;
    runtime.brain_lab->aside.reset();
    runtime.brain_lab->desk.forget_match();
}

void restart_brain_lab(Runtime& runtime) {
    if (brain_lab_running(runtime))
        runtime.brain_lab->desk.restart();
}

bool take_brain_lab_action(Runtime& runtime, std::string_view action) {
    return brain_lab_running(runtime) && runtime.brain_lab->desk.action(action);
}

bool brain_lab_setup_open(const Runtime& runtime) {
    return runtime.brain_lab && runtime.oa_screens &&
           runtime.oa_screens->layer().find(oa::app::brain_lab_setup::screen_name) != nullptr;
}

std::string brain_lab_map(const Runtime& runtime) {
    return runtime.brain_lab ? runtime.brain_lab->desk.state().setup.map : std::string{};
}

void choose_brain_lab_map(Runtime& runtime, const std::string& map) {
    if (runtime.brain_lab)
        runtime.brain_lab->desk.choose_map(map);
}

uint16_t brain_lab_inspected(const Runtime& runtime) {
    return brain_lab_running(runtime) ? runtime.brain_lab->desk.inspected() : uint16_t{0};
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
