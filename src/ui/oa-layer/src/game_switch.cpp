// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "game_switch.hpp"

#include "oa/platform/system.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/theme.hpp"

#include <iostream>
#include <set>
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

namespace {

/// Writes the count a tab shows, and the keys of its installed packages in order.
///
/// The packages come in the order the folder gives them, which differs from
/// one machine to the next.
///
/// @param word the kind's word on the line
/// @param tab the tab that lists the kind
/// @param kind the kind
/// @param model the Library
void note_library_kind(
    std::string_view word, library::Tab tab, library::Kind kind, const library::Library& model
) {
    std::multiset<std::string> keys;
    for (const library::Installed& row : model.inputs.installed)
        if (row.kind == kind)
            keys.insert(row.key);
    std::cout << "Library " << word << ' ' << library::tab_count(model, tab);
    for (const std::string& key : keys)
        std::cout << ' ' << key;
    std::cout << '\n';
}

/// Writes the names of the mods the installed packages are made for, each
/// once, and the keys of the rows marked not compatible.
///
/// @param model the Library
void note_library_fits(const library::Library& model) {
    std::set<std::string> names;
    const auto gather = [&](const auto& facts) {
        if (!facts)
            return;
        for (const library::WorksWith& made_for : facts->works_with)
            if (!made_for.name.empty())
                names.insert(made_for.name);
    };
    for (const library::Installed& row : model.inputs.installed) {
        gather(row.mutator);
        gather(row.brain);
        gather(row.keys);
    }
    for (const std::string& name : names)
        std::cout << "Library works-with " << name << '\n';
    std::cout << "Library not-compatible";
    for (const library::Entry& entry : model.entries)
        if (entry.installed != nullptr && entry.not_compatible)
            std::cout << ' ' << entry.id.key;
    std::cout << '\n';
}

} // namespace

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
    note_library_kind("brains", library::Tab::brains, library::Kind::brain, model);
    note_library_kind("keys", library::Tab::keys, library::Kind::key_layout, model);
    note_library_kind("mutators", library::Tab::mutators, library::Kind::mutator, model);
    note_library_fits(model);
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
