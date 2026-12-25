// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "unit_info_box.hpp"

#include "menu_controls.hpp"
#include "network_box.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"

#include <ostream>
#include <stdexcept>
#include <utility>

namespace oa::kingdoms::app {
namespace gui = ui::gui;
using formats::gui::Kind;
using formats::gui::Widget;

Widget UnitInfoBox::read(const AssetStore& store, int32_t width, int32_t height) {
    Widget root;
    if (auto problem = read_network_box(store, "unitinfo", width, height, root); !problem.empty())
        throw std::runtime_error(problem);
    return root;
}

UnitInfoBox::UnitInfoBox(
    const AssetStore& store,
    int32_t width,
    int32_t height,
    GameSound* sound,
    std::vector<std::string> beneath
)
    : root_(read(store, width, height)),
      desk_(root_, width, height, sizeof(ui::hud::UnitInfoDialog)),
      input_(root_, nullptr, nullptr, sound, false, true) {
    input_.stand_over(std::move(beneath));
}

ui::hud::UnitInfoDialog& UnitInfoBox::dialog() {
    return *reinterpret_cast<ui::hud::UnitInfoDialog*>(&desk_.window(desk_.root()));
}

void UnitInfoBox::write(KingdomsWindow& control, const char* text, int32_t style) {
    gui::gui_set_state_text(records(), control, control.state_index, text, style);
}

void UnitInfoBox::show_picture(
    KingdomsWindow& control, const char* file, const char* sequence, int32_t frame, int32_t mode
) {
    const auto desk = records();
    gui::toolkit_ops::window_set_state_image(
        &control,
        control.state_index,
        desk_.picture(file, sequence, frame, mode),
        gui::ToolkitAccess(desk.store, desk.hooks, desk.desktop)
    );
}

bool UnitInfoBox::take(const MenuEvent& event) {
    (void)input_.battle_menu_input(event);
    const auto pressed = input_.take_setup_child();
    if (!pressed)
        return false;
    auto& box = dialog();
    const auto desk = records();
    const auto& name = root_.children.at(*pressed).name.text;
    const auto* button = gui::window_named(desk, box.base.help.window, name.c_str(), nullptr);
    ui::hud::CardHooks hooks{};
    hooks.store = desk.store;
    hooks.toolkit = desk.hooks;
    ui::hud::ui_hud_close_unit_info(
        box, {gui::toolkit_rules::activated_code, desk_.reference(button)}, hooks
    );
    return box.base.help.window.close != 0;
}

std::string
UnitInfoBox::draw(AssetStore& store, present::surface::Frame& frame, PictureCache& cache) const {
    auto filled = root_;
    for (size_t index = 0; index < filled.children.size(); ++index)
        filled.children[index].state = input_.state(index);
    input_.apply_help(filled, input_.help_text());
    if (auto problem = draw_panel(store, filled, frame, cache); !problem.empty())
        return problem;
    auto shown = filled;
    shown.children.clear();
    WidgetDesk::flatten(shown, filled);
    return draw_controls(store, shown, frame, cache).problem;
}

void UnitInfoBox::describe(std::ostream& line) const {
    line << root_.x << ',' << root_.y << ':';
    for (const auto& child : root_.children) {
        if (child.kind == Kind::button)
            line << ' ' << child.name.text << '@' << child.x + child.width / 2 << ','
                 << child.y + child.height / 2;
        const auto state = static_cast<size_t>(child.state);
        if (child.name.text == "UnitImage" && state < child.frames.size() &&
            !child.frames[state].sequence.text.empty())
            line << " picture " << child.frames[state].sequence.text;
        for (const auto* figure : {"MaxVelocity", "Acceleration", "TurnRate"})
            if (child.name.text == figure && state < child.texts.size())
                line << ' ' << figure << " \"" << child.texts[state].text.text << '"';
    }
}

} // namespace oa::kingdoms::app
