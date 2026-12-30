// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// For the tests of the managed copy: a copy of the check's files that ends at
// each of its steps and is started again. It ends as a program that is
// closed does, as Stop does, and as a full disk does.
#pragma once

#include "oa/app/game_files/content_copy.hpp"
#include "oa/test/check.hpp"
#include "oa/test/folder_state.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::copy_tests {

/// Runs the copy under test with a request.
using RunCopy = std::function<CopyResult(const CopyRequest& request)>;

/// The player's folder as it was when the copy reported a step.
struct CopyStep {
    std::filesystem::path folder{};
    std::filesystem::path record{}; ///< the record of the file's bundle, below the folder
    std::filesystem::path file{};   ///< the file, below the folder
    bool finished{};                ///< the file came into its place, and was recorded
};

/// Keeps the player's folder at each step, or stops the copy at one.
struct StepReports {
    std::filesystem::path user{};
    std::filesystem::path kept{}; ///< where the folders are kept; empty to keep none
    std::vector<CopyStep> steps{};
    std::atomic<bool> stop{};
    std::size_t count{};
    uint32_t files_done{};
    std::size_t stop_at{}; ///< the report that stops the copy, from 1; 0 for none
};

/// Takes a report of the copy. A CopyRequest::on_progress for StepReports.
///
/// @param context the StepReports
/// @param progress the report
inline void take_step(void* context, const CopyProgress& progress) {
    auto& reports = *static_cast<StepReports*>(context);
    if (++reports.count == reports.stop_at)
        reports.stop.store(true);
    if (reports.kept.empty())
        return;
    CopyStep step;
    step.folder = reports.kept / std::to_string(reports.count);
    for (const auto& bundle : copy_check_bundles()) {
        if (bundle.id != progress.bundle_id)
            continue;
        const auto folder = bundle_folder({}, bundle);
        step.record = folder / std::string(content_record_name);
        step.file = folder / std::string(progress.copy_name);
    }
    step.finished = progress.files_done > std::exchange(reports.files_done, progress.files_done);
    test::copy_folder(reports.user, step.folder);
    reports.steps.push_back(std::move(step));
}

/// Makes a path that ends in more text.
///
/// @param path the path
/// @param ending the text
/// @return the path with the text after its last name
[[nodiscard]] inline std::filesystem::path
with_ending(std::filesystem::path path, std::string_view ending) {
    path += ending;
    return path;
}

/// Makes a request that copies the check's files a few bytes at a time.
///
/// @param user the player's folder
/// @return the request
[[nodiscard]] inline CopyRequest step_request(const std::filesystem::path& user) {
    CopyRequest request;
    request.user_folder = user;
    request.bundles = copy_check_bundles();
    request.share_blocks = false;
    request.chunk_bytes = 8;
    return request;
}

/// Tells whether a folder is taken as a whole copy of the base game only when
/// it holds every file of it.
///
/// @param user the player's folder
/// @return false when the base game is taken as there and a file is missing
[[nodiscard]] inline bool present_only_when_whole(const std::filesystem::path& user) {
    if (!managed_base_present(user, copy_check_bundles()))
        return true;
    const auto& base = copy_check_bundles().front();
    for (const auto& file : base.files) {
        if (!std::filesystem::exists(bundle_folder(user, base) / std::string(file.copy_name)))
            return false;
    }
    return true;
}

/// Ends a copy at each of its steps and starts it again. Each time the
/// player's folder must end with the same files, bytes and records as after a
/// copy nothing ended.
///
/// @param scratch a folder this check owns
/// @param copy runs the copy
inline void check_interrupted_copy(const std::filesystem::path& scratch, const RunCopy& copy) {
    namespace fs = std::filesystem;
    StepReports whole;
    whole.user = scratch / "whole";
    whole.kept = scratch / "step";
    auto request = step_request(whole.user);
    request.on_progress = take_step;
    request.progress_context = &whole;
    OA_CHECK(copy(request).status == CopyStatus::finished);
    const auto want = test::folder_state(whole.user);
    OA_CHECK(managed_base_present(whole.user, copy_check_bundles()));
    OA_CHECK(whole.steps.size() > copy_check_files().size());

    const auto goes_on = [&](const fs::path& user) {
        OA_CHECK(present_only_when_whole(user));
        const auto again = with_ending(user, "-again");
        test::copy_folder(user, again);
        OA_CHECK(copy(step_request(again)).status == CopyStatus::finished);
        OA_CHECK(test::folder_state(again) == want);
    };
    // The program was closed when the copy reported the step.
    for (std::size_t index = 0; index < whole.steps.size(); ++index) {
        const auto& step = whole.steps[index];
        if (step.finished) {
            // Closed between the file's new name and the record: the record is the one before.
            const auto unrecorded = with_ending(step.folder, "-unrecorded");
            test::copy_folder(step.folder, unrecorded);
            fs::remove(unrecorded / step.record);
            if (index > 0 && fs::exists(whole.steps[index - 1].folder / step.record))
                fs::copy_file(
                    whole.steps[index - 1].folder / step.record, unrecorded / step.record
                );
            // Closed one step before: every byte is there, still under the unfinished name.
            const auto unnamed = with_ending(step.folder, "-unnamed");
            test::copy_folder(unrecorded, unnamed);
            fs::rename(unnamed / step.file, with_ending(unnamed / step.file, ".part"));
            goes_on(unrecorded);
            goes_on(unnamed);
        }
        goes_on(step.folder);
    }
    // The player stopped the copy at each report.
    for (std::size_t report = 1; report <= whole.steps.size(); ++report) {
        StepReports stopped;
        stopped.user = scratch / ("stopped-" + std::to_string(report));
        stopped.stop_at = report;
        auto cut = step_request(stopped.user);
        cut.on_progress = take_step;
        cut.progress_context = &stopped;
        cut.stop = &stopped.stop;
        const auto status = copy(cut).status;
        OA_CHECK(status == CopyStatus::stopped || test::folder_state(stopped.user) == want);
        goes_on(stopped.user);
    }
    // The disk filled up before the copy looked at it for the first time, the second, and so on.
    bool finished = false;
    for (int looks = 0; !finished && looks < 10; ++looks) {
        int left = looks;
        auto full = step_request(scratch / ("full-" + std::to_string(looks)));
        full.free_space_context = &left;
        full.free_space = [](void* context, const fs::path&) {
            const bool room = (*static_cast<int*>(context))-- > 0;
            return FreeSpace{.bytes = room ? content_copy_margin * 2 : 0, .known = true};
        };
        const auto result = copy(full);
        finished = result.status == CopyStatus::finished;
        OA_CHECK(finished || result.status == CopyStatus::no_space);
        OA_CHECK(
            finished || result.error == "There is not enough free space to copy the game into Open "
                                        "Annihilation. Free some space and start the game again."
        );
        goes_on(full.user_folder);
    }
    OA_CHECK(finished);
}

} // namespace oa::app::copy_tests
