// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/app/content/downloads.hpp"
#include "oa/app/content/map_packs.hpp"
#include "oa/app/content/service.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/ui/library/room_packages.hpp"

#include <functional>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace oa::app::content::room {

namespace mp = oa::ui::frontend_multiplayer;
using Values = std::map<std::string, std::string>;
using Queue =
    std::function<std::optional<uint64_t>(std::string_view, std::string_view, std::string&)>;

/// One download this machine started for a mutator of the host's list, and
/// why the last try failed.
struct TrackedFetch {
    std::string id;      ///< the host's id
    std::string prefix;  ///< the host's SHA-256 prefix
    uint64_t item = 0;   ///< the queue item; 0 when none is being followed
    std::string failure; ///< why the last try failed, in English; empty after a press
};

/// Read the room's offers in host order and follow downloads already in flight.
[[nodiscard]] std::vector<mp::HostMutatorFetch> mutator_rows(
    std::span<const netgame::PresenceMutator> mutators,
    const oa::data::mutator_library::Listing& listing,
    content::Service& service,
    const Values& values,
    const std::vector<content::DownloadView>& items,
    std::vector<TrackedFetch>& tracks,
    std::string_view game_id = {}
);

/// Queue only releases matching the host's list, including a retry of a failed item.
void fetch_mutators(
    std::span<const mp::HostMutatorFetch> rows,
    content::Service& service,
    const Values& values,
    std::vector<TrackedFetch>& tracks,
    const Queue& queue,
    std::string_view game_id = {}
);

/// The registry offer, when a catalogue knows this mutator.
[[nodiscard]] mp::MutatorOffer
mutator_offer(content::Service& service, const Values& values, const mp::HostMutator& mutator);

/// The host's map pack, only if it came from a catalogue.
[[nodiscard]] std::optional<netgame::PresenceMapPack>
map_record(const oa::app::PackMap& map, const content::Snapshot* snapshot);

/// The installed pack, preferring an exact match.
[[nodiscard]] mp::LocalPack
local_pack(std::span<const oa::app::PackMap> maps, std::string_view id, std::string_view sha256);

/// What the catalogue offers and, if listed, the package whose maps can be checked.
[[nodiscard]] const data::catalogue::Package* map_offer(
    const content::Snapshot& snapshot,
    const mp::HostPack& host,
    const Values& values,
    bool downloads_folder,
    mp::Offer& offer,
    bool& refreshing
);

/// The selected map in the catalogue entry, if listed.
[[nodiscard]] const data::catalogue::MapEntry*
listed_map(const data::catalogue::Package& package, std::string_view host_map);

/// Queue the pack only if its catalogue still lists the host's release.
[[nodiscard]] std::optional<uint64_t> fetch_map(
    const mp::HostPack& host, content::Service& service, const Queue& queue, std::string& why
);

/// Whether the player allows downloads from this registry.
[[nodiscard]] bool registry_fetches(const content::RegistryView& view, const Values& values);

/// True for a completed, failed or cancelled download.
[[nodiscard]] bool ended(content::DownloadState stage) noexcept;

/// Case-insensitive package key comparison.
[[nodiscard]] bool same_key(std::string_view first, std::string_view second) noexcept;

} // namespace oa::app::content::room
