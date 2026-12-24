// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "control_box.hpp"

#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"

#include <stdexcept>
#include <string_view>

namespace oa::kingdoms::app {
namespace menus = ui::ingame_menus;
namespace dialogs = ui::screens_dialogs;

struct ControlScreen::Question {
    dialogs::Display display{};
    dialogs::Screen screen{display};
    std::unique_ptr<MenuInput> input{};
};

ControlScreen::ControlScreen(
    const AssetStore& store,
    int32_t width,
    int32_t height,
    netgame::records::Session& session,
    const PlayerInfoSource& players
)
    : NetworkBox("Control", players), store_(store), width_(width), height_(height),
      session_(session) {
}

ControlScreen::~ControlScreen() = default;

std::unique_ptr<ControlScreen> ControlScreen::open(
    const AssetStore& store,
    int32_t width,
    int32_t height,
    netgame::records::Session& session,
    const PlayerInfoSource& players,
    std::string& problem
) {
    std::unique_ptr<ControlScreen> box(new ControlScreen(store, width, height, session, players));
    problem = box->load(
        store,
        "multiplayercontrol",
        width,
        height,
        static_cast<uint32_t>(sizeof(menus::ControlDialog))
    );
    if (!problem.empty())
        return {};
    auto& hooks = box->dialogs_;
    hooks.context = box.get();
    hooks.lookup = [](void*, const char* id) { return ui::language::wording(nullptr, id); };
    hooks.find_window = [](void* context, const char* name, const char*) -> KingdomsWindow* {
        auto& self = *static_cast<ControlScreen*>(context);
        return name == std::string_view("MultiPlayerControl")
                   ? &self.record<menus::ControlDialog>().dialog.help.window
                   : nullptr;
    };
    // The question is a screen of its own. The routine supplies its words.
    hooks.prepare_box = [](void*, ui::frontend::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
    hooks.fill_box = [](void* context,
                        ui::frontend::KingdomsMesgBox*,
                        const char* text,
                        int32_t,
                        void (*)(int32_t)) { static_cast<ControlScreen*>(context)->ask(text); };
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
    // take() reads the answer from the question's own screen.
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

void ControlScreen::ask(const char* text) {
    constexpr int32_t in_battle = 3;
    question_ = std::make_unique<Question>();
    dialogs::Request request{"yesno", text, ui::language::active_word()};
    request.phase = in_battle;
    if (auto problem = question_->screen.open(store_, request, width_, height_); !problem.empty())
        throw std::runtime_error(problem);
    question_->input = std::make_unique<MenuInput>(question_->screen);
    (void)question_->input->handle({MenuEvent::Kind::move, pointer_x_, pointer_y_});
}

std::string ControlScreen::take(const MenuEvent& event) {
    if (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
        event.kind == MenuEvent::Kind::release) {
        pointer_x_ = event.x;
        pointer_y_ = event.y;
    }
    if (!question_)
        return NetworkBox::take(event);
    if (event.right)
        return {};
    (void)question_->input->handle(event);
    if (!question_->input->closed())
        return {};
    constexpr int32_t yes = 4;
    const int32_t choice = question_->screen.choice;
    question_.reset();
    netgame::records::RejectHooks hooks{};
    hooks.context = this;
    hooks.open_control_or_reject = [](void* context) {
        static_cast<ControlScreen*>(context)->ask_next();
    };
    netgame::records::net_confirm_reject_code_9(session_, 1, queue_.selected, choice, hooks);
    desk_->apply();
    return choice == yes ? "Yes" : "No";
}

std::string ControlScreen::draw(
    AssetStore& store, present::surface::Frame& frame, PictureCache& cache, const Dim& dim
) {
    if (!question_)
        return NetworkBox::draw(store, frame, cache, dim);
    if (auto problem = draw_box(store, frame, cache); !problem.empty())
        return problem;
    dim();
    auto shown = question_->screen.root;
    const auto& input = *question_->input;
    for (size_t index = 0; index < shown.children.size(); ++index)
        shown.children[index].state = input.state(index);
    input.apply_help(shown, input.help_text());
    if (auto problem = draw_panel(store, shown, frame, cache); !problem.empty())
        return problem;
    return draw_controls(store, shown, frame, cache).problem;
}

std::string ControlScreen::describe() const {
    auto line = NetworkBox::describe();
    if (!question_)
        return line;
    for (const auto& child : question_->screen.root.children) {
        if (child.kind == formats::gui::Kind::button)
            line += ' ' + child.name.text + '@' + std::to_string(child.x + child.width / 2) + ',' +
                    std::to_string(child.y + child.height / 2);
        else if (
            child.name.text == "Message" && child.state >= 0 &&
            static_cast<size_t>(child.state) < child.texts.size()
        )
            line += " asks \"" + child.texts[static_cast<size_t>(child.state)].text.text + '"';
    }
    return line;
}

} // namespace oa::kingdoms::app
