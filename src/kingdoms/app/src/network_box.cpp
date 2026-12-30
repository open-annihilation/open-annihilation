// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "network_box.hpp"

#include "battle_message.hpp"
#include "campaign.hpp"
#include "game_sound.hpp"
#include "widget_shift.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <sstream>
#include <stdexcept>
#include <utility>

namespace oa::kingdoms::app {
namespace {
namespace gui = ui::gui;
namespace menus = ui::ingame_menus;
using formats::gui::Kind;
using formats::gui::Widget;

/// A check box's resting states: clear and ticked. Greyed is 0.
constexpr int32_t box_clear = 3;
constexpr int32_t box_ticked = 4;
} // namespace

void centre_in_battlefield(Widget& root, int32_t width, int32_t height) {
    KingdomsWindow window{};
    window.width = root.width;
    window.height = root.height;
    ui::frontend::profiles::WindowHooks place{};
    place.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
        w.left = x;
        w.top = y;
    };
    ui::frontend::profiles::ui_center_in_play_area(window, {width, height}, place);
    shift_widget(root, window.left - root.x, window.top - root.y);
}

std::string read_network_box(
    const AssetStore& store, const char* file, int32_t width, int32_t height, Widget& root
) {
    if (auto problem = read_panel(store, file, root); !problem.empty())
        return problem;
    gui::panel::word_captions(root, [](const char* id) {
        return ui::language::wording(nullptr, id);
    });
    centre_in_battlefield(root, width, height);
    return {};
}

struct NetworkBox::Message {
    BattleMessage box;
    bool asks{};
};

NetworkBox::NetworkBox(std::string_view title, const PlayerInfoSource& players)
    : title_(title), players_(players) {
}

NetworkBox::~NetworkBox() = default;

void NetworkBox::answered(int32_t) {
}

std::string NetworkBox::load(
    const AssetStore& store, const char* file, int32_t width, int32_t height, uint32_t record_bytes
) {
    if (auto problem = read_network_box(store, file, width, height, root_); !problem.empty())
        return problem;
    store_ = &store;
    width_ = width;
    height_ = height;
    desk_ = std::make_unique<WidgetDesk>(root_, width, height, record_bytes);
    desk_->resolve_outside(this, [](void* context, oa_ref32 ref) -> uint8_t* {
        const auto& players = static_cast<NetworkBox*>(context)->players_;
        return reinterpret_cast<uint8_t*>(&players.info(players.context, ref));
    });
    const auto records = desk_->records();
    toolkit_ = records.hooks;
    widgets_.store = records.store;
    widgets_.toolkit = &toolkit_;
    widgets_.desktop = records.desktop;
    screen_.context = this;
    screen_.text_lock = [](void*) -> oa_ref32 { return 0; };
    screen_.text_acquire = [](void*, oa_ref32) {};
    screen_.text_release = [](void*, oa_ref32) {};
    // The rows fill in players' names alone. The widest are wider than their cells.
    screen_.set_caption = [](void* context, KingdomsWindow& w, const char* text, int32_t flags) {
        const auto desk = static_cast<NetworkBox*>(context)->desk_->records();
        gui::gui_set_state_text(
            desk, w, w.state_index, text, flags | ui::text::fonts::caption_whole
        );
    };
    dialogs_.context = this;
    dialogs_.lookup = [](void*, const char* id) { return ui::language::wording(nullptr, id); };
    // A message is a screen of its own. The routine that opens it supplies its words.
    dialogs_.prepare_box = [](void*, ui::frontend::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
    dialogs_.fill_box = [](void* context,
                           ui::frontend::KingdomsMesgBox*,
                           const char* text,
                           int32_t kind,
                           void (*on_result)(int32_t)) {
        static_cast<NetworkBox*>(context)->show_message(text, kind, on_result != nullptr);
    };
    return {};
}

menus::AllianceHooks NetworkBox::row_hooks() {
    menus::AllianceHooks rows{};
    rows.context = this;
    rows.info = [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo& {
        const auto& players = static_cast<NetworkBox*>(context)->players_;
        return players.info(players.context, ref);
    };
    rows.frame_id =
        [](void* context, const char* file, const char* sequence, int32_t frame, int32_t flags) {
            return static_cast<NetworkBox*>(context)->desk_->picture(file, sequence, frame, flags);
        };
    return rows;
}

menus::ActionHooks NetworkBox::action_hooks(void* context) {
    return {context, widgets_, screen_, state_, dialogs_};
}

std::string NetworkBox::draw(
    AssetStore& store, present::surface::Frame& frame, PictureCache& cache, const Dim& dim
) {
    if (messages_.empty())
        dim();
    if (auto problem = draw_box(store, frame, cache); !problem.empty())
        return problem;
    for (const auto& message : messages_) {
        if (message == messages_.back())
            dim();
        if (auto problem = message->box.draw(store, frame, cache); !problem.empty())
            return problem;
    }
    return {};
}

std::string
NetworkBox::draw_box(AssetStore& store, present::surface::Frame& frame, PictureCache& cache) {
    if (auto problem = draw_panel(store, root_, frame, cache); !problem.empty())
        return problem;
    Widget shown = root_;
    shown.children.clear();
    WidgetDesk::flatten(shown, root_);
    for (auto& line : shown.children)
        if (same_name(line.name.text, "HelpText") && line.state >= 0 &&
            static_cast<size_t>(line.state) < line.texts.size())
            set_hover_text(line.texts[static_cast<size_t>(line.state)], help_);
    return draw_controls(store, shown, frame, cache).problem;
}

void NetworkBox::show_message(const char* text, int32_t kind, bool asks) {
    auto beneath = sounds_named(root_);
    beneath.insert(beneath.end(), beneath_.begin(), beneath_.end());
    std::unique_ptr<Message> message(new Message{
        .box{*store_, text, kind, width_, height_, sound_, std::move(beneath)}, .asks = asks
    });
    help_.clear();
    (void)message->box.take({MenuEvent::Kind::move, pointer_x_, pointer_y_});
    messages_.push_back(std::move(message));
}

std::string NetworkBox::answer(const MenuEvent& event) {
    auto& front = *messages_.back();
    const auto choice = front.box.take(event);
    if (!choice)
        return {};
    const bool asks = front.asks;
    messages_.pop_back();
    if (asks)
        answered(*choice);
    desk_->apply();
    return std::string(BattleMessage::button_name(*choice));
}

bool NetworkBox::follow_players() {
    const auto open = messages_.size();
    check_players();
    if (messages_.size() == open)
        return false;
    desk_->apply();
    return true;
}

void NetworkBox::sound_through(GameSound* sound, std::vector<std::string> beneath) {
    sound_ = sound;
    beneath_ = std::move(beneath);
}

std::string NetworkBox::take(const MenuEvent& event) {
    if (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
        event.kind == MenuEvent::Kind::release) {
        pointer_x_ = event.x;
        pointer_y_ = event.y;
    }
    if (!messages_.empty())
        return answer(event);
    if (event.kind == MenuEvent::Kind::press)
        return press(event.x, event.y);
    if (event.kind == MenuEvent::Kind::move)
        help_ = help_here();
    if (event.kind == MenuEvent::Kind::key && !event.repeat) {
        if (event.key == menu_keys::escape)
            return press_named(root_.escape_key);
        if (event.key == menu_keys::enter)
            return press_named(root_.enter_key);
    }
    return {};
}

std::string NetworkBox::help_here() {
    const auto ref = desk_->control_at(pointer_x_, pointer_y_);
    // The screen's own help text names the buttons for Enter and Escape.
    if (!ref || ref == desk_->root())
        return {};
    const char* words = ui::language::wording(nullptr, desk_->widget(ref)->help.text.text.c_str());
    return words ? cross_platform_caption(words) : std::string{};
}

std::string NetworkBox::press(int32_t x, int32_t y) {
    const auto ref = desk_->control_at(x, y);
    const auto* item = ref ? desk_->widget(ref) : nullptr;
    if (!item || ref == desk_->root())
        return {};
    auto& w = desk_->window(ref);
    const auto records = desk_->records();
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    if (item->kind == Kind::check_box) {
        if (w.state_index == box_clear || w.state_index == box_ticked)
            gui::toolkit_ops::window_set_state(
                &w, w.state_index == box_clear ? box_ticked : box_clear, access
            );
    } else if (item->kind == Kind::button) {
        if (sound_)
            sound_->press(*item);
        run_button(ref);
    } else {
        return {};
    }
    desk_->apply();
    return item->name.text;
}

std::string NetworkBox::press_named(const std::string& name) {
    for (const auto& child : root_.children) {
        if (child.kind != Kind::button || name.empty() || !same_name(child.name.text, name))
            continue;
        const auto button =
            desk_->control_at(child.x + child.width / 2, child.y + child.height / 2);
        if (!button || desk_->widget(button) != &child)
            return {};
        run_button(button);
        if (sound_ && (!closed() || outlasts_box(beneath_, press_sound(child))))
            sound_->press(child);
        desk_->apply();
        return child.name.text;
    }
    return {};
}

bool NetworkBox::closed() {
    return desk_->window(desk_->root()).close != 0;
}

std::string NetworkBox::describe() const {
    std::ostringstream line;
    line << title_ << " at " << root_.x << ',' << root_.y << ':';
    for (const auto& button : root_.children)
        if (button.kind == Kind::button)
            line << ' ' << button.name.text << '@' << button.x + button.width / 2 << ','
                 << button.y + button.height / 2;
    for (const auto& row : root_.children) {
        if (row.kind != Kind::group_box || row.name.text.size() != 1 || !row.enabled)
            continue;
        line << " [" << row.name.text;
        for (const auto& child : row.children) {
            if (child.kind == Kind::check_box)
                line << ' ' << child.name.text << '@' << child.x + child.width / 2 << ','
                     << child.y + child.height / 2 << '=' << child.state;
            if (child.name.text == "PlayerName" && child.state >= 0 &&
                static_cast<size_t>(child.state) < child.texts.size())
                line << ' ' << child.texts[static_cast<size_t>(child.state)].text.text;
        }
        line << ']';
    }
    if (!help_.empty())
        line << " help \"" << help_ << '"';
    if (messages_.empty())
        return line.str();
    const auto& front = *messages_.back();
    front.box.describe(line, front.asks ? "asks" : "says");
    return line.str();
}

} // namespace oa::kingdoms::app
