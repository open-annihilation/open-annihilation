// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "shell_updates.hpp"

#include "oa/app/update/choices.hpp"
#include "oa/app/update/offer.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/library/text.hpp"

#include <algorithm>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {

namespace {

namespace prefs = oa::platform::preferences;
namespace settings = oa::ui::engine_settings;

/// Frames in a row the main menu shows before the first automatic check.
constexpr uint32_t kMenuFrames = 2;

/// Returns a check's way as the update check names it.
///
/// @param chosen the way Settings shows
/// @return the same way
update::CheckMode check_mode(settings::UpdateCheck chosen) noexcept {
    switch (chosen) {
    case settings::UpdateCheck::when_asked:
        return update::CheckMode::when_asked;
    case settings::UpdateCheck::never:
        return update::CheckMode::never;
    case settings::UpdateCheck::automatically:
        break;
    }
    return update::CheckMode::automatically;
}

/// Tells whether a hosted game carries out an action of the update card: it
/// looks for a release, opens its page and keeps the player's choice of it.
///
/// @param action the action
/// @return true for those
bool acts_here(update::Act action) noexcept {
    switch (action) {
    case update::Act::check_now:
    case update::Act::retry:
    case update::Act::open_page:
    case update::Act::whats_new:
    case update::Act::skip:
    case update::Act::try_version:
        return true;
    default:
        return false;
    }
}

/// Returns a release's page and what to say where no browser opens.
///
/// @param address the page; empty takes the page every release is on
/// @return the page
oa::ui::game_switch::ReleasePage release_page(std::string address) {
    if (address.empty())
        address = std::string(update::words::releases_page);
    const oa::ui::library::TextHooks hooks{nullptr, [](void*, std::string_view english) {
                                               return oa::data::languages::interface_text(english);
                                           }};
    std::string by_hand =
        oa::ui::library::filled(hooks, update::words::game_mode, {{"page", address}});
    return {std::move(address), std::move(by_hand)};
}

} // namespace

ShellUpdates::ShellUpdates(const Options& options, std::filesystem::path settings_file)
    : options_(&options), settings_file_(std::move(settings_file)) {
    static_cast<void>(read());
}

oa::ui::game_switch::UpdateHooks ShellUpdates::hooks() {
    return {
        .context = this,
        .paint = [](
                     void* context, settings::Dialog& dialog
                 ) { return static_cast<ShellUpdates*>(context)->paint(dialog); },
        .take = [](
                    void* context, settings::Dialog& dialog, settings::DialogAction action
                ) { return static_cast<ShellUpdates*>(context)->take(dialog, action); },
        .keep = [](
                    void* context, const settings::Dialog& dialog
                ) { static_cast<ShellUpdates*>(context)->keep(dialog); },
        .tick = [](void* context,
                   bool at_menu,
                   bool in_match) { static_cast<ShellUpdates*>(context)->tick(at_menu, in_match); }
    };
}

bool ShellUpdates::read() {
    read_at_ = wall_seconds();
    if (settings_file_.empty())
        return true;
    try {
        values_ = prefs::load(settings_file_);
        return true;
    } catch (const std::exception& failure) {
        std::cerr << "open-annihilation: update check: failed: " << failure.what() << '\n';
        return false;
    }
}

void ShellUpdates::store() {
    if (settings_file_.empty())
        return;
    try {
        prefs::save(settings_file_, values_);
    } catch (const std::exception& failure) {
        std::cerr << "open-annihilation: update check: failed: " << failure.what() << '\n';
    }
}

bool ShellUpdates::may_check() const {
    return may_check_for_release(*options_, values_);
}

bool ShellUpdates::make_checker() {
    if (checker_ != nullptr)
        return true;
    std::string failure;
    const auto folder = updates_folder(*options_, failure);
    if (!folder) {
        if (!std::exchange(told_folder_, true))
            std::cerr << "open-annihilation: update check: failed: " << failure << '\n';
        return false;
    }
    checker_ = std::make_unique<update::Checker>(*folder);
    return true;
}

void ShellUpdates::start(const prefs::Values& values, bool asked) {
    if (!may_check() || (asked && in_match_) ||
        update::read_check_mode(values) == update::CheckMode::never || !make_checker())
        return;
    const uint64_t before = checker_->snapshot().generation;
    checker_->start(update_source(*options_, values), program_build(), asked);
    // A start that did not publish a check leaves the hour where it was.
    if (!asked && checker_->snapshot().generation != before)
        automatic_began_ = wall_seconds();
}

void ShellUpdates::tick(bool at_menu, bool in_match) {
    in_match_ = in_match;
    // The setup writes that it is done while the menu is up.
    if (at_menu && !may_check() && read_at_ != wall_seconds())
        static_cast<void>(read());
    // The first menu reads the feed an earlier check stored, with no request.
    if (checker_ == nullptr && at_menu && may_check() &&
        update::read_check_mode(values_) != update::CheckMode::never && make_checker())
        static_cast<void>(checker_->remember(update_source(*options_, values_), program_build()));
    if (checker_ == nullptr)
        return;
    if (update::CheckSnapshot latest = checker_->snapshot();
        latest.generation != held_.generation) {
        held_ = std::move(latest);
        log_update_check(program_build().release, held_);
        if (held_.checked_at.has_value()) {
            const bool current = read();
            update::write_checked(values_, *held_.checked_at);
            if (current)
                store();
        }
    }
    menu_frames_ = at_menu ? std::min(menu_frames_ + 1, kMenuFrames) : 0;
    const update::CheckPlace place = in_match  ? update::CheckPlace::match
                                     : at_menu ? update::CheckPlace::menu
                                               : update::CheckPlace::elsewhere;
    if (!automatic_began_.has_value() && menu_frames_ < kMenuFrames)
        return;
    if (update::automatic_check_starts(
            update::read_check_mode(values_),
            update::read_checked(values_),
            automatic_began_,
            wall_seconds(),
            place,
            held_.state == update::CheckState::checking
        ))
        start(values_, false);
}

bool ShellUpdates::paint(settings::Dialog& dialog) {
    const update::ThisBuild built = program_build();
    update::CentreInputs inputs;
    inputs.current_version = built.version_text;
    inputs.mode = update::read_check_mode(values_);
    inputs.skipped = update::read_skipped(values_);
    inputs.manager = std::string(update::packager_name());
    inputs.check = held_.state;
    inputs.check_failure = held_.failure_kind;
    if (held_.offer.release != nullptr) {
        inputs.offer_version = held_.offer.release->version_text;
        inputs.offer_release = held_.offer.release->release;
    }
    inputs.by_hand = held_.offer.by_hand;
    // This game puts no release in place, whatever this copy could do.
    inputs.way = update::install_way(
        update::replaces_itself(), update::packager_name(), std::nullopt, false, true, false
    );
    dialog.updates.installs_here = false;
    const auto mode = static_cast<int32_t>(dialog.chosen.update_check);
    const bool moved = std::exchange(dialog.updates.mode, mode) != mode;
    return paint_update_page(
               dialog,
               {.centre = update::centre_state(inputs),
                .check = held_,
                .card = update::replaces_itself(),
                .testing = update::run_channel(options_->update_channel, values_) ==
                           update::Channel::testing,
                .header_note = dialog.header_note,
                .acts = acts_here}
           ) ||
           moved;
}

oa::ui::game_switch::ReleasePage
ShellUpdates::take(settings::Dialog& dialog, settings::DialogAction action) {
    // A check the dialog shows, but has not stored yet, is the one asked for.
    const auto ask = [&] {
        static_cast<void>(read());
        prefs::Values shown = values_;
        update::write_check_mode(shown, check_mode(dialog.chosen.update_check));
        start(shown, true);
    };
    if (action == settings::DialogAction::check_updates) {
        ask();
        return {};
    }
    if (action == settings::DialogAction::open_release)
        return release_page(offer_page(held_.offer));
    if (action != settings::DialogAction::update_action)
        return {};
    const int32_t act = std::exchange(dialog.update_act, -1);
    if (act < 0 || act > static_cast<int32_t>(update::Act::whats_new))
        return {};
    switch (static_cast<update::Act>(act)) {
    case update::Act::check_now:
    case update::Act::retry:
        ask();
        return {};
    case update::Act::open_page:
        return release_page(offer_page(held_.offer));
    case update::Act::whats_new:
        return release_page(
            held_.offer.release != nullptr ? held_.offer.release->page : std::string{}
        );
    case update::Act::skip:
        if (held_.offer.release != nullptr && read()) {
            update::write_skipped(values_, held_.offer.release->release);
            store();
        }
        return {};
    case update::Act::try_version:
        if (read()) {
            update::clear_skipped(values_);
            store();
        }
        return {};
    default:
        return {};
    }
}

void ShellUpdates::keep(const settings::Dialog& dialog) {
    static_cast<void>(read());
    if (dialog.chosen.update_check == settings::UpdateCheck::never) {
        if (checker_ != nullptr)
            checker_->cancel();
    } else if (dialog.chosen.update_channel != dialog.opened.update_channel) {
        start(values_, true);
    }
}

} // namespace oa::app
