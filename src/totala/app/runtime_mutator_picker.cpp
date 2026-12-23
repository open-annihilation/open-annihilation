// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mutator picker's feed and its opening for Total Annihilation. The
// picker is a screen of the OA layer (oa/ui/oa_layer/setup_pickers.hpp).
// open_mutator_picker hands it the request with the name of the mod being
// played. The runtime's own feed is installed until a check replaces it:
// its list is the layer's one list builder (oa/ui/oa_layer/picker_lists.hpp)
// over the player's Mutators folder, the catalogues and the download queue,
// with the verdicts the file holds for the mod being played, and its check
// dry-runs on the Library's worker.

#include "oa_layer.hpp"

#include "library_host.hpp"

#include "oa/app/content/downloads.hpp"
#include "oa/app/game_directory.hpp"
#include "oa/app/mod_summary.hpp"
#include "oa/app/runtime.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/platform/files.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/mutator_picker/screen.hpp"
#include "oa/ui/oa_layer/picker_lists.hpp"
#include "oa/ui/oa_layer/setup_pickers.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace picker = oa::ui::mutator_picker;
namespace library = oa::ui::library;
namespace layer = oa::ui::oa_layer;

/// Returns a badge the picker draws from a decoded picture.
///
/// @param picture the decoded picture
/// @return the badge; nothing for an empty picture
std::optional<library::Badge> badge_of(const ModBadge& picture) {
    if (picture.width == 0 || picture.height == 0 || picture.pixels.empty())
        return std::nullopt;
    return library::Badge{picture.pixels, picture.width, picture.height};
}

/// Reads a mutator's icon and decodes it as a mod badge.
///
/// A file larger than max_mod_badge_bytes, an empty file, or one that cannot
/// be read gives no badge. Called only while the own feed builds its inputs.
///
/// @param path the icon file
/// @return the badge; empty when there is none
ModBadge read_limited_badge(const std::filesystem::path& path) {
    std::FILE* file = oa::platform::open_file(path, "rb");
    if (file == nullptr)
        return {};
    std::vector<uint8_t> bytes;
    std::array<uint8_t, 4096> chunk{};
    bool failed = false;
    while (!failed) {
        const std::size_t read = std::fread(chunk.data(), 1, chunk.size(), file);
        if (read > 0) {
            if (bytes.size() + read > max_mod_badge_bytes) {
                failed = true;
                break;
            }
            bytes.insert(
                bytes.end(), chunk.begin(), chunk.begin() + static_cast<std::ptrdiff_t>(read)
            );
        }
        if (read < chunk.size()) {
            if (std::ferror(file) != 0)
                failed = true;
            break;
        }
    }
    std::fclose(file);
    if (failed || bytes.empty())
        return {};
    return read_mod_badge(bytes);
}

/// Decodes an installed package's icon as a mod badge.
///
/// @param context unused
/// @param file the icon file
/// @return the badge; nothing for a file that is missing, too large or not a picture
std::optional<library::Badge> read_icon(void* /*context*/, const std::filesystem::path& file) {
    return badge_of(read_limited_badge(file));
}

/// True when the list's last mutator, whose verdict is shown, declares the
/// maps layer. A prerequisite's maps layer is that prerequisite's change.
///
/// @param list the mutators, prerequisites included
/// @return true when the last one does
bool list_declares_maps(std::span<const oa::data::mutators::ResolvedMutator> list) {
    if (list.empty())
        return false;
    for (const oa::formats::oamut::Layer layer : list.back().manifest.layers) {
        if (layer == oa::formats::oamut::Layer::maps)
            return true;
    }
    return false;
}

/// The clash mode a picker choice stores.
///
/// @param clash the mode the picker shows
/// @return the mode a resolved mutator stores
oa::formats::oamut::ClashMode clash_mode_of(picker::Clash clash) {
    return clash == picker::Clash::add ? oa::formats::oamut::ClashMode::add
                                       : oa::formats::oamut::ClashMode::replace;
}

/// The On set as the choices a check's list reads.
///
/// @param chosen the On mutators
/// @return one choice each, in the same order
std::vector<MutatorCheckChoice> choices_of(const std::vector<picker::Chosen>& chosen) {
    std::vector<MutatorCheckChoice> choices;
    choices.reserve(chosen.size());
    for (const picker::Chosen& one : chosen) {
        MutatorCheckChoice choice;
        choice.id = one.id;
        choice.options = one.options;
        if (one.clash)
            choice.clashes = clash_mode_of(*one.clash);
        choices.push_back(std::move(choice));
    }
    return choices;
}

} // namespace

void Runtime::destroy_mutator_list_hold(layer::MutatorListHold* hold) noexcept {
    delete hold;
}

layer::MutatorListHold& Runtime::mutator_list_hold() {
    if (mutator_picker_ == nullptr)
        mutator_picker_.reset(new layer::MutatorListHold{});
    return *mutator_picker_;
}

library::PlayedMod Runtime::mutator_played_mod() const {
    library::PlayedMod mod;
    if (!plays_mod())
        return mod;
    if (const oa::data::mod_profile::ModProfile* profile = mod_profile()) {
        mod.id = profile->id;
        mod.name = profile->name;
        mod.version = profile->version;
    }
    if (mod.name.empty())
        mod.name = path_to_utf8(played_mod_folder().filename());
    return mod;
}

void Runtime::fill_picker_readers(layer::PackageReaders& readers) {
    readers.context = &library_host();
    readers.icon = read_icon;
    readers.ask_picture = [](void* context, std::string_view registry, std::string_view url) {
        static_cast<LibraryHost*>(context)->ask_cached_picture(registry, url);
    };
    readers.cached_picture = [](void* context, std::string_view registry, std::string_view url) {
        return static_cast<LibraryHost*>(context)->cached_picture(registry, url);
    };
    readers.listed_mutator = [](const oa::data::catalogue::Package& package) {
        return facts_of(package);
    };
}

uint64_t Runtime::own_picker_generation(void* context) {
    Runtime& runtime = *static_cast<Runtime*>(context);
    // Done, failed and cancelled items. Byte progress moves the queue's own
    // generation and is left out, so a download does not rebuild this list
    // on every frame.
    uint64_t ended = 0;
    for (const content::DownloadView& item : runtime.content_downloads().view()) {
        const content::DownloadState state = item.state;
        if (state == content::DownloadState::done || state == content::DownloadState::failed ||
            state == content::DownloadState::cancelled)
            ++ended;
    }
    uint64_t pictures = 0;
    uint64_t verdicts = 0;
    if (runtime.library_ != nullptr) {
        if (runtime.library_->work.pictures != nullptr)
            pictures = runtime.library_->work.pictures->generation();
        verdicts = runtime.library_->verdict_generation;
    }
    return runtime.content_service().generation() + pictures + ended + verdicts;
}

std::optional<uint64_t> Runtime::own_picker_enqueue(
    void* context, std::string_view registry, std::string_view key, std::string* why
) {
    return static_cast<Runtime*>(context)->queue_download(
        registry, key, content::DownloadReason::install, why
    );
}

void Runtime::own_picker_retry(void* context, std::string_view registry, std::string_view key) {
    Runtime& runtime = *static_cast<Runtime*>(context);
    const std::vector<content::DownloadView> downloads = runtime.content_downloads().view();
    for (const content::DownloadView& item : downloads) {
        if (item.target.registry != registry || item.target.key != key)
            continue;
        if (item.state != content::DownloadState::failed &&
            item.state != content::DownloadState::cancelled)
            continue;
        runtime.content_downloads().retry(item.item);
        return;
    }
}

void Runtime::own_picker_cancel(void* context, std::string_view registry, std::string_view key) {
    Runtime& runtime = *static_cast<Runtime*>(context);
    const std::vector<content::DownloadView> downloads = runtime.content_downloads().view();
    // Waiting as the row says it: queued, asking for a key, or held for the
    // player's confirmation. Nothing has been fetched yet.
    std::optional<uint64_t> waiting;
    for (const content::DownloadView& item : downloads)
        if (item.target.registry == registry && item.target.key == key &&
            phase_of(item.state) == library::QueueItem::Phase::waiting)
            waiting = item.item;
    if (waiting)
        runtime.content_downloads().cancel(*waiting);
}

picker::Inputs Runtime::own_picker_inputs(void* context, picker::Setup /*setup*/) {
    Runtime& runtime = *static_cast<Runtime*>(context);
    layer::MutatorListHold& hold = runtime.mutator_list_hold();
    const std::shared_ptr<const content::Snapshot> snapshot = runtime.content_service().snapshot();
    const std::vector<content::DownloadView> downloads = runtime.content_downloads().view();
    layer::MutatorListSources sources;
    sources.folder =
        runtime.user_folder() / std::string(data::mutator_library::mutators_folder_name);
    sources.played = runtime.mutator_played_mod();
    sources.base_game = library::supported_base;
    sources.base_name = library::words::base_supported;
    sources.snapshot = snapshot.get();
    sources.downloads = &downloads;
    runtime.fill_picker_readers(sources.readers);
    layer::MutatorListBuilt built = layer::build_mutator_inputs(hold, sources);
    LibraryHost& host = runtime.library_host();
    ++host.shown_listings;
    const oa::base::sha256::Digest mod_digest = runtime.mutator_mod_digest();
    const std::vector<oa::data::mutators::RememberedVerdict> stored =
        runtime.read_mutator_verdicts();
    // An On mutator is read with the On set's options. An Off one uses defaults.
    const std::vector<MutatorCheckChoice> on = choices_of(hold.shown_on);
    for (picker::Mutator& mutator : built.inputs.mutators) {
        mutator.verdict = {};
        if (!mutator.installed)
            continue;
        bool shown = false;
        for (const MutatorCheckChoice& choice : on)
            if (choice.id == mutator.id)
                shown = true;
        const std::span<const MutatorCheckChoice> used =
            shown ? std::span<const MutatorCheckChoice>(on) : std::span<const MutatorCheckChoice>{};
        const std::optional<std::vector<oa::data::mutators::ResolvedMutator>> list =
            LibraryHost::resolve_shown_list(
                built.installed, mutator.id, used, &host.work.mutator_digests
            );
        if (!list)
            continue;
        if (const std::optional<oa::data::mutators::VerdictRecord> record =
                LibraryHost::verdict_for(runtime, *list, mod_digest, stored)) {
            mutator.verdict = library::verdict_of_record(*record, built.inputs.text);
            library::apply_map_fact(
                mutator.verdict, *record, list_declares_maps(*list), built.inputs.text
            );
        }
    }
    return built.inputs;
}

bool Runtime::own_picker_check(void* context, std::string_view id, const picker::Chosen& chosen) {
    Runtime& runtime = *static_cast<Runtime*>(context);
    if (id.empty())
        return false;
    std::vector<MutatorCheckChoice> on;
    bool subject_on = false;
    if (runtime.mutator_picker_ != nullptr) {
        for (const picker::Chosen& one : runtime.mutator_picker_->shown_on)
            if (one.id == id)
                subject_on = true;
        if (subject_on)
            on = choices_of(runtime.mutator_picker_->shown_on);
    }
    if (subject_on) {
        for (MutatorCheckChoice& choice : on) {
            if (choice.id != id)
                continue;
            choice.options = chosen.options;
            if (chosen.clash)
                choice.clashes = clash_mode_of(*chosen.clash);
            else
                choice.clashes.reset();
        }
    }
    const std::filesystem::path mutators_folder =
        runtime.user_folder() / std::string(data::mutator_library::mutators_folder_name);
    const data::mutator_library::Listing listing =
        data::mutator_library::list_installed(mutators_folder);
    const std::optional<std::vector<oa::data::mutators::ResolvedMutator>> list =
        LibraryHost::resolve_shown_list(
            listing, id, on, &runtime.library_host().work.mutator_digests
        );
    if (!list)
        return false;
    oa::data::mutators::DryRunJob job;
    try {
        job = runtime.prepare_mutator_check(*list);
    } catch (const std::exception&) {
        return false;
    }
    const std::string logged =
        list->back().manifest.id.empty() ? std::string(id) : list->back().manifest.id;
    MutatorCheck prepared;
    prepared.id = std::string(id);
    prepared.key = job.key;
    prepared.work = LibraryHost::dry_run_work(std::move(job), logged);
    runtime.library_host().enqueue_prepared_check(runtime, std::move(prepared));
    return true;
}

bool Runtime::open_mutator_picker(MutatorPickerRequest request) {
    if (!mutator_picker_feed_set_)
        restore_mutator_picker_feed();
    request.mod_name = mutator_played_mod().name;
    return layer::open_mutator_picker(oa_layer(), std::move(request));
}

void Runtime::set_mutator_picker_feed(MutatorPickerFeed feed) {
    mutator_picker_feed_ = feed;
    mutator_picker_feed_set_ = true;
    layer::forget_mutator_picker_pictures(oa_layer());
    if (mutator_picker_ != nullptr) {
        mutator_picker_->library.reset();
        mutator_picker_->badges.clear();
        mutator_picker_->badge_index.clear();
        mutator_picker_->badge_failed.clear();
    }
}

void Runtime::restore_mutator_picker_feed() {
    MutatorPickerFeed feed;
    feed.context = this;
    feed.inputs = own_picker_inputs;
    feed.generation = own_picker_generation;
    feed.enqueue = own_picker_enqueue;
    feed.cancel = own_picker_cancel;
    feed.retry = own_picker_retry;
    feed.check = own_picker_check;
    set_mutator_picker_feed(feed);
}

} // namespace oa::app
