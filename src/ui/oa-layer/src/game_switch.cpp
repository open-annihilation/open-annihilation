// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "game_switch.hpp"

#include "oa/platform/system.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/theme.hpp"

#include <iostream>
#include <string>
#include <variant>

namespace oa::ui::oa_layer {

void draw_game_switch(
    const kit::Canvas& canvas,
    const kit::Rect& face,
    kit::OaButtonState state,
    std::string_view name
) {
    const auto fill = state == kit::OaButtonState::pressed   ? kit::colour::accent_held
                      : state == kit::OaButtonState::hovered ? kit::colour::accent_light
                                                             : kit::colour::accent;
    kit::fill_round_rect(canvas, face, face.width / 2, fill);
    if (!name.empty())
        kit::box_text(
            canvas, kit::FontRole::regular, name, face, kit::Align::centre, kit::colour::on_accent
        );
}

bool layer_notes_requested() {
    const auto value = oa::platform::environment_value("OA_NOTE_LIBRARY");
    return value.has_value() && !value->empty() && value->front() != '0';
}

void note_library_tabs(const kit::DisplayList& list, const library::Library& model) {
    if (!layer_notes_requested())
        return;
    bool packages = false;
    for (const kit::Control& control : list.controls)
        packages =
            packages || control.name == "library.tab.mods" || control.name == "library.tab.maps";
    if (!packages)
        return;
    std::string tabs;
    for (const kit::Control& control : list.controls) {
        if (!control.name.starts_with("library.tab."))
            continue;
        if (!tabs.empty())
            tabs.push_back(' ');
        tabs += control.name;
    }
    std::cout << "Library " << tabs << '\n';
    std::string mods;
    for (const library::Installed& row : model.inputs.installed) {
        if (row.kind != library::Kind::mod)
            continue;
        if (!mods.empty())
            mods.push_back(' ');
        mods += row.key;
    }
    std::string maps;
    for (const library::InstalledMaps& pack : model.inputs.map_packs) {
        if (pack.key.empty())
            continue;
        if (!maps.empty())
            maps.push_back(' ');
        maps += pack.key;
    }
    std::cout << "Library mods " << mods << '\n';
    std::cout << "Library maps " << maps << '\n';
}

void note_dialog_place(
    std::string_view name,
    const kit::Viewport& canvas,
    const kit::Rect& place,
    const kit::DisplayList& list
) {
    if (!layer_notes_requested())
        return;
    std::cout << "Dialog " << name << ' ' << canvas.width << 'x' << canvas.height << " scale "
              << canvas.scale_percent << " at " << place.x << ' ' << place.y << ' ' << place.width
              << ' ' << place.height << '\n';
    for (const kit::Control& control : list.controls) {
        const kit::Rect at = kit::to_canvas(control.rect, canvas.scale_percent);
        std::cout << "Dialog control " << control.name << ' ' << place.x + at.x << ' '
                  << place.y + at.y << ' ' << at.width << ' ' << at.height << '\n';
        if (!control.text.empty())
            std::cout << "Dialog value " << control.name << ' ' << control.text << '\n';
    }
    for (const kit::AutomationEntry& entry : kit::automation_parts(list, {})) {
        if (!entry.part || !entry.shown)
            continue;
        const kit::Rect at = kit::to_canvas(entry.rect, canvas.scale_percent);
        std::cout << "Dialog control " << entry.name << ' ' << place.x + at.x << ' '
                  << place.y + at.y << ' ' << at.width << ' ' << at.height << '\n';
    }
    for (const kit::Item& item : list.items) {
        if (!item.text.empty())
            std::cout << "Dialog line " << item.text << '\n';
        for (const std::string& line : item.lines)
            if (!line.empty())
                std::cout << "Dialog line " << line << '\n';
        if (const auto* row = std::get_if<kit::RowFrame>(&item.look))
            for (const std::string& hint : row->hint_texts)
                std::cout << "Dialog line " << hint << '\n';
    }
}

} // namespace oa::ui::oa_layer
