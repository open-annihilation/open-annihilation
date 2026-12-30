// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Settings' Game Content for whichever game is running (game_content_rows.hpp).

#include "oa/app/startup/game_content_rows.hpp"

#include "oa/app/content/expansion.hpp"
#include "oa/app/game_files/game_files_import.hpp"
#include "oa/app/startup/setup_before_game.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/platform/trash.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

namespace fs = std::filesystem;
namespace kit = oa::ui::kit;
namespace settings = oa::ui::engine_settings;

namespace {

/// "Checking… N%". The check's thread only counts files; this writes the line.
std::string checking_line(uint32_t done, uint32_t total) {
    constexpr std::string_view mark = "{percent}";
    std::string text{oa::data::languages::interface_text("Checking… {percent}%")};
    const uint64_t percent = total == 0 ? 0 : uint64_t{done} * 100 / total;
    if (const auto at = text.find(mark); at != std::string::npos)
        text.replace(at, mark.size(), std::to_string(percent));
    return text;
}

/// The check Game Content starts. It hashes off the UI thread.
struct ContentCheckJob {
    ~ContentCheckJob() {
        stop.store(true);
        if (worker.joinable())
            worker.join();
    }

    std::mutex mutex{};
    std::atomic<bool> stop{false};
    std::atomic<bool> exited{true};
    std::thread worker{};
    uint64_t generation{0};        ///< bumped to discard a check that was stopped
    uint64_t worker_generation{0}; ///< the generation the running thread serves
    bool running{false};
    bool restart{false}; ///< start again once the thread has left
    bool changed{false};
    bool result_ready{false};
    uint32_t done{0};
    uint32_t total{0};
    ContentCheck result{};
    ManagedContent content{}; ///< what it checks, or is to check next
};

ContentCheckJob& content_check_job() {
    static ContentCheckJob job;
    return job;
}

/// A copy Game Content started. The copying step's worker does the bytes.
struct ContentCopyWatch {
    bool active{false}; ///< a copy this dialog started has not finished
    bool awake{false};  ///< the screen saver was turned off for that copy
    ManagedContent content{};
    std::vector<settings::GameContentRow> before{}; ///< the rows before the bytes moved
};

ContentCopyWatch& content_copy_watch() {
    static ContentCopyWatch watch;
    return watch;
}

/// The check's progress. It runs on the check's thread and only stores counts.
bool on_settings_check(uint32_t done, uint32_t total, void* context) {
    if (context == nullptr)
        return false;
    auto* job = static_cast<ContentCheckJob*>(context);
    const std::lock_guard<std::mutex> lock(job->mutex);
    if (job->stop.load() || job->generation != job->worker_generation)
        return false;
    job->done = done;
    job->total = total;
    job->changed = true;
    return true;
}

/// Checks one game's copy. Kingdoms' is a folder of its own, with its demo
/// among the bundles; every other copy is.
///
/// @param content what is listed
/// @param on_progress told after each file
/// @param context passed to on_progress
/// @param stop ends the check early
/// @return the check
ContentCheck check_content(
    const ManagedContent& content,
    ContentCheckProgress on_progress,
    void* context,
    const std::atomic<bool>* stop
) {
    if (content.game != GameId::kingdoms)
        return check_managed_content(content.folder, content.bundles, on_progress, context, stop);
    ContentCheck check = game_files::check_kingdoms_folder(
        game_files::kingdoms_copy_folder(content.folder), on_progress, context, stop
    );
    if (stop->load())
        return check;
    const auto demo = std::ranges::find(
        content.bundles, game_row(content.game).demo_id(), &oa::data::content_bundles::Bundle::id
    );
    if (demo != content.bundles.end()) {
        ContentCheck own =
            check_managed_content(content.folder, {&*demo, 1}, on_progress, context, stop);
        std::ranges::move(own.bundles, std::back_inserter(check.bundles));
    }
    return check;
}

/// Starts a check. The caller has joined any thread that was still running.
void launch_content_check(const ManagedContent& content) {
    ContentCheckJob& job = content_check_job();
    if (content.folder.empty() || job.worker.joinable())
        return;
    job.stop.store(false);
    job.exited.store(false);
    uint64_t generation = 0;
    {
        const std::lock_guard<std::mutex> lock(job.mutex);
        ++job.generation;
        generation = job.generation;
        job.worker_generation = generation;
        job.running = true;
        job.restart = false;
        job.result_ready = false;
        job.changed = true;
        job.done = 0;
        job.total = 0;
        job.content = content;
        job.result = {};
    }
    job.worker = std::thread([generation, content] {
        ContentCheckJob& held = content_check_job();
        ContentCheck check;
        bool threw = false;
        try {
            check = check_content(content, on_settings_check, &held, &held.stop);
        } catch (const std::exception&) {
            threw = true;
        }
        {
            const std::lock_guard<std::mutex> lock(held.mutex);
            if (!threw && held.generation == generation && !held.stop.load()) {
                held.result = std::move(check);
                held.result_ready = true;
            }
            held.running = false;
            held.changed = true;
        }
        held.exited.store(true);
    });
}

/// Asks a running check to stop. A restart waits until that thread has left,
/// so this does not join it.
void halt_content_check(bool restart_after, const ManagedContent& content) {
    ContentCheckJob& job = content_check_job();
    job.stop.store(true);
    const std::lock_guard<std::mutex> lock(job.mutex);
    job.restart = restart_after && !content.folder.empty();
    if (!content.folder.empty())
        job.content = content;
    ++job.generation;
    job.result_ready = false;
    job.result = {};
    job.done = 0;
    job.total = 0;
    job.changed = true;
}

/// Joins a check that has left, then starts one that was asked for again.
void service_content_check() {
    ContentCheckJob& job = content_check_job();
    if (job.exited.load() && job.worker.joinable())
        job.worker.join();
    bool start = false;
    ManagedContent content;
    {
        const std::lock_guard<std::mutex> lock(job.mutex);
        if (!job.worker.joinable() && job.restart && !content_copy_watch().active) {
            start = true;
            content = job.content;
            job.restart = false;
        }
    }
    if (start)
        launch_content_check(content);
}

/// Starts a check, or asks the running one to start again when it leaves.
void request_content_check(const ManagedContent& content) {
    if (content.folder.empty() || content_copy_watch().active)
        return;
    ContentCheckJob& job = content_check_job();
    if (job.worker.joinable() && !job.exited.load()) {
        halt_content_check(true, content);
        return;
    }
    if (job.worker.joinable())
        job.worker.join();
    launch_content_check(content);
}

/// Lists the names of the files in a folder and in the folders right in it,
/// where an installation keeps an expansion's archives.
///
/// @param folder the folder; one that cannot be read lists none
/// @return the names, without their folders
std::vector<std::string> installed_file_names(const fs::path& folder) {
    std::vector<std::string> names;
    std::error_code error;
    for (auto entry = fs::recursive_directory_iterator(
             folder, fs::directory_options::skip_permission_denied, error
         );
         !error && entry != fs::recursive_directory_iterator();
         entry.increment(error)) {
        std::error_code unread;
        if (entry.depth() > 0)
            entry.disable_recursion_pending();
        if (entry->is_regular_file(unread))
            names.push_back(oa::platform::path_to_utf8(entry->path().filename()));
    }
    return names;
}

/// Tells whether an installation holds an expansion: every archive the
/// bundle lists, or every file of one that lists no archive.
///
/// @param bundle the expansion
/// @param folder the full game's installation
/// @return true when it does
bool installation_holds(const oa::data::content_bundles::Bundle& bundle, const fs::path& folder) {
    const auto base = [](std::string_view name) {
        const auto slash = name.find_last_of("/\\");
        return slash == std::string_view::npos ? name : name.substr(slash + 1);
    };
    const std::vector<std::string> names = installed_file_names(folder);
    const auto held = [&](const oa::data::content_bundles::ContentFile& file) {
        const auto named = [&](std::string_view wanted) {
            return std::ranges::any_of(names, [&](const std::string& name) {
                return game_files::same_game_file_name(name, base(wanted));
            });
        };
        return named(file.copy_name) || std::ranges::any_of(file.source_names, named);
    };
    const auto archive = [&](const oa::data::content_bundles::ContentFile& file) {
        return archive_file_name(base(file.copy_name));
    };
    const bool archives = std::ranges::any_of(bundle.files, archive);
    return !bundle.files.empty() && std::ranges::all_of(bundle.files, [&](const auto& file) {
        return (archives && !archive(file)) || held(file);
    });
}

/// Tells whether a bundle the copy does not hold is installed all the same,
/// as the Library's Games say it: the game has a folder of its own.
///
/// @param bundle the bundle
/// @return true when the game, its demo or the expansion is installed
bool installed_elsewhere(
    const oa::data::content_bundles::Bundle& bundle, const oa::ui::game_switch::GameServices& games
) {
    for (const GameId game : all_games) {
        const GameRow& row = game_row(game);
        if (!oa::data::content_bundles::bundle_of_game(bundle, row.token(), true))
            continue;
        const bool demo = bundle.id == row.demo_id();
        const fs::path folder = games.installed(demo ? row.demo() : row.full());
        if (folder.empty())
            continue;
        if (bundle.kind != oa::data::content_bundles::Kind::expansion ||
            installation_holds(bundle, folder))
            return true;
    }
    return false;
}

/// Names the folder the game in play reads its files from, and whether it is
/// the player's own copy. It stays unnamed where no shell knows of one.
///
/// @param[in,out] dialog the dialog
/// @param content what the page lists
void name_played_folder(settings::Dialog& dialog, const ManagedContent& content) {
    dialog.game_content_folder.clear();
    dialog.game_content_own_copy = true;
    const GameRow& row = game_row(content.game);
    // The demo may run while the full game is installed too.
    const bool demo = content.games->games().rows[static_cast<std::size_t>(row.demo())].playing;
    fs::path folder = content.games->installed(demo ? row.demo() : row.full());
    if (folder.empty())
        folder = content.games->installed(demo ? row.full() : row.demo());
    if (folder.empty())
        return;
    std::error_code error;
    const fs::path played = fs::weakly_canonical(folder, error);
    if (!error)
        folder = played;
    dialog.game_content_folder = oa::platform::path_to_utf8(folder.lexically_normal());
    const fs::path copies =
        content.folder.empty() ? fs::path{} : fs::weakly_canonical(content.folder, error);
    const fs::path inside = copies.empty() ? fs::path{} : folder.lexically_relative(copies);
    dialog.game_content_own_copy = !inside.empty() && *inside.begin() != "..";
}

/// Lists every bundle with its size. An empty folder says nothing is copied.
/// A folder that has a copy says the check is starting, and does not hash.
void lay_game_content(settings::Dialog& dialog, const ManagedContent& content) {
    name_played_folder(dialog, content);
    const bool look = !content.folder.empty();
    const std::string waiting = checking_line(0, 0);
    dialog.game_content.clear();
    dialog.game_content_strays.clear();
    dialog.game_content.reserve(content.bundles.size());
    for (const auto& bundle : content.bundles) {
        settings::GameContentRow row;
        row.id = std::string(bundle.id);
        row.name = std::string(oa::data::languages::interface_text(bundle.english_name));
        uint64_t bytes = 0;
        for (const auto& file : bundle.files)
            bytes += file.size;
        row.size = settings::download_size_text(bytes);
        row.checking = look;
        row.absent = std::string(
            oa::data::languages::interface_text(
                installed_elsewhere(bundle, *content.games) ? "Installed · not checked"
                                                            : "Not added"
            )
        );
        row.check = look ? waiting : row.absent;
        dialog.game_content.push_back(std::move(row));
    }
}

/// Names the stray archives a check found, each on its own row.
///
/// @param[in,out] dialog the dialog
/// @param check the check
void paint_strays(settings::Dialog& dialog, const ContentCheck& check) {
    dialog.game_content_strays.clear();
    for (const ContentBundleCheck& bundle : check.bundles)
        for (const ContentStrayArchive& stray : bundle.strays) {
            settings::GameContentStray row;
            row.line = content_stray_line(bundle, stray);
            row.name = stray.name;
            row.path =
                oa::platform::path_to_utf8(stray.folder / oa::platform::path_from_utf8(stray.name));
            dialog.game_content_strays.push_back(std::move(row));
        }
}

/// What Game Content says while a repair waits for the game to close.
constexpr std::string_view repair_waits = "Restart the game to finish the repair.";

/// Says beside Check again what the check the player asked for found.
///
/// @param[in,out] dialog the dialog
/// @param check the check; one that lists no bundle found no copy
/// @param waits a repair is ready, for when the game has closed
void say_what_was_found(settings::Dialog& dialog, const ContentCheck& check, bool waits) {
    if (!std::exchange(dialog.game_content_asked, false))
        return;
    const bool differ = std::ranges::any_of(check.bundles, [](const ContentBundleCheck& bundle) {
        return bundle.files_differ > 0;
    });
    dialog.game_content_result = std::string(
        oa::data::languages::interface_text(
            check.bundles.empty()
                ? "OA has no copy of its own to check. The game plays from its own folder."
            : differ && waits ? repair_waits
            : differ          ? "Checked. Some files differ; copy them again."
                              : "Checked. Every file OA copied is right."
        )
    );
}

/// Writes a finished check onto the rows. `found` is not kept.
void paint_check_result(settings::Dialog& dialog, const ContentCheck& check, bool waits) {
    paint_strays(dialog, check);
    say_what_was_found(dialog, check, waits);
    for (settings::GameContentRow& row : dialog.game_content) {
        const ContentBundleCheck* found = nullptr;
        for (const ContentBundleCheck& checked : check.bundles) {
            if (checked.id == row.id) {
                found = &checked;
                break;
            }
        }
        row.checking = false;
        row.copying = false;
        row.bar_done = -1;
        row.bar_whole = 1;
        if (found == nullptr) {
            row.check = row.absent;
            row.warn = false;
        } else {
            row.check = content_bundle_line(*found);
            row.warn = found->files_differ > 0;
        }
    }
}

/// Writes the check's percent onto every row.
void paint_checking(settings::Dialog& dialog, uint32_t done, uint32_t total) {
    const std::string line = checking_line(done, total);
    for (settings::GameContentRow& row : dialog.game_content) {
        row.checking = true;
        row.copying = false;
        row.warn = false;
        row.bar_done = -1;
        row.bar_whole = 1;
        row.check = line;
    }
}

/// Finds what a copy says of a row: its own bundle, or, for the first row, a
/// part of the game no row names while that part is copied or differs.
///
/// @param view the copy
/// @param rows the rows
/// @param row the row
/// @return the bundle's place in the view, or -1
int find_copy_bundle(
    const oa::ui::first_run::CopyView& view,
    const std::vector<settings::GameContentRow>& rows,
    const settings::GameContentRow& row
) {
    using oa::ui::first_run::CopyPhase;
    int own = -1;
    int part = -1;
    for (int index = 0; index < static_cast<int>(view.bundles.size()); ++index) {
        const auto& bundle = view.bundles[static_cast<std::size_t>(index)];
        if (bundle.id == row.id)
            own = index;
        else if (
            ((view.opening && index == 0) || bundle.phase == CopyPhase::copying ||
             bundle.phase == CopyPhase::differ) &&
            std::ranges::find(rows, bundle.id, &settings::GameContentRow::id) == rows.end()
        )
            part = index;
    }
    return part >= 0 && &row == &rows.front() ? part : own;
}

} // namespace

void paint_game_content_copy(
    settings::Dialog& dialog,
    const oa::ui::first_run::CopyView& view,
    const std::vector<settings::GameContentRow>& before
) {
    dialog.game_content = before;
    if (view.hashing) {
        paint_checking(dialog, view.check_done, view.check_total);
        // The bytes have landed. Cancel stays on the row that was copying, so
        // the check can be stopped without closing Settings.
        for (settings::GameContentRow& row : dialog.game_content) {
            const int index = find_copy_bundle(view, dialog.game_content, row);
            if (index < 0)
                continue;
            if (view.bundles[static_cast<std::size_t>(index)].phase ==
                oa::ui::first_run::CopyPhase::copying)
                row.copying = true;
        }
        return;
    }
    const bool landed = view.bytes_landed && !view.running && !view.checked;
    for (settings::GameContentRow& row : dialog.game_content) {
        const int index = find_copy_bundle(view, dialog.game_content, row);
        row.copying = false;
        row.checking = false;
        row.bar_done = -1;
        row.bar_whole = 1;
        if (index < 0)
            continue;
        const oa::ui::first_run::CopyBundle& bundle = view.bundles[static_cast<std::size_t>(index)];
        if (view.checked) {
            if (bundle.phase == oa::ui::first_run::CopyPhase::waiting) {
                row.check = row.absent;
                row.warn = false;
            } else {
                row.check = bundle.amount.empty()
                                ? std::string(oa::data::languages::interface_text("Copied"))
                                : bundle.amount;
                row.warn = bundle.phase == oa::ui::first_run::CopyPhase::differ;
            }
            continue;
        }
        if (landed && bundle.phase != oa::ui::first_run::CopyPhase::waiting) {
            row.check = view.verdict.empty()
                            ? std::string(oa::data::languages::interface_text("Copied"))
                            : view.verdict;
            row.warn = !view.verdict.empty();
            continue;
        }
        // The first part takes Cancel until the copy names the part it is reading.
        if (view.opening ? index != 0 : bundle.phase != oa::ui::first_run::CopyPhase::copying)
            continue;
        row.copying = true;
        row.warn = false;
        row.check = oa::ui::first_run::copy_progress_text(view);
        if (view.opening || view.overall.empty())
            continue;
        // The bar counts what the line over it counts, the whole copy.
        row.bar_done = view.done;
        row.bar_whole = view.whole > 0 ? view.whole : 1;
    }
}

namespace {

/// True when two row lists would draw differently.
bool content_rows_differ(
    const std::vector<settings::GameContentRow>& left,
    const std::vector<settings::GameContentRow>& right
) {
    if (left.size() != right.size())
        return true;
    for (std::size_t index = 0; index < left.size(); ++index) {
        const settings::GameContentRow& a = left[index];
        const settings::GameContentRow& b = right[index];
        if (a.check != b.check || a.warn != b.warn || a.copying != b.copying ||
            a.checking != b.checking || a.bar_done != b.bar_done || a.bar_whole != b.bar_whole)
            return true;
    }
    return false;
}

/// True when a row was still being checked.
bool rows_checking(const std::vector<settings::GameContentRow>& rows) {
    for (const settings::GameContentRow& row : rows)
        if (row.checking)
            return true;
    return false;
}

/// Asks for a place and starts the copy on the copying step's thread.
/// The dialog keeps drawing. A second copy while one is running is ignored.
/// @param[in,out] dialog the dialog
/// @param window the window the picker is attached to
/// @param content what the dialog lists and the folder the copy goes into
void start_game_content_copy(
    settings::Dialog& dialog, SDL_Window* window, const ManagedContent& content
) {
    ContentCopyWatch& watch = content_copy_watch();
    const fs::path& user_folder = content.folder;
    if (watch.active || user_folder.empty())
        return;
    const bool was_checking = rows_checking(dialog.game_content);
    halt_content_check(false, content);
    oa::ui::first_run::GameOffer offer;
    if (!locate_game(
             content.game,
             LocateFor::copy,
             {.options = content.options,
              .window = window,
              .player = user_folder,
              .offer = &offer,
              .tones = game_row(content.game).tones}
        )
             .added) {
        setup_release_located();
        if (was_checking)
            halt_content_check(true, content);
        return;
    }
    watch.before = dialog.game_content;
    for (settings::GameContentRow& row : watch.before) {
        row.copying = false;
        row.bar_done = -1;
    }
    watch.content = content;
    if (!game_row(content.game).copy({.player = user_folder, .offer = &offer})) {
        setup_release_located();
        watch.before.clear();
        if (was_checking)
            halt_content_check(true, content);
        return;
    }
    if (content.game == GameId::kingdoms)
        dialog.game_content_result.clear();
    watch.active = true;
    if (!watch.awake) {
        SDL_DisableScreenSaver();
        watch.awake = true;
    }
}

} // namespace

ManagedContent managed_content(
    const fs::path& user_folder,
    const StartOptions& options,
    const oa::ui::game_switch::GameServices& games
) {
    using oa::data::content_bundles::Bundle;
    static const auto listed = [] {
        std::vector<Bundle> bundles;
        for (const Bundle& bundle : oa::data::content_bundles::bundles())
            if (bundle.id != content::war_room_package)
                bundles.push_back(bundle);
        return bundles;
    }();
    return {.bundles = listed, .folder = user_folder, .options = &options, .games = &games};
}

ManagedContent managed_content_of(
    GameId game,
    const fs::path& user_folder,
    const StartOptions& options,
    const oa::ui::game_switch::GameServices& games
) {
    using oa::data::content_bundles::Bundle;
    static const auto listed = [] {
        std::array<std::vector<Bundle>, game_count> bundles;
        for (const GameId one : all_games) {
            for (const Bundle& bundle : oa::data::content_bundles::bundles())
                if (bundle.id != content::war_room_package &&
                    oa::data::content_bundles::bundle_of_game(bundle, game_row(one).token(), true))
                    bundles[static_cast<std::size_t>(one)].push_back(bundle);
        }
        return bundles;
    }();
    return {
        .bundles = listed[static_cast<std::size_t>(game)],
        .folder = user_folder,
        .game = game,
        .options = &options,
        .games = &games
    };
}

void fill_game_content(settings::Dialog& dialog, const ManagedContent& content) {
    lay_game_content(dialog, content);
    request_content_check(content);
}

bool refresh_game_content_rows(settings::Dialog& dialog, std::optional<ContentCheck>& checked) {
    service_content_check();
    ContentCopyWatch& watch = content_copy_watch();
    if (watch.active) {
        oa::ui::first_run::CopyView view;
        static_cast<void>(setup_pull_copy(view));
        const bool cancelled_bytes =
            !view.running && !view.hashing && !view.bytes_landed && !view.checked;
        if (cancelled_bytes) {
            if (watch.content.game == GameId::kingdoms) {
                dialog.game_content_result = view.verdict;
                if (!view.changed.empty())
                    dialog.game_content_result =
                        std::string(oa::data::languages::interface_text(view.changed_title)) +
                        ". " +
                        std::string(oa::data::languages::interface_text(view.changed_advice));
            } else if (!view.verdict.empty())
                std::ignore = settings::set_folder_notice(dialog, view.verdict);
            dialog.game_content = watch.before;
        } else {
            paint_game_content_copy(dialog, view, watch.before);
        }
        if (!view.running && !view.hashing) {
            const bool resume = cancelled_bytes && rows_checking(watch.before);
            const ManagedContent content = watch.content;
            if (!cancelled_bytes && content_waits(content.folder, content.bundles))
                dialog.game_content_result =
                    std::string(oa::data::languages::interface_text(repair_waits));
            setup_stop_join();
            setup_release_located();
            if (watch.awake)
                SDL_EnableScreenSaver();
            watch = {};
            if (resume)
                request_content_check(content);
        }
        // A match draws the dialog only when this says so, so the bar moves
        // on the frames the copy is running.
        return true;
    }
    ContentCheckJob& job = content_check_job();
    bool apply = false;
    bool running = false;
    uint32_t done = 0;
    uint32_t total = 0;
    ContentCheck result;
    ManagedContent content;
    {
        const std::lock_guard<std::mutex> lock(job.mutex);
        running = job.running || !job.exited.load();
        done = job.done;
        total = job.total;
        if (job.result_ready) {
            apply = true;
            result = std::move(job.result);
            content = job.content;
            job.result_ready = false;
            running = false;
        }
    }
    if (apply) {
        const std::vector<settings::GameContentRow> saved = dialog.game_content;
        const std::size_t strays = dialog.game_content_strays.size();
        paint_check_result(dialog, result, content_waits(content.folder, content.bundles));
        checked = std::move(result);
        return strays != dialog.game_content_strays.size() ||
               content_rows_differ(saved, dialog.game_content);
    }
    if (running) {
        paint_checking(dialog, done, total);
        return true;
    }
    return false;
}

void take_game_content_request(
    settings::Dialog& dialog,
    settings::DialogAction action,
    SDL_Window* window,
    const ManagedContent& content
) {
    switch (action) {
    case settings::DialogAction::check_content:
        // A copy is already reading the files. The check waits for it.
        if (content_copy_watch().active)
            return;
        dialog.game_content_asked = true;
        dialog.game_content_result.clear();
        // With no copy there is nothing to read, and the row says so at once.
        if (content.folder.empty()) {
            say_what_was_found(dialog, {}, false);
            return;
        }
        paint_checking(dialog, 0, 0);
        request_content_check(content);
        return;
    case settings::DialogAction::copy_content_again:
        start_game_content_copy(dialog, window, content);
        return;
    case settings::DialogAction::cancel_content_copy:
        // Stop between chunks. The dialog keeps drawing, and the bytes already
        // in the managed folders stay.
        if (content_copy_watch().active)
            setup_request_cancel();
        return;
    default:
        return;
    }
}

std::optional<settings::GameContentStray> take_pressed_stray(settings::Dialog& dialog) {
    const int32_t pressed = std::exchange(dialog.stray_pressed, -1);
    if (pressed < 0 || static_cast<std::size_t>(pressed) >= dialog.game_content_strays.size())
        return std::nullopt;
    return dialog.game_content_strays[static_cast<std::size_t>(pressed)];
}

kit::Question stray_removal_question(const settings::GameContentStray& stray) {
    namespace languages = oa::data::languages;
    const bool trash = oa::platform::system_has_trash();
    kit::Question asked;
    asked.title = std::string(languages::interface_text("Game content"));
    asked.paragraphs.push_back({stray.line, false});
    std::string sentence(
        languages::interface_text(
            trash ? "Move {file} to the trash?" : "Delete {file}? This system has no trash."
        )
    );
    const std::size_t mark = sentence.find("{file}");
    if (mark != std::string::npos)
        sentence.replace(mark, std::string_view("{file}").size(), stray.name);
    asked.paragraphs.push_back({sentence, false});
    asked.buttons.push_back({std::string(languages::interface_text("Cancel")), false, "cancel"});
    asked.buttons.push_back(
        {std::string(languages::interface_text(trash ? "Move to Trash" : "Delete")), true, "remove"}
    );
    asked.primary_button = 1;
    asked.cancel_button = 0;
    asked.marked = 0;
    asked.word = "content-stray";
    return asked;
}

void remove_game_content_stray(
    settings::Dialog* dialog, const settings::GameContentStray& stray, const ManagedContent& content
) {
    const fs::path file = oa::platform::path_from_utf8(stray.path);
    const oa::platform::TrashMove moved = oa::platform::move_to_trash(file);
    if (moved.moved)
        std::cerr << "open-annihilation: game content: moved " << stray.path
                  << (moved.place == oa::platform::TrashPlace::trash ? " to the trash\n"
                                                                     : " away (deleted)\n");
    else
        std::cerr << "open-annihilation: game content: " << stray.path
                  << " could not be moved to the trash: " << moved.error << '\n';
    std::cerr.flush();
    if (dialog == nullptr)
        return;
    if (!moved.moved)
        std::ignore = settings::set_folder_notice(*dialog, moved.error);
    if (content_copy_watch().active)
        return;
    paint_checking(*dialog, 0, 0);
    request_content_check(content);
}

void finish_game_content() {
    setup_request_cancel();
    ContentCheckJob& job = content_check_job();
    job.stop.store(true);
    {
        const std::lock_guard<std::mutex> lock(job.mutex);
        job.restart = false;
        ++job.generation;
        job.result_ready = false;
    }
    setup_stop_join();
    if (job.worker.joinable())
        job.worker.join();
    setup_release_located();
    ContentCopyWatch& watch = content_copy_watch();
    if (watch.awake)
        SDL_EnableScreenSaver();
    watch = {};
}

void show_content_notice_over(
    oa::ui::oa_layer::OaLayer& layer,
    oa::ui::oa_layer::GameScreen main_menu,
    const ContentCheck& check,
    std::function<void()> ok,
    std::function<bool()> left
) {
    using oa::ui::oa_layer::NoticeScreen;
    using oa::ui::oa_layer::QuestionScreen;
    const ContentNoticeCopy copy = content_difference_notice(check);
    oa::ui::kit::Notice told;
    told.title = copy.title;
    told.paragraphs.reserve(copy.lines.size());
    for (const std::string& line : copy.lines)
        told.paragraphs.push_back({line, false});
    told.open_caption = copy.details;
    told.ok_caption = copy.ok;
    told.word = std::string(content_notice_word);
    NoticeScreen::Host host;
    host.ok = std::move(ok);
    host.tick = std::move(left);
    // DETAILS lists the files. Settings' Game Content page replaces this
    // list; the notice stays open underneath it.
    host.open = [&layer, main_menu, check] {
        const ContentNoticeCopy files = content_file_notice(check);
        oa::ui::kit::Question asked;
        asked.title = files.title;
        asked.paragraphs.reserve(files.lines.size());
        for (const std::string& line : files.lines)
            asked.paragraphs.push_back({line, false});
        asked.buttons.push_back({files.ok, true, "ok"});
        asked.cancel_button = 0;
        asked.primary_button = 0;
        asked.word = "content-files";
        QuestionScreen::Host answers;
        answers.answer = [](int32_t) { return true; };
        layer.push(
            std::make_unique<QuestionScreen>(layer, main_menu, std::move(asked), std::move(answers))
        );
        return std::string();
    };
    layer.show_when_free(
        std::make_unique<NoticeScreen>(layer, main_menu, std::move(told), std::move(host))
    );
}

} // namespace oa::app
