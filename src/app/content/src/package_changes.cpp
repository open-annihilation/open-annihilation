// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Packages that arrived, installed one after another, and Roll back: each
// goes on in the background while another program holds its files.
#include "oa/app/content/package_changes.hpp"

#include "package_folders.hpp"

#include "oa/app/content/expansion.hpp"
#include "oa/app/package_install/oamod.hpp"
#include "oa/app/package_install/prompts.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/content_needs.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/library/games.hpp"
#include "oa/ui/library/text.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <tuple>
#include <utility>

namespace oa::app::content {

namespace fs = std::filesystem;
namespace install = package_install;
namespace library = oa::ui::library;
using oa::platform::path_to_utf8;

namespace {

/// Joins a problem's detail and its lines.
///
/// @param file the package
/// @param detail the log line; empty when there is none
/// @param lines the manifest's lines
/// @return the text
std::string
problem_text(const fs::path& file, std::string_view detail, const std::vector<std::string>& lines) {
    std::string text = path_to_utf8(file.filename());
    if (!detail.empty())
        text += ": " + std::string(detail);
    for (const std::string& line : lines) {
        text.push_back('\n');
        text += line;
    }
    if (detail.empty() && lines.empty())
        text += ": the package was not installed";
    return text;
}

} // namespace

struct PackageArrivals::Job {
    install::OpenedPackage package{};
    const install::PackageKind* kind{};
    fs::path user_folder{};
    std::string game{};
    fs::path game_folder{};
    install::PlacedPackage placed{};
    std::string problem{}; ///< set when the package is refused before it is opened

    /// Installs it, on the worker's thread.
    ///
    /// @param timing the waits and the hooks
    void run(const install::ChangeOptions& timing);
};

void PackageArrivals::Job::run(const install::ChangeOptions& timing) {
    const auto& [file, origin] = package;
    if (kind != nullptr && kind->name == "expansion" &&
        origin.kind == install::OriginKind::catalogue) {
        install::Problem refused;
        const auto* identity =
            game.empty() ? &oa::platform::first_game() : oa::platform::find_game(game);
        const auto base = identity ? identity->id : std::string_view{};
        placed.placed =
            install_game_expansion(file, user_folder, base, origin, {}, nullptr, refused, timing);
        if (!placed.placed)
            problem = problem_text(file, install::refusal_text(*kind, refused), refused.lines);
        return;
    }
    install::PackageOptions options{};
    options.game = game;
    options.refuse_to_ask = origin.kind == install::OriginKind::catalogue;
    if (kind != nullptr && kind->name == "oashader")
        options.game_folder = game_folder;
    placed = install::install_package_file(file, origin, user_folder, options, timing);
}

PackageArrivals::~PackageArrivals() {
    worker_.stop();
    if (job_ == nullptr)
        return;
    if (job_->placed.placed) {
        install::finish_package_file();
        install::report_package_outcome(
            {job_->package.file, install::OutcomeResult::installed, {}}
        );
    } else {
        install::return_package_file(job_->package);
    }
}

std::optional<library::EntryId> PackageArrivals::waiting() const {
    if (job_ == nullptr || job_->kind == nullptr)
        return std::nullopt;
    const auto kind = library_kind(job_->kind->name);
    if (!kind)
        return std::nullopt;
    const install::Origin& origin = job_->package.origin;
    return library::EntryId{origin.registry, *kind, origin.catalogue_id};
}

std::string PackageArrivals::install(
    const fs::path& user_folder,
    std::string_view game,
    const fs::path& game_folder,
    std::optional<install::OriginKind> from,
    std::vector<const install::PackageKind*>* arrived
) {
    std::string problems;
    for (;;) {
        std::ignore = worker_.pump();
        if (worker_.busy())
            return problems;
        if (const auto job = std::exchange(job_, nullptr); job != nullptr) {
            const fs::path& file = job->package.file;
            const install::PlacedPackage& placed = job->placed;
            std::string problem = std::move(job->problem);
            if (!placed.placed && problem.empty())
                problem = placed.would_ask
                              ? std::string(
                                    oa::data::languages::interface_text(
                                        placed.same_source ? held_release_words : held_copy_words
                                    )
                                )
                              : problem_text(file, placed.detail, placed.lines);
            install::finish_package_file();
            // The download queue learns what became of a file it handed over, and
            // the inbox forgets where this file came from.
            install::report_package_outcome(
                {file,
                 placed.placed ? install::OutcomeResult::installed
                               : install::OutcomeResult::refused,
                 problem}
            );
            if (placed.placed) {
                if (arrived != nullptr && job->kind != nullptr)
                    arrived->push_back(job->kind);
            } else {
                if (!problems.empty())
                    problems.push_back('\n');
                problems += problem;
            }
        }
        auto opened = install::take_package_file(from);
        if (!opened)
            return problems;
        // An empty date is written as a fixed one, and a file says its own.
        if (opened->origin.kind == install::OriginKind::catalogue)
            opened->origin.installed = install::utc_date_text(std::chrono::system_clock::now());
        job_ = std::make_shared<Job>();
        job_->kind = install::kind_for_file(opened->file);
        job_->package = std::move(*opened);
        job_->user_folder = user_folder;
        job_->game = game;
        job_->game_folder = game_folder;
        worker_.timing = timing;
        std::ignore = worker_.start(
            [job = job_](const install::ChangeOptions& options) {
                try {
                    job->run(options);
                } catch (const std::exception& error) {
                    job->problem = path_to_utf8(job->package.file.filename()) + ": " + error.what();
                }
            },
            {}
        );
    }
}

void roll_back_library_package(
    install::ChangeWorker& worker,
    const fs::path& user_folder,
    const fs::path& game_folder,
    const library::Inputs& inputs,
    const library::Installed& row,
    const library::TextHooks& text,
    std::function<void(std::optional<ui::kit::Question>)> done
) {
    const auto failure = [name = row.name, kind = row.kind, text] {
        auto note = install::oamod::roll_back_failed_prompt(name).prompt;
        if (kind == library::Kind::graphics_pack)
            note.title = library::shown(text, library::words::action_roll_back);
        return note;
    };
    const bool mod = row.kind == library::Kind::mod;
    if ((!mod && row.kind != library::Kind::graphics_pack) || row.playing || inputs.in_match ||
        !row.kept || user_folder.empty() || worker.busy())
        return done(failure());
    const auto* kind = install::find_kind(package_kind_name(row.kind));
    if (!kind ||
        !one_folder(row.folder.parent_path(), user_folder / std::string(kind->root_folder)))
        return done(failure());
    const auto current = kind->read_installed(row.folder);
    const auto kept = kind->read_backup(row.folder);
    if (current.kind != install::FolderKind::package || current.version != row.version ||
        current.revision != row.revision || !kept || kept->kind != install::FolderKind::package ||
        kept->version != row.kept->version || kept->revision != row.kept->revision ||
        !formats::content_needs::package_game_refusal(
             kept->supported_games, library::library_game_id(inputs)
        )
             .empty() ||
        (mod && !playable_backup(row.folder, game_folder, profile_game(inputs))))
        return done(failure());
    const auto changed = std::make_shared<bool>(false);
    std::ignore = worker.start(
        [changed, kind, folder = row.folder, current](const install::ChangeOptions& timing) {
            install::ChangeOptions options = timing;
            options.expected = current;
            *changed = install::commit_change(
                           *kind,
                           folder.parent_path(),
                           path_to_utf8(folder.filename()),
                           install::Change::roll_back,
                           options
            )
                           .changed;
        },
        [changed, failure, done = std::move(done)] {
            done(*changed ? std::nullopt : std::optional(failure()));
        }
    );
}

void keep_changing_row(
    library::Inputs& inputs, const library::Inputs& shown, library::Kind kind, std::string_view key
) {
    const auto same = [&](const library::Installed& row) {
        return row.kind == kind && row.key == key;
    };
    const auto before = std::ranges::find_if(shown.installed, same);
    if (before == shown.installed.end())
        return;
    if (const auto now = std::ranges::find_if(inputs.installed, same);
        now != inputs.installed.end()) {
        *now = *before;
        return;
    }
    inputs.installed.push_back(*before);
    if (kind != library::Kind::map_pack)
        return;
    for (const library::InstalledMaps& pack : shown.map_packs)
        if (pack.key == key)
            inputs.map_packs.push_back(pack);
}

} // namespace oa::app::content
