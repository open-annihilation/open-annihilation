// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "shell_updates.hpp"

#include "runtime_update_start.hpp"
#include "update_page.hpp"

#include "oa/app/update/choices.hpp"
#include "oa/data/languages/interface_text.hpp"

#include <exception>
#include <functional>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {

namespace {

namespace prefs = oa::platform::preferences;
namespace settings = oa::ui::engine_settings;
namespace game_switch = oa::ui::game_switch;

} // namespace

class ShellUpdates::Game final : public UpdateGame {
  public:

    explicit Game(ShellUpdates& shell) : shell_(shell) {}

    [[nodiscard]] const Options& options() const override { return *shell_.options_; }

    [[nodiscard]] prefs::Values& values() override { return shell_.values_; }

    void keep(const std::function<void(prefs::Values&)>& change) override {
        const bool current = shell_.read();
        change(shell_.values_);
        if (!current || shell_.settings_file_.empty())
            return;
        try {
            prefs::save(shell_.settings_file_, shell_.values_);
        } catch (const std::exception& failure) {
            std::cerr << "open-annihilation: update: " << failure.what() << '\n';
        }
    }

    void replace(prefs::Values values) override {
        if (!shell_.settings_file_.empty())
            prefs::save(shell_.settings_file_, values);
        shell_.values_ = std::move(values);
    }

    [[nodiscard]] std::filesystem::path preferences_file() const override {
        return shell_.settings_file_;
    }

    [[nodiscard]] std::string_view language() const override {
        return oa::data::languages::interface_language().tag;
    }

    [[nodiscard]] OaLayer& layer() override { return *shell_.scene_.layer; }

    [[nodiscard]] oa::ui::oa_layer::GameScreen main_menu() const override {
        return oa::ui::oa_layer::GameScreen{shell_.scene_.main_menu};
    }

    [[nodiscard]] bool in_match() const override { return shell_.scene_.in_match; }

    [[nodiscard]] bool menu_reached() const override { return shell_.scene_.at_menu; }

    [[nodiscard]] bool menu_settled() override { return shell_.scene_.settled; }

    [[nodiscard]] bool asks_itself() const override { return shell_.entry_result_.has_value(); }

    void check() override {
        shell_.record_.start(
            options(), shell_.values_, player_place(in_match(), menu_reached()), true
        );
    }

    void quit(int status, bool /*roll_back*/) override {
        shell_.closing_ = true;
        shell_.status_ = status;
    }

    [[nodiscard]] bool opens_pages() const override { return shell_.scene_.opens_pages; }

    void open_page(const std::string& address) override {
        if (shell_.scene_.open_page != nullptr)
            shell_.scene_.open_page(shell_.scene_.game, address);
    }

    void open_folder(const std::filesystem::path& folder) override {
        if (shell_.scene_.open_folder != nullptr)
            shell_.scene_.open_folder(shell_.scene_.game, folder);
    }

  private:

    ShellUpdates& shell_;
};

ShellUpdates::ShellUpdates(const Options& options, std::filesystem::path settings_file)
    : options_(&options), settings_file_(std::move(settings_file)),
      game_(std::make_unique<Game>(*this)) {
    flow_.stand_in(*game_);
    static_cast<void>(read());
    // The game reads its preferences after this, so it plays with those of the
    // version that came back.
    flow_.settle_roll_back();
}

ShellUpdates::~ShellUpdates() = default;

game_switch::UpdateHooks ShellUpdates::hooks() {
    static constexpr auto of = [](void* context) -> ShellUpdates& {
        return *static_cast<ShellUpdates*>(context);
    };
    return {
        .context = this,
        .paint = [](void* context, settings::Dialog& dialog) { return of(context).paint(dialog); },
        .take =
            [](void* context, settings::Dialog& dialog, settings::DialogAction action) {
                ShellUpdates& self = of(context);
                // Before its first frame the game has no layer to ask on.
                if (self.scene_.layer == nullptr)
                    return;
                static_cast<void>(self.read());
                static_cast<void>(self.flow_.take_button(dialog, action));
            },
        .keep = [](void* context,
                   const settings::Dialog& dialog) { of(context).follow_ok(dialog); },
        .tick = [](void* context,
                   const game_switch::UpdateScene& scene) { return of(context).tick(scene); },
        .note = [](void* context) { return of(context).flow_.header_note(); },
        .focus_pill =
            [](void* context, bool on) {
                ShellUpdates& self = of(context);
                return self.scene_.layer != nullptr && self.flow_.focus_pill(on);
            },
        .press_pill =
            [](void* context) {
                ShellUpdates& self = of(context);
                if (self.scene_.layer != nullptr)
                    self.flow_.press_pill();
            },
        .entry = [](void* context,
                    game_switch::EntryAction action) { return of(context).entry(action); }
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
        std::cerr << "open-annihilation: update: " << failure.what() << '\n';
        return false;
    }
}

bool ShellUpdates::tick(const game_switch::UpdateScene& scene) {
    scene_ = scene;
    if (scene_.layer == nullptr)
        return closing_;
    // The setup writes that it is done while the menu is up.
    if (scene_.at_menu && !may_check_for_release(*options_, values_) && read_at_ != wall_seconds())
        static_cast<void>(read());
    if (scene_.at_menu)
        record_.read_stored(*options_, values_);
    if (record_.take_snapshot())
        if (const std::optional<int64_t> finished = record_.finished_at())
            game_->keep([&finished](prefs::Values& values) {
                update::write_checked(values, *finished);
            });
    flow_.tick();
    const update::CheckPlace place = player_place(scene_.in_match, scene_.at_menu);
    if (!entry_result_ && record_.automatic_due(values_, place))
        record_.start(*options_, values_, place, false);
    return closing_;
}

game_switch::EntryUpdate ShellUpdates::entry(game_switch::EntryAction action) {
    using game_switch::EntryAction;
    using game_switch::EntryResult;
    using game_switch::EntryUpdate;
    if (action == EntryAction::check) {
        // The player may have just turned the online features on.
        entry_result_.reset();
        if (!read())
            return {EntryResult::failed};
        // A run that will never ask the feed goes on, as Total Annihilation's
        // does: one whose welcome is not recorded, or with no folder to check in.
        if (!may_check_for_release(*options_, values_) ||
            update::read_check_mode(values_) == update::CheckMode::never ||
            !record_.folder(*options_))
            return {EntryResult::current};
        entry_generation_ = record_.checker ? record_.checker->snapshot().generation : 0;
        game_->check();
        if (!record_.checker)
            return {EntryResult::failed};
        entry_began_ = 0;
        entry_result_ = EntryResult::waiting;
    }
    if (entry_result_ == EntryResult::downloading ||
        (entry_result_ == EntryResult::offer && action == EntryAction::update)) {
        EntryUpdate next = flow_.entry_download(action);
        if (next.result == EntryResult::downloading)
            entry_result_ = next.result;
        else
            entry_result_.reset();
        return next;
    }
    if (action == EntryAction::cancel) {
        entry_result_.reset();
        return {EntryResult::cancelled};
    }
    // tick() takes the worker's answer for both the entry and the centre.
    // Neither a saved feed nor an answer from before this request can let
    // the game in. Keep the offered release until Update or Cancel.
    if (record_.held.generation > entry_generation_ && !record_.held.remembered) {
        EntryUpdate next = flow_.entry_answer(record_.held, false);
        if (next.result != EntryResult::waiting) {
            if (next.result == EntryResult::offer)
                entry_result_ = next.result;
            else
                entry_result_.reset();
            return next;
        }
    }
    if (UpdateFlow::entry_timed_out(entry_began_)) {
        if (record_.checker)
            record_.checker->cancel();
        entry_result_.reset();
        return {EntryResult::failed};
    }
    return {EntryResult::waiting};
}

bool ShellUpdates::paint(settings::Dialog& dialog) {
    const auto mode = static_cast<int32_t>(dialog.chosen.update_check);
    const bool moved = std::exchange(dialog.updates.mode, mode) != mode;
    return flow_.paint(dialog) || moved;
}

void ShellUpdates::follow_ok(const settings::Dialog& dialog) {
    static_cast<void>(read());
    if (dialog.chosen.update_check == settings::UpdateCheck::never) {
        if (record_.checker != nullptr)
            record_.checker->cancel();
    } else if (dialog.chosen.update_channel != dialog.opened.update_channel) {
        game_->check();
    }
}

int ShellUpdates::finish() {
    // The game has closed, and its layer with it.
    scene_ = {};
    static_cast<void>(read());
    if (status_ == 0) {
        if (flow_.hand_off_requested())
            flow_.hand_off();
        else if (record_.roll_back_asked)
            flow_.hand_off_roll_back();
    }
    if (status_ == 0 && !flow_.handed_over())
        release_quit_start(*options_);
    return status_;
}

} // namespace oa::app
