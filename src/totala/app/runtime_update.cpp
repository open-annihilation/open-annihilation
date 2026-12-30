// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's part in a new release: this runtime as the game the
// update flow stands in, and its check for a release. The first settled main
// menu of a run starts it, and another starts an hour after that one began,
// wherever the player is. A result is shown on the main menu, never over a
// match. The feed an earlier check stored is read again at the first menu,
// so a release out, or one already downloaded, is known without a request.
#include "oa/app/runtime.hpp"

#include "oa/app/update/choices.hpp"
#include "oa/app/update/page.hpp"
#include "oa/app/update/start_count.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "update_state.hpp"

#include <exception>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace oa::app {

/// This runtime, as the flow of a new release sees it.
class Runtime::UpdateState::Game final : public UpdateGame {
  public:

    explicit Game(Runtime& runtime) : runtime_(runtime) {}

    [[nodiscard]] const Options& options() const override { return runtime_.options_; }

    [[nodiscard]] oa::platform::preferences::Values& values() override {
        return runtime_.preference_values_;
    }

    void keep(const std::function<void(oa::platform::preferences::Values&)>& change) override {
        change(runtime_.preference_values_);
        runtime_.preferences_dirty_ = true;
        try {
            runtime_.flush_preferences();
        } catch (const std::exception& failure) {
            std::cerr << "open-annihilation: update: " << failure.what() << '\n';
        }
    }

    void replace(oa::platform::preferences::Values values) override {
        const std::filesystem::path live = preferences_file();
        oa::platform::preferences::save(
            live.empty() ? oa::platform::preferences::default_file() : live, values
        );
        runtime_.preference_values_ = std::move(values);
        runtime_.preferences_dirty_ = false;
    }

    [[nodiscard]] std::filesystem::path preferences_file() const override {
        const auto& named = runtime_.options_.preferences_file;
        return named && !named->empty() ? *named : runtime_.preference_path_;
    }

    [[nodiscard]] std::string_view language() const override {
        return runtime_.shown_language().tag;
    }

    [[nodiscard]] std::string_view reported_name() const override { return "ta"; }

    [[nodiscard]] OaLayer& layer() override { return runtime_.oa_layer(); }

    [[nodiscard]] oa::ui::oa_layer::GameScreen main_menu() const override {
        return Screen::main_menu;
    }

    [[nodiscard]] bool in_match() const override {
        return runtime_.match_ != nullptr || runtime_.screen_ == Screen::match;
    }

    [[nodiscard]] bool menu_reached() const override {
        return runtime_.screen_ == Screen::main_menu && !runtime_.frame_owned_by_package() &&
               runtime_.state_.state == frontend::state_id::main_menu;
    }

    [[nodiscard]] bool at_menu() const override {
        return menu_reached() && runtime_.state_.pending_signal != frontend::signal_id::multiplayer;
    }

    // An entry into an expansion asks about the check itself.
    [[nodiscard]] bool asks_itself() const override {
        return runtime_.expansion_entry_holds_check();
    }

    [[nodiscard]] bool menu_settled() override { return runtime_.update_menu_settled(); }

    void check() override { runtime_.start_update_check(true); }

    void quit(int status, bool roll_back) override {
        runtime_.roll_back_requested_ = runtime_.roll_back_requested_ || roll_back;
        runtime_.quit_requested_ = true;
        runtime_.exit_status_ = status;
    }

    [[nodiscard]] bool opens_pages() const override { return web_address_available(); }

    void open_page(const std::string& address) override { runtime_.open_web_link(address); }

    void open_folder(const std::filesystem::path& folder) override {
        std::ignore = runtime_.open_player_folder(folder);
    }

  private:

    Runtime& runtime_;
};

void Runtime::destroy_update_state(UpdateState* state) noexcept {
    delete state;
}

UpdateFlow& Runtime::update_flow() {
    if (update_ == nullptr)
        update_.reset(new UpdateState());
    if (update_->game == nullptr) {
        update_->game = std::make_unique<UpdateState::Game>(*this);
        update_->flow.stand_in(*update_->game);
    }
    return update_->flow;
}

void Runtime::cancel_update_check() noexcept {
    if (update_ != nullptr && update_->checker != nullptr)
        update_->checker->cancel();
}

const update::CheckSnapshot& Runtime::update_snapshot() const {
    if (update_ == nullptr) {
        static const update::CheckSnapshot empty;
        return empty;
    }
    return update_->held;
}

bool Runtime::update_menu_settled() {
    return screen_ == Screen::main_menu && !frame_owned_by_package() &&
           state_.state == frontend::state_id::main_menu &&
           state_.pending_signal != frontend::signal_id::multiplayer &&
           oa::ui::frontend_dialogs::dialog_count() == 0 && engine_settings_dialog() == nullptr;
}

bool Runtime::start_update_download() {
    return update_flow().start_download();
}

void Runtime::open_release_page() {
    update_flow().open_release_page();
}

update::Centre Runtime::update_centre() {
    return update_flow().centre_now();
}

void Runtime::take_update_action(update::Act action) {
    update_flow().take_action(action);
}

std::string Runtime::update_header_note() {
    return update_flow().header_note();
}

bool Runtime::take_update_button(
    oa::ui::engine_settings::Dialog& dialog, oa::ui::engine_settings::DialogAction action
) {
    return update_flow().take_button(dialog, action);
}

bool Runtime::apply_update_download(oa::ui::engine_settings::Dialog& dialog) {
    return update_flow().paint(dialog);
}

void Runtime::open_update_pill_from_order() {
    if (oa_layer_ != nullptr)
        update_flow().press_pill();
}

bool Runtime::hand_off_requested() const {
    return update_ != nullptr && update_->flow.stands() && update_->flow.hand_off_requested();
}

void Runtime::hand_off_update() {
    update_flow().hand_off();
}

void Runtime::hand_off_roll_back() {
    update_flow().hand_off_roll_back();
}

Runtime::AskedUpdate Runtime::asked_update() {
    // These runs will not check, welcome or not. The entry goes on in the
    // same pass instead of waiting for a menu that may never settle.
    if (!options_.update_feed.has_value() && (options_.unattended || options_.headless_check))
        return AskedUpdate::pass;
    if (update::read_check_mode(preference_values_) == update::CheckMode::never)
        return AskedUpdate::pass;
    std::ignore = update_flow();
    if (!update_->folder(options_))
        return AskedUpdate::pass;
    const bool preference_done = oa::ui::first_run::welcome_done(preference_values_);
    const bool welcome_blocks = first_run_blocks_language_notice();
    // A named preferences file, a headless check or a remote run hides the
    // welcome without recording it done, so an asked check never starts.
    if (!preference_done && !welcome_blocks)
        return AskedUpdate::pass;
    if (match_ != nullptr || screen_ == Screen::match)
        return AskedUpdate::later;
    if (!preference_done || welcome_blocks)
        return AskedUpdate::later;
    return AskedUpdate::run;
}

void Runtime::start_update_check(bool asked) {
    // An asked check that has to wait, or that will not run, leaves the
    // worker as it is. The caller waits, or goes on.
    if (asked && asked_update() != AskedUpdate::run)
        return;
    if (first_run_blocks_language_notice())
        return;
    std::ignore = update_flow();
    const bool in_match = match_ != nullptr || screen_ == Screen::match;
    update_->start(
        options_, preference_values_, player_place(in_match, screen_ == Screen::main_menu), asked
    );
}

void Runtime::tick_update_check(bool start_automatic) {
    UpdateFlow& flow = update_flow();
    // The first menu reads the feed an earlier check stored, once, with no
    // request: a release out is offered again (Later asks at the next
    // start), and a package already downloaded is found. Never reads nothing.
    if (screen_ == Screen::main_menu)
        update_->read_stored(options_, preference_values_);
    flow.follow_check();
    flow.tick();
    const bool in_match = match_ != nullptr || screen_ == Screen::match;
    const update::CheckPlace place = player_place(in_match, screen_ == Screen::main_menu);
    // An entry that must not wait reads the stored result above and leaves
    // the automatic check for a later tick, so this pass does not dial out.
    if (start_automatic && update_->automatic_due(preference_values_, place))
        start_update_check(false);
}

bool Runtime::update_menu_ready() {
    return update_ != nullptr && update_menu_settled() && update_->menu_ready();
}

bool Runtime::report_update_handoff() {
    // A run that ends here ended through the game's own exit, not a crash.
    // A start the player quit before the main menu takes back its count, so
    // only a crash or an error that stops the game counts towards a roll back.
    if (exit_status_ == 0 && (update_ == nullptr || !update_->flow.handed_over()))
        release_quit_start(options_);
    return update_ == nullptr || !update_->flow.stands() || update_->flow.report_hand_off();
}

bool Runtime::report_roll_back_handoff() {
    if (!options_.check_update_roll_back || options_.roll_back_case != "settings")
        return true;
    return update_flow().report_roll_back();
}

} // namespace oa::app
