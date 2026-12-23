// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutators and the brains of a battle room: which room shows and where
// its OA buttons stand, what the OA layer's two pickers list, and what a
// choice made in them changes. The pickers are screens of the layer
// (oa/ui/oa_layer/setup_pickers.hpp), which reaches this file through the
// game surface and the engine services the run fills.

#include "runtime_calls.hpp"

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/picker_feeds.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/ui/oa_layer/picker_lists.hpp"
#include "oa/ui/oa_layer/setup_pickers.hpp"

namespace oa::kingdoms::app {

namespace layer = oa::ui::oa_layer;
namespace picker = oa::ui::mutator_picker;
namespace brains = oa::ui::brain_picker;

/// What the two pickers list and keep while a room shows.
struct SetupPickers {
    layer::MutatorListHold mutator_hold{};        ///< the mutator list's catalogue and pictures
    layer::BrainListHold brain_hold{};            ///< the brain list's pictures
    oa::data::brain_library::Listing installed{}; ///< the player's Brains folder, listed
    bool shown{};                                 ///< a room showed when it was last asked
    oa::app::MutatorPickerFeed mutator_feed{};    ///< where the mutator picker reads
    oa::app::BrainPickerFeed brain_feed{};        ///< where the brain picker reads
};

namespace {

/// The Mutators button of a battle room, over the player rows, in the room's pixels.
constexpr oa::ui::kit::Rect kMutatorsButton{456, 4, 160, 22};
/// The brain button of the first player row, left of the row's name.
constexpr oa::ui::kit::Rect kBrainButton{2, 62, 60, 18};
/// From one player row to the next.
constexpr int32_t kRowHeight = 22;
/// The player rows a battle room has.
constexpr int32_t kRows = 8;

/// Tells whether this machine's player hosts the network room.
///
/// @param lan the room
/// @return false for a guest
bool hosts(const LanRoom& lan) {
    return lan.info(lan.game().local_seat).host != 0;
}

/// Returns what the pickers keep, making it at the first use.
///
/// @param runtime the running session
/// @return what they keep
SetupPickers& pickers_of(Runtime& runtime) {
    if (!runtime.setup_pickers)
        runtime.setup_pickers = std::make_shared<SetupPickers>();
    return *runtime.setup_pickers;
}

/// Returns the mod this run plays, as the lists compare and name it.
///
/// @param runtime the running session
/// @return the mod; an empty id for the original game
oa::ui::library::PlayedMod listed_mod(const Runtime& runtime) {
    if (!runtime.profile)
        return {};
    return {
        .id = runtime.profile->id,
        .version = runtime.profile->version,
        .name = runtime.profile->name.empty()
                    ? oa::platform::path_to_utf8(runtime.mod_folder.filename())
                    : runtime.profile->name
    };
}

/// Lists the computer players of the skirmish's room.
///
/// @param battle the room
/// @param[out] seats the computer players that have a row
void fill_seats(const setup::Battle& battle, std::vector<oa::app::SetupSeat>& seats) {
    for (int32_t slot = 0; slot < kRows; ++slot) {
        if (!setup::computer_seat(battle, slot))
            continue;
        oa::app::SetupSeat seat;
        seat.slot = slot;
        const auto& name = battle.game.players[slot].name;
        seat.name.assign(std::begin(name), std::ranges::find(name, '\0'));
        seat.button = kBrainButton;
        seat.button.y += kRowHeight * slot;
        seat.choice = battle.brain_choices[static_cast<std::size_t>(slot)];
        seats.push_back(std::move(seat));
    }
}

/// Lists a room's buttons for the pad and Tab, by the names automation gives
/// them: Mutators, then the computer players' in row order.
///
/// @param shown the room's setup
/// @param[out] stops the buttons
void list_stops(const oa::app::SetupShown& shown, std::vector<pad_menus::Stop>& stops) {
    const auto add = [&stops](std::string name, const oa::ui::kit::Rect& place) {
        stops.push_back({std::move(name), place.x, place.y, place.width, place.height});
    };
    add("oa." + std::string(layer::setup_mutators_control), shown.mutators_button);
    for (const auto& seat : shown.seats)
        add("oa." + std::string(layer::setup_brain_control) + std::to_string(seat.slot),
            seat.button);
}

/// Lists the installed mutators for the picker (MutatorPickerFeed::inputs).
///
/// @param context the running session
/// @return the mutators the picker can show
picker::Inputs kingdoms_mutator_inputs(void* context, picker::Setup /*setup*/) {
    auto& runtime = *static_cast<Runtime*>(context);
    constexpr auto& base = oa::data::mod_profile::base_games[1];
    static_assert(base.id == oa::data::mod_profile::kingdoms_base_game_id);
    layer::MutatorListSources sources;
    sources.folder = runtime.mutators_folder;
    sources.played = listed_mod(runtime);
    sources.base_game = base.id;
    sources.base_name = base.name;
    return layer::build_mutator_inputs(pickers_of(runtime).mutator_hold, sources).inputs;
}

/// Lists the brains for the picker (BrainPickerFeed::brains).
///
/// @param context the running session
/// @return the built-in player, then the installed brains
std::vector<brains::Brain> kingdoms_brain_list(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    auto& pickers = pickers_of(runtime);
    layer::BrainListSources sources;
    sources.installed = &pickers.installed;
    sources.played = listed_mod(runtime);
    return layer::list_picker_brains(pickers.brain_hold, sources);
}

} // namespace

namespace runtime_calls {

bool room_setup_shown(Runtime& runtime, oa::app::SetupShown& shown) {
    auto& pickers = pickers_of(runtime);
    const BattleRoom room = shown_room(runtime);
    const bool opened = !std::exchange(pickers.shown, room != BattleRoom::none);
    runtime.setup_stops.clear();
    if (room == BattleRoom::none)
        return false;
    if (opened)
        pickers.installed = oa::data::brain_library::list_installed(
            runtime.user_folder / std::string(oa::data::brain_library::brains_folder_name)
        );
    shown.kind = room == BattleRoom::network ? picker::Setup::multiplayer : picker::Setup::skirmish;
    shown.host = room != BattleRoom::network || hosts(*runtime.lan);
    shown.mutators_button = kMutatorsButton;
    // The computer player's level is the room's, not the seat's. The picker
    // names the levels Easy, Medium and Hard itself, in the language shown.
    shown.level_fixed = true;
    if (room == BattleRoom::skirmish && !pickers.installed.brains.empty())
        fill_seats(*runtime.setup_battle, shown.seats);
    list_stops(shown, runtime.setup_stops);
    return true;
}

std::vector<picker::Chosen> room_mutators(const Runtime& runtime) {
    if (shown_room(runtime) == BattleRoom::network)
        return layer::chosen_from_resolved(runtime.lan->match_mutators());
    if (runtime.no_mutators)
        return {};
    return layer::chosen_from_resolved(runtime.mutators);
}

void set_room_mutators(Runtime& runtime, const std::vector<picker::Chosen>& set) {
    const bool network = runtime.in_room && runtime.lan;
    if (network && !hosts(*runtime.lan))
        return;
    std::string error;
    auto resolved = layer::resolve_chosen(
        set, oa::data::mutator_library::list_installed(runtime.mutators_folder), error
    );
    if (!resolved) {
        runtime.pending.push_back("The mutators were not changed: " + error);
        return;
    }
    if (!runtime.launch_mutators)
        runtime.launch_mutators = {runtime.mutators, runtime.no_mutators};
    runtime.mutators = std::move(*resolved);
    runtime.no_mutators = false;
    std::string line = "Room mutators";
    for (const auto& one : runtime.mutators)
        line += ' ' + one.manifest.id;
    runtime.pending.push_back(runtime.mutators.empty() ? line + " none" : line);
    if (!network)
        return;
    runtime.lan->set_loadout(runtime.profile.get(), runtime.mutators, runtime.mutators_folder);
    if (auto problem = runtime.lan->resend_loadout(); !problem.empty())
        (void)connection_error(runtime, std::move(problem));
}

void set_room_brain(Runtime& runtime, int32_t slot, const brains::Choice& choice, bool every_seat) {
    setup::choose_brain(*runtime.setup_battle, slot, choice, every_seat);
    runtime.pending.push_back(
        "Room brain " + (every_seat ? std::string("every seat") : std::to_string(slot + 1)) + ' ' +
        (choice.brain.empty() ? "builtin" : choice.brain)
    );
}

void fill_picker_feeds(Runtime& runtime, oa::app::EngineServices& engine) {
    auto& pickers = pickers_of(runtime);
    pickers.mutator_feed.context = &runtime;
    pickers.mutator_feed.inputs = kingdoms_mutator_inputs;
    pickers.brain_feed.context = &runtime;
    pickers.brain_feed.brains = kingdoms_brain_list;
    engine.mutator_picker_feed = &pickers.mutator_feed;
    engine.brain_picker_feed = &pickers.brain_feed;
}

layer::MutatorListHold& mutator_list_hold(Runtime& runtime) {
    return pickers_of(runtime).mutator_hold;
}

layer::BrainListHold& brain_list_hold(Runtime& runtime) {
    return pickers_of(runtime).brain_hold;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
