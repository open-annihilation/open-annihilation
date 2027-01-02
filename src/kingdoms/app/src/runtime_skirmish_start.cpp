// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starting a skirmish battle: from the setup, or from a saved skirmish
// resumed, and the map stem the battle is named by.
//
// Also check_match, which loads the match any start asks for and plays it.

#include "match_setup.hpp"
#include "recording_keyframes.hpp"

#include "campaign.hpp"
#include "campaign_restore.hpp"
#include "game_sound.hpp"
#include "input_script.hpp"
#include "lan.hpp"
#include "loading.hpp"
#include "match_keys.hpp"
#include "match_state.hpp"
#include "menu_controls.hpp"
#include "package_checks.hpp"
#include "runtime.hpp"
#include "runtime_brain_lab.hpp"
#include "runtime_calls.hpp"
#include "runtime_camera.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"

#include "oa/app/brain_match/brain_notice.hpp"
#include "oa/app/mutators_memory/questions.hpp"
#include "oa/app/content/save_notes.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/base/sha256.hpp"
#include "oa/base/text.hpp"
#include "oa/data/key_library/library.hpp"
#include "oa/data/limits.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/data/saves/save_mod.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/app/brain_play.hpp"
#include "oa/kingdoms/app/extension.hpp"
#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/data/content_digest.hpp"
#include "oa/kingdoms/data/defs_movement.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/netgame/records/record_types.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/ui/console/message_ring.hpp"
#include "oa/kingdoms/ui/frontend/dialogs.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/platform/memory_status.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#if __has_include("oa_engine_build.hpp")
#include "oa_engine_build.hpp"
#endif

namespace oa::kingdoms::app {

namespace runtime_calls {

namespace memory = oa::app::mutators_memory;

namespace {

/// Stores a setup's last set, or clears only its key for Forget it.
void store_mutators(const Runtime& runtime, const oa::data::mutators::Loadout& loadout) {
    if (!runtime.preferences_file)
        return;
    try {
        const std::string key(skirmish_mutators_key);
        auto values = prefs::load(*runtime.preferences_file);
        if (!loadout.entries.empty())
            values[key] = oa::data::mutators::canonical_loadout(loadout);
        else if (!values.erase(key))
            return;
        prefs::save(*runtime.preferences_file, values);
    } catch (const std::exception& error) {
        write_problem(error.what());
    }
}

/// Asks before removing anything from the setup. A refusal of the list as
/// a whole has no single id to leave out, so the retry plays without the set.
void offer_mutator_retry(Runtime& runtime, std::vector<oa::app::MutatorStartStop> stops) {
    auto asked = memory::start_question(stops);
    const auto retry = asked.primary_button;
    runtime.oa_screens->prompt(
        std::move(asked), [&runtime, stops = std::move(stops), retry](int32_t button) {
            if (button != retry)
                return;
            std::vector<std::string> among;
            for (const auto& one : runtime.mutators)
                among.push_back(one.manifest.id);
            const auto drop = memory::stopped_ids(runtime.mutators_folder, among, stops);
            if (!runtime.launch_mutators)
                runtime.launch_mutators = {runtime.mutators, runtime.no_mutators};
            std::erase_if(runtime.mutators, [&](const auto& one) {
                return drop.empty() || drop.contains(one.manifest.id);
            });
            (void)start_skirmish(runtime);
        }
    );
}

/// Keeps the map, players and rules a loaded battle was saved with.
std::shared_ptr<ui::screens_skirmish::Battle>
loaded_battle(const Setup& setup, const std::string& map) {
    auto battle = std::make_shared<ui::screens_skirmish::Battle>();
    battle->map = map;
    battle->rules = setup.rules;
    ui::screens_skirmish::seat_players(*battle, setup.game, setup.info);
    return battle;
}

/// Tells the player why the battle they asked for is not on the screen.
///
/// @param[in,out] runtime the run
/// @param problem why, or empty when the match only did not finish loading
void tell_refused_start(Runtime& runtime, std::string_view problem) {
    namespace languages = oa::data::languages;
    const auto reason =
        problem.empty() ? languages::interface_text("the match could not be built") : problem;
    runtime.oa_screens->notice_now(
        "battle-refused",
        "Open Annihilation",
        oa::app::fill_notice_token(
            languages::interface_text("The battle could not start: {reason}"), "{reason}", reason
        )
    );
}

/// Loads the terrain for Play, Load or Restart and enters the battle.
///
/// A save supplies its own seats during loading. A fresh start uses the
/// room or the saved roster.
/// @param[in,out] runtime the run
/// @param battle the new battle, with its save ready for Load
/// @param mutators the chosen mutators, overridden by the save during Load
/// @param saved_map the map from the save, empty for Play and Restart
void finish_start(
    Runtime& runtime,
    std::shared_ptr<LiveBattle> battle,
    const std::vector<oa::data::mutators::ResolvedMutator>& mutators,
    const std::string& saved_map = {}
) {
    release_menu_pictures(runtime);
    const bool resume = battle->resume.has_value();
    // Nobody plays a watched battle, and its seats' orders are not kept.
    battle->record_skirmish = !resume && !battle->watcher && records_games(runtime);
    const auto* setup = battle->loaded ? battle->loaded.get() : runtime.setup_battle.get();
    const auto& map = resume ? saved_map : setup->map;
    std::string report;
    const auto problem = check_terrain(
        runtime.keyboard,
        *runtime.store,
        map,
        false,
        runtime.match_ticks.value_or(0),
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        nullptr,
        false,
        &runtime.ground,
        battle.get(),
        nullptr,
        nullptr,
        runtime.sound.get(),
        &runtime.skirmish_rules,
        runtime.options.language(),
        resume ? nullptr : setup,
        battle->played_profile.get(),
        mutators,
        runtime.mutators_folder,
        runtime.no_mutators,
        {},
        resume ? std::filesystem::path{} : runtime.user_folder,
        resume ? std::string_view{} : std::string_view{map},
        {},
        nullptr,
        options::battle_visuals(runtime.options),
        nullptr,
        packages_folder(runtime)
    );
    const bool missing_files = !resume && runtime.profile && battle->mod_gaps.games_cannot_start();
    if (missing_files)
        runtime.oa_screens->missing_mod_files(battle->mod_gaps);
    if (resume) {
        if (!runtime.match_completed || !battle->state)
            runtime.refused_save = problem.empty() ? damaged_save : problem;
        else if (!battle->loaded)
            battle->loaded = loaded_battle(*battle->state, map);
    }
    runtime.pending.push_back(problem.empty() ? std::move(report) : problem);
    const bool retry = !battle->mutator_stops.empty() && !battle->loaded;
    if (retry)
        offer_mutator_retry(runtime, std::move(battle->mutator_stops));
    else if (!resume && !missing_files && (!problem.empty() || !runtime.match_completed))
        tell_refused_start(runtime, problem);
    if (!problem.empty() || !runtime.match_completed)
        return;
    if (battle->record_skirmish) {
        auto& state = *battle->state;
        const auto file = next_recording(runtime, map, {});
        std::vector<session::recording::NamedPlayer> players;
        for (const auto& seat : state.game.players)
            if (seat.occupied)
                players.push_back(
                    {session::recording::game_file::skirmish_id(seat.index),
                     {seat.name, strnlen(seat.name, sizeof seat.name)}}
                );
        const auto failure = state.recorder->open(
            {.map = map,
             .game = {},
             .player = players.front().name,
             .mod = played_mod(runtime),
             .engine = OA_ENGINE_VERSION},
            players,
            file,
            {runtime.seed.value_or(1), state.mutator_loadout}
        );
        state.env.record_local = failure.empty();
        state.recording_note = recording_notice(runtime, file, failure);
        if (!failure.empty()) {
            state.delivery.hooks.record_local = nullptr;
            state.recorder.reset();
        }
    }
    // The battle comes back to the room it was started or loaded from.
    if (runtime.skirmish)
        runtime.skirmish->start_battle();
    enter_battle(runtime, std::move(battle));
}

/// Starts a fresh skirmish from the room or a loaded battle's starting roster.
/// Restart brings the previous battle's mutators even when it used the room's roster.
void begin_skirmish(
    Runtime& runtime,
    std::shared_ptr<const ui::screens_skirmish::Battle> loaded = {},
    const std::vector<oa::data::mutators::ResolvedMutator>* restarted = nullptr
) {
    auto battle = begin_played_battle(runtime, runtime.saves != nullptr);
    battle->loaded = std::move(loaded);
    const auto& mutators = restarted ? *restarted : runtime.mutators;
    // Record the set before any script runs. Only Play with a non-empty
    // selection changes what the room offers next time.
    if ((restarted || runtime.launch_mutators) && !mutators.empty() && !runtime.no_mutators &&
        runtime.preferences_file) {
        const auto loadout = oa::data::mutators::loadout_of(mutators);
        if (!restarted)
            store_mutators(runtime, loadout);
        battle->sentinel =
            memory::Sentinel::open_folder(runtime.preferences_file->parent_path() / "Kingdoms");
        battle->sentinel.write({memory::Setup::skirmish, loadout});
    }
    finish_start(runtime, std::move(battle), mutators);
}

} // namespace

void resume_skirmish(Runtime& runtime, const char* path, std::span<const int32_t> failed) {
    auto battle = begin_played_battle(runtime, runtime.saves != nullptr);
    const auto ground = prepare_skirmish_resume(*battle, path);
    if (!ground) {
        refuse_save(runtime, damaged_save);
        return;
    }
    const auto map = map_stem(*ground);
    const auto previous = runtime.battle && runtime.battle->state
                              ? map_stem(runtime.battle->state->selected.strings[1])
                              : std::string{};
    const auto packages = packages_folder(runtime);
    const bool expansion = iron_plague_installed(runtime);
    auto reason = select_pack_map(*runtime.store, packages, map, expansion);
    if (reason.empty())
        reason =
            saved_battle_problem(path, *runtime.store, map, false, runtime.played_profile.get());
    if (!reason.empty()) {
        std::ignore = select_pack_map(*runtime.store, packages, previous, expansion);
        refuse_save(runtime, std::move(reason));
        return;
    }
    const auto note = oa::app::content::beside(oa::platform::path_from_utf8(path));
    battle->saved_brains =
        oa::data::saves::content_record_from_text(oa::app::content::read_note(note)).brains;
    std::erase_if(battle->saved_brains, [&](const auto& seat) {
        return std::ranges::find(failed, seat.player) != failed.end();
    });
    // Two battles do not fit the smallest machines, so the running one goes first.
    if (runtime.showing_battle && !return_from_battle(runtime))
        return;
    finish_start(runtime, battle, runtime.mutators, map);
    if (battle->failed_brains.empty())
        return;
    // Only the loaded match can start a brain when Load came from the menu.
    auto stopped = std::move(battle->failed_brains);
    stopped.reserve(stopped.size() + failed.size());
    for (const auto& brain : failed)
        stopped.push_back(brain);
    battle.reset();
    if (offer_built_in(runtime, oa::platform::path_from_utf8(path), std::move(stopped)))
        runtime.refused_save.clear();
}

void offer_mutator_crash(Runtime& runtime) {
    if (!runtime.preferences_file || runtime.mutator_crash_offered)
        return;
    runtime.mutator_crash_offered = true;
    auto sentinel =
        memory::Sentinel::open_folder(runtime.preferences_file->parent_path() / "Kingdoms");
    auto crash = sentinel.take_leftover();
    if (!crash || !crash->setup || crash->loadout.entries.empty())
        return;
    auto asked = memory::forget_question(runtime.mutators_folder, crash->loadout);
    const auto forget = asked.primary_button;
    runtime.oa_screens->prompt(std::move(asked), [&runtime, forget](int32_t button) {
        if (button == forget)
            store_mutators(runtime, {});
    });
}

bool start_skirmish(Runtime& runtime) {
    begin_skirmish(runtime);
    return true;
}

std::string start_watched_battle(
    Runtime& runtime,
    std::shared_ptr<const ui::screens_skirmish::Battle> room,
    bool (*step)(void* context, LiveBattle& battle, bool fixed),
    void* context,
    const BrainLabSeating& brains
) {
    auto battle = begin_played_battle(runtime, runtime.saves != nullptr);
    battle->loaded = std::move(room);
    battle->watcher.emplace(LiveBattle::Watcher{context, step, &brains, 0.0});
    const auto noted = runtime.pending.size();
    finish_start(runtime, std::move(battle), {});
    if (runtime.battle && runtime.battle->watcher)
        return {};
    return runtime.pending.size() > noted ? runtime.pending.back() : std::string{};
}

std::string
start_room_battle(Runtime& runtime, std::shared_ptr<const ui::screens_skirmish::Battle> room) {
    const auto noted = runtime.pending.size();
    begin_skirmish(runtime, std::move(room));
    if (runtime.battle && runtime.battle->state)
        return {};
    return runtime.pending.size() > noted ? runtime.pending.back()
                                          : std::string("The battle did not start.");
}

bool restart_battle(Runtime& runtime) {
    if (brain_lab_running(runtime)) {
        restart_brain_lab(runtime);
        return true;
    }
    // The battle goes before the next is loaded, and what it was played with goes along.
    const auto loaded = runtime.battle->loaded;
    const auto mutators = std::move(runtime.battle->state->mutators);
    if (runtime.story) {
        release_battle(runtime);
        runtime.story->victory.reset();
        return start_chapter(runtime, nullptr, &mutators);
    }
    if (!return_from_battle(runtime))
        return false;
    begin_skirmish(runtime, loaded, &mutators);
    return true;
}

} // namespace runtime_calls

namespace {

constexpr int32_t network_kind = 3;

/// The tick at which --give-orders sends each monarch of a network match
/// against another player's monarch, after its opening move.
constexpr uint32_t network_attack_tick = 60;

/// Keeps the room's seats and unit catalogue before the map places the monarchs.
void record_skirmish(Setup& state) {
    constexpr uint8_t playing = 1;
    state.recorder = std::make_unique<session::recorder::Recorder>();
    auto& recorder = *state.recorder;
    for (const auto& seat : state.game.players) {
        if (!seat.occupied)
            continue;
        records::wire::PlayerSetup block{
            records::record_type::player_setup, state.info[seat.index]
        };
        auto& info = block.info;
        info.lobby_role = playing;
        info.host = seat.index == state.game.local_seat;
        if (info.host) {
            store_settings(info, state.rules);
            base::text::copy_terminated(info.map_name, state.selected.mission_name);
        }
        recorder.skirmish(0, seat.index, std::bit_cast<std::array<uint8_t, sizeof block>>(block));
    }
    constexpr auto prefix = sizeof(records::UnitRecordHeader);
    std::array<uint8_t, prefix + sizeof(uint32_t)> names{records::record_type::unit_names};
    base::bytes::store_le16(names.data() + 1, static_cast<uint16_t>(names.size()));
    base::bytes::store_le32(names.data() + prefix, recorded_names_checksum(state));
    recorder.skirmish(0, state.game.local_seat, names);
    state.delivery.hooks.context = &state;
    state.delivery.hooks.record_local =
        [](void* owner, uint8_t seat, std::span<const uint8_t> bytes) {
            auto& active = match(owner);
            active.recorder->skirmish(active.game.sim_tick, seat, bytes);
        };
}

/// Unmounts a layer this start mounted, unless the live match keeps it.
struct MutatorLayerHold {
    AssetStore& store;
    bool hold{false};
    bool keep{false};

    explicit MutatorLayerHold(AssetStore& files) : store(files) {}

    MutatorLayerHold(const MutatorLayerHold&) = delete;
    MutatorLayerHold& operator=(const MutatorLayerHold&) = delete;

    ~MutatorLayerHold() {
        if (hold && !keep && store.mutator_layer_mounted())
            static_cast<void>(store.unmount_mutator_layer());
    }
};

} // namespace

std::string fetch_network_map(
    AssetStore& store,
    LanRoom& lan,
    const std::string& map,
    const std::filesystem::path& user_folder,
    const std::vector<oa::data::mutators::ResolvedMutator>& mutators,
    const std::filesystem::path& mutators_folder,
    bool no_mutators,
    std::optional<uint32_t> seed,
    const oa::data::mod_profile::ModProfile* played_profile
) {
    auto setup = std::make_unique<Setup>(store, lan.state());
    play_by_profile(*setup, played_profile);
    auto& game = setup->game;
    auto& selected = setup->selected;
    if (map.size() >= sizeof(selected.mission_name))
        return "The map name is too long.";
    lan.bind_load_clock(setup->display, {.seconds = elapsed});
    lan.bind_transfer_store(&store, user_folder);
    setup->rules = lan.settings();
    std::memset(selected.mission_name, 0, sizeof(selected.mission_name));
    std::copy(map.begin(), map.end(), selected.mission_name);
    // The other players see this machine without its map until it arrives.
    selected.after_kingdom = 0;
    if (auto error = lan.start_loading(); !error.empty())
        return error;
    if (!read_table(store, "gamedata/sidedata.tdf", setup->sides, data::defs_sides::load_text))
        return "Could not read the side definitions.";
    data::defs_sides::store(&game, &setup->sides);
    if (!read_table(
            store, "gamedata/moveinfo.tdf", setup->movement, data::defs_movement::load_text
        ))
        return "Could not read the movement classes.";
    MutatorLayerHold layers{store};
    if (auto reason = mount_match_mutators(
            store, *setup, mutators, mutators_folder, seed, nullptr, layers.hold, no_mutators
        );
        !reason.empty())
        return reason;
    const defs::LoadContext context{
        .movement = &setup->movement, .sides = game.sides, .side_count = game.side_count
    };
    const auto set =
        setup->rules.crusades_balance ? defs::UnitSet::crusades : defs::UnitSet::standard;
    if (!defs::load_installed(store, set, &setup->types, &context, nullptr))
        return "Could not load the skirmish units.";
    for (const auto& type : setup->types.units)
        setup->definitions.push_back(type.def);
    game.unit_def_count = static_cast<int32_t>(setup->definitions.size());
    game.unit_defs = 1;
    setup->hooks.session_kind = [](void* owner, oa_ref32) {
        return mission::campaign_kind(&match(owner).selected.header);
    };
    filter_types(*setup, store, context);
    if (auto error = lan.exchange_names(setup->types); !error.empty())
        return error;
    return lan.fetch_map();
}

std::string check_match(
    BattleKeyboard& keyboard,
    AssetStore& store,
    const std::string& terrain_path,
    AssetData terrain_file,
    const formats::ota::MapMetadata& metadata,
    const formats::tnt::Map& terrain,
    const formats::ota::MapMarker& first,
    const formats::ota::MapMarker* second,
    uint32_t display_width,
    uint32_t display_height,
    std::size_t ticks,
    present::surface::Frame& loading_frame,
    std::optional<present::surface::Frame>* snapshot,
    std::ostream& out,
    bool& completed,
    std::optional<uint32_t> seed,
    const std::filesystem::path& trace_digest,
    Campaign* story,
    std::string_view source,
    bool give_orders,
    GroundPicture* picture,
    LiveBattle* live,
    const SkirmishSides* sides,
    LanRoom* lan,
    GameSound* sound_device,
    const KingdomsMatchSettings* solo_rules,
    const std::string& language,
    const ui::screens_skirmish::Battle* battle,
    const std::vector<oa::data::mutators::ResolvedMutator>& mutators,
    const std::filesystem::path& mutators_folder,
    bool no_mutators,
    const oa::data::limits::MapSide* map_side,
    std::string_view brain_match,
    const std::filesystem::path& user_folder,
    std::string_view map_name,
    std::string_view brain_levels,
    const oa::data::mod_profile::ModProfile* played_profile,
    const session::demo::Watch* watch,
    const ui::screens_options::BattleVisuals& visuals,
    WarRoomScoreRead* scores,
    const std::filesystem::path& packages_folder
) {
    completed = false;
    const auto castle_flag = oa::platform::environment_value("OA_CASTLE_CHECK");
    const bool castle_check = castle_flag && *castle_flag == "1";
    const auto whole_flag = oa::platform::environment_value("OA_CASTLE_WHOLE");
    const bool castle_whole = castle_check && whole_flag && *whole_flag == "1";
    if (battle && (battle->rules.unit_modulus < OA_KINGDOMS_UNIT_MODULUS_MIN ||
                   battle->rules.unit_modulus > max_seat_units))
        return "Invalid unit limit.";
    auto state = lan ? nullptr : std::make_unique<MatchState>();
    auto setup = std::make_unique<Setup>(store, lan ? lan->state() : *state);
    setup->owned_state = std::move(state);
    setup->map_side = map_side;
    setup->visual.pixel_sampling = visuals.show_blood;
    setup->visual.anti_alias = visuals.anti_alias;
    setup->visual.damage_bars = visuals.damage_bars;
    setup->visual.draw_shadows = visuals.draw_shadows;
    setup->visual.shading = visuals.shading;
    setup->castle_check = castle_check;
    setup->castle_whole = castle_whole;
    const auto pointer_flag = oa::platform::environment_value("OA_KINGDOMS_POINTER_CURSOR");
    setup->pointer_cursor_report = pointer_flag && *pointer_flag == "1";
    setup->report_combat = oa::platform::environment_value("OA_KINGDOMS_COMBAT") == "1";
    if (!story && !lan && solo_rules)
        setup->rules = *solo_rules;
    const auto* bench =
        picture && picture->choice && picture->choice->bench && picture->choice->bench->map.empty()
            ? &*picture->choice->bench
            : nullptr;
    if (bench) {
        setup->rules.unit_modulus = OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX;
        setup->rules.favorite_units = OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX;
        setup->rules.los_on = 0;
        setup->rules.mapping_on = 0;
    }
    if (story)
        for (auto* pace : {&setup->fixed_pace, &setup->fixed_view.pace})
            pace->follow_briefing();
    if (live) {
        if (live->pace)
            setup->pace = live->pace;
        setup->external_saves = live->external_saves;
        setup->watched = live->watcher.has_value();
        live->visuals = visuals;
        setup->options = live->interface_choices;
        setup->options.use_left_click = live->use_left_click;
        take_view_hacks(*setup, live->hacks);
        // A loaded battle keeps the selection its save holds, none included.
        constexpr uint8_t looks = 2;
        setup->monarch_tries =
            live->hacks.select_commander_at_start.enabled && !live->resume ? looks : 0;
        setup->speed = std::bit_cast<sim::core::commands::GameSpeed>(setup->options);
    } else if (picture && picture->left_click_orders) {
        setup->options.use_left_click = *picture->left_click_orders;
    }
    if (!sound_device) {
        setup->silent_device = std::make_unique<GameSound>();
        sound_device = setup->silent_device.get();
    }
    setup->sound_device = sound_device;
    if (watch) {
        if (!watch->problem.empty())
            return watch->problem;
        if (ticks > watch->last_tick)
            return "The recording ends at tick " + std::to_string(watch->last_tick) + ".";
        setup->recorded.emplace(*watch);
        if (live && live->recording_keyframes)
            setup->recording_keyframes = live->recording_keyframes;
        setup->selected.header.kind = network_kind;
        // The recorded map is installed, so nothing is fetched from a host.
        setup->selected.after_kingdom = 1;
        setup->schema.header = setup->selected.header;
        setup->rules = host_settings(watch->rules);
        setup->rules.unit_modulus = watch->unit_limit;
        setup->gods.second = watch->rules.copied_word;
    }
    if (lan) {
        setup->room = lan;
        setup->base_offer = lan->base_offer();
        lan->bind_load_clock(setup->display, {.seconds = elapsed});
        lan->bind_transfer_store(&store, user_folder);
        setup->rules = lan->settings();
        out << "Kingdoms battle rules " << ui::screens_skirmish::rules_line(setup->rules) << '\n';
        // The host publishes the god appearance time in its player setup.
        // Map scripts can still cancel the schedule during mission setup.
        setup->gods.second = lan->host_info().copied_word;
        out << "Kingdoms god appearance second " << setup->gods.second << '\n';
        setup->schema.header = setup->selected.header;
        if (setup->rules.unit_modulus <= 0 || setup->rules.unit_modulus > max_seat_units)
            return "The network unit limit is outside the pool.";
        // Watching seats join the load but take no start on the map.
        setup->markers.resize(
            netgame::lobby::net_count_battle_players(setup->game, match_roster(*setup))
        );
    }
    setup->terrain_file = std::move(terrain_file);
    setup->walk_state.keyboard = &keyboard;
    setup->walk_state.keys = &setup->battle_keys;
    auto& game = setup->game;
    auto& selected = setup->selected;
    if (story) {
        story->victory.reset();
        selected = story->mission;
    }
    if (terrain_path.size() >= sizeof(selected.strings[1]) ||
        metadata.kingdom.size() >= sizeof(selected.kingdom))
        return "The map or kingdom name is too long.";
    std::copy(terrain_path.begin(), terrain_path.end(), selected.strings[1]);
    // A local skirmish has no host map name. The saved Mission is the ground file's stem.
    if (!story && !lan && selected.mission_name[0] == '\0') {
        const auto slash = terrain_path.find_last_of("/\\");
        const auto leaf =
            std::string_view(terrain_path).substr(slash == std::string::npos ? 0 : slash + 1);
        auto stem = leaf;
        if (stem.size() > 4) {
            const auto ext = stem.substr(stem.size() - 4);
            if (ext == ".tnt" || ext == ".TNT" || ext == ".ota" || ext == ".OTA")
                stem.remove_suffix(4);
        }
        if (stem.empty() || stem.size() >= sizeof(selected.mission_name))
            return "The map name is too long.";
        std::copy(stem.begin(), stem.end(), selected.mission_name);
    }
    std::copy(metadata.kingdom.begin(), metadata.kingdom.end(), selected.kingdom);
    selected.min_wind = metadata.min_wind_speed.empty()
                            ? 100
                            : formats::tdf::parse_int(metadata.min_wind_speed.c_str());
    selected.max_wind = metadata.max_wind_speed.empty()
                            ? 2000
                            : formats::tdf::parse_int(metadata.max_wind_speed.c_str());
    selected.tidal_strength =
        static_cast<float>(formats::tdf::parse_double(metadata.tidal_strength.c_str()));
    selected.lava_world = formats::tdf::parse_int(metadata.lava_world.c_str());
    selected.no_sea_level_trigger = formats::tdf::parse_int(metadata.no_sea_level_trigger.c_str());
    selected.water_does_damage = formats::tdf::parse_int(metadata.water_does_damage.c_str());
    selected.water_damage = formats::tdf::parse_int(metadata.water_damage.c_str());
    selected.has_scenario = formats::tdf::parse_int(metadata.has_scenario.c_str());
    if (lan) {
        const auto& host = lan->host_info();
        static_assert(sizeof(selected.mission_name) >= sizeof(host.map_name));
        std::memcpy(selected.mission_name, host.map_name, sizeof(host.map_name));
        selected.after_kingdom = 1;
        if (auto error = lan->start_loading(); !error.empty())
            return error;
    }
    setup->playback = sound_device->playback;
    audio::sound::audio_stop_all_samples(
        game,
        setup->playback,
        {.context = sound_device, .stop = [](void* owner, oa_ref32) {
             oa::audio::mixer_stop_voices(static_cast<GameSound*>(owner)->mixer);
         }}
    );
    setup->battle_labels.load(store, language.c_str());
    if (lan) {
        lan->bind_match_services(
            setup->announcements,
            &store,
            &setup->battle_labels,
            loading_frame.width(),
            loading_frame.height()
        );
    }
    // No [Map Data] block uses the default computer profile.
    const std::string_view profile = metadata.kingdoms_map
                                         ? std::string_view{metadata.kingdoms_map->ai_profile}
                                         : std::string_view{};
    if (!set_computer_profile(selected, store, profile, setup->battle_labels.language))
        return "Computer profile path too long.";
    LoadDialog loading(
        store,
        setup->battle_labels,
        loading_frame,
        story ? std::string(selected.mission_name) : metadata.mission_name,
        setup->selected.header.kind,
        setup->info
    );
    if (lan)
        loading.waiting_name = [lan] { return lan->waiting_name(); };
    // Local setup has already read the map description, ground and map data.
    constexpr uint8_t complete = 100;
    ui::frontend::LoadStageMarks stages{.map = complete, .terrain = complete, .map_data = complete};
    const auto update_loading = [&] {
        // A network match reports the same live mission stages to the screen and its peers.
        if (lan)
            stages = {
                game.texture_percent,
                game.map_load_percent,
                game.terrain_load_percent,
                game.plot_load_percent,
                game.unit_load_percent,
                game.wreck_load_percent,
                game.path_setup_percent
            };
        loading.update(game, stages);
        if (lan)
            report_loading_players(loading.panel(), out);
        if (story)
            story->journal.root = loading.panel();
        if (picture && picture->present_loading)
            picture->present_loading(loading_frame);
    };
    update_loading();
    const int32_t initial_percent = loading.percent;
    if (!read_table(store, "gamedata/sidedata.tdf", setup->sides, data::defs_sides::load_text))
        return "Could not read the side definitions.";
    data::defs_sides::store(&game, &setup->sides);
    if (story) {
        if (auto error = read_chapter(*setup, *story, source, out); !error.empty())
            return error;
    } else if (!second)
        return "Missing second skirmish start.";
    if (battle) {
        if (auto error = take_room(*setup, *battle); !error.empty())
            return error;
    } else if (watch) {
        auto hooks = match_roster(*setup);
        hooks.clear_chat = [](void*, KingdomsGame& match_game) {
            ui::console::clear_message_ring(match_game);
        };
        if (auto error = session::demo::seat_players(game, setup->info, hooks, *watch);
            !error.empty())
            return error;
        setup->rules.side = setup->info[0].side;
        setup->markers.resize(watch->seats.size());
        update_loading();
        report_loading_players(loading.panel(), out);
    } else if (!story && sides) {
        const auto playable = [&game](const std::string& name) -> int32_t {
            for (int32_t i = 0; i < game.side_count; ++i) {
                const auto& side = game.sides[i];
                if (side.commander[0] && same_name(side.name, name))
                    return i;
            }
            return -1;
        };
        setup->rules.side = playable(sides->player);
        setup->rules.enemy_side = playable(sides->computer);
        if (setup->rules.side < 0)
            return "Unknown or unplayable side: " + sides->player + ".";
        if (setup->rules.enemy_side < 0)
            return "Unknown or unplayable side: " + sides->computer + ".";
    } else if (
        !story &&
        (game.side_count <= setup->rules.side || game.side_count <= setup->rules.enemy_side)
    )
        return "The two skirmish sides are missing.";
    if (!read_table(
            store, "gamedata/moveinfo.tdf", setup->movement, data::defs_movement::load_text
        ))
        return "Could not read the movement classes.";
    const defs::LoadContext context{
        .movement = &setup->movement,
        .sides = game.sides,
        .side_count = game.side_count,
        .lava_map = metadata.lava_world == "1"
    };
    auto& types = setup->types;
    // A saved match goes on with its own rules, whatever the room holds now. They choose the
    // units that are loaded and the slots each seat has.
    if (live && live->resume)
        take_saved_rules(**live->resume, setup->rules);
    const auto set =
        setup->rules.crusades_balance ? defs::UnitSet::crusades : defs::UnitSet::standard;
    play_by_profile(*setup, played_profile);
    if (live != nullptr && live->resume) {
        if (auto reason = check_saved_mod(*live->resume->get(), setup->saved_mod); !reason.empty())
            return reason;
    }
    MutatorLayerHold layers{store};
    // Watch takes its rules from the file, including a game with no mutators.
    const bool play_none = watch ? watch->mutators.loadout.empty() : no_mutators;
    if (const std::string mutator_reason = mount_match_mutators(
            store, *setup, mutators, mutators_folder, seed, live, layers.hold, play_none
        );
        !mutator_reason.empty())
        return mutator_reason;
    if (!defs::load_installed(store, set, &types, &context, nullptr) || types.units.size() <= 1 ||
        types.units.size() - 1 > std::numeric_limits<uint16_t>::max()) {
        if (live && played_profile && types.units.size() <= 1)
            live->mod_gaps.no_units = true;
        return "Could not load the skirmish units.";
    }
    if (!lan) {
        stages.units = complete;
        update_loading();
    }
    if (!read_features(store, terrain, *setup))
        return "Could not load the map's feature definitions.";

    if (!lan) {
        stages.features = complete;
        update_loading();
    }

    setup->definitions.reserve(types.units.size());
    for (const auto& type : types.units)
        setup->definitions.push_back(type.def);

    auto& env = setup->env;
    // No campaign, room or recording has chosen the players of such a battle.
    const bool own_players = !story && !battle && !lan && !watch;
    auto* saved = live && live->resume ? live->resume->get() : nullptr;
    open_pool(*setup, env, own_players, story != nullptr, seed, saved);
    if (own_players)
        seat_builtin_computers(
            *setup, sides && sides->both_computers ? "builtin,builtin" : brain_match
        );
    if (!story && !watch)
        open_wild_seat(*setup, lan, live && live->resume);
    const auto& map = *terrain.kingdoms;
    setup->window_width = static_cast<int32_t>(display_width);
    setup->window_height = static_cast<int32_t>(display_height);
    game.fx_pcx = setup->effect_colours.open(store, "fx", 3);
    if (!game.fx_pcx)
        return "Could not load the effect palette.";
    game.colorlogos_pcx = setup->logo_colours.open(store, "colorlogos", 4);
    if (!game.colorlogos_pcx)
        return "Could not load the side logo palette.";
    game.cursors_pcx = setup->cursor_colours.open(store, "cursors", 5);
    if (!game.cursors_pcx)
        return "Could not load the cursor palette.";
    bind_start(*setup, map);
    // Rebuilding a watched battle must start both random streams at the
    // same point, even for recordings from before seeds were stored.
    setup->start.seed = seed;
    if (watch && !seed)
        setup->start.seed = watch->mutators.seed;
    setup->trace_path = trace_digest;
    setup->report = &out;
    setup->snapshot_tick = setup->fixed_view.last_tick = ticks;
    setup->play_past_end = picture && picture->play_past_end;
    if (ticks) {
        // A player's wait under the result is three seconds. This run is as long at any speed.
        setup->counted_run = true;
        setup->status.finish.clock = {setup.get(), [](void* owner) {
                                          return frame_middle(match(owner).sampled);
                                      }};
    }
    setup->packs.player = picture;
    // The card holds one match's ground: this is another.
    if (picture)
        ++picture->match;
    // A snapshot is made of the recorded battlefield, whichever renderer
    // draws it. A battle in play chooses frame by frame (step_battle).
    if (picture && picture->choice &&
        (snapshot || (live && picture->renderer() == oa::ui::engine_settings::Renderer::full_3d))) {
        setup->picture = picture;
        if (picture->show_damage)
            setup->visual.damage_bars = 1;
        if (picture->pointer) {
            setup->pointer_received = true;
            game.mouse_x = picture->pointer->first;
            game.mouse_y = picture->pointer->second;
        }
    }
    // A chapter inherits the book's pointer in every renderer. It can show
    // a feature immediately, but only a focused event starts edge scrolling.
    if ((live || snapshot) && story && story->book_pointer && !setup->pointer_received) {
        const auto [x, y] = *story->book_pointer;
        sample_battle_pointer(*setup, x, y, false);
    }
    if (!lan) {
        stages.move_info = complete;
        update_loading();
    }
    const auto report_loading = [&] {
        out << "Loading screen: " << initial_percent << "% to " << loading.percent << "%";
        if (!loading.clip.picture.pixels.empty())
            out << ", movie picture " << loading.clip.picture.index + 1 << " of "
                << loading.screen.movie_frames;
        out << '\n';
    };
    if (!lan)
        report_loading();
    std::vector<NetworkSeat> lan_seats;
    if (!story) {
        sha::Hasher hash;
        word(hash, static_cast<uint32_t>(game.map_tiles_x));
        word(hash, static_cast<uint32_t>(game.map_tiles_y));
        word(hash, game.sea_level);
        sha::update(hash, map.heights);
        for (const auto cell : map.feature_cells)
            word(hash, cell);
        word(hash, static_cast<uint32_t>(game.units_per_player));
        word(hash, setup->rules.monarch_death);
        word(hash, setup->rules.los_on);
        word(hash, setup->rules.mapping_on);
        word(hash, setup->rules.random_start_locations);
        word(hash, setup->rules.crusades_balance);
        hash_pool(hash, *setup);
        out << (lan     ? "Network setup: "
                : watch ? "Recorded setup: "
                        : "Skirmish setup: ")
            << game.side_count << " sides, " << env.def_count - 1 << " unit types, "
            << game.feature_def_count << " feature types\n"
            << "Unit pool: " << env.unit_count << " slots, " << game.units_per_player
            << " per seat, one spare\n";
        if (battle)
            out << "Players: " << game.player_count << '\n';
        size_t ordinal = 0;
        for (const auto& player : game.players) {
            if (player.occupied == 0)
                continue;
            const auto& info = setup->info[player.player_info - 1];
            const auto& side = game.sides[info.side];
            if ((watch && player.index == game.local_seat) || wild_seat(*setup, player) ||
                (lan && lan->watching(player.index)))
                continue;
            const auto* unit = defs::find_by_unitname(&types, side.commander);
            if (!unit || unit->def.id == 0 || unit->def.id >= env.def_count) {
                if (live && played_profile)
                    live->mod_gaps.missing_commanders.push_back({side.name, side.commander});
                return "Missing commander for " + std::string(side.nameprefix) + ".";
            }
            const auto& definition = env.defs[unit->def.id];
            if (!unit->assets.movement_class.empty() && definition.movement_class == 0)
                return "Missing movement class for " + std::string(side.commander) + ".";
            char key[sizeof(KingdomsUnitDef::unitname)];
            sim::core::commands::sim_copy_unit_def_name(key, env.defs, unit->def.id);
            const auto* start = ordinal == 0 ? &first : second;
            if (ordinal >= occupied_seats) {
                const auto label = "StartPos" + std::to_string(ordinal + 1);
                if (!metadata.kingdoms_map)
                    return "Missing or invalid " + label + ".";
                const auto& markers = metadata.kingdoms_map->specials;
                const auto it = std::find_if(markers.begin(), markers.end(), [&](const auto& item) {
                    return same_name(item.special_what, label);
                });
                if (it == markers.end() || it->x < 0 || it->z < 0 ||
                    it->x >= static_cast<int32_t>(map.width) ||
                    it->z >= static_cast<int32_t>(map.height))
                    return "Missing or invalid " + label + ".";
                start = &*it;
            }
            const auto& marker = *start;
            if (battle) {
                const auto team =
                    sim::core::phases::info_alliance_mark(setup->info[player.player_info - 1]).mark;
                word(hash, team);
                out << "Player " << +player.index << ": " << player.name << ", colour "
                    << +info.colour << ", team " << +team << '\n';
            }
            sim::map::CellPoint point{};
            if (!read_marker(*setup, marker, static_cast<uint8_t>(ordinal++), point))
                return "Start marker outside the world coordinate range.";
            const int32_t x = point.x;
            const int32_t z = point.z;
            word(hash, info.side);
            word(hash, info.colour);
            word(hash, static_cast<uint32_t>(x));
            word(hash, static_cast<uint32_t>(z));
            word(hash, definition.id);
            word(hash, definition.max_damage);
            word(hash, definition.movement_class);
            const std::string_view name(key);
            sha::update(hash, {reinterpret_cast<const uint8_t*>(name.data()), name.size()});
            if (lan) {
                // The host assigns the starts while the match loads.
                lan_seats.push_back(
                    {player.index,
                     side.nameprefix,
                     std::string(name),
                     definition.id,
                     definition.max_damage}
                );
                continue;
            }
            if (watch) {
                // The recording places the players' units itself.
                out << "Recorded player " << player.name << ": " << side.name << ", colour "
                    << +info.colour << ", slots " << player.units_begin << '-' << player.units_end
                    << ", definition " << name << '\n';
                continue;
            }
            out << "Seat " << +player.index << " ("
                << (player.status == tick::seat_mode_local ? "local"
                                                           : (lan ? "remote" : "computer"))
                << ", " << side.nameprefix << "), slots " << player.units_begin << '-'
                << player.units_end << ": " << marker.special_what << " " << marker.x << ','
                << marker.z << " cells, raw XZ " << x << ',' << z << ", definition " << name << " #"
                << definition.id << ", max health " << definition.max_damage << '\n';
        }
        const auto digest = sha::to_hex(sha::finish(hash));
        out << "Setup SHA-256: " << std::string_view(digest.data(), digest.size()) << '\n';
        for (const auto& marker : setup->markers) {
            sim::map::CellPoint point{};
            if (!scenario::sim_marker_point(setup->markers, point, marker.id))
                return "Missing start marker.";
            out << "Start " << marker.id + 1
                << " ground height: " << sim::map::map_ground_height(game, env.plots, point)
                << '\n';
        }
    }
    if (live && live->resume) {
        setup->resume = std::move(live->resume);
        setup->resume_loaded = true;
        game.mission_script = 1;
        bind_resume(*setup);
    }
    if (lan) {
        // The battle loads the units that every player has.
        filter_types(*setup, store, context);
        if (auto error = lan->exchange_names(types, update_loading); !error.empty())
            return error;
        setup->catalogue.filter.shared = &lan->shared_units();
    } else if (watch && !watch->shared_units.empty()) {
        setup->catalogue.filter.shared = &watch->shared_units;
    }
    if (!select_types(*setup, store, context, out))
        return lan && lan->units_differ() ? "The players selected different unit files."
                                          : "Missing commander in the match unit table.";
    if (watch) {
        const auto& shared = watch->shared_units;
        if (shared.empty() ? recorded_names_checksum(*setup) != watch->names_checksum
                           : types.units.size() - 1 != shared.size())
            return "The recording was played with other unit files than this installation's.";
        out << "Recorded unit names agreed.\n";
    }
    if (lan) {
        std::function<bool(const std::string&)> played;
        if (lan->units_differ())
            played = [files =
                          played_files(store, terrain, source, *setup)](const std::string& path) {
                return path.starts_with("guis/") || files.contains(path);
            };
        const auto content = data::content_digest::content_digests(store, played);
        if (auto error = lan->exchange_units(types, content); !error.empty())
            return error;
        out << "Network mission selected. Unit names agreed.\n";
    }
    ui::hud::set_hud_bounds(game, setup->play_area, display_width, display_height);
    const auto& area = setup->play_area;
    if (lan) {
        // The battle's windows sit in the middle of the play area, not of the screen.
        lan->bind_match_services(
            setup->announcements,
            &store,
            &setup->battle_labels,
            area.x2 - area.x1 + 1,
            area.y2 - area.y1 + 1
        );
    }
    if (area.x2 >= game.map_pixels_x || area.y2 >= game.map_pixels_y)
        return "The play area is larger than the map. Choose a smaller resolution.";
    if (picture && picture->drag_start) {
        const auto [x, y] = *picture->drag_start;
        if (!picture->pointer || x < area.x1 || x > area.x2 || y < area.y1 || y > area.y2)
            return "A selection drag must start in the playfield.";
    }
    out << "Play area: " << area.x2 - area.x1 + 1 << 'x' << area.y2 - area.y1 + 1 << " pixels.\n";
    if (story)
        bind_story(*setup);
    else if (lan || watch) {
        if (auto error = bind_scenario(*setup, out); !error.empty())
            return error;
    }
    uint32_t local_slot = 0;
    if (live && live->record_skirmish)
        record_skirmish(*setup);
    decltype(LanRoom::brain_choices) local_brains{};
    const auto seated_brains = [&](BrainSeating seating) {
        auto brains = brain_sources(*setup);
        brains.profile = played_profile;
        const bool saved_seats = live && !live->saved_brains.empty();
        if ((battle || lan || saved_seats || !brain_match.empty()) &&
            ui::screens_campaign::expansion_installed(store, battle && battle->suppress_expansion))
            brains.expansions.emplace_back(oa::platform::kingdoms().expansions.front().id);
        brains.seed = seed.value_or(1);
        brains.ticks = ticks;
        brains.map_name = std::string(map_name);
        brains.packages_folder = packages_folder;
        brains.battle = battle;
        if (lan) {
            for (uint8_t seat = 0; seat < local_brains.size(); ++seat)
                if (lan->own_seat(seat) && lan->computer(seat))
                    local_brains[seat] = lan->brain_choices[seat];
            brains.network = local_brains;
        } else if (saved_seats) {
            namespace brain = oa::data::brain_library;
            const auto installed = seat_brains(packages_folder);
            auto roster = loaded_battle(*setup, std::string(map_name));
            for (const auto& seat : live->saved_brains) {
                if (brain::find(installed, seat.id))
                    ui::screens_skirmish::choose_brain(
                        *roster, seat.player, {.brain = seat.id, .level = seat.level}, false
                    );
            }
            live->loaded = std::move(roster);
            brains.battle = live->loaded.get();
        }
        brains.brain_match = brain_match;
        brains.brain_levels = brain_levels;
        brains.seating = seating;
        if (live && live->watcher)
            brains.lab = live->watcher->brains;
        return brains;
    };
    if (ticks || live)
        setup->before_first_pass = [&] {
            std::string unseated;
            const auto brains = seated_brains(BrainSeating::first_pass);
            setup->brain_match = open_brain_match(brains, out, unseated);
            if (picture && !lan)
                open_brain_shadows(*setup, brains, picture->brain_shadow, out);
        };
    if (lan)
        setup->show_loading = update_loading;
    const auto pending = ui_start_match_loading(*setup, out);
    setup->show_loading = {};
    setup->before_first_pass = {};
    // The match loader has now finished the textures, mission tables and starts.
    if (lan)
        report_loading();
    else if (pending.empty() && picture && picture->present_loading) {
        stages.textures = game.texture_percent;
        update_loading();
    }
    if (setup->resume_loaded && !setup->load_failure.empty())
        return std::string(setup->load_failure);
    if (lan) {
        if (!pending.empty() || lan->stage() != LanStage::loaded)
            return "The network match did not finish loading." + pending;
        if (auto error = report_network_starts(*setup, lan_seats, out); !error.empty())
            return error;
    }
    const bool scripted = setup->script.kind == scenario::MapScriptKind::scenario;
    if (lan && scripted) {
        if (auto error = lan->enter_scripted_battle(); !error.empty())
            return error;
    } else if (lan) {
        // Each other player's monarch is the commander of that player's side.
        const auto& script = setup->load.script_hooks.owner;
        std::array<uint16_t, OA_KINGDOMS_PLAYER_COUNT> commanders{};
        for (std::size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            const auto& seat = game.players[i];
            if (!seat.occupied || lan->own_seat(seat.index) || lan->watching(seat.index))
                continue;
            const auto side = script.player_info(script.context, seat)->side;
            commanders[i] =
                static_cast<uint16_t>(script.type_id(script.context, game.sides[side].commander));
        }
        sim::orders::ConstructionEnv build{};
        bind_build_completion(*setup, build.hooks);
        if (auto error = lan->exchange_commanders(build, commanders); !error.empty())
            return error;
    }
    if (story) {
        auto& chapter = *setup->chapter;
        out << "Scenario: " << setup->schema.cob;
        if (chapter.image && chapter.owner) {
            out << ", " << store.file_size(setup->schema.cob) << " bytes, "
                << chapter.image->entry_points.size() << " entries, "
                << (chapter.owner->machine.program_error() ? "program error" : "program bound")
                << "\n";
        } else
            out << ", no bound program\n";
        for (const auto& seat : game.players) {
            if (!seat.occupied)
                continue;
            const auto& info = *player_info(setup.get(), seat.player_info);
            out << "Campaign seat " << +seat.index << " " << game.sides[info.side].name
                << " colour " << +info.colour << " active " << +seat.units_live << "\n";
        }
        if (pending.empty()) {
            const auto& script = setup->script.holder.script;
            out << "Map triggers: " << script.trigger_count << '\n';
            for (size_t i = 0; i < script.trigger_filled.size(); ++i) {
                if (!script.trigger_filled[i])
                    continue;
                const auto& rect = script.triggers[i];
                out << "Trigger " << i << " at " << rect.origin_x << ',' << rect.origin_z;
                if (rect.radius)
                    out << " radius " << rect.radius;
                else
                    out << " to " << rect.far_x << ',' << rect.far_z;
                out << '\n';
            }
            story->notice.clear();
        } else {
            story->notice = "Stopped at" + pending;
        }
    }
    const auto live_count = report_units(*setup, "LIVE", out);
    if (!live_count)
        return "Live unit has an invalid type or order queue.";
    if (lan && lan->watching(game.local_seat)) {
        out << "Watching the battle. ";
        report_sight(*setup, out);
        out << '\n';
    }
    if (!pending.empty()) {
        out << "Match start blocked. Units placed: " << *live_count << ".";
        if (!*live_count)
            out << " No live positions, facings or health.";
        out << '\n';
    } else if (story) {
        out << "Mission started. Live units: " << *live_count << ".\n";
    } else if (watch) {
        out << "Watching " << watch->map << " to tick " << watch->last_tick << ": "
            << watch->records.size() << " records.\n";
    } else {
        const auto& script = setup->load.script_hooks.owner;
        for (std::size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            const auto& seat = game.players[i];
            if (!seat.occupied || seat.status == 0 || wild_seat(*setup, seat) ||
                (lan && lan->watching(seat.index)))
                continue;
            if (lan && lan->left_loading(seat.index)) {
                out << "Player " << seat.name << " left before the battle began.\n";
                continue;
            }
            // A map's script starts a player with any units, or with none yet.
            if (scripted) {
                if (i == game.local_seat)
                    local_slot = first_live_slot(seat, setup->slots);
                continue;
            }
            const auto side = script.player_info(script.context, seat)->side;
            const auto id = script.type_id(script.context, game.sides[side].commander);
            if (lan && !lan->own_seat(static_cast<uint8_t>(i))) {
                // exchange_commanders checked this slot and the completed build.
                // The first full state from its owner is still outstanding.
                if (seat.unit_limit != 1 || lan->stage() != LanStage::placed)
                    return "Missing remote commander placement.";
                out << "Remote commander built. Awaiting owner state.\n";
                continue;
            }
            const auto slot = live_type_slot(seat, setup->slots, id);
            if (i == game.local_seat)
                local_slot = slot;
            // A player of a saved match may have lost its monarch before the save.
            if (!slot && !setup->resume_loaded)
                return "Missing live commander for seat " + std::to_string(i) + ".";
        }
    }
    if (seed)
        out << "Requested match seed: " << *seed << '\n';
    // Terrain and mission loading can both replace records named by this walk.
    setup->walk_state.bind(setup->walk);
    // A chapter runs the desktop every frame. Model redraw decisions use the
    // match's random stream even when no picture is being saved.
    // The castle check was read once at setup. It uses the same desktop output
    // as any other snapshot match, so every pump draws the software battle view.
    const bool budget_run = setup->castle_check;
    const auto output =
        snapshot || story || live ? tick::ReplayOutput::desktop : tick::ReplayOutput::simulation;
    // A match that is not played live still draws with the preferences the
    // picture names: the picture rows, how far the view zooms out, and the
    // control rows. Nothing in the run changes them after that. The panels
    // are laid out before the camera copies the battlefield.
    std::optional<CameraChoices> pictured;
    if (!live && pending.empty() && setup->battle_map && setup->software && !setup->camera) {
        // No live battle reads the player's settings. The picture rows and how
        // far the view zooms out come from the preferences the run was given.
        // The control rows come from those preferences too, so a counted match
        // still holds the view and scales the panels the run asked for.
        const auto layout = packages_folder / std::string(oa::data::key_library::keys_folder_name);
        const RunKeys bound = picture && picture->run_keys ? *picture->run_keys : RunKeys{};
        pictured = read_camera_choices(std::nullopt, layout, {}, bound);
        if (picture && picture->preferences) {
            const auto asked =
                read_camera_choices(picture->preferences, layout, {}, bound).settings;
            pictured->settings.new_unit_shadows = asked.new_unit_shadows;
            pictured->settings.explosion_flash = asked.explosion_flash;
            pictured->settings.weapon_lighting = asked.weapon_lighting;
            pictured->settings.heat_distortion = asked.heat_distortion;
            pictured->settings.fog_of_war = asked.fog_of_war;
            pictured->settings.lighter_far_units = asked.lighter_far_units;
            pictured->settings.zoomed_out_units = asked.zoomed_out_units;
            pictured->settings.zoomed_out_after = asked.zoomed_out_after;
            pictured->settings.max_zoom_out = asked.max_zoom_out;
            pictured->settings.show_keys_on_buttons = asked.show_keys_on_buttons;
            pictured->settings.build_cards = asked.build_cards;
            pictured->settings.double_click_selects = asked.double_click_selects;
            pictured->settings.hud_scaling = asked.hud_scaling;
            pictured->settings.group_keys_centre = asked.group_keys_centre;
            pictured->settings.window_edge = asked.window_edge;
            pictured->settings.edge_stickiness = asked.edge_stickiness;
            pictured->settings.focus_lost = asked.focus_lost;
            pictured->settings.view_past_map_edge = asked.view_past_map_edge;
        }
        pictured->settings.sun_shadows = picture && picture->sun_shadows;
        setup->show_keys_on_buttons = pictured->settings.show_keys_on_buttons;
        setup->build_cards = pictured->settings.build_cards;
        setup->double_click_selects = pictured->settings.double_click_selects;
        setup->hud_scaling = pictured->settings.hud_scaling;
        setup->group_keys_centre = pictured->settings.group_keys_centre;
        setup->window_edge = pictured->settings.window_edge;
        setup->edge_stickiness = pictured->settings.edge_stickiness;
        setup->focus_lost = pictured->settings.focus_lost;
        adopt_hud_scale(*setup);
    }
    if (pending.empty() && (output == tick::ReplayOutput::desktop || game.movie_index > 0)) {
        if (auto problem = load_battle_panels(*setup); !problem.empty())
            return problem;
    }
    if (pictured && !setup->camera) {
        setup->camera = std::make_unique<match_calls::MatchCamera>(*setup, [](bool) {});
        // A picture's own water strengths replace the file's, as a counted
        // match asks for them on the picture rather than in the preferences.
        if (picture) {
            pictured->settings.water_ripples = picture->water_ripples;
            pictured->settings.coastal_waves = picture->coastal_waves;
            pictured->settings.underwater_shimmer = picture->underwater_shimmer;
            pictured->settings.naval_reflections = picture->naval_reflections;
        }
        setup->camera->choose(*pictured);
        setup->camera->start_battle();
        setup->picture = picture && picture->choice ? picture : nullptr;
        setup->camera->set_turned_drawable(
            setup->picture &&
            setup->picture->renderer() == oa::ui::engine_settings::Renderer::full_3d &&
            turns_on_card(*setup->picture)
        );
    }
    // A counted match never enters the live loop, which copies Smooth motion.
    if (!live && setup->software && picture)
        setup->software->smooth = picture->smooth_motion;
    const auto missing = ticks || snapshot || live ? pending_tick(*setup, output) : std::string{};
    if (snapshot && !ticks && pending.empty() && missing.empty()) {
        focus_snapshot(*setup);
        setup->hooks.list_units(setup.get());
        setup->hooks.refresh_desktop(setup.get(), 1, 1);
    }
    formats::gui::Widget panels{};
    bool brain_done = false;
    if ((ticks || live) && pending.empty() && missing.empty()) {
        std::string brain_error;
        auto brains = seated_brains(BrainSeating::rest);
        // A saved battle asks the player about its brains, and Brain Lab names
        // the brain it could not seat.
        std::vector<BrainRefusal> refused;
        if (brains.lab == nullptr && (lan || (live && live->saved_brains.empty())))
            brains.refused = &refused;
        setup->brain_match =
            open_brain_match(brains, out, brain_error, std::move(setup->brain_match));
        if (!brain_error.empty()) {
            if (live && !live->saved_brains.empty())
                live->failed_brains = failed_brains(live->saved_brains, std::move(brains));
            return brain_error;
        }
        for (const auto& one : refused) {
            const auto line =
                oa::app::brain_notice(oa::app::brain_could_not_start_words, one.name, one.reason);
            announce_battle_line(setup.get(), line.c_str());
        }
    }
    if (pending.empty() && missing.empty() && setup->recorded) {
        if (setup->resume_loaded && game.sim_tick > 0) {
            setup->recorded->skip_through(game.sim_tick);
            // A saved moment does not keep each seat's clock. A seat left at
            // tick 0 is late, the pace keeps a fraction, and the next tick
            // never starts.
            for (auto& player : game.players)
                if (player.occupied != 0)
                    player.body_tick = game.sim_tick;
            game.clock_accum = 0;
            game.tick_iterations = 0;
            restore_recording_moment(*setup);
        }
        if (setup->recording_keyframes)
            take_recording_keyframe(*setup, game.sim_tick);
    }
    if (ticks && pending.empty() && missing.empty()) {
        if (picture && picture->note_tick) {
            setup->note_tick = picture->note_tick;
            setup->note_tick_context = picture->note_tick_context;
        }
        // The frame budget is for a seat at its unit limit. Place a mobile unit from the
        // installation on a grid until that seat is full, then time the ticks.
        if (budget_run && setup->rules.unit_modulus > 0 && setup->env.defs) {
            const int32_t want = setup->rules.unit_modulus;
            uint32_t type = 0;
            for (int32_t i = 1; i < setup->game.unit_def_count; ++i) {
                const auto& def = setup->env.defs[i];
                if (def.bmcode != 1 || (def.trait_flags & OA_KINGDOMS_TRAIT_ACCEPTED) == 0)
                    continue;
                const auto allowed = static_cast<int32_t>(def.total_allowed);
                if (allowed != -1 && allowed < want)
                    continue;
                type = static_cast<uint32_t>(i);
                break;
            }
            int32_t height = 0;
            for (const auto& unit : setup->slots) {
                if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0) {
                    height = unit.pos_y;
                    break;
                }
            }
            if (type != 0 && setup->game.map_pixels_x > 1 && setup->game.map_pixels_y > 1) {
                constexpr int32_t world = 1 << 16;
                constexpr int32_t side = 23;
                const int32_t step_x = setup->game.map_pixels_x / (side + 1);
                const int32_t step_y = setup->game.map_pixels_y / (side + 1);
                bool full = false;
                for (int32_t row = 1; row <= side && !full; ++row) {
                    for (int32_t col = 1; col <= side; ++col) {
                        const int32_t x = col * step_x * world;
                        const int32_t z = row * step_y * world;
                        if (!units::sim_place_unit(
                                setup->env,
                                setup->game.local_seat,
                                type,
                                x,
                                height,
                                z,
                                0,
                                0,
                                0,
                                0,
                                0
                            )) {
                            full = true;
                            break;
                        }
                    }
                }
            }
        }
        if (budget_run && picture && picture->input.empty()) {
            // The same arrow-key hold the campaign checks use. Each key moves one
            // attribute cell. Right, then left, so the view crosses castle.tnt
            // whichever edge it started on.
            const auto hold = [&](int32_t key, std::size_t first, std::size_t last) {
                for (std::size_t frame = first; frame <= last && frame <= ticks; ++frame) {
                    MenuEvent event{};
                    event.kind = MenuEvent::Kind::key;
                    event.key = key;
                    picture->input.emplace_back(frame, event);
                }
            };
            hold(menu_keys::right, 1, 200);
            if (ticks > 200) {
                MenuEvent release{};
                release.kind = MenuEvent::Kind::key_up;
                release.key = menu_keys::right;
                picture->input.emplace_back(201, release);
            }
            hold(menu_keys::left, 202, 400);
        }
        if (picture && !picture->input.empty()) {
            if (auto problem = open_battle_desktop(*setup, store); !problem.empty())
                return problem;
        }
        std::size_t next_input = 0;
        std::string panel_error;
        const auto advance = [&](std::size_t count) {
            std::size_t done = 0;
            // Under "Victory" or "Defeat" the input can still ask for the results.
            const auto takes_input = [&] { return takes_orders(*setup) || result_shown(*setup); };
            while (picture && takes_input() && next_input < picture->input.size()) {
                const auto& [frame, event] = picture->input[next_input];
                if (frame > setup->sampled + count - done)
                    break;
                const auto wait = frame - 1 - setup->sampled;
                if (wait) {
                    const auto ran = advance_match(*setup, wait, output);
                    done += ran;
                    if (ran != wait)
                        return done;
                    if (!takes_input())
                        break;
                }
                // An order due after the last tick comes before the next frame's input.
                setup->give_due_orders();
                if (!setup->order_problem.empty())
                    return done;
                // Drawing only the last snapshot must not leave earlier events
                // hitting terrain through a build or command button. A press that
                // follows another input in its frame also needs the panels that
                // input brought up, as a player sees them before pressing again.
                if (!next_input || picture->input[next_input - 1].first != frame ||
                    event.kind == MenuEvent::Kind::press) {
                    formats::gui::Widget root{};
                    panel_error = prepare_battle_panels(*setup, store, root);
                    if (!panel_error.empty())
                        return done;
                }
                if (event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up)
                    keyboard.update(event.key, event.kind == MenuEvent::Kind::key, event.scancode);
                BattleAction chosen = BattleAction::none;
                if (takes_orders(*setup))
                    record_input(*setup, event);
                apply_battle_input(*setup, event, chosen);
                ++next_input;
            }
            return done + advance_match(*setup, count - done, output);
        };
        const auto moves = story     ? story->moves
                           : picture ? picture->moves
                                     : std::span<const MatchMove>{};
        constexpr int32_t cell = scale * (1 << 16);
        for (const auto& move : moves) {
            if (move.tick >= ticks || move.x > INT32_MAX / cell || move.z > INT32_MAX / cell)
                return "Move outside the match.";
        }
        // A mission's opening script makes its units selectable in the first tick.
        bool opening_due = give_orders && story;
        std::size_t next_move = 0;
        // Called inside the frame, so an order never shortens the frame it falls in.
        setup->give_due_orders = [&] {
            const auto played = setup->sampled;
            // Take the last frame's controls before dispatching its orders.
            // When called from the input loop, wait for that frame's events.
            constexpr auto steps = FixedView::ticks_a_picture;
            const bool pending_input = picture && next_input < picture->input.size() &&
                                       picture->input[next_input].first == played + 1;
            if (snapshot && played < ticks && ticks - played <= steps && played % steps == 0 &&
                !(picture &&
                  (picture->view_unit || picture->select_visible || picture->drag_start)) &&
                !pending_input && panel_error.empty())
                panel_error = prepare_battle_panels(*setup, store, panels);
            if (!setup->order_problem.empty() || !takes_orders(*setup))
                return;
            if (opening_due && played == 1) {
                opening_due = false;
                if (!issue_replay_move(*setup, local_slot, out))
                    setup->order_problem = "Could not order a local unit to a movement objective.";
            }
            while (setup->order_problem.empty() && next_move < moves.size() &&
                   moves[next_move].tick == played)
                setup->order_problem = give_scripted_order(*setup, moves[next_move++], out);
        };
        if (give_orders && !story && !issue_replay_move(*setup, local_slot, out))
            return "Could not issue a movement order to the local commander.";
        std::size_t advanced = 0;
        if (give_orders && lan && advanced < network_attack_tick && ticks > network_attack_tick) {
            advanced += advance(network_attack_tick - advanced);
            if (!panel_error.empty())
                return panel_error;
            if (advanced == network_attack_tick && game.finish_clock < 0 &&
                setup->load_failure.empty() && !issue_network_attack(*setup, local_slot, out))
                return "Could not order the local monarch to attack.";
        }
        if (bench) {
            if (auto problem = run_bench(*setup, *bench, out); !problem.empty())
                return problem;
            advanced = setup->sampled;
        } else {
            if (setup->recording_keyframes)
                setup->recording_keyframes->landing =
                    game.sim_tick + static_cast<uint32_t>(ticks - advanced);
            advanced += advance(ticks - advanced);
            if (setup->recording_keyframes)
                setup->recording_keyframes->landing = 0;
        }
        // The opening order of a run of one tick is due after its last tick.
        setup->give_due_orders();
        setup->give_due_orders = {};
        if (!panel_error.empty())
            return panel_error;
        if (!setup->order_problem.empty())
            return setup->order_problem;
        if (takes_orders(*setup) && !setup->trace_failed) {
            if (opening_due)
                return "The mission stopped before its first order.";
            if (next_move != moves.size())
                return "The match stopped before a move.";
        }
        // Receive the peer's final update before closing both channels.
        if (lan && advanced && setup->load_failure.empty()) {
            // A match that played every tick waits for it, as each fixed step
            // does. One that ended early may have no such update to come.
            const auto stepped = setup->clock.lock_step;
            if (advanced == ticks)
                setup->clock.lock_step = 1;
            setup->hooks.dispatch_records(setup.get());
            setup->clock.lock_step = stepped;
        }
        if (!setup->load_failure.empty())
            return "Match stopped at " + std::string(setup->load_failure) + ".";
        brain_done = setup->brain_match && brain_match_ended(setup->brain_match.get());
        if (!setup->trace_failed &&
            (advanced != setup->sampled || (advanced != ticks && plays_on(*setup) && !brain_done)))
            return "The skirmish stopped before the requested tick.";
        // The last tick's combat is applied after the sample of that tick.
        if (setup->note_tick)
            setup->note_tick(setup->note_tick_context, *setup);
    }
    if (story && setup->sampled) {
        const auto& chapter = *setup->chapter;
        out << "Map ticks: " << chapter.map_ticks << ", trigger hits: " << chapter.trigger_hits
            << ", victory checks: " << chapter.victory_checks
            << ", defeat checks: " << chapter.defeat_checks << ".\n";
        const auto report_conditions = [&](const char* name, int32_t count, bool victory) {
            for (int32_t i = 0; i < count; ++i) {
                const auto ref = victory ? setup->end.lists.victory[i] : setup->end.lists.defeat[i];
                const auto& condition = objective_at(*setup, ref);
                out << name << " condition " << i + 1 << ": " << chapter.queries.at(ref - 1)
                    << " queries, satisfied " << condition.satisfied << ", celebrated "
                    << condition.celebrated << ".\n";
            }
        };
        report_conditions("Victory", setup->objectives.victory_count, true);
        report_conditions("Defeat", setup->objectives.defeat_count, false);
    }
    if (setup->sampled && !report_units(*setup, "FINAL", out))
        return "Live unit has an invalid type or order queue.";
    if (setup->sampled && setup->recorded)
        write_recorded_scores(*setup, out);
    if (setup->sampled && lan)
        out << unit_digest(*setup) << '\n';
    report_move(*setup, out);
    if (setup->trace.is_open())
        setup->trace.close();
    if (setup->trace_failed || setup->trace.fail())
        return "Could not write the skirmish tick trace.";
    if (!trace_digest.empty() && !setup->sampled && !live)
        out << "No tick trace written.\n";
    completed = pending.empty() && missing.empty() &&
                (setup->sampled == ticks || !plays_on(*setup) || brain_done);
    // Unit removal at shutdown can also notify the mission. Only a result
    // reached during play belongs to the player returning to the book.
    if (story && completed && result_opens(game))
        story->victory = match_result(game);
    if (snapshot && completed && !(story && story->victory)) {
        if (picture && picture->view_unit && !setup->focused)
            return "The requested unit is not live at the snapshot tick.";
        if (auto problem = draw_battle_panels(*setup, store, picture, panels); !problem.empty())
            return problem;
        if (!setup->leader_board.news.empty())
            out << std::exchange(setup->leader_board.news, {}) << '\n';
        auto& frame = setup->software->frame;
        out << "Battle view: " << frame.width() << 'x' << frame.height() << " at " << game.view_x
            << ',' << game.view_y << " pixels, visible units: " << game.hot_index << ".\n";
        if (setup->next_layer)
            out << "Linked shot pictures: " << setup->next_layer << ".\n";
        if (setup->drops_drawn || setup->spots_drawn)
            out << "Blood drawn: " << setup->drops_drawn << " drops, " << setup->spots_drawn
                << " ground spots.\n";
        const auto& world = setup->software->world;
        if (!world.bolts.empty() || !world.rings.empty())
            out << "Effect primitives: " << world.bolts.size() << " bolts, " << world.rings.size()
                << " rings.\n";
        if (setup->picture) {
            std::ignore = match_calls::draw_turned_view(*setup, *setup->picture);
            setup->software->present(*setup->picture, setup->battle, out);
        }
        if (picture && picture->full_turn) {
            if (!setup->picture)
                return "A full turn needs the Full 3D renderer.";
            if (auto problem =
                    match_calls::draw_full_turn(*setup, *setup->picture, *picture->full_turn, out);
                !problem.empty())
                return problem;
        }
        snapshot->emplace(std::move(frame));
    }
    if (ticks) {
        write_brain_match_report(setup->brain_match.get(), out);
        report_brain_shadows(*setup, out);
    }
    if (live && completed) {
        out << "Ready for play.";
    } else {
        out << "Ticks run: " << setup->sampled << " of " << ticks << ".";
        if (!setup->sampled)
            out << " No simulation digest.";
    }
    if (!pending.empty() || !missing.empty())
        out << "\nPending:" << pending << missing;
    out << '\n';
    if (!setup->mutator_loadout.empty())
        note_played_mutators(*setup, out, user_folder, live, !play_none && !mutators.empty());
    if (budget_run && setup) {
        namespace cache = present::terrain_cache;
        const auto& xp = cache::budget_for(cache::Platform::windows_xp);
        const auto& pi = cache::budget_for(cache::Platform::raspberry_pi_4);
        auto peak_limit = std::min(xp.peak_bytes, pi.peak_bytes);
        auto frame_limit =
            static_cast<uint64_t>(std::min(xp.frame_microseconds, pi.frame_microseconds));
        auto view_limit = static_cast<uint64_t>(
            std::min(xp.view_decode_microseconds, pi.view_decode_microseconds)
        );
        const auto number = [](const char* name) -> std::optional<uint64_t> {
            const auto text = oa::platform::environment_value(name);
            if (!text || text->empty())
                return std::nullopt;
            uint64_t value = 0;
            const auto* begin = text->data();
            const auto parsed = std::from_chars(begin, begin + text->size(), value);
            if (parsed.ec != std::errc{} || parsed.ptr != begin + text->size())
                return std::nullopt;
            return value;
        };
        if (const auto over = number("OA_CASTLE_PEAK_BYTES"))
            peak_limit = *over;
        if (const auto over = number("OA_CASTLE_FRAME_US"))
            frame_limit = *over;
        oa::platform::MemorySample sample{};
        const bool sampled =
            oa::platform::sample_process_memory(nullptr, &sample) && sample.peak_working_set != 0;
        const uint64_t peak = sampled ? sample.peak_working_set : 0;
        uint32_t live_units = 0;
        for (const auto& unit : setup->slots)
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0)
                ++live_units;
        const auto& kept = setup->ground_cache;
        std::ostringstream line;
        line << "Castle budget: peak " << peak << " slowest " << setup->slowest_tick_us << " units "
             << live_units << " cache " << kept.kept_bytes() / cache::square_bytes << '/'
             << kept.budget() / cache::square_bytes << " evict " << kept.drops() << " pool "
             << setup->game.units_per_player << " cold " << setup->slowest_cold_us;
        out << line.str() << '\n';
        std::cout << line.str() << std::endl;
        std::string commit_text = "unknown";
#ifdef OA_ENGINE_BUILD
        {
            constexpr std::string_view build = OA_ENGINE_BUILD;
            const auto plus = build.rfind('+');
            if (plus != std::string_view::npos && plus + 1 < build.size())
                commit_text.assign(build.substr(plus + 1));
            else if (!build.empty())
                commit_text.assign(build);
        }
#endif
        std::cout << "Castle budget commit: " << commit_text << std::endl;
        for (std::size_t i = 0; i < setup->castle_picture_tick.size(); ++i) {
            if (setup->castle_picture_tick[i] == 0)
                continue;
            const auto hex = std::string_view(
                setup->castle_picture_hex[i].data(), setup->castle_picture_hex[i].size()
            );
            std::ostringstream picture_line;
            picture_line << "Castle picture " << setup->castle_picture_tick[i] << ' ' << hex;
            out << picture_line.str() << '\n';
            std::cout << picture_line.str() << std::endl;
        }
        const bool pictures =
            setup->castle_picture_tick[0] != 0 && setup->castle_picture_tick[1] != 0;
        const bool over_budget =
            !setup->castle_whole &&
            (!sampled || peak > peak_limit || setup->cached_pumps == 0 ||
             setup->slowest_tick_us > frame_limit || setup->slowest_cold_us > view_limit ||
             kept.kept_bytes() == 0 || kept.kept_bytes() > kept.budget() || kept.drops() == 0 ||
             !pictures);
        if (over_budget) {
            std::cout << "Castle budget exceeded" << std::endl;
            return "Castle budget exceeded";
        }
    }
    if (live && completed && !(story && story->victory)) {
        setup->report = &live->report;
        live->ground = picture;
        live->state = std::move(setup);
        layers.keep = true;
    }
    if (scores != nullptr && scores->seats != nullptr && scores->capacity > 0) {
        const Setup* played = nullptr;
        if (live != nullptr && live->state)
            played = live->state.get();
        else if (setup)
            played = setup.get();
        if (played != nullptr) {
            scores->count = copy_score_seats(
                *played,
                scores->seats,
                scores->capacity,
                &scores->local_seat,
                &scores->link_flags,
                &scores->finish_clock
            );
        }
    }
    return {};
}

} // namespace oa::kingdoms::app
