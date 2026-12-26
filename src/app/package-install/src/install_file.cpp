// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One package file, opened, planned, unpacked and put in place. The Kingdoms
// library calls install_package_file. The Total Annihilation installer calls
// change_from_plan and accept_staged, which that function uses too, unpacks a
// budget at a time, checks the staged files once when they are unpacked and
// puts them in place on a later frame. Errors are values. The staging folder is
// discarded before install_package_file returns.

#include "oa/app/package_install.hpp"

#include "oa/platform/files.hpp"

#include <exception>
#include <string>
#include <utility>
#include <vector>

namespace oa::app::package_install {

namespace fs = std::filesystem;
namespace zip = oa::formats::zip;

namespace {

/// Deletes the folders a change left to be removed.
///
/// @param folders those folders
void delete_discards(const std::vector<fs::path>& folders) {
    if (folders.empty())
        return;
    Discarder discarder;
    discarder.add(folders);
    while (discarder.step()) {
    }
}

/// A package that was not put in place.
///
/// @param detail the log line
/// @param lines the manifest's lines
/// @return the result
PlacedPackage not_placed(std::string detail, std::vector<std::string> lines) {
    PlacedPackage failed;
    failed.detail = std::move(detail);
    failed.lines = std::move(lines);
    return failed;
}

} // namespace

PlannedChange change_from_plan(const InstallPlan& plan) {
    PlannedChange chosen;
    const bool ask_new = plan.kind == PlanKind::ask_install || plan.kind == PlanKind::ask_alongside;
    chosen.folder = ask_new && !plan.alongside.empty() ? plan.alongside : plan.target;
    if (plan.kind == PlanKind::ask_reinstall || plan.reinstalling)
        chosen.change = Change::reinstall;
    else if (
        plan.kind == PlanKind::ask_update || plan.kind == PlanKind::ask_version || plan.replacing
    )
        chosen.change = Change::replace;
    else
        chosen.change = Change::install;
    if (chosen.change != Change::install)
        chosen.expected = plan.installed;
    return chosen;
}

bool accept_staged(
    const PackageKind& kind,
    const fs::path& staging,
    const Package& package,
    const PackageOptions& options,
    Problem& problem
) {
    if (kind.check_staged == nullptr)
        return true;
    return kind.check_staged(staging, package, options, problem);
}

StagedCommit commit_staged(
    const PackageKind& kind,
    const Package& package,
    const PackageOptions& package_options,
    const fs::path& staging,
    const fs::path& root,
    std::string_view target,
    Change change,
    const ChangeOptions& timing,
    Problem& problem
) {
    StagedCommit done;
    if (!accept_staged(kind, staging, package, package_options, problem)) {
        done.accepted = false;
        done.result.detail = problem.detail;
        done.result.refusal = problem.refusal;
        return done;
    }
    done.result = commit_change(kind, root, target, change, timing);
    return done;
}

PlacedPackage install_package_file(
    const fs::path& file,
    Origin origin,
    const fs::path& user_folder,
    const PackageOptions& options,
    const ChangeOptions& timing
) {
    try {
        if (origin.installed.empty())
            origin.installed = "2000-01-01";
        const PackageResult opened = open_package(file, options);
        if (!opened.package || opened.package->kind == nullptr ||
            opened.package->kind->plan == nullptr)
            return not_placed(opened.problem.detail, opened.problem.lines);
        const PackageKind& kind = *opened.package->kind;
        const fs::path root = user_folder / std::string(kind.root_folder);
        Incoming incoming = opened.package->incoming;
        incoming.origin = origin;
        const InstallPlan plan = kind.plan(incoming, folder_hooks(kind, root));
        if (plan.kind == PlanKind::refuse)
            return not_placed("the package was refused", {});
        // Mods ask about a different version even when the player already
        // chose Update. Check the origin of the actual target the plan chose.
        const PlannedChange chosen = change_from_plan(plan);
        const auto& held = plan.installed.origin;
        const bool same_source =
            origin.kind == OriginKind::catalogue && held && held->kind == OriginKind::catalogue &&
            held->registry == origin.registry && held->catalogue_id == origin.catalogue_id;
        const bool update = same_source && held->release < origin.release;
        if (options.refuse_to_ask &&
            (chosen.change == Change::install ? plan.kind != PlanKind::install : !update)) {
            const bool no_older = same_source && !update;
            PlacedPackage kept = not_placed(
                no_older ? "the copy held is no older" : "a copy from somewhere else is kept", {}
            );
            kept.would_ask = true;
            kept.same_source = no_older;
            return kept;
        }
        if (chosen.folder.empty())
            return not_placed("the package names no folder", {});
        Problem problem{};
        Unpacking unpacking;
        bool started = false;
        try {
            if (!unpacking.start(
                    *opened.package, root, chosen.folder, chosen.expected, origin, problem
                )) {
                delete_discards(unpacking.discards());
                return not_placed(problem.detail, problem.lines);
            }
            started = true;
            auto step = zip::StreamStep::more;
            while (step == zip::StreamStep::more)
                step = unpacking.step(uint64_t{1} << 20, problem);
            if (step != zip::StreamStep::done) {
                unpacking.cancel();
                delete_discards(unpacking.discards());
                return not_placed(problem.detail, problem.lines);
            }
            ChangeOptions change_options = timing;
            change_options.expected = chosen.expected;
            const StagedCommit staged = commit_staged(
                kind,
                *opened.package,
                options,
                unpacking.staging(),
                root,
                chosen.folder,
                chosen.change,
                change_options,
                problem
            );
            if (!staged.accepted) {
                unpacking.cancel();
                delete_discards(unpacking.discards());
                return not_placed(problem.detail, problem.lines);
            }
            delete_discards(staged.result.discards);
            delete_discards(unpacking.discards());
            if (!staged.result.changed)
                return not_placed(staged.result.detail, {});
            PlacedPackage placed;
            placed.placed = true;
            placed.folder = root / oa::platform::path_from_utf8(chosen.folder);
            return placed;
        } catch (const std::exception& error) {
            if (started)
                unpacking.cancel();
            delete_discards(unpacking.discards());
            return not_placed(error.what(), {});
        }
    } catch (const std::exception& error) {
        return not_placed(error.what(), {});
    }
}

} // namespace oa::app::package_install
