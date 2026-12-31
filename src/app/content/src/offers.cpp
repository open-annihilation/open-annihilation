// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/offers.hpp"

#include "oa/app/content/settings.hpp"
#include "oa/app/game_files/game_directory.hpp"
#include "oa/base/signing/ed25519.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/formats/url.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace oa::app::content {

namespace library = ui::library;

namespace {

/// Reads a catalogue entry's works-with list, leaving out what cannot be read.
///
/// @param package the catalogue entry
/// @return the Library's entries, in the same order
std::vector<library::WorksWith> works_with_of(const data::catalogue::Package& package) {
    std::vector<library::WorksWith> works;
    for (const std::string& written : package.works_with) {
        const std::optional<formats::oamut::Condition> condition =
            formats::oamut::parse_condition(written);
        if (!condition)
            continue;
        library::WorksWith item;
        item.id = condition->id;
        item.range = condition->range_text;
        works.push_back(std::move(item));
    }
    return works;
}

/// Returns whether an update changes the rules, as the Library says it.
///
/// @param change what the updates logic found
/// @return the Library's
library::UpdateNote::Rules rules_of(RulesChange change) noexcept {
    switch (change) {
    case RulesChange::same:
        return library::UpdateNote::Rules::same;
    case RulesChange::changes:
        return library::UpdateNote::Rules::changes;
    case RulesChange::unknown:
        return library::UpdateNote::Rules::unknown;
    }
    return library::UpdateNote::Rules::unknown;
}

/// Returns why an update cannot be installed, as the Library says it.
///
/// @param blocked what the updates logic found
/// @return the Library's
library::UpdateNote::Blocked blocked_of(Blocked blocked) noexcept {
    switch (blocked) {
    case Blocked::none:
        return library::UpdateNote::Blocked::none;
    case Blocked::engine:
        return library::UpdateNote::Blocked::engine;
    case Blocked::hacks:
        return library::UpdateNote::Blocked::hacks;
    case Blocked::base:
        return library::UpdateNote::Blocked::base;
    }
    return library::UpdateNote::Blocked::none;
}

/// Fills one registry's row from what is held of it.
///
/// @param view the registry
/// @param preferences the preferences
/// @param game_id the game whose packages are counted
/// @param now the time, in seconds since 1970
/// @return the row, without its icon
library::Registry registry_row(
    const RegistryView& view,
    const platform::preferences::Values& preferences,
    std::string_view game_id,
    int64_t now
) {
    const data::registry::Descriptor& descriptor = view.registry.descriptor;
    library::Registry registry;
    registry.id = descriptor.id;
    registry.name = descriptor.name;
    registry.title = descriptor.title;
    registry.description = descriptor.description;
    registry.author = descriptor.author;
    registry.built_in = view.registry.origin == data::registry::Origin::built_in;
    registry.downloads_on =
        descriptor.install_id != data::registry::InstallIdUse::required ||
        read_install_id(preferences, descriptor.id).state != InstallIdState::off;
    registry.on = view.registry.enabled;
    if (!view.registry.url.empty())
        registry.address = view.registry.url;
    else
        registry.address = formats::url::url_text(descriptor.catalogue);
    registry.packages = view.catalogue ? listed_package_count(*view.catalogue, game_id) : 0;
    if (view.checked)
        registry.checked_ago = std::max(now - *view.checked, int64_t{0});
    registry.mirrors = view.registry.player_mirrors.size();
    registry.unreachable = !view.last_error.empty();
    registry.refreshing = view.refreshing;
    for (const data::registry::RegistryKey& signing_key : descriptor.keys) {
        library::SigningKey shown_key;
        shown_key.fingerprint = std::string(base::signing::fingerprint(signing_key.key).view());
        shown_key.public_key = std::string(base::signing::public_key_text(signing_key.key).view());
        registry.keys.push_back(std::move(shown_key));
    }
    return registry;
}

} // namespace

library::MutatorFacts facts_of(const data::catalogue::Package& package) {
    library::MutatorFacts facts;
    facts.tags = package.tags;
    facts.works_with = works_with_of(package);
    for (const data::catalogue::MutatorRequirement& requirement : package.requires_mutators) {
        library::Prerequisite need;
        need.id = requirement.id;
        need.range = requirement.range_text;
        facts.needs.push_back(std::move(need));
    }
    for (const data::catalogue::MutatorRequirement& requirement : package.conflicts_with)
        facts.conflicts.push_back(requirement.id);
    for (const oa::formats::oamut::Layer layer : package.layers)
        facts.layers.emplace_back(oa::formats::oamut::layer_name(layer));
    for (const data::catalogue::OptionSummary& option : package.options) {
        library::OptionLine line;
        line.label = option.label;
        if (!option.value_labels.empty())
            line.values = option.value_labels;
        else
            for (const data::catalogue::ChoiceValueText& value : option.values)
                line.values.push_back(value.text);
        facts.options.push_back(std::move(line));
    }
    return facts;
}

library::BrainFacts brain_facts_of(const data::catalogue::Package& package) {
    library::BrainFacts facts;
    facts.tags = package.tags;
    for (const data::catalogue::BrainLevel& level : package.levels) {
        library::BrainLevel line;
        line.id = level.id;
        line.name = level.name;
        line.difficulty = brain_difficulty_of(level.difficulty);
        facts.levels.push_back(std::move(line));
    }
    facts.works_with = works_with_of(package);
    facts.requires_engine = package.requires_engine_text;
    facts.requires_expansions = package.required_expansions;
    facts.full_awareness = package.full_awareness;
    facts.network_bytes = package.network_bytes;
    return facts;
}

library::KeyLayoutFacts key_facts_of(const data::catalogue::Package& package) {
    library::KeyLayoutFacts facts;
    facts.tags = package.tags;
    facts.works_with = works_with_of(package);
    facts.requires_engine = package.requires_engine_text;
    facts.base = package.key_base;
    facts.keyboard = package.keyboard.empty() ? "any" : package.keyboard;
    facts.pointer = package.pointer;
    facts.helpers = package.helpers;
    facts.changes = package.changes;
    facts.triggers = package.triggers;
    return facts;
}

std::string registries_refusal(data::registry::Refusal refusal, std::string_view why) {
    if (refusal == data::registry::Refusal::none)
        return {};
    std::string notice = "OA could not change the registries: ";
    notice += why.empty() ? std::string_view(data::registry::refusal_text(refusal)) : why;
    while (!notice.empty() && notice.back() == '.')
        notice.pop_back();
    notice += '.';
    return notice;
}

void append_library_registries(
    library::Inputs& inputs,
    const Snapshot& snapshot,
    const platform::preferences::Values& preferences,
    std::string_view game_id,
    const RegistryPicture& picture
) {
    const int64_t now = std::chrono::duration_cast<std::chrono::seconds>(
                            std::chrono::system_clock::now().time_since_epoch()
    )
                            .count();
    std::optional<int64_t> newest;
    for (const RegistryView& view : snapshot.registries) {
        if (view.registry.conflicting)
            continue;
        library::Registry registry = registry_row(view, preferences, game_id, now);
        if (picture)
            picture(registry, view);
        if (!registry.shipped_logo && view.catalogue && !view.catalogue->icon.empty() &&
            view.served_from) {
            if (const auto resolved =
                    formats::url::resolve_reference(*view.served_from, view.catalogue->icon))
                registry.icon_url = formats::url::url_text(*resolved);
        }
        inputs.registries.push_back(std::move(registry));
        if (!view.registry.enabled)
            continue;
        if (view.checked && (!newest || *view.checked > *newest))
            newest = view.checked;
        if (!view.last_error.empty() && !view.refreshing)
            inputs.offline = true;
        // The header's refresh icon asks the registries that are on and
        // can be fetched, and waits while one of them is being asked.
        if (view.status != RegistryStatus::needs_developer_mode) {
            inputs.can_check = true;
            inputs.checking = inputs.checking || view.refreshing;
        }
    }
    inputs.list_age_seconds = newest ? std::max(now - *newest, int64_t{0}) : int64_t{-1};
}

void describe_library_listing(
    library::Listing& listing, const data::catalogue::Package& package, std::string_view base_game
) {
    using data::catalogue::Kind;
    listing.publisher = package.publisher;
    listing.author = package.author;
    listing.summary = package.summary;
    listing.homepage = package.homepage;
    listing.tags = package.tags;
    listing.requires_engine = package.requires_engine_text;
    listing.base = package.requires_base;
    listing.sim_hash = package.sim_hash;
    listing.game_hacks = static_cast<uint32_t>(std::max(package.hacks_sim.value_or(0), int32_t{0}));
    listing.view_hacks =
        static_cast<uint32_t>(std::max(package.hacks_view.value_or(0), int32_t{0}));
    listing.hack_ids = package.hack_ids;
    listing.size = package.size;
    listing.coverage = package.coverage;
    listing.published = package.published;
    listing.supported_games = package.supported_games;
    listing.required_expansions = package.required_expansions;
    if (package.kind == Kind::oamut || package.kind == Kind::oabrain ||
        package.kind == Kind::oakeys) {
        // Their base and hacks are not a mod's. Another base, or a hack
        // list, would block GET for the wrong reason.
        if (listing.base != base_game)
            listing.base.clear();
        listing.hack_ids.clear();
        listing.game_hacks = 0;
        listing.view_hacks = 0;
    }
    if (package.kind == Kind::oamut)
        listing.mutator = facts_of(package);
    if (package.kind == Kind::oabrain || package.kind == Kind::oakeys) {
        // A required expansion would block GET too, or replace the row's own
        // fit words, and GET stays on when a layout's engine range is unmet.
        listing.required_expansions.clear();
        listing.supported_games.clear();
        if (package.kind == Kind::oabrain)
            listing.brain = brain_facts_of(package);
        else
            listing.keys = key_facts_of(package);
    }
    for (const data::catalogue::MapEntry& map : package.maps) {
        library::MapLine line;
        line.name = map.name;
        line.players = map.players;
        line.size = std::to_string(map.width) + "x" + std::to_string(map.height);
        line.stem = map.stem;
        listing.maps.push_back(std::move(line));
    }
    if (package.campaign)
        for (const data::catalogue::MissionEntry& mission : package.campaign->missions)
            listing.maps.push_back(mission_line(mission.title, mission.side, mission.difficulty));
}

void address_map_previews(
    library::Listing& listing, const data::catalogue::Package& package, const Snapshot& snapshot
) {
    const RegistryView* view =
        package.maps.empty() ? nullptr : registry_view(snapshot, listing.registry);
    if (view == nullptr || !view->served_from)
        return;
    for (std::size_t at = 0; at < package.maps.size() && at < listing.maps.size(); ++at)
        if (const std::string& preview = package.maps[at].preview; !preview.empty())
            if (const auto url = formats::url::resolve_reference(*view->served_from, preview))
                listing.maps[at].preview_url = formats::url::url_text(*url);
}

void append_library_updates(
    library::Inputs& inputs,
    std::span<const InstalledPackage> installed,
    std::span<const Update> updates
) {
    for (const Update& update : updates) {
        if (update.installed >= installed.size() || installed[update.installed].kind == nullptr)
            continue;
        const std::optional<library::Kind> kind =
            library_kind(installed[update.installed].kind->name);
        if (!kind)
            continue;
        library::UpdateNote note;
        note.registry = update.registry;
        note.kind = *kind;
        note.key = update.key;
        note.to_release = update.to_release;
        note.to_version = update.to_version;
        note.to_revision = update.to_revision;
        note.size = update.size;
        note.from_rules = update.from_rules;
        note.to_rules = update.to_rules;
        note.rules = rules_of(update.rules);
        note.blocked = blocked_of(update.blocked);
        note.blocked_detail = update.blocked_detail;
        inputs.updates.push_back(std::move(note));
    }
}

void offer_library_packages(
    library::Inputs& inputs,
    Session& session,
    const std::filesystem::path& user_folder,
    const platform::preferences::Values& preferences,
    std::map<uint64_t, uint64_t>& finished_scans,
    const RegistryPicture& picture
) {
    const std::shared_ptr<const Snapshot> snapshot = session.service().snapshot();
    if (!snapshot)
        return;
    append_library_registries(
        inputs,
        *snapshot,
        preferences,
        inputs.base_game,
        [&](library::Registry& row, const RegistryView& view) {
            if (picture)
                picture(row, view);
            for (const auto& mirror : view.registry.player_mirrors)
                row.mirror_addresses.push_back(formats::url::url_text(mirror));
        }
    );
    append_library_listings(inputs, *snapshot, [&](library::Listing& listing, const Entry& entry) {
        describe_library_listing(listing, *entry.package, inputs.base_game);
        address_map_previews(listing, *entry.package, *snapshot);
    });
    UpdateRules rules = this_engine_rules();
    rules.base_game = inputs.base_game;
    inputs.engine = rules.engine;
    std::vector<InstalledPackage> installed = list_installed(user_folder);
    std::erase_if(installed, own_key_layout);
    for (InstalledPackage& package : installed) {
        name_mutator_games(package, *snapshot);
        const Match match = match_installed(package, *snapshot);
        if (match.provenance == Provenance::matched) {
            std::string error;
            if (!adopt_match(package, match, &error) && !error.empty())
                std::cerr << "open-annihilation: library: " << error << '\n';
        }
        for (library::Installed& row : inputs.installed)
            if (row.folder == package.folder)
                row.supported_games = package.supported_games;
        if (match.provenance == Provenance::own)
            continue;
        for (library::Installed& row : inputs.installed) {
            if (row.folder != package.folder)
                continue;
            row.registry = match.registry;
            row.key = match.key;
            row.release = match.release;
            row.rules = package.rules;
        }
        if (package.kind != nullptr && library_kind(package.kind->name) == library::Kind::map_pack)
            for (library::InstalledMaps& pack : inputs.map_packs)
                if (pack.registry.empty() && pack.key == package.key) {
                    pack.registry = match.registry;
                    pack.key = match.key;
                }
    }
    append_library_updates(inputs, installed, find_updates(installed, *snapshot, rules));
    name_mutator_facts(inputs);
    name_brain_facts(inputs);
    name_key_facts(inputs);
    for (const DownloadView& queued : session.downloads().view())
        append_library_download(
            inputs, queued, snapshot.get(), finished_scans, &data::languages::interface_text
        );
}

} // namespace oa::app::content
