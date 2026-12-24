// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "control_box.hpp"

#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"

#include <string_view>

namespace oa::kingdoms::app {
namespace menus = ui::ingame_menus;

std::unique_ptr<ControlScreen> ControlScreen::open(
    const AssetStore& store,
    int32_t width,
    int32_t height,
    netgame::records::Session& session,
    const PlayerInfoSource& players,
    std::string& problem
) {
    std::unique_ptr<ControlScreen> box(new ControlScreen(session, players));
    problem = box->load(
        store,
        "multiplayercontrol",
        width,
        height,
        static_cast<uint32_t>(sizeof(menus::ControlDialog))
    );
    if (!problem.empty())
        return {};
    box->dialogs_.find_window =
        [](void* context, const char* name, const char*) -> KingdomsWindow* {
        auto& self = static_cast<ControlScreen&>(*static_cast<NetworkBox*>(context));
        return name == std::string_view("MultiPlayerControl")
                   ? &self.record<menus::ControlDialog>().dialog.help.window
                   : nullptr;
    };
    box->desk_->on_notice(
        box.get(), [](void* context, oa_ref32, const ui::gui::WindowNotify& note) {
            static_cast<ControlScreen*>(context)->activate(
                {static_cast<uint32_t>(note.code), note.source}
            );
        }
    );
    menus::ui_bind_watcher_row(
        box->record<menus::ControlDialog>(),
        session.game,
        box->queue_,
        box->desk_->records(),
        box->screen_,
        box->row_hooks()
    );
    box->desk_->apply();
    return box;
}

void ControlScreen::run_button(oa_ref32 button) {
    activate({ui::gui::toolkit_rules::activated_code, button});
}

void ControlScreen::activate(menus::Click click) {
    auto hooks = action_hooks(this);
    // answered() takes the answer, from the question's own screen.
    hooks.reject_answer = [](int32_t) {};
    ui::screens_multiplayer::ui_cancel_watch(
        record<menus::ControlDialog>(), click, session_, queue_, hooks
    );
}

void ControlScreen::ask_next() {
    auto hooks = action_hooks(this);
    hooks.reject_answer = [](int32_t) {};
    menus::ui_open_control_or_reject(queue_, session_.game, hooks);
}

void ControlScreen::check_players() {
    menus::ui_reset_control_for_players(
        record<menus::ControlDialog>(),
        session_.game,
        queue_,
        desk_->records(),
        screen_,
        row_hooks(),
        dialogs_
    );
}

void ControlScreen::answered(int32_t choice) {
    netgame::records::RejectHooks hooks{};
    hooks.context = this;
    hooks.open_control_or_reject = [](void* context) {
        static_cast<ControlScreen*>(context)->ask_next();
    };
    netgame::records::net_confirm_reject_code_9(session_, 1, queue_.selected, choice, hooks);
}

} // namespace oa::kingdoms::app
