// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/update/schedule.hpp"

#include "oa/app/update/page.hpp"

#include "oa/app/update/build.hpp"
#include "oa/app/update/choices.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <utility>

namespace oa::app {

namespace {

namespace prefs = oa::platform::preferences;

/// Frames in a row the main menu shows before the first automatic check.
constexpr uint32_t kMenuFrames = 2;

} // namespace

update::CheckPlace player_place(bool during_match, bool at_menu) noexcept {
    if (during_match)
        return update::CheckPlace::match;
    if (at_menu)
        return update::CheckPlace::menu;
    return update::CheckPlace::elsewhere;
}

int64_t UpdateSchedule::now() const {
    return schedule_now.has_value() ? *schedule_now : wall_seconds();
}

std::optional<std::filesystem::path> UpdateSchedule::folder(const StartOptions& options) {
    std::string failure;
    std::optional<std::filesystem::path> found = updates_folder(options, failure);
    if (!found && !std::exchange(logged_folder, true))
        std::cerr << "open-annihilation: update check: failed: " << failure << '\n';
    return found;
}

bool UpdateSchedule::make_checker(const StartOptions& options) {
    if (checker != nullptr)
        return true;
    const std::optional<std::filesystem::path> kept = folder(options);
    if (!kept)
        return false;
    checker = std::make_unique<update::Checker>(*kept);
    return true;
}

bool UpdateSchedule::checking() const {
    return checker != nullptr && checker->snapshot().state == update::CheckState::checking;
}

void UpdateSchedule::read_stored(const StartOptions& options, const prefs::Values& values) {
    if (checker != nullptr || !may_check_for_release(options, values) ||
        update::read_check_mode(values) == update::CheckMode::never || !make_checker(options))
        return;
    const update::ThisBuild built = program_build();
    release = built.release;
    static_cast<void>(checker->remember(update_source(options, values), built));
}

bool UpdateSchedule::take_snapshot() {
    if (checker == nullptr)
        return false;
    update::CheckSnapshot latest = checker->snapshot();
    if (latest.generation == seen_generation)
        return false;
    seen_generation = latest.generation;
    held = std::move(latest);
    log_update_check(release, held);
    return true;
}

std::optional<int64_t> UpdateSchedule::finished_at() const {
    if (held.state == update::CheckState::up_to_date || held.state == update::CheckState::offered ||
        held.state == update::CheckState::failed)
        return held.checked_at;
    return std::nullopt;
}

void UpdateSchedule::count_menu_frame(bool settled) {
    menu_frames = settled ? std::min(menu_frames + 1, kMenuFrames) : 0;
}

bool UpdateSchedule::menu_ready() const noexcept {
    return menu_frames >= kMenuFrames;
}

bool UpdateSchedule::automatic_due(const prefs::Values& values, update::CheckPlace place) const {
    if (!automatic_began.has_value() && !menu_ready())
        return false;
    return update::automatic_check_starts(
        update::read_check_mode(values),
        update::read_checked(values),
        automatic_began,
        now(),
        place,
        checking()
    );
}

void UpdateSchedule::start(
    const StartOptions& options, const prefs::Values& values, update::CheckPlace place, bool asked
) {
    if (!may_check_for_release(options, values))
        return;
    if (place == update::CheckPlace::match && (asked || !automatic_began.has_value()))
        return;
    const update::CheckMode mode = update::read_check_mode(values);
    if (mode == update::CheckMode::never)
        return;
    const int64_t began = now();
    if (!asked) {
        // --update-and-quit counts its asked check in `ran` and names no
        // start time, so the hourly check does not add another.
        if (!automatic_began.has_value() && ran)
            return;
        if (checking() ||
            !update::check_due(mode, update::read_checked(values), automatic_began, began))
            return;
    }
    if (!make_checker(options))
        return;
    const update::ThisBuild built = program_build();
    release = built.release;
    const uint64_t before = checker->snapshot().generation;
    checker->start(update_source(options, values), built, asked);
    // A start that did not publish a check leaves the hour where it was, so
    // a check still running is not pushed back.
    if (!asked && checker->snapshot().generation != before) {
        automatic_began = began;
        ran = true;
    }
}

} // namespace oa::app
