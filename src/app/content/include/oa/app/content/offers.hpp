// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the registries offer, as the Library lists it, for every game: the
// registries themselves, a catalogue entry's details and facts, and the
// updates found for what is installed. The game is a parameter: the id
// packages name its base game by (Inputs::base_game). offer_library_packages
// does all of it for a game whose Library has no worker of its own.
#pragma once

#include "oa/app/content/library.hpp"
#include "oa/app/content/session.hpp"
#include "oa/app/content/updates.hpp"
#include "oa/data/catalogue/catalogue.hpp"
#include "oa/data/registry/trust.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/library/library.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>

namespace oa::app::content {

/// Copies a catalogue mutator's facts. Names stay empty for the caller to fill.
///
/// @param package the catalogue entry
/// @return the facts
[[nodiscard]] ui::library::MutatorFacts facts_of(const data::catalogue::Package& package);

/// Copies a catalogue brain's facts. Names stay empty for the caller to fill.
///
/// @param package the catalogue entry
/// @return the facts
[[nodiscard]] ui::library::BrainFacts brain_facts_of(const data::catalogue::Package& package);

/// Copies a catalogue layout's facts. Names stay empty for the caller to fill.
///
/// @param package the catalogue entry
/// @return the facts
[[nodiscard]] ui::library::KeyLayoutFacts key_facts_of(const data::catalogue::Package& package);

/// Writes what the Registries tab says when a change is refused.
///
/// @param refusal what the service answered
/// @param why the service's own words; empty uses the refusal's
/// @return the sentence; empty when nothing was refused
[[nodiscard]] std::string registries_refusal(data::registry::Refusal refusal, std::string_view why);

/// Gives a registry's row its icon, which only a game with pictures has.
using RegistryPicture =
    std::function<void(ui::library::Registry& row, const RegistryView& registry)>;

/// Adds the registries' rows, how old their lists are, and whether they can
/// be asked for them again. A registry another one conflicts with is left out.
///
/// @param[in,out] inputs the Library's lists
/// @param snapshot the catalogues in effect
/// @param preferences the preferences, which say where downloads are off
/// @param game_id the game whose packages are counted; empty is the game being played
/// @param picture gives a row its icon; empty gives none
void append_library_registries(
    ui::library::Inputs& inputs,
    const Snapshot& snapshot,
    const platform::preferences::Values& preferences,
    std::string_view game_id = {},
    const RegistryPicture& picture = {}
);

/// Fills a listing's details, its maps and its kind's facts from the
/// catalogue. A mutator, a brain and a key layout keep no base but the game's
/// own, and no hacks, which are a mod's reasons against GET.
///
/// @param[in,out] listing the listing append_library_listings made
/// @param package the catalogue entry
/// @param base_game the id packages name the base game in play by
void describe_library_listing(
    ui::library::Listing& listing,
    const data::catalogue::Package& package,
    std::string_view base_game
);

/// Gives each listed map its preview's address, resolved against the host that
/// served the catalogue. A map with no preview keeps none.
///
/// @param[in,out] listing the listing describe_library_listing filled
/// @param package the catalogue entry
/// @param snapshot the catalogues it comes from
void address_map_previews(
    ui::library::Listing& listing, const data::catalogue::Package& package, const Snapshot& snapshot
);

/// Adds the updates found for the installed packages.
///
/// @param[in,out] inputs the Library's lists
/// @param installed the packages the updates were found for
/// @param updates what find_updates gave
void append_library_updates(
    ui::library::Inputs& inputs,
    std::span<const InstalledPackage> installed,
    std::span<const Update> updates
);

/// Adds what the registries offer to a Library whose installed packages are
/// filled: the registries, the listings for the base game the inputs name,
/// the release each installed package came from, its update, and the queue.
///
/// @param[in,out] inputs the Library's lists, with fill_library_packages' rows
/// @param session the registries and the queue
/// @param user_folder the player's folder
/// @param preferences the preferences
/// @param[in,out] finished_scans the reading each finished download was first seen at
/// @param picture gives a registry's row its icon; empty gives none
void offer_library_packages(
    ui::library::Inputs& inputs,
    Session& session,
    const std::filesystem::path& user_folder,
    const platform::preferences::Values& preferences,
    std::map<uint64_t, uint64_t>& finished_scans,
    const RegistryPicture& picture = {}
);

} // namespace oa::app::content
