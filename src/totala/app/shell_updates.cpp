// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "shell_updates.hpp"

#include "update_page.hpp"

#include "oa/app/update/choices.hpp"
#include "oa/app/update/offer.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/library/text.hpp"

#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {

namespace {

namespace prefs = oa::platform::preferences;
namespace settings = oa::ui::engine_settings;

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

void ShellUpdates::start(const prefs::Values& values, bool asked) {
    check_.start(*options_, values, place_, asked);
}

void ShellUpdates::tick(bool at_menu, bool in_match) {
    place_ = player_place(in_match, at_menu);
    // The setup writes that it is done while the menu is up.
    if (at_menu && !may_check_for_release(*options_, values_) && read_at_ != wall_seconds())
        static_cast<void>(read());
    if (at_menu)
        check_.read_stored(*options_, values_);
    if (check_.take_snapshot()) {
        if (const std::optional<int64_t> finished = check_.finished_at()) {
            const bool current = read();
            update::write_checked(values_, *finished);
            if (current)
                store();
        }
    }
    check_.count_menu_frame(at_menu);
    if (check_.automatic_due(values_, place_))
        start(values_, false);
}

bool ShellUpdates::paint(settings::Dialog& dialog) {
    const update::ThisBuild built = program_build();
    update::CentreInputs inputs;
    inputs.current_version = built.version_text;
    inputs.mode = update::read_check_mode(values_);
    inputs.skipped = update::read_skipped(values_);
    inputs.manager = std::string(update::packager_name());
    inputs.check = check_.held.state;
    inputs.check_failure = check_.held.failure_kind;
    if (check_.held.offer.release != nullptr) {
        inputs.offer_version = check_.held.offer.release->version_text;
        inputs.offer_release = check_.held.offer.release->release;
    }
    inputs.by_hand = check_.held.offer.by_hand;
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
                .check = check_.held,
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
        return release_page(offer_page(check_.held.offer));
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
        return release_page(offer_page(check_.held.offer));
    case update::Act::whats_new:
        return release_page(
            check_.held.offer.release != nullptr ? check_.held.offer.release->page : std::string{}
        );
    case update::Act::skip:
        if (check_.held.offer.release != nullptr && read()) {
            update::write_skipped(values_, check_.held.offer.release->release);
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
        if (check_.checker != nullptr)
            check_.checker->cancel();
    } else if (dialog.chosen.update_channel != dialog.opened.update_channel) {
        start(values_, true);
    }
}

} // namespace oa::app
