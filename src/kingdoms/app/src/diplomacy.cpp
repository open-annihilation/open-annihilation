// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "diplomacy.hpp"

#include "campaign.hpp"
#include "menu_controls.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <sstream>
#include <string_view>

namespace oa::kingdoms::app {
namespace {
namespace gui = ui::gui;
namespace menus = ui::ingame_menus;
using formats::gui::Kind;
using formats::gui::Widget;

/// A check box's resting states: clear and ticked. Greyed is 0.
constexpr int32_t box_clear = 3;
constexpr int32_t box_ticked = 4;

void shift(Widget& w, int32_t dx, int32_t dy) {
    w.x += dx;
    w.y += dy;
    for (auto& child : w.children)
        shift(child, dx, dy);
}
} // namespace

struct DiplomacyScreen::Parts {
    Widget root{};
    std::unique_ptr<WidgetDesk> desk{};
    DiplomacyServices services{};
    gui::WidgetHooks widgets{};
    gui::ToolkitHooks toolkit{};
    ui::frontend::screens::ScreenHooks screen{};
    ui::frontend::screens::ScreenMenuState state{};
    ui::frontend::DialogHooks dialogs{};

    menus::Diplomacy& record() {
        return *reinterpret_cast<menus::Diplomacy*>(&desk->window(desk->root()));
    }
};

DiplomacyScreen::~DiplomacyScreen() = default;

std::unique_ptr<DiplomacyScreen> DiplomacyScreen::open(
    const AssetStore& store,
    int32_t width,
    int32_t height,
    int32_t play_width,
    const KingdomsGame& game,
    const ui::console::ConsoleDialog& console,
    const DiplomacyServices& services,
    std::string& problem
) {
    std::unique_ptr<DiplomacyScreen> screen(new DiplomacyScreen());
    screen->parts_ = std::make_unique<Parts>();
    auto& p = *screen->parts_;
    if (problem = read_panel(store, "diplomacy", p.root); !problem.empty())
        return {};
    // The dialog opens in the middle of the play area.
    shift(
        p.root, (play_width - p.root.width) / 2 - p.root.x, (height - p.root.height) / 2 - p.root.y
    );
    p.services = services;
    p.desk = std::make_unique<WidgetDesk>(
        p.root, width, height, static_cast<uint32_t>(sizeof(menus::Diplomacy))
    );
    p.desk->resolve_outside(&p, [](void* context, oa_ref32 ref) -> uint8_t* {
        auto& parts = *static_cast<Parts*>(context);
        return reinterpret_cast<uint8_t*>(&parts.services.info(parts.services.context, ref));
    });
    const auto records = p.desk->records();
    p.toolkit = records.hooks;
    p.widgets.store = records.store;
    p.widgets.toolkit = &p.toolkit;
    p.widgets.desktop = records.desktop;
    p.screen.context = &p;
    p.screen.text_lock = [](void*) -> oa_ref32 { return 0; };
    p.screen.text_acquire = [](void*, oa_ref32) {};
    p.screen.text_release = [](void*, oa_ref32) {};
    p.screen.set_caption = [](void* context, KingdomsWindow& w, const char* text, int32_t flags) {
        const auto records = static_cast<Parts*>(context)->desk->records();
        gui::gui_set_state_text(records, w, w.state_index, text, flags);
    };
    menus::AllianceHooks alliances{};
    alliances.context = &p;
    alliances.info = [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo& {
        const auto& s = static_cast<Parts*>(context)->services;
        return s.info(s.context, ref);
    };
    alliances.frame_id =
        [](void* context, const char* file, const char* sequence, int32_t frame, int32_t flags) {
            return static_cast<Parts*>(context)->desk->picture(file, sequence, frame, flags);
        };
    menus::ui_bind_alliance_toggles(p.record(), game, console, records, p.screen, alliances);
    p.desk->apply();
    return screen;
}

std::string
DiplomacyScreen::draw(AssetStore& store, present::surface::Frame& frame, PictureCache& cache) {
    auto& p = *parts_;
    if (auto problem = draw_panel(store, p.root, frame, cache); !problem.empty())
        return problem;
    Widget shown = p.root;
    shown.children.clear();
    WidgetDesk::flatten(shown, p.root);
    return draw_controls(store, shown, frame, cache).problem;
}

std::string DiplomacyScreen::press(
    int32_t x, int32_t y, KingdomsGame& game, ui::console::ConsoleDialog& console
) {
    auto& p = *parts_;
    const auto ref = p.desk->control_at(x, y);
    auto* item = ref ? p.desk->widget(ref) : nullptr;
    if (!item || ref == p.desk->root())
        return {};
    auto& w = p.desk->window(ref);
    const auto records = p.desk->records();
    const gui::ToolkitAccess access(records.store, records.hooks, records.desktop);
    if (item->kind == Kind::check_box) {
        if (w.state_index == box_clear || w.state_index == box_ticked)
            gui::toolkit_ops::window_set_state(
                &w, w.state_index == box_clear ? box_ticked : box_clear, access
            );
    } else if (item->kind == Kind::button) {
        run_button(ref, game, console);
    } else {
        return {};
    }
    p.desk->apply();
    return item->name.text;
}

void DiplomacyScreen::run_button(
    oa_ref32 button, KingdomsGame& game, ui::console::ConsoleDialog& console
) {
    auto& p = *parts_;
    menus::ActionHooks hooks{&p, p.widgets, p.screen, p.state, p.dialogs};
    hooks.share_units = [](void* context, uint8_t seat) {
        const auto& s = static_cast<Parts*>(context)->services;
        s.share_units(s.context, seat);
    };
    hooks.share_map = [](void* context, uint8_t seat, bool enabled) {
        const auto& s = static_cast<Parts*>(context)->services;
        s.share_map(s.context, seat, enabled);
    };
    menus::ui_handle_diplomacy_buttons(
        p.record(), {gui::toolkit_rules::activated_code, button}, game, console, hooks
    );
}

std::string DiplomacyScreen::escape(KingdomsGame& game, ui::console::ConsoleDialog& console) {
    auto& p = *parts_;
    for (const auto& child : p.root.children) {
        if (child.kind != Kind::button || !same_name(child.name.text, p.root.escape_key))
            continue;
        const auto button =
            p.desk->control_at(child.x + child.width / 2, child.y + child.height / 2);
        if (!button || p.desk->widget(button) != &child)
            return {};
        run_button(button, game, console);
        p.desk->apply();
        return child.name.text;
    }
    return {};
}

bool DiplomacyScreen::closed() {
    return parts_->record().dialog.help.window.close != 0;
}

std::string DiplomacyScreen::describe() const {
    const auto& root = parts_->root;
    std::ostringstream line;
    line << "Diplomacy at " << root.x << ',' << root.y << ':';
    for (const auto& button : root.children)
        if (button.kind == Kind::button)
            line << ' ' << button.name.text << '@' << button.x + button.width / 2 << ','
                 << button.y + button.height / 2;
    for (const auto& row : root.children) {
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
    return line.str();
}

} // namespace oa::kingdoms::app
