// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The brain picker's feed and its opening for Total Annihilation. The
// picker is a screen of the OA layer (oa/ui/oa_layer/setup_pickers.hpp).
// open_brain_picker hands it the request with the name of the mod being
// played and the built-in player's levels as the game names them. The
// runtime's own feed is installed until a check replaces it: its list is
// the layer's one list (oa/ui/oa_layer/picker_lists.hpp) over the brains
// installed in the player's Brains folder, the mods the game lists and the
// expansions that are on.

#include "oa_layer.hpp"

#include "engine_settings_state.hpp"

#include "oa/app/brain_seats.hpp"
#include "oa/app/content/updates.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/game_files/mod_summary.hpp"
#include "oa/app/runtime.hpp"
#include "oa/data/brain_library/library.hpp"
#include "oa/data/match_rules/difficulty_names.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/brain_picker/screen.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/oa_layer/picker_lists.hpp"
#include "oa/ui/oa_layer/setup_pickers.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace brains = oa::ui::brain_picker;
namespace library = oa::ui::library;
namespace layer = oa::ui::oa_layer;

/// The built-in player's 3.1c labels, easy then medium then hard.
constexpr std::array<std::string_view, 3> kLevelLabels{"Easy", "Medium", "Hard"};

/// The modal screen of the layer the picker may open over: the Brain Lab
/// setup, which opens it for its seats.
constexpr std::string_view kOpensOver = "brain-lab";

/// The mod being played, for a brain's fit. Empty when the game plays no mod.
///
/// A template so a free function never names `EngineSettingsState`, which is
/// private to Runtime. The caller is a member and passes that state.
///
/// @param mods the mods the game lists
/// @return the mod's id, name and version; an empty id is the base game
template <typename Mods>
library::PlayedMod played_mod(const Mods& mods) {
    library::PlayedMod played;
    if (mods.playing_mod_folder.empty())
        return played;
    for (std::size_t place = 0; place < mods.mod_folders.size() && place < mods.mod_names.size() &&
                                place < mods.mod_details.size();
         ++place) {
        if (mods.mod_folders[place] != mods.playing_mod_folder)
            continue;
        const auto& details = mods.mod_details[place];
        played.id = details.profile_id;
        played.name = mods.mod_names[place];
        if (details.version != mod_summary_no_version)
            played.version = details.version;
        break;
    }
    return played;
}

/// The name the picker shows for the mod being played. Empty says No Mod.
///
/// @param mods the mods the game lists
/// @return the mod's name; empty when none is playing
template <typename Mods>
std::string played_mod_name(const Mods& mods) {
    return played_mod(mods).name;
}

/// The mods the game lists, each by its manifest id and the name a player
/// reads, for naming what a brain works with.
///
/// @param mods the mods the game lists
/// @return one record a mod, in the game's order
template <typename Mods>
std::vector<layer::ListedMod> listed_mods(const Mods& mods) {
    std::vector<layer::ListedMod> listed;
    for (std::size_t place = 0; place < mods.mod_details.size() && place < mods.mod_names.size();
         ++place)
        listed.push_back({mods.mod_details[place].profile_id, mods.mod_names[place]});
    return listed;
}

} // namespace

void Runtime::destroy_brain_list_hold(layer::BrainListHold* hold) noexcept {
    delete hold;
}

layer::BrainListHold& Runtime::brain_list_hold() {
    if (brain_picker_state_ == nullptr)
        brain_picker_state_.reset(new layer::BrainListHold{});
    return *brain_picker_state_;
}

std::array<std::string, 3> Runtime::built_in_level_names() {
    const oa::data::match_rules::AiDifficultyNames rule = difficulty_names();
    std::array<std::string, 3> names;
    for (int32_t difficulty = 0; difficulty < 3; ++difficulty) {
        const int32_t slot = oa::data::match_rules::difficulty_name_index(rule, difficulty);
        const std::size_t label_at = slot >= 0 && slot < 3 ? static_cast<std::size_t>(slot)
                                                           : static_cast<std::size_t>(difficulty);
        names[static_cast<std::size_t>(difficulty)] = translate_ui(kLevelLabels[label_at]);
    }
    return names;
}

std::vector<brains::Brain> Runtime::own_brain_picker_brains(void* context) {
    // The only place the picker's list reads the installed brains or decodes
    // an icon. draw and tick do not call this. The listing is the one
    // already read; this does not open a manifest or a script itself.
    Runtime& runtime = *static_cast<Runtime*>(context);
    const auto& mods = runtime.engine_settings_state();
    layer::BrainListSources sources;
    sources.installed = &runtime.installed_brains();
    const oa::data::match_rules::AiDifficultyNames names = runtime.difficulty_names();
    for (const oa::formats::oabrain::Difficulty written :
         {oa::formats::oabrain::Difficulty::easy,
          oa::formats::oabrain::Difficulty::medium,
          oa::formats::oabrain::Difficulty::hard})
        sources.level_incomes[static_cast<std::size_t>(written)] =
            level_seat_difficulty(written, names);
    sources.played = played_mod(mods);
    sources.expansions = runtime.content_choice().expansions;
    sources.mods = listed_mods(mods);
    runtime.fill_picker_readers(sources.readers);
    return layer::list_picker_brains(runtime.brain_list_hold(), sources);
}

uint64_t Runtime::own_brain_picker_generation(void* context) {
    // Either count only rises. The high half is the brain listing and the low
    // half is the copied bundles, so a change of either rebuilds the list.
    // This does not list a folder.
    const Runtime& runtime = *static_cast<Runtime*>(context);
    const uint64_t brains = runtime.installed_brains_generation_;
    const uint64_t content = content_bundles_generation();
    return (brains << 32) | (content & 0xffffffffu);
}

bool Runtime::open_brain_picker(BrainPickerRequest request) {
    if (!brain_picker_feed_set_)
        restore_brain_picker_feed();
    request.mod_name = played_mod_name(engine_settings_state());
    request.built_in_level_names = built_in_level_names();
    request.over_modal = kOpensOver;
    return layer::open_brain_picker(oa_layer(), std::move(request));
}

void Runtime::set_brain_picker_feed(BrainPickerFeed feed) {
    brain_picker_feed_ = feed;
    brain_picker_feed_set_ = true;
    layer::forget_brain_picker_pictures(oa_layer());
    if (brain_picker_state_ != nullptr)
        brain_picker_state_->badges.clear();
}

void Runtime::restore_brain_picker_feed() {
    BrainPickerFeed feed;
    feed.context = this;
    feed.brains = own_brain_picker_brains;
    feed.generation = own_brain_picker_generation;
    set_brain_picker_feed(feed);
}

} // namespace oa::app
