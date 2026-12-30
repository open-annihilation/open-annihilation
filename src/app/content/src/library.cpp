// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/content/library.hpp"

#include "oa/formats/url.hpp"

namespace oa::app::content {

namespace library = ui::library;

namespace {

/// Returns the Library's kind for a catalogue's kind.
///
/// @param kind the catalogue's kind
/// @return the Library's kind, or nothing for a demo offered on Game files
std::optional<library::Kind> kind_of(data::catalogue::Kind kind) noexcept {
    switch (kind) {
    case data::catalogue::Kind::oamod:
        return library::Kind::mod;
    case data::catalogue::Kind::oamap:
        return library::Kind::map_pack;
    case data::catalogue::Kind::oalang:
        return library::Kind::language;
    case data::catalogue::Kind::expansion:
        // The caller lists an expansion on downloadable_expansions and does
        // not build a Library row for it.
        return library::Kind::mod;
    case data::catalogue::Kind::oamut:
        return library::Kind::mutator;
    case data::catalogue::Kind::oabrain:
        return library::Kind::brain;
    case data::catalogue::Kind::oakeys:
        return library::Kind::key_layout;
    case data::catalogue::Kind::oagfx:
        return library::Kind::graphics_pack;
    case data::catalogue::Kind::installer:
        return std::nullopt;
    }
    return std::nullopt;
}

} // namespace

std::optional<library::QueueItem::Phase> phase_of(DownloadState state) noexcept {
    using Phase = library::QueueItem::Phase;
    switch (state) {
    case DownloadState::waiting:
    case DownloadState::asking:
    case DownloadState::challenge:
    case DownloadState::paused_for_match:
        return Phase::waiting;
    case DownloadState::downloading:
        return Phase::downloading;
    case DownloadState::verifying:
        return Phase::verifying;
    case DownloadState::handing_over:
    case DownloadState::installing:
        return Phase::installing;
    case DownloadState::failed:
        return Phase::failed;
    case DownloadState::done:
        return Phase::installed;
    case DownloadState::cancelled:
        return std::nullopt;
    }
    return std::nullopt;
}

const RegistryView* registry_view(const Snapshot& snapshot, std::string_view registry) {
    for (const RegistryView& view : snapshot.registries)
        if (!view.registry.conflicting && view.registry.descriptor.id == registry)
            return &view;
    return nullptr;
}

void append_library_listings(
    library::Inputs& inputs,
    const Snapshot& snapshot,
    const std::function<void(library::Listing&, const Entry&)>& describe
) {
    for (const Entry& entry : snapshot.entries) {
        if (entry.package == nullptr)
            continue;
        const data::catalogue::Package& package = *entry.package;
        if (package.kind == data::catalogue::Kind::expansion) {
            library::DownloadableExpansion& offered = inputs.downloadable_expansions.emplace_back();
            offered.id = package.id;
            offered.registry = entry.registry;
            offered.name = package.name;
            offered.version = package.version;
            offered.file = package.file;
            offered.sha256 = package.sha256;
            offered.size = package.size;
            offered.extends = package.extends;
            continue;
        }
        const auto kind = kind_of(package.kind);
        if (!kind)
            continue;
        library::Listing& listing = inputs.listings.emplace_back();
        listing.registry = entry.registry;
        listing.kind = *kind;
        listing.key = package.id;
        listing.name = package.name;
        listing.version = package.version;
        listing.revision = package.revision;
        listing.release = package.release;
        if (!package.badge.empty()) {
            const RegistryView* view = registry_view(snapshot, entry.registry);
            if (view && view->served_from) {
                if (const auto url =
                        formats::url::resolve_reference(*view->served_from, package.badge))
                    listing.badge_url = formats::url::url_text(*url);
            }
        }
        describe(listing, entry);
    }
}

void append_library_download(
    library::Inputs& inputs,
    const DownloadView& queued,
    const Snapshot* snapshot,
    std::map<uint64_t, uint64_t>& finished_scans,
    LookUp look_up
) {
    const std::optional<library::QueueItem::Phase> phase = phase_of(queued.state);
    const auto kind = kind_of(queued.target.kind);
    if (!phase || !kind)
        return;
    library::QueueItem& item = inputs.queue.emplace_back();
    item.registry = queued.target.registry;
    item.kind = *kind;
    item.expansion = queued.target.kind == data::catalogue::Kind::expansion;
    item.key = queued.target.key;
    item.name = queued.target.name;
    item.release = queued.target.release;
    if (*phase == library::QueueItem::Phase::installed) {
        item.finished_scan =
            finished_scans.try_emplace(queued.item, inputs.installed_generation).first->second;
    }
    if (snapshot)
        for (const Entry& entry : snapshot->entries)
            if (entry.package != nullptr && entry.registry == item.registry &&
                entry.package->id == item.key) {
                item.version = entry.package->version;
                break;
            }
    item.phase = *phase;
    item.done_bytes = queued.done;
    item.total_bytes = queued.target.size;
    if (*phase == library::QueueItem::Phase::failed) {
        // The reason once, in the player's language: a check the server
        // asked for names the registry, and a refusal is the installer's
        // own reason.
        item.problem = failure_message(queued, look_up);
        item.retryable = queued.failure != DownloadFailure::install_id_off &&
                         queued.failure != DownloadFailure::not_offered;
    }
}

} // namespace oa::app::content
