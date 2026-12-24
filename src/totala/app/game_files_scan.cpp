// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Listing a source and the SourceScan worker (game_files_import.hpp): the
// listing through the platform's hooks or a walk of the folder, the name
// check, the plan and the engine's check on a local source.
//
// A folder is first read by name only (its top, then two levels below), so
// that choosing a whole drive is answered after a few directory reads
// instead of a long listing. Only a folder that looks like a game folder is
// listed fully. Nothing is read from a file held in the cloud before the
// player taps COPY: the engine's check on the source runs only when every
// planned file is on the device.
#include "oa/app/game_files_import.hpp"
#include "oa/app/content_copy.hpp"
#include "oa/app/disk_image_source.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/platform/preferences/identity.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <system_error>
#include <unordered_set>
#include <utility>

namespace oa::app::game_files {
namespace {

namespace threads = oa::base::threads;

/// The separator a display location puts between folders (U+203A, UTF-8).
constexpr std::string_view location_separator = " \xe2\x80\xba ";
/// Listing depth that has no limit.
constexpr uint32_t whole_tree = std::numeric_limits<uint32_t>::max();

/// What a listing through the platform's hooks gathers.
struct HookListing {
    std::vector<SourceEntry>* entries{};                                ///< where entries go
    const std::atomic<bool>* stop{};                                    ///< ends it early
    void (*progress)(void* userdata, uint32_t files, uint64_t bytes){}; ///< told the count
    void* userdata{};                                                   ///< for progress
    uint32_t files{};                                                   ///< files so far
    uint64_t bytes{};                                                   ///< their known sizes
};

/// Takes one entry the platform listed.
///
/// @param userdata the HookListing
/// @param entry the entry
void take_listed_entry(void* userdata, const SourceEntry& entry) {
    auto& listing = *static_cast<HookListing*>(userdata);
    if (listing.stop != nullptr && listing.stop->load())
        return;
    listing.entries->push_back(entry);
    if (entry.folder || entry.link)
        return;
    ++listing.files;
    if (entry.size_known)
        listing.bytes += entry.size;
    if (listing.progress != nullptr)
        listing.progress(listing.userdata, listing.files, listing.bytes);
}

/// Walks a folder with std::filesystem: symbolic links are reported and never followed.
///
/// @param source the folder
/// @param max_depth levels below `source` listed; 0 lists its own entries only
/// @param[out] entries the entries found, appended
/// @param[out] error why it could not be listed
/// @param stop ends it early; may be null
/// @param progress told the count and bytes so far; may be null
/// @param userdata passed to `progress`
/// @return true when the whole listing was read
bool walk_folder(
    const fs::path& source,
    uint32_t max_depth,
    std::vector<SourceEntry>& entries,
    std::string& error,
    const std::atomic<bool>* stop,
    void (*progress)(void* userdata, uint32_t files, uint64_t bytes),
    void* userdata
) {
    struct Pending {
        fs::path folder{};      ///< the folder to read
        std::string relative{}; ///< its path below the source
        uint32_t depth{};       ///< 0 for the source itself
    };

    std::error_code failure;
    if (!fs::is_directory(source, failure)) {
        error = failure ? failure.message() : "it is not a folder";
        return false;
    }
    uint32_t files = 0;
    uint64_t bytes = 0;
    std::vector<Pending> pending{{source, {}, 0}};
    while (!pending.empty()) {
        const Pending at = std::move(pending.back());
        pending.pop_back();
        fs::directory_iterator entry{at.folder, failure};
        for (const fs::directory_iterator end; !failure && entry != end; entry.increment(failure)) {
            if (stop != nullptr && stop->load()) {
                error.clear();
                return false;
            }
            const auto name = path_to_utf8(entry->path().filename());
            SourceEntry listed;
            listed.path = at.relative.empty() ? name : at.relative + "/" + name;
            std::error_code status_error;
            const auto status = entry->symlink_status(status_error);
            if (status_error) {
                error = listed.path + ": " + status_error.message();
                return false;
            }
            if (fs::is_symlink(status)) {
                listed.link = true;
                entries.push_back(std::move(listed));
                continue;
            }
            if (fs::is_directory(status)) {
                listed.folder = true;
                if (at.depth < max_depth)
                    pending.push_back({entry->path(), listed.path, at.depth + 1});
                entries.push_back(std::move(listed));
                continue;
            }
            // Devices, sockets and pipes are no game data and are not listed.
            if (!fs::is_regular_file(status))
                continue;
            listed.size = entry->file_size(status_error);
            if (!status_error)
                listed.modified = seconds_since_1970(entry->last_write_time(status_error));
            if (status_error) {
                error = listed.path + ": " + status_error.message();
                return false;
            }
            ++files;
            bytes += listed.size;
            entries.push_back(std::move(listed));
            if (progress != nullptr)
                progress(userdata, files, bytes);
        }
        if (failure) {
            error = (at.relative.empty() ? path_to_utf8(at.folder.filename()) : at.relative) +
                    ": " + failure.message();
            return false;
        }
    }
    return true;
}

/// Drops a trailing separator from a folder's path, so that its name is its last component.
///
/// @param folder the folder, as a picker may give it
/// @return the same folder without a trailing separator
[[nodiscard]] fs::path without_trailing_separator(fs::path folder) {
    while (!folder.has_filename() && folder.has_relative_path())
        folder = folder.parent_path();
    return folder;
}

/// Splits a '/'-separated path into its components.
///
/// @param path the path
/// @return its components, empty ones left out
std::vector<std::string_view> components_of(std::string_view path) {
    std::vector<std::string_view> parts;
    while (!path.empty()) {
        const auto slash = path.find('/');
        const auto part = path.substr(0, slash);
        if (!part.empty())
            parts.push_back(part);
        if (slash == std::string_view::npos)
            break;
        path.remove_prefix(slash + 1);
    }
    return parts;
}

/// Joins a display location and a folder below it.
///
/// @param location the display location
/// @param relative a folder below it, '/'-separated
/// @return the location with each folder after the separator
std::string location_below(std::string_view location, std::string_view relative) {
    std::string out(location);
    for (const auto part : components_of(relative)) {
        if (!out.empty())
            out += location_separator;
        out += part;
    }
    return out;
}

/// Returns the longest folder that holds every one of some files.
///
/// @param files absolute files
/// @return their common folder
fs::path common_folder(const std::vector<fs::path>& files) {
    if (files.empty())
        return {};
    fs::path common = files.front().parent_path();
    for (const auto& file : files) {
        const fs::path parent = file.parent_path();
        fs::path shared;
        auto left = common.begin();
        auto right = parent.begin();
        while (left != common.end() && right != parent.end() && *left == *right) {
            shared /= *left;
            ++left;
            ++right;
        }
        common = shared;
    }
    return common;
}

/// Plans the files a picker chose one by one: the demo's installer, or archives whose common
/// folder is the source, each copied to the top of the game folder.
///
/// @param kind SourceKind::archives or SourceKind::demo_installer
/// @param files the chosen files, absolute
/// @param location the display location; the file's or their folder's name when empty
/// @param installed what is installed; null for none
/// @param[out] error why a file could not be read
/// @return the plan; nothing when a file could not be read
std::optional<ImportPlan> plan_chosen_files(
    SourceKind kind,
    const std::vector<fs::path>& files,
    std::string location,
    const InstalledSummary* installed,
    std::string& error
) {
    const bool installer = kind == SourceKind::demo_installer;
    const fs::path source = installer ? files.front() : common_folder(files);
    const fs::path base = installer ? source.parent_path() : source;
    std::vector<SourceEntry> entries;
    for (const auto& file : files) {
        SourceEntry entry;
        entry.path = path_to_utf8(file.lexically_relative(base));
        if (entry.path.empty() || entry.path == ".")
            entry.path = path_to_utf8(file.filename());
        std::replace(entry.path.begin(), entry.path.end(), '\\', '/');
        std::error_code failure;
        const auto status = fs::symlink_status(file, failure);
        entry.link = !failure && fs::is_symlink(status);
        if (!failure && !entry.link && !fs::is_regular_file(status))
            failure = std::make_error_code(std::errc::no_such_file_or_directory);
        if (!failure && !entry.link)
            entry.size = fs::file_size(file, failure);
        if (!failure && !entry.link)
            entry.modified = seconds_since_1970(fs::last_write_time(file, failure));
        if (failure) {
            error = path_to_utf8(file.filename()) + ": " + failure.message();
            return std::nullopt;
        }
        entries.push_back(std::move(entry));
    }
    if (location.empty())
        location = path_to_utf8(installer ? source.filename() : base.filename());
    return plan_import(kind, source, std::move(location), entries, installed);
}

/// Tells whether a plan holds a file that is downloaded when it is read.
///
/// @param plan the plan
/// @return true when one is held in the cloud
bool holds_remote_files(const ImportPlan& plan) {
    return std::any_of(plan.files.begin(), plan.files.end(), [](const PlannedFile& file) {
        return file.remote;
    });
}

} // namespace

bool list_source(
    const GameFilesHooks& hooks,
    const fs::path& source,
    uint32_t max_depth,
    std::vector<SourceEntry>* entries,
    std::string* error,
    const std::atomic<bool>* stop,
    void (*progress)(void* userdata, uint32_t files, uint64_t bytes),
    void* userdata
) {
    std::vector<SourceEntry> ignored_entries;
    std::string ignored_error;
    auto& out = entries != nullptr ? *entries : ignored_entries;
    auto& why = error != nullptr ? *error : ignored_error;
    why.clear();
    if (hooks.list_source == nullptr)
        return walk_folder(source, max_depth, out, why, stop, progress, userdata);
    HookListing listing{&out, stop, progress, userdata, 0, 0};
    const bool listed = hooks.list_source(
        hooks.context, path_to_utf8(source).c_str(), max_depth, take_listed_entry, &listing, &why
    );
    if (stop != nullptr && stop->load()) {
        why.clear();
        return false;
    }
    if (!listed && why.empty())
        why = "the folder could not be listed";
    return listed;
}

namespace {

/// What a scan's worker and the screen share.
struct ScanState {
    mutable threads::Mutex mutex{};   ///< guards snapshot
    ScanSnapshot snapshot{};          ///< the latest state
    std::atomic<bool> stop{false};    ///< Cancel
    std::atomic<bool> running{false}; ///< the worker runs
    GameFilesHooks hooks{};           ///< the platform's hooks
    ImportPaths paths{};              ///< the import's folders
    ScanRequest request{};            ///< what to scan
    fs::path folder{};                ///< the folder scanned: the chosen one, or one below it
    std::string location{};           ///< its display location
};

/// Changes a scan's snapshot under its lock.
///
/// @param[in,out] shared the scan
/// @param change what to change
template <typename Change>
void publish(ScanState& shared, Change change) {
    threads::LockGuard lock(shared.mutex);
    change(shared.snapshot);
}

/// Tells the screen how many files are listed so far.
///
/// @param userdata the scan's ScanState
/// @param files files listed
/// @param bytes their known sizes
void publish_count(void* userdata, uint32_t files, uint64_t bytes) {
    publish(*static_cast<ScanState*>(userdata), [&](ScanSnapshot& snapshot) {
        snapshot.files = files;
        snapshot.bytes = bytes;
    });
}

/// Ends a scan as failed.
///
/// @param[in,out] shared the scan
/// @param failure why
/// @param error what to tell
void fail_scan(ScanState& shared, ScanSnapshot::Failure failure, std::string error) {
    publish(shared, [&](ScanSnapshot& snapshot) {
        snapshot.stage = ScanStage::failed;
        snapshot.failure = failure;
        snapshot.error = std::move(error);
    });
}

/// Scans files a picker chose one by one: the demo's installer, or archives.
///
/// @param[in,out] shared the scan
void scan_chosen_files(ScanState& shared) {
    const auto& request = shared.request;
    std::vector<fs::path> files;
    for (const auto& path : request.paths)
        files.push_back(path_from_utf8(path));
    if (files.empty()) {
        fail_scan(shared, ScanSnapshot::Failure::unreadable, "no file was chosen");
        return;
    }
    std::optional<InstalledSummary> installed;
    if (request.kind == SourceKind::archives)
        installed = summarize_installed(shared.hooks, shared.paths);
    std::string error;
    auto planned = plan_chosen_files(
        request.kind, files, request.location, installed ? &*installed : nullptr, error
    );
    if (!planned) {
        fail_scan(shared, ScanSnapshot::Failure::unreadable, std::move(error));
        return;
    }
    planned->movable = request.movable;
    const auto plan = std::make_shared<const ImportPlan>(std::move(*planned));
    const bool installer = request.kind == SourceKind::demo_installer;
    // The demo's installer is recognised by its size here; the check after the copy reads it.
    const bool recognised = !installer || (files.size() == 1 && plan->files.size() == 1 &&
                                           plan->files.front().size == demo_1997.installer_size);
    publish(shared, [&](ScanSnapshot& snapshot) {
        snapshot.plan = plan;
        snapshot.files = static_cast<uint32_t>(plan->files.size());
        snapshot.bytes = plan->total_bytes;
        if (recognised) {
            snapshot.stage = ScanStage::planned;
            return;
        }
        snapshot.stage = ScanStage::failed;
        snapshot.failure = ScanSnapshot::Failure::not_demo_installer;
        snapshot.error = path_to_utf8(files.front().filename()) +
                         " is not the release of the Total Annihilation demo (1997) that Open "
                         "Annihilation recognises.";
    });
}

/// Scans a chosen folder: the name check, the listing, the plan and the engine's check.
///
/// @param[in,out] shared the scan
void scan_folder(ScanState& shared) {
    const auto& request = shared.request;
    const auto cancelled = [&] {
        if (!shared.stop.load())
            return false;
        fail_scan(shared, ScanSnapshot::Failure::none, {});
        return true;
    };
    auto names = check_names(shared.hooks, shared.paths, shared.folder);
    const auto look = names.look;
    const auto read_error = names.error;
    publish(shared, [&](ScanSnapshot& snapshot) { snapshot.names = std::move(names); });
    if (cancelled())
        return;
    if (!read_error.empty()) {
        fail_scan(shared, ScanSnapshot::Failure::unreadable, read_error);
        return;
    }
    switch (look) {
    case TopLook::already_there:
        publish(shared, [](ScanSnapshot& snapshot) { snapshot.stage = ScanStage::already_there; });
        return;
    case TopLook::nested:
        publish(shared, [](ScanSnapshot& snapshot) { snapshot.stage = ScanStage::nested; });
        return;
    case TopLook::nothing: {
        DemoSetup none;
        none.outcome = DemoOutcome::no_installer;
        fail_scan(shared, ScanSnapshot::Failure::not_a_game, describe_archive_problem(none));
        return;
    }
    case TopLook::game:
    case TopLook::in_documents:
        break;
    }
    std::vector<SourceEntry> entries;
    std::string error;
    const bool listed = list_source(
        shared.hooks,
        shared.folder,
        whole_tree,
        &entries,
        &error,
        &shared.stop,
        publish_count,
        &shared
    );
    if (cancelled())
        return;
    if (!listed) {
        fail_scan(shared, ScanSnapshot::Failure::unreadable, std::move(error));
        return;
    }
    std::optional<InstalledSummary> installed;
    if (request.kind == SourceKind::additions_folder)
        installed = summarize_installed(shared.hooks, shared.paths);
    auto planned = plan_import(
        request.kind, shared.folder, shared.location, entries, installed ? &*installed : nullptr
    );
    planned.movable = request.movable;
    planned.move_in_place =
        look == TopLook::in_documents && request.kind == SourceKind::game_folder;
    if (cancelled())
        return;

    // The engine's own check, when every planned file is on the device.
    std::optional<GameInstall> source_check;
    const bool remote = holds_remote_files(planned);
    std::error_code failure;
    const bool game_folder_there = fs::is_directory(shared.paths.game_folder, failure);
    if (!remote && request.inspect_local) {
        switch (import_mode_of(planned)) {
        case ImportMode::replace:
            // A folder that holds only the demo's installer is checked once copied, when its
            // archive is unpacked.
            if (planned.has_archives)
                source_check = inspect_game_install(
                    shared.folder, shared.paths.data_folder, demo_1997, request.mod
                );
            break;
        case ImportMode::add:
            // An archive already installed is kept, not copied: the source's copy of it, laid
            // over the game folder, would stand in for the one the game plays.
            if (game_folder_there &&
                std::none_of(planned.kept.begin(), planned.kept.end(), [](const std::string& kept) {
                    const auto slash = kept.rfind('/');
                    return is_archive_name(
                        slash == std::string::npos ? kept : kept.substr(slash + 1)
                    );
                }))
                source_check = inspect_game_install(
                    shared.paths.game_folder,
                    shared.paths.data_folder,
                    demo_1997,
                    request.mod,
                    shared.folder
                );
            break;
        case ImportMode::mod:
            if (game_folder_there) {
                ModChoice choice = request.mod;
                choice.folder = shared.folder;
                source_check = inspect_game_install(
                    shared.paths.game_folder, shared.paths.data_folder, demo_1997, choice
                );
            }
            break;
        case ImportMode::remove:
            break;
        }
    }
    if (cancelled())
        return;
    const auto plan = std::make_shared<const ImportPlan>(std::move(planned));
    publish(shared, [&](ScanSnapshot& snapshot) {
        snapshot.plan = plan;
        snapshot.source_check = std::move(source_check);
        snapshot.source_check_skipped = remote;
        // The plan is whole; the screen asks "Is this the right folder?" before Ready to copy.
        snapshot.failure = plan->total_bytes > far_too_large_bytes
                               ? ScanSnapshot::Failure::too_large
                               : ScanSnapshot::Failure::none;
        snapshot.stage = ScanStage::planned;
    });
}

/// Runs a scan on its worker thread.
///
/// @param argument the scan's ScanState
void run_scan(void* argument) {
    auto& shared = *static_cast<ScanState*>(argument);
    if (shared.request.kind == SourceKind::demo_installer ||
        shared.request.kind == SourceKind::archives)
        scan_chosen_files(shared);
    else
        scan_folder(shared);
    shared.running.store(false);
}

} // namespace

/// What the scan's worker and the screen share.
struct SourceScan::Shared : ScanState {};

SourceScan::~SourceScan() {
    if (shared_)
        shared_->stop.store(true);
    threads::join_thread(thread_);
}

bool SourceScan::start(
    const GameFilesHooks& hooks, const ImportPaths& paths, ScanRequest request, std::string* error
) {
    std::string ignored;
    auto& why = error != nullptr ? *error : ignored;
    if (busy()) {
        why = "a scan is already running";
        return false;
    }
    if (request.paths.empty()) {
        why = "nothing was chosen";
        return false;
    }
    threads::join_thread(thread_);
    auto shared = std::make_shared<Shared>();
    shared->hooks = hooks;
    shared->paths = paths;
    shared->folder = without_trailing_separator(path_from_utf8(request.paths.front()));
    shared->location =
        request.location.empty() ? path_to_utf8(shared->folder.filename()) : request.location;
    shared->request = std::move(request);
    shared->running.store(true);
    shared_ = shared;
    if (!threads::start_thread(thread_, run_scan, static_cast<ScanState*>(shared.get()))) {
        shared->running.store(false);
        fail_scan(*shared, ScanSnapshot::Failure::unreadable, "the scan could not start");
        why = "the scan could not start";
        return false;
    }
    return true;
}

bool SourceScan::use_nested(std::size_t index, std::string* error) {
    std::string ignored;
    auto& why = error != nullptr ? *error : ignored;
    if (!shared_ || busy()) {
        why = "no scan waits for a folder below";
        return false;
    }
    const auto snapshot = this->snapshot();
    if (snapshot.stage != ScanStage::nested || index >= snapshot.names.nested.size()) {
        why = "no such folder below";
        return false;
    }
    threads::join_thread(thread_);
    const auto& relative = snapshot.names.nested[index];
    shared_->folder /= path_from_utf8(relative);
    shared_->location = location_below(shared_->location, relative);
    shared_->stop.store(false);
    publish(*shared_, [](ScanSnapshot& state) { state = ScanSnapshot{}; });
    shared_->running.store(true);
    if (!threads::start_thread(thread_, run_scan, static_cast<ScanState*>(shared_.get()))) {
        shared_->running.store(false);
        fail_scan(*shared_, ScanSnapshot::Failure::unreadable, "the scan could not start");
        why = "the scan could not start";
        return false;
    }
    return true;
}

void SourceScan::cancel() noexcept {
    if (!shared_)
        return;
    shared_->stop.store(true);
    if (!busy())
        publish(*shared_, [](ScanSnapshot& snapshot) {
            if (snapshot.stage == ScanStage::planned || snapshot.stage == ScanStage::failed)
                return;
            snapshot.stage = ScanStage::failed;
            snapshot.failure = ScanSnapshot::Failure::none;
            snapshot.error.clear();
        });
}

ScanSnapshot SourceScan::snapshot() const {
    if (!shared_)
        return {};
    threads::LockGuard lock(shared_->mutex);
    return shared_->snapshot;
}

bool SourceScan::busy() const noexcept {
    return shared_ && shared_->running.load();
}

bool kingdoms_demo_candidate(const fs::path& file, const DemoRelease& release) {
    std::error_code error;
    return fs::is_regular_file(fs::symlink_status(file, error)) &&
           fs::file_size(file, error) == release.installer_size;
}

namespace {

namespace installs = oa::platform::game_installs;

/// Files a Kingdoms folder must hold before a search offers it.
constexpr std::string_view kingdoms_markers[]{"data.hpi", "maps.hpi"};

/// How deep a bottle's drive is walked looking for those files.
constexpr uint32_t bottle_search_depth = 4;
/// The most folders walked under one bottle.
constexpr std::size_t bottle_folder_limit = 2048;

/// Tells whether a folder holds every marker, matched without case.
///
/// @param folder the folder
/// @param markers the file names
/// @return true when each marker is a file in the folder
[[nodiscard]] bool
holds_markers(const fs::path& folder, std::span<const std::string_view> markers) {
    if (markers.empty())
        return false;
    std::error_code error;
    fs::directory_iterator entries(folder, error);
    if (error)
        return false;
    std::vector<bool> found(markers.size(), false);
    for (const fs::directory_iterator end; !error && entries != end; entries.increment(error)) {
        if (!entries->is_regular_file(error))
            continue;
        const auto name = path_to_utf8(entries->path().filename());
        std::size_t index = 0;
        for (const std::string_view marker : markers) {
            if (same_game_file_name(name, marker))
                found[index] = true;
            ++index;
        }
    }
    return std::all_of(found.begin(), found.end(), [](bool have) { return have; });
}

/// Adds a folder once, by its canonical path.
///
/// @param[in,out] found the folders already offered
/// @param[in,out] seen canonical paths already offered
/// @param folder the folder
/// @param game_id which game
/// @param where where it was found
void offer_folder(
    std::vector<LocatedInstall>& found,
    std::unordered_set<std::string>& seen,
    const fs::path& folder,
    std::string game_id,
    std::string where
) {
    if (found.size() >= installs::most_candidates)
        return;
    std::error_code error;
    const fs::path canonical = fs::weakly_canonical(folder, error);
    const std::string key = path_to_utf8(error ? folder : canonical);
    if (!seen.insert(key).second)
        return;
    found.push_back(
        LocatedInstall{error ? folder : canonical, std::move(game_id), std::move(where)}
    );
}

/// Offers every folder the store search returned.
///
/// @param[in,out] found the folders already offered
/// @param[in,out] seen canonical paths already offered
/// @param candidates the store search's folders
/// @param game_id which game
void offer_candidates(
    std::vector<LocatedInstall>& found,
    std::unordered_set<std::string>& seen,
    const std::vector<installs::Candidate>& candidates,
    std::string_view game_id
) {
    for (const auto& candidate : candidates)
        offer_folder(
            found,
            seen,
            candidate.folder,
            std::string(game_id),
            std::string(installs::source_words(candidate.source, candidate.removable))
        );
}

/// Offers a Kingdoms folder sitting in a Steam library's common folder, with no app number.
///
/// @param[in,out] found the folders already offered
/// @param[in,out] seen canonical paths already offered
/// @param steam_root Steam's folder
void offer_steam_common(
    std::vector<LocatedInstall>& found,
    std::unordered_set<std::string>& seen,
    const fs::path& steam_root
) {
    std::error_code error;
    const fs::path common = steam_root / "steamapps" / "common";
    fs::directory_iterator entries(common, error);
    if (error)
        return;
    for (const fs::directory_iterator end; !error && entries != end; entries.increment(error)) {
        if (!entries->is_directory(error))
            continue;
        if (holds_markers(entries->path(), kingdoms_markers))
            offer_folder(
                found,
                seen,
                entries->path(),
                std::string(oa::platform::kingdoms().id),
                "your Steam library"
            );
    }
}

/// Walks a bottle's drive for a Kingdoms folder and offers the first one.
///
/// @param[in,out] found the folders already offered
/// @param[in,out] seen canonical paths already offered
/// @param drive the bottle's drive_c
/// @param where "CrossOver" or "Whisky"
void offer_bottle(
    std::vector<LocatedInstall>& found,
    std::unordered_set<std::string>& seen,
    const fs::path& drive,
    std::string_view where
) {
    struct Pending {
        fs::path folder{};
        uint32_t depth{};
    };

    std::vector<Pending> pending{{drive, 0}};
    std::size_t walked = 0;
    while (!pending.empty() && walked < bottle_folder_limit) {
        const Pending at = std::move(pending.back());
        pending.pop_back();
        ++walked;
        if (holds_markers(at.folder, kingdoms_markers)) {
            offer_folder(
                found, seen, at.folder, std::string(oa::platform::kingdoms().id), std::string(where)
            );
            return;
        }
        if (at.depth >= bottle_search_depth)
            continue;
        std::error_code error;
        fs::directory_iterator entries(at.folder, error);
        std::vector<fs::path> children;
        for (const fs::directory_iterator end; !error && entries != end; entries.increment(error)) {
            if (!entries->is_directory(error) || entries->is_symlink(error))
                continue;
            const auto name = path_to_utf8(entries->path().filename());
            if (installs::folder_cannot_hold_game(name) || same_game_file_name(name, "windows") ||
                same_game_file_name(name, "users"))
                continue;
            children.push_back(entries->path());
        }
        // Smallest name first, so a check can put a folder at a known step of the walk.
        std::sort(
            children.begin(), children.end(), [](const fs::path& left, const fs::path& right) {
                return left.filename() < right.filename();
            }
        );
        for (auto child = children.rbegin(); child != children.rend(); ++child)
            pending.push_back({*child, at.depth + 1});
    }
}

/// Offers Kingdoms folders inside CrossOver and Whisky bottles under a home folder.
///
/// @param[in,out] found the folders already offered
/// @param[in,out] seen canonical paths already offered
/// @param home the home folder
void offer_bottles(
    std::vector<LocatedInstall>& found, std::unordered_set<std::string>& seen, const fs::path& home
) {
    if (home.empty())
        return;

    struct BottleRoot {
        fs::path folder{};
        std::string_view where{};
    };

    const BottleRoot roots[] = {
        {home / "Library" / "Application Support" / "CrossOver" / "Bottles", "CrossOver"},
        {home / "Library" / "Application Support" / "Whisky" / "Bottles", "Whisky"},
        {home / "Library" / "Containers" / "com.isaacmarovitz.Whisky" / "Data" / "Library" /
             "Application Support" / "Whisky" / "Bottles",
         "Whisky"},
    };
    for (const BottleRoot& root : roots) {
        std::error_code error;
        fs::directory_iterator entries(root.folder, error);
        if (error)
            continue;
        for (const fs::directory_iterator end; !error && entries != end; entries.increment(error)) {
            if (!entries->is_directory(error))
                continue;
            const fs::path drive = entries->path() / "drive_c";
            if (fs::is_directory(drive, error))
                offer_bottle(found, seen, drive, root.where);
        }
    }
}

/// Builds the store search's places from the ones the import was given.
///
/// @param places the import's places
/// @return the store search's places
[[nodiscard]] installs::SearchRoots roots_from(const InstallSearchPlaces& places) {
    installs::SearchRoots roots;
    roots.home = places.home;
    roots.steam_roots = places.steam_roots;
    roots.gog_roots = places.gog_roots;
    roots.heroic_configs = places.heroic_configs;
    roots.prefix_parents = places.prefix_parents;
    roots.prefix_sources.assign(places.prefix_parents.size(), installs::Source::lutris);
    std::size_t index = 0;
    for (const uint8_t kind : places.prefix_kinds) {
        if (index >= places.prefix_parents.size())
            break;
        if (kind == prefix_kind_bottles)
            roots.prefix_sources.at(index) = installs::Source::bottles;
        ++index;
    }
    return roots;
}

/// Lists both games in the same platform search roots.
///
/// @param roots platform search places
/// @return the distinct installations, Total Annihilation first
[[nodiscard]] std::vector<LocatedInstall> search_folders(const installs::SearchRoots& roots) {
    std::vector<LocatedInstall> found;
    std::unordered_set<std::string> seen;
    offer_candidates(
        found,
        seen,
        installs::find_candidates(
            roots, installs::descriptor_of(oa::platform::total_annihilation())
        ),
        oa::platform::total_annihilation().id
    );
    installs::InstallDescriptor kingdoms{};
    kingdoms.marker_files = kingdoms_markers;
    offer_candidates(
        found, seen, installs::find_candidates(roots, kingdoms), oa::platform::kingdoms().id
    );
    for (const fs::path& steam : roots.steam_roots)
        offer_steam_common(found, seen, steam);
    offer_bottles(found, seen, roots.home);
    return found;
}

/// Hashes a whole file.
///
/// @param path the file
/// @param[out] digest its SHA-256
/// @param[out] error why it could not be read
/// @return true when the whole file was hashed
[[nodiscard]] bool
hash_regular_file(const fs::path& path, oa::base::sha256::Digest& digest, std::string& error) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        error = "The file could not be read.";
        return false;
    }
    oa::base::sha256::Hasher hasher;
    std::array<char, oa::base::sha256::block_size> buffer{};
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto got = static_cast<std::size_t>(input.gcount());
        oa::base::sha256::update(
            hasher, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(buffer.data()), got)
        );
    }
    digest = oa::base::sha256::finish(hasher);
    return true;
}

/// Which build one release file's bytes name.
enum class ReleaseFile : uint8_t {
    absent,  ///< the file is not in the game folder
    mac,     ///< the macOS build's size and digest
    windows, ///< the Windows build's size and digest
    neither, ///< present, and neither build
};

/// Names one release file, or reports that it could not be read.
///
/// An absent file names nothing. A present file names a build only when its size and digest
/// are that build's.
///
/// @param source the open game folder
/// @param image the disk image, or null when `source` is a folder
/// @param files the folder's files
/// @param mac the macOS file
/// @param windows the Windows file
/// @param[out] named which build the bytes named
/// @param[out] error why the file could not be read
/// @return false when a present file could not be read
[[nodiscard]] bool classify_release_file(
    ContentSource& source,
    DiskImageContentSource* image,
    const std::vector<ContentSourceFile>& files,
    const oa::platform::HashedFile& mac,
    const oa::platform::HashedFile& windows,
    ReleaseFile& named,
    std::string& error
) {
    const ContentSourceFile* found = nullptr;
    for (const auto& file : files) {
        if (file.name.find('/') != std::string::npos)
            continue;
        if (same_game_file_name(file.name, mac.file_name)) {
            found = &file;
            break;
        }
    }
    if (found == nullptr) {
        named = ReleaseFile::absent;
        return true;
    }
    oa::base::sha256::Digest digest{};
    if (image != nullptr) {
        if (!image->hash_file(found->name, digest, &error))
            return false;
    } else {
        fs::path resolved;
        if (!source.locate(found->name, resolved, &error))
            return false;
        if (!hash_regular_file(resolved, digest, error))
            return false;
    }
    const auto matches = [&](const oa::platform::HashedFile& expected) {
        const auto wanted = oa::base::sha256::parse_hex(expected.sha256_hex);
        return found->size == expected.size_bytes && wanted && *wanted == digest;
    };
    if (matches(mac))
        named = ReleaseFile::mac;
    else if (matches(windows))
        named = ReleaseFile::windows;
    else
        named = ReleaseFile::neither;
    return true;
}

/// Opens a disk image without hashing it.
[[nodiscard]] std::unique_ptr<DiskImageContentSource> kingdoms_image(const fs::path& path) {
    return std::make_unique<DiskImageContentSource>(
        path,
        oa::data::content_bundles::bundles(),
        DiskImageOptions{.require_known_installer = false, .kingdoms_wrapper = true}
    );
}

/// The game folder inside GOG's application; empty when it holds none.
[[nodiscard]] fs::path kingdoms_application_folder(const fs::path& application) {
    installs::SearchRoots roots;
    roots.gog_roots = {application};
    installs::InstallDescriptor game{};
    game.marker_files = kingdoms_markers;
    game.gog_game_id = "1207658912";
    std::error_code failure;
    const auto root = fs::canonical(application, failure);
    for (const auto& found : installs::find_candidates(roots, game)) {
        if (!passes_through_link(root, found.folder))
            return found.folder;
    }
    return {};
}

} // namespace

std::unique_ptr<ContentSource> open_kingdoms_mac_source(
    const fs::path& path,
    const oa::platform::HashedFile& module,
    KingdomsReport& report,
    std::string& error,
    const KingdomsReleaseMarks& marks
) {
    std::error_code failure;
    const auto status = fs::symlink_status(path, failure);
    std::unique_ptr<ContentSource> source;
    DiskImageContentSource* image = nullptr;
    bool package_file = false;
    if (fs::is_regular_file(status)) {
        const auto bytes = fs::file_size(path, failure);
        if (!failure && static_cast<uint64_t>(bytes) == kingdoms_mac_package.size_bytes) {
            oa::base::sha256::Digest digest{};
            if (!hash_regular_file(path, digest, error) || !kingdoms_mac_package_digest(digest)) {
                if (error.empty())
                    error = "This is not the recognised GOG release of Kingdoms.";
                return {};
            }
            package_file = true;
        }
        auto disk = kingdoms_image(path);
        image = disk.get();
        source = std::move(disk);
    } else if (fs::is_directory(status)) {
        if (const auto folder = kingdoms_application_folder(path); !folder.empty())
            source = std::make_unique<FolderContentSource>(
                folder, oa::data::content_bundles::bundles(), false
            );
    }
    if (!source) {
        error = "Choose the GOG Kingdoms application or disk image.";
        return {};
    }
    std::vector<ContentSourceFile> files;
    if (!source->list(files, &error))
        return {};
    if (!image)
        report = kingdoms_presence(source->disk_root());
    const bool valid = image ? image->kingdoms_archive("data.hpi") : report.runtime_accepts;
    if (!valid) {
        error = "Kingdoms needs a readable data.hpi.";
        return {};
    }
    const auto expected = oa::base::sha256::parse_hex(module.sha256_hex);
    for (const auto& file : files) {
        if (file.size != module.size_bytes || file.name.find('/') != std::string::npos ||
            !same_game_file_name(path_to_utf8(path_from_utf8(file.name).extension()), ".icd"))
            continue;
        oa::base::sha256::Digest digest{};
        if (image) {
            if (!image->hash_file(file.name, digest, &error))
                return {};
        } else {
            fs::path resolved;
            if (!source->locate(file.name, resolved, &error))
                return {};
            std::ifstream input(resolved, std::ios::binary);
            std::vector<uint8_t> bytes(static_cast<std::size_t>(module.size_bytes));
            if (!input.read(
                    reinterpret_cast<char*>(bytes.data()),
                    static_cast<std::streamsize>(bytes.size())
                )) {
                error = "The game module could not be read.";
                return {};
            }
            digest = oa::base::sha256::digest_of(bytes);
        }
        if (expected == digest) {
            // Absent is what classify assigns when the file is missing. Neither is the refusal
            // state, so a file that is present and matches nothing cannot be read as absent.
            ReleaseFile gog = ReleaseFile::neither;
            ReleaseFile icon = ReleaseFile::neither;
            if (!classify_release_file(
                    *source, image, files, marks.mac_goggame, marks.windows_goggame, gog, error
                ) ||
                !classify_release_file(
                    *source, image, files, marks.mac_icon, marks.windows_icon, icon, error
                ))
                return {};
            const bool mixed = (gog == ReleaseFile::mac && icon == ReleaseFile::windows) ||
                               (gog == ReleaseFile::windows && icon == ReleaseFile::mac);
            if (gog == ReleaseFile::neither || icon == ReleaseFile::neither || mixed) {
                error = "This is not the recognised GOG release of Kingdoms.";
                return {};
            }
            KingdomsBuild build = KingdomsBuild::none;
            if (package_file || (gog == ReleaseFile::mac && icon == ReleaseFile::mac))
                build = KingdomsBuild::mac_package;
            else if (gog == ReleaseFile::windows)
                build = KingdomsBuild::windows_offline;
            if (image) {
                const bool plague = image->kingdoms_archive("IPData.hpi") &&
                                    image->kingdoms_archive("IPMissions.hpi");
                report = kingdoms_mac_parts(files, plague);
            }
            report.build = build;
            return source;
        }
    }
    error = "This is not the recognised GOG release of Kingdoms.";
    return {};
}

std::unique_ptr<ContentSource> open_kingdoms_windows_source(
    const fs::path& path,
    const oa::platform::HashedFile& module,
    KingdomsReport& report,
    std::string& error
) {
    error.clear();
    auto installer = std::make_unique<WindowsInstallerSource>(
        path, oa::data::content_bundles::bundles(), InstallerCheck{.known_hash = false}
    );
    std::vector<ContentSourceFile> files;
    if (!installer->list(files, &error)) {
        if (error.empty())
            error = "This installer could not be read.";
        return {};
    }
    // 1 is a version-2 archive, 0 is missing or another version, -1 could not be read.
    const auto archive = [&](std::string_view name) {
        const ContentSourceFile* found = nullptr;
        for (const auto& file : files) {
            if (file.name.find('/') != std::string::npos)
                continue;
            if (same_game_file_name(file.name, name)) {
                found = &file;
                break;
            }
        }
        if (found == nullptr)
            return 0;
        std::array<uint8_t, 8> header{};
        if (!installer->read_prefix(found->name, header, &error))
            return -1;
        const bool version2 =
            oa::base::bytes::load_le32(header.data()) == oa::formats::hpi::HeaderMarker &&
            oa::base::bytes::load_le32(header.data() + 4) == oa::formats::hpi::VersionV2;
        return version2 ? 1 : 0;
    };
    const int data = archive("data.hpi");
    if (data < 0)
        return {};
    if (data != 1) {
        error = "Kingdoms needs a readable data.hpi.";
        return {};
    }
    const auto expected = oa::base::sha256::parse_hex(module.sha256_hex);
    bool matched = false;
    for (const auto& file : files) {
        if (file.size != module.size_bytes || file.name.find('/') != std::string::npos)
            continue;
        const auto extension = path_to_utf8(path_from_utf8(file.name).extension());
        if (!same_game_file_name(extension, ".icd"))
            continue;
        oa::base::sha256::Digest digest{};
        if (!installer->hash_file(file.name, digest, &error))
            return {};
        if (expected == digest) {
            matched = true;
            break;
        }
    }
    if (!matched) {
        error = "This is not the recognised GOG release of Kingdoms.";
        return {};
    }
    const int plague_data = archive("IPData.hpi");
    const int plague_missions = archive("IPMissions.hpi");
    if (plague_data < 0 || plague_missions < 0)
        return {};
    report = kingdoms_mac_parts(files, plague_data == 1 && plague_missions == 1);
    return installer;
}

namespace {

/// Tells whether a listing names a file at the game folder's top.
[[nodiscard]] bool lists_file(std::span<const ContentSourceFile> files, std::string_view name) {
    return std::ranges::any_of(files, [&](const ContentSourceFile& file) {
        return same_game_file_name(file.name, name);
    });
}

} // namespace

KingdomsPlace describe_kingdoms_place(const fs::path& path, KingdomsReport& report) {
    std::error_code failure;
    const auto extension = path_to_utf8(path.extension());
    if (fs::is_directory(path, failure)) {
        const bool application = same_game_file_name(extension, ".app");
        const fs::path folder = application ? kingdoms_application_folder(path) : path;
        if (folder.empty() || !oa::inspect_kingdoms_install(folder).present)
            return KingdomsPlace::none;
        report = kingdoms_presence(folder);
        return application ? KingdomsPlace::application : KingdomsPlace::folder;
    }
    if (!fs::is_regular_file(path, failure))
        return KingdomsPlace::none;
    std::vector<ContentSourceFile> files;
    std::string ignored;
    if (same_game_file_name(extension, ".dmg")) {
        const auto image = kingdoms_image(path);
        if (!image->list(files, &ignored) || !image->kingdoms_archive("data.hpi"))
            return KingdomsPlace::none;
        report = kingdoms_mac_parts(
            files,
            image->kingdoms_archive("IPData.hpi") && image->kingdoms_archive("IPMissions.hpi")
        );
        return KingdomsPlace::disk_image;
    }
    if (!same_game_file_name(extension, ".exe"))
        return KingdomsPlace::none;
    WindowsInstallerSource installer(
        path, oa::data::content_bundles::bundles(), InstallerCheck{.known_hash = false}
    );
    if (!installer.list(files, &ignored) || !lists_file(files, "data.hpi") ||
        !lists_file(files, "maps.hpi"))
        return KingdomsPlace::none;
    report = kingdoms_mac_parts(
        files, lists_file(files, "IPData.hpi") && lists_file(files, "IPMissions.hpi")
    );
    return KingdomsPlace::installer;
}

std::unique_ptr<ContentSource> open_kingdoms_place(
    const fs::path& path,
    KingdomsPlace place,
    std::string& error,
    const oa::platform::HashedFile& module
) {
    KingdomsReport report;
    switch (place) {
    case KingdomsPlace::folder:
        if (oa::inspect_kingdoms_install(path).present)
            return std::make_unique<FolderContentSource>(
                path, oa::data::content_bundles::bundles(), false
            );
        break;
    case KingdomsPlace::application:
    case KingdomsPlace::disk_image:
        return open_kingdoms_mac_source(path, module, report, error);
    case KingdomsPlace::installer:
        return open_kingdoms_windows_source(path, module, report, error);
    case KingdomsPlace::none:
        break;
    }
    error = "This folder does not hold a Kingdoms installation.";
    return {};
}

std::vector<LocatedInstall> locate_game_folders(const InstallSearchPlaces& places) {
    return search_folders(roots_from(places));
}

std::vector<LocatedInstall> locate_game_folders_here() {
    auto roots = installs::default_search_roots();
    // Heroic on macOS keeps its list beside Application Support. Other desktops have no such
    // folder; a missing one is skipped. The path is added on every desktop so the check can see it.
    if (!roots.home.empty())
        roots.heroic_configs.push_back(roots.home / "Library" / "Application Support" / "heroic");
    return search_folders(roots);
}

} // namespace oa::app::game_files
