// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle room's catalogue decisions and the downloads a guest requests.
#include "oa/app/content/room_packages.hpp"

#include "oa/app/content/settings.hpp"
#include "oa/app/package_install/origin.hpp"
#include "oa/data/map_pack/map_name.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/catalogue/catalogue.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include <algorithm>
#include <exception>
#include <iostream>
#include <limits>
#include <utility>

namespace oa::app::content::room {

namespace oamut = oa::formats::oamut;
namespace package_install = oa::app::package_install;

namespace {

/// A catalogue entry the fetch may queue, beside the offer the state reads.
struct Look {
    mp::MutatorOffer offer{};
    std::string package_id;       ///< the catalogue key, when fetchable_exact is set
    bool fetchable_exact = false; ///< a usable registry with downloads on lists the prefix
};

/// Writes one line about fetching the host's mutators.
///
/// @param line what happened, without a line end
void log_line(std::string_view line) {
    std::cerr << "open-annihilation: host mutators: " << line << '\n';
}

/// Returns a digest as 64 lower-case hex digits.
///
/// @param digest the digest
/// @return the text
std::string hex_text(const oa::base::sha256::Digest& digest) {
    const auto hex = oa::base::sha256::to_hex(digest);
    return std::string(hex.data(), hex.size());
}

/// Returns hex digits in lower case.
///
/// @param text the SHA-256 as stored
/// @return the same digits in lower case
std::string lower_hex(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const unsigned char letter : text) {
        if (letter >= 'A' && letter <= 'Z')
            out.push_back(static_cast<char>(letter - 'A' + 'a'));
        else
            out.push_back(static_cast<char>(letter));
    }
    return out;
}

/// Tells whether a package SHA-256 starts with the host's prefix.
///
/// The same rule as mutator_fetch_state: 16 lower-case hex digits, and only
/// at the start.
///
/// @param sha256 the package SHA-256, lower-case hex
/// @param prefix the host's prefix
/// @return true when the SHA-256 starts with that prefix
bool starts_with_prefix(std::string_view sha256, std::string_view prefix) noexcept {
    return prefix.size() == mp::host_mutator_prefix_digits && sha256.size() >= prefix.size() &&
           sha256.compare(0, prefix.size(), prefix) == 0;
}

} // namespace

/// Tells whether two ASCII texts are the same, case ignored, as package keys are.
///
/// @param first a text
/// @param second another
/// @return true when they are the same
bool same_key(std::string_view first, std::string_view second) noexcept {
    if (first.size() != second.size())
        return false;
    for (std::size_t at = 0; at < first.size(); ++at) {
        const auto lower = [](char letter) {
            return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
        };
        if (lower(first[at]) != lower(second[at]))
            return false;
    }
    return true;
}

/// Tells whether a queue item has ended: done, failed or cancelled.
///
/// @param stage where it stands
/// @return true when it has ended
bool ended(content::DownloadState stage) noexcept {
    return stage == content::DownloadState::done || stage == content::DownloadState::failed ||
           stage == content::DownloadState::cancelled;
}

namespace {

/// Tells whether a registry may be used: on, not set aside for a built-in
/// registry of its id, and allowed by Developer Mode.
///
/// @param registry the registry
/// @return true when it may be used
bool registry_usable(const content::RegistryView& registry) noexcept {
    return registry.registry.enabled && !registry.registry.conflicting &&
           registry.status != content::RegistryStatus::disabled &&
           registry.status != content::RegistryStatus::needs_developer_mode &&
           registry.status != content::RegistryStatus::conflicting;
}

/// Tells whether downloads from a registry are on: its install ID is not
/// off where the registry needs one.
///
/// @param values the preference values
/// @param registry the registry
/// @return true when they are on
bool registry_downloads_on(
    const std::map<std::string, std::string>& values, const content::RegistryView& registry
) {
    if (registry.registry.descriptor.install_id != oa::data::registry::InstallIdUse::required)
        return true;
    return content::read_install_id(values, registry.registry.descriptor.id).state !=
           content::InstallIdState::off;
}

/// Tells whether a registry's catalogue has been read.
///
/// A refresh that found nothing has been read too: it lists nothing.
///
/// @param registry the registry
/// @return true when a decision can treat the catalogue as known
bool catalogue_loaded(const content::RegistryView& registry) noexcept {
    return registry.catalogue != nullptr ||
           (registry.status == content::RegistryStatus::failed && !registry.refreshing);
}

/// Fills the registry half of an offer.
///
/// @param registry the registry
/// @param usable the registry may be used
/// @param downloads downloads from it are on
/// @param loaded its catalogue has been read
/// @return the offer, with nothing listed
mp::MutatorOffer
registry_offer(const content::RegistryView& registry, bool usable, bool downloads, bool loaded) {
    mp::MutatorOffer offer;
    offer.registry_known = true;
    offer.registry_usable = usable;
    offer.downloads_on = downloads;
    offer.catalogue_loaded = loaded;
    offer.registry_id = registry.registry.descriptor.id;
    offer.registry_name = registry.registry.descriptor.name;
    return offer;
}

/// Fills an offer from one catalogue entry.
///
/// @param registry the registry that lists it
/// @param package the entry
/// @param usable the registry may be used
/// @param downloads downloads from it are on
/// @return the offer
mp::MutatorOffer package_offer(
    const content::RegistryView& registry,
    const oa::data::catalogue::Package& package,
    bool usable,
    bool downloads
) {
    mp::MutatorOffer offer = registry_offer(registry, usable, downloads, true);
    offer.listed = true;
    offer.sha256 = hex_text(package.sha256);
    offer.name = package.name;
    offer.version = package.version;
    offer.release = package.release;
    offer.bytes = package.size;
    return offer;
}

/// Looks through the catalogues for one mutator of the host's list.
///
/// Registries are taken in the snapshot's order. A release whose SHA-256
/// starts with the prefix, from a registry that is on and whose downloads
/// are on, is the one a press can queue. Until a usable registry's catalogue
/// has been read, the offer waits. A registry that is off, or whose
/// downloads are off, is reported only when no fetchable release and no
/// unread catalogue remain. Another release of the id is reported as listed
/// and is never the one a press queues.
///
/// @param snapshot the catalogues in effect
/// @param values the preference values
/// @param downloads_folder the game has a downloads folder
/// @param id the mutator's id
/// @param prefix the host's SHA-256 prefix
/// @return the offer, and the catalogue key when the host's release can be queued
Look look_up(
    const content::Snapshot& snapshot,
    const std::map<std::string, std::string>& values,
    bool downloads_folder,
    std::string_view id,
    std::string_view prefix,
    std::string_view game_id
) {
    Look fetchable;
    Look blocked_exact;
    Look other;
    Look waiting;
    Look blocked;
    Look opened;
    for (const content::RegistryView& registry : snapshot.registries) {
        if (registry.registry.conflicting)
            continue;
        const bool usable = registry_usable(registry);
        const bool downloads = downloads_folder && registry_downloads_on(values, registry);
        const bool fetch = usable && downloads;
        const bool loaded = catalogue_loaded(registry);
        if (!fetch && !blocked.offer.registry_known)
            blocked.offer = registry_offer(registry, usable, downloads, loaded);
        if (fetch && !loaded) {
            if (!waiting.offer.registry_known)
                waiting.offer = registry_offer(registry, true, true, false);
            continue;
        }
        if (registry.catalogue == nullptr)
            continue;
        if (fetch && !opened.offer.registry_known)
            opened.offer = registry_offer(registry, true, true, true);
        for (const oa::data::catalogue::Package& package : registry.catalogue->packages) {
            // A list for the game being played is what a lobby may offer.
            // Another game's mutator of the same id and hash is not that offer.
            if (package.kind != oa::data::catalogue::Kind::oamut || !same_key(package.id, id) ||
                !content::package_listed_for(package, game_id))
                continue;
            const mp::MutatorOffer offer = package_offer(registry, package, usable, downloads);
            const bool exact = starts_with_prefix(offer.sha256, prefix);
            if (exact && fetch && !fetchable.fetchable_exact) {
                fetchable.offer = offer;
                fetchable.package_id = package.id;
                fetchable.fetchable_exact = true;
            } else if (exact && !fetch && !blocked_exact.offer.listed) {
                blocked_exact.offer = offer;
            } else if (!exact && fetch && !other.offer.listed) {
                other.offer = offer;
            }
        }
    }
    if (fetchable.fetchable_exact)
        return fetchable;
    if (waiting.offer.registry_known)
        return waiting;
    if (blocked_exact.offer.listed)
        return blocked_exact;
    if (other.offer.listed)
        return other;
    if (opened.offer.registry_known)
        return opened;
    if (blocked.offer.registry_known)
        return blocked;
    return {};
}

/// The installed release of an id, when the Mutators folder has one.
///
/// @param listing the installed mutators
/// @param id the mutator's id
/// @return the release; not installed when the id is absent
mp::LocalMutator local_of(const oa::data::mutator_library::Listing& listing, std::string_view id) {
    mp::LocalMutator local;
    const oa::data::mutator_library::InstalledMutator* found =
        oa::data::mutator_library::find(listing, id);
    if (found == nullptr)
        return local;
    local.installed = true;
    local.sha256 = lower_hex(found->package_sha256);
    local.version = oamut::version_text(found->manifest.version);
    return local;
}

/// Finds the download this machine is following for one mutator.
///
/// @param tracks the downloads being followed
/// @param host the mutator
/// @return the download; null when this press has not queued it
TrackedFetch* tracked(std::vector<TrackedFetch>& tracks, const mp::HostMutator& host) {
    for (TrackedFetch& one : tracks) {
        if (one.id == host.id && one.prefix == host.sha256_prefix)
            return &one;
    }
    return nullptr;
}

/// Finds or starts the download followed for one mutator of the host's list.
///
/// @param tracks the downloads being followed
/// @param host the mutator
/// @return the download
TrackedFetch& remember(std::vector<TrackedFetch>& tracks, const mp::HostMutator& host) {
    if (TrackedFetch* found = tracked(tracks, host))
        return *found;
    TrackedFetch made;
    made.id = host.id;
    made.prefix = host.sha256_prefix;
    tracks.push_back(std::move(made));
    return tracks.back();
}

/// Keeps a failure, in English, and says so in the log.
///
/// @param track the download
/// @param id the mutator's id, as the host named it
/// @param reason why, in English; empty becomes the queue's refusal
void keep_failure(TrackedFetch& track, std::string_view id, std::string_view reason) {
    track.item = 0;
    track.failure = std::string(reason);
    if (track.failure.empty())
        track.failure = content::failure_text(content::DownloadFailure::refused);
    log_line("couldn't get " + std::string(id) + ": " + track.failure);
}

/// Follows this machine's own downloads. A failure is kept until a press.
/// A cancelled download is forgotten, so the offer shows again and nothing
/// is queued until the next press. An install is logged once.
///
/// @param tracks the downloads being followed
/// @param items the download queue
void follow_tracks(
    std::vector<TrackedFetch>& tracks, const std::vector<content::DownloadView>& items
) {
    for (TrackedFetch& track : tracks) {
        if (track.item == 0)
            continue;
        const auto found =
            std::find_if(items.begin(), items.end(), [&track](const content::DownloadView& item) {
                return item.item == track.item;
            });
        if (found != items.end() && !ended(found->state))
            continue;
        if (found != items.end() && found->state == content::DownloadState::failed) {
            track.failure = content::failure_text(found->failure);
            if (track.failure.empty())
                track.failure = content::failure_text(content::DownloadFailure::refused);
            log_line("couldn't get " + track.id + ": " + track.failure);
        } else if (found != items.end() && found->state == content::DownloadState::done) {
            log_line("installed " + track.id);
        }
        track.item = 0;
    }
}

/// Tells whether a queued package is the host's release of this mutator and
/// has not ended.
///
/// @param item the queue item
/// @param host the mutator
/// @return true when it is that release, still running
bool running_release(const content::DownloadView& item, const mp::HostMutator& host) {
    if (ended(item.state) || item.target.kind != oa::data::catalogue::Kind::oamut)
        return false;
    if (!same_key(item.target.key, host.id))
        return false;
    return starts_with_prefix(hex_text(item.target.sha256), host.sha256_prefix);
}

/// Drops downloads for mutators the host's list no longer names.
///
/// @param tracks the downloads being followed
/// @param hosts the host's list
void keep_listed(std::vector<TrackedFetch>& tracks, const std::vector<mp::HostMutator>& hosts) {
    std::vector<TrackedFetch> still;
    still.reserve(tracks.size());
    for (const TrackedFetch& track : tracks) {
        const bool named =
            std::any_of(hosts.begin(), hosts.end(), [&track](const mp::HostMutator& host) {
                return host.id == track.id && host.sha256_prefix == track.prefix;
            });
        if (named)
            still.push_back(track);
    }
    tracks = std::move(still);
}

} // namespace

using mp::HostMutatorFetch;

std::vector<HostMutatorFetch> mutator_rows(
    std::span<const netgame::PresenceMutator> mutators,
    const oa::data::mutator_library::Listing& listing,
    content::Service& service,
    const Values& values,
    const std::vector<content::DownloadView>& items,
    std::vector<TrackedFetch>& tracks,
    std::string_view game_id
) {
    std::vector<HostMutatorFetch> rows;
    const std::shared_ptr<const content::Snapshot> snapshot = service.snapshot();
    const bool downloads_folder = !service.content_folder().empty();
    follow_tracks(tracks, items);

    std::vector<mp::HostMutator> hosts;
    rows.reserve(mutators.size());
    hosts.reserve(mutators.size());
    for (const netgame::PresenceMutator& item : mutators) {
        HostMutatorFetch row;
        row.mutator = mp::host_mutator_of(item);
        hosts.push_back(row.mutator);
        row.offer = snapshot == nullptr ? mp::MutatorOffer{}
                                        : look_up(
                                              *snapshot,
                                              values,
                                              downloads_folder,
                                              row.mutator.id,
                                              row.mutator.sha256_prefix,
                                              game_id
                                          )
                                              .offer;
        const mp::LocalMutator local = local_of(listing, row.mutator.id);
        const TrackedFetch* follow = tracked(tracks, row.mutator);
        const bool failed = follow != nullptr && !follow->failure.empty();
        bool downloading = false;
        if (follow != nullptr && follow->item != 0) {
            for (const content::DownloadView& queued : items) {
                if (queued.item != follow->item || ended(queued.state))
                    continue;
                downloading = true;
                row.done = queued.done;
                if (row.offer.bytes == 0)
                    row.offer.bytes = queued.target.size;
                break;
            }
        }
        if (!downloading) {
            for (const content::DownloadView& queued : items) {
                if (!running_release(queued, row.mutator))
                    continue;
                downloading = true;
                row.done = queued.done;
                if (row.offer.bytes == 0)
                    row.offer.bytes = queued.target.size;
                break;
            }
        }
        row.state = mp::mutator_fetch_state(row.mutator, local, row.offer, downloading, failed);
        if (row.state == mp::MutatorFetch::failed && follow != nullptr)
            row.failure = follow->failure;
        rows.push_back(std::move(row));
    }
    keep_listed(tracks, hosts);
    return rows;
}

void fetch_mutators(
    std::span<const HostMutatorFetch> rows,
    content::Service& service,
    const Values& values,
    std::vector<TrackedFetch>& tracks,
    const Queue& queue,
    std::string_view game_id
) {
    const std::shared_ptr<const content::Snapshot> snapshot = service.snapshot();
    const bool downloads_folder = !service.content_folder().empty();
    for (const HostMutatorFetch& row : rows) {
        if (row.state != mp::MutatorFetch::get &&
            row.state != mp::MutatorFetch::other_release_get &&
            row.state != mp::MutatorFetch::failed)
            continue;
        const Look found = snapshot == nullptr ? Look{}
                                               : look_up(
                                                     *snapshot,
                                                     values,
                                                     downloads_folder,
                                                     row.mutator.id,
                                                     row.mutator.sha256_prefix,
                                                     game_id
                                                 );
        TrackedFetch& track = remember(tracks, row.mutator);
        // The catalogue's SHA-256 must start with the host's prefix. The
        // queue then checks the file against that catalogue SHA-256.
        if (!found.fetchable_exact || found.package_id.empty() ||
            !starts_with_prefix(found.offer.sha256, row.mutator.sha256_prefix)) {
            keep_failure(
                track, row.mutator.id, content::failure_text(content::DownloadFailure::not_offered)
            );
            continue;
        }
        std::string why;
        const std::optional<uint64_t> queued =
            queue(found.offer.registry_id, found.package_id, why);
        if (!queued) {
            keep_failure(track, row.mutator.id, why);
            continue;
        }
        track.item = *queued;
        track.failure.clear();
        log_line(
            "downloading " + row.mutator.id + " release " + std::to_string(found.offer.release) +
            " from " + found.offer.registry_id
        );
    }
}

mp::MutatorOffer
mutator_offer(content::Service& service, const Values& values, const mp::HostMutator& mutator) {
    const std::shared_ptr<const content::Snapshot> snapshot = service.snapshot();
    if (snapshot == nullptr)
        return {};
    const bool downloads_folder = !service.content_folder().empty();
    return look_up(*snapshot, values, downloads_folder, mutator.id, mutator.sha256_prefix, {})
        .offer;
}

/// Returns the registry of an id in a snapshot: the one in effect when an
/// added registry of that id is set aside for a built-in one.
///
/// @param snapshot the snapshot
/// @param id the registry's id
/// @return the registry; null when the player has none of that id
const content::RegistryView* registry_of(const content::Snapshot& snapshot, std::string_view id) {
    for (const content::RegistryView& registry : snapshot.registries)
        if (registry.registry.descriptor.id == id && !registry.registry.conflicting)
            return &registry;
    return nullptr;
}

/// Returns the catalogue entry of a map pack in a snapshot.
///
/// @param snapshot the snapshot
/// @param host the host's pack, whose registry and id are looked for
/// @return the entry; null when the catalogues in effect do not list it
const oa::data::catalogue::Package*
listed_pack(const content::Snapshot& snapshot, const mp::HostPack& host) {
    for (const content::Entry& entry : snapshot.entries)
        if (entry.package != nullptr && entry.registry == host.registry_id &&
            entry.package->kind == oa::data::catalogue::Kind::oamap &&
            same_key(entry.package->id, host.id))
            return entry.package;
    return nullptr;
}

/// Returns the map of a catalogue entry that the host plays: the one of the
/// host's map name, else the one of its stem.
///
/// @param package the entry
/// @param host_map the host's map name
/// @return the map; null when the entry names neither
const oa::data::catalogue::MapEntry*
listed_map(const oa::data::catalogue::Package& package, std::string_view host_map) {
    const auto split = oa::data::map_pack::split_pack_map_name(host_map);
    const oa::data::catalogue::MapEntry* by_stem = nullptr;
    for (const oa::data::catalogue::MapEntry& map : package.maps) {
        if (map.map == host_map)
            return &map;
        if (by_stem == nullptr && split && map.stem == split->stem)
            by_stem = &map;
    }
    return by_stem;
}

bool registry_fetches(const content::RegistryView& view, const Values& values) {
    return registry_usable(view) && registry_downloads_on(values, view);
}

const data::catalogue::Package* map_offer(
    const content::Snapshot& snapshot,
    const mp::HostPack& host,
    const Values& values,
    bool downloads_folder,
    mp::Offer& offer,
    bool& refreshing
) {
    const content::RegistryView* registry = registry_of(snapshot, host.registry_id);
    if (registry == nullptr)
        return nullptr;
    offer.registry_known = true;
    offer.registry_name = registry->registry.descriptor.name;
    offer.registry_enabled = registry_usable(*registry);
    offer.downloads_on = downloads_folder && registry_downloads_on(values, *registry);
    // A refresh that found nothing has read the catalogue too: it lists nothing.
    offer.catalogue_loaded =
        registry->catalogue != nullptr ||
        (registry->status == content::RegistryStatus::failed && !registry->refreshing);
    refreshing = registry->refreshing;
    if (const oa::data::catalogue::Package* listed = listed_pack(snapshot, host)) {
        offer.listed = true;
        offer.sha256 = hex_text(listed->sha256);
        offer.pack_name = listed->name;
        offer.version = listed->version;
        offer.release = listed->release;
        offer.bytes = listed->size;
        return listed;
    }
    return nullptr;
}

std::optional<uint64_t> fetch_map(
    const mp::HostPack& host, content::Service& service, const Queue& queue, std::string& why
) {
    const auto snapshot = service.snapshot();
    const auto* listed = snapshot ? listed_pack(*snapshot, host) : nullptr;
    if (!listed || hex_text(listed->sha256) != host.sha256) {
        why = content::failure_text(content::DownloadFailure::not_offered);
        return {};
    }
    return queue(host.registry_id, listed->id, why);
}

mp::LocalPack
local_pack(std::span<const oa::app::PackMap> maps, std::string_view id, std::string_view sha256) {
    oa::ui::frontend_multiplayer::LocalPack local;
    for (const auto& map : maps) {
        if (map.id != id)
            continue;
        // The release asked for wins over another of the same id.
        if (local.installed && map.sha256 != sha256)
            continue;
        local.installed = true;
        local.sha256 = map.sha256;
        local.registry_id = map.registry;
        local.release = map.release;
        if (map.sha256 == sha256)
            break;
    }
    return local;
}

std::optional<netgame::PresenceMapPack>
map_record(const oa::app::PackMap& map, const content::Snapshot* snapshot) {
    std::optional<package_install::Origin> origin;
    try {
        origin = package_install::read_origin(map.folder);
    } catch (const std::exception&) {
        // A record that cannot be read is no record.
    }
    if (!origin || origin->kind != package_install::OriginKind::catalogue || !origin->sha256 ||
        origin->release < 1 || origin->release > std::numeric_limits<uint32_t>::max())
        return {};
    oa::netgame::PresenceMapPack pack;
    pack.key = map.id;
    pack.release = static_cast<uint32_t>(origin->release);
    pack.sha256 = *origin->sha256;
    pack.registry = origin->registry;
    // Empty for a built-in registry, one added from a file, and one no
    // longer in effect.

    if (snapshot)
        for (const auto& view : snapshot->registries)
            if (view.registry.descriptor.id == pack.registry) {
                pack.descriptor_url = view.registry.url;
                break;
            }
    pack.name = map.pack_name;
    pack.version = map.pack_version;
    return pack;
}

} // namespace oa::app::content::room
