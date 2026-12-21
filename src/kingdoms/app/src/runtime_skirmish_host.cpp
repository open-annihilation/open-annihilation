// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The skirmish setup room: its captions and map list, the solo rules, the
// computer players' seats and sides, opening the setup and its input.

#include "runtime_calls.hpp"

namespace oa::kingdoms::app {

namespace {

/// The fixed two-seat skirmish uses the same map for display and for Play.
constexpr const char* kSkirmishMap = "Abnar's Terrace";

/// Binds the desktop to the current setup page, preserving the pointer when pages change.
void bind_setup(Runtime& runtime) {
    auto menu = std::make_unique<MenuInput>(
        runtime.skirmish->panel(),
        nullptr,
        nullptr,
        runtime.sound.get(),
        false,
        std::string_view{},
        std::string_view{},
        true
    );
    if (runtime.skirmish->page() == setup::Page::room)
        menu->bind_skirmish(runtime.setup_battle->rules);
    // The main menu goes under the room before the room has a menu of its own.
    const auto& previous = runtime.menu ? runtime.menu : runtime.covered_menu;
    menu->handle({MenuEvent::Kind::move, previous->pointer_x(), previous->pointer_y()});
    runtime.menu = std::move(menu);
}

/// Copies `--brain-match` library specs onto the room's seats. Empty pieces are skipped.
void seat_launch_brains(Runtime& runtime) {
    if (runtime.launch == nullptr || runtime.launch->brain_match.empty() || !runtime.setup_battle)
        return;
    const std::string_view list = runtime.launch->brain_match;
    int seat = 0;
    std::size_t start = 0;
    while (seat < OA_KINGDOMS_PLAYER_COUNT && start <= list.size()) {
        const auto comma = list.find(',', start);
        const auto piece = list.substr(
            start, comma == std::string_view::npos ? std::string_view::npos : comma - start
        );
        start = comma == std::string_view::npos ? list.size() + 1 : comma + 1;
        if (piece.empty())
            continue;
        runtime.setup_battle->brains[static_cast<std::size_t>(seat)] = std::string(piece);
        ++seat;
    }
}

} // namespace

namespace runtime_calls {

bool open_setup(Runtime& runtime, std::string_view name) {
    seat_launch_brains(runtime);
    if (name == "bod" || name == "battlemenumulti")
        return open_caller(runtime, name, false);
    const auto page = name == "choosemap"        ? setup::Page::choose_map
                      : name == "viewmap"        ? setup::Page::view_map
                      : name == "playerdialogue" ? setup::Page::players
                                                 : setup::Page::room;
    runtime.player_profiles.folder = player_saves_folder(runtime, oa::platform::kingdoms().id);
    if (page != setup::Page::room && !runtime.caller &&
        !open_caller(
            runtime,
            page == setup::Page::players ? "bod" : "battlemenumulti",
            page == setup::Page::view_map
        ))
        return false;
    runtime.last_list.reset();
    runtime.skirmish = std::make_unique<setup::Setup>(
        *runtime.store,
        *runtime.setup_battle,
        runtime.player_profiles,
        runtime.options,
        [&runtime](const formats::gui::Widget& label, std::string& text) {
            wrap_caption(*runtime.store, *runtime.frame, runtime.pictures, label, text);
        },
        runtime.played_side()
    );
    const auto& current = page == setup::Page::players ? runtime.player_profiles.current
                          : page == setup::Page::room  ? runtime.setup_battle->map
                                                       : runtime.network_map;
    if (runtime.demo || !runtime.skirmish->open(page, current)) {
        fail(runtime, "Could not open " + std::string(name) + ".");
        return false;
    }
    if (page != setup::Page::room)
        runtime.behind_dialog = runtime.composed;
    if (page == setup::Page::room) {
        runtime.in_setup = true;
        runtime.room.reset();
        // The room covers the main menu and its moving figures.
        if (runtime.menu)
            runtime.covered_menu = std::move(runtime.menu);
        runtime.overlay.open_menu(
            "battlemenusingle", {runtime.screen.width, runtime.screen.height}
        );
    }
    bind_setup(runtime);
    runtime.pending.push_back("Opened " + std::string(name) + ".");
    return true;
}

bool seat_brain_sides(Runtime& runtime) {
    if (runtime.launch == nullptr || runtime.launch->brain_sides.empty())
        return true;
    std::string error;
    const auto parsed = oa::app::parse_brain_sides(runtime.launch->brain_sides, error);
    if (!parsed) {
        fail(runtime, error);
        return false;
    }
    const auto source = runtime.store->read_if_present("gamedata/sidedata.tdf");
    data::defs_sides::SideTable sides;
    if (!source || source->bytes.size() > UINT32_MAX ||
        !data::defs_sides::load_text(
            reinterpret_cast<const char*>(source->bytes.data()),
            static_cast<uint32_t>(source->bytes.size()),
            &sides,
            nullptr
        )) {
        fail(runtime, "Could not read the side definitions.");
        return false;
    }
    for (std::size_t index = 0; index < parsed->size(); ++index) {
        const int32_t side = (*parsed)[index];
        if (side >= 0 && side < sides.count && sides.sides[side].commander[0] != '\0')
            continue;
        oa::app::write_brain_match_side_lacked(
            std::cout, static_cast<int>(index) + 1, side, static_cast<uint32_t>(sides.count)
        );
        std::cout.flush();
        fail(runtime, "The brain match names a side this game does not have.");
        return false;
    }
    runtime.skirmish_rules.side = (*parsed)[0];
    runtime.skirmish_rules.enemy_side = (*parsed)[1];
    return true;
}

PicturePace* live_pace(Runtime& runtime) {
    return runtime.headless ? nullptr : &runtime.pace;
}

bool prepare_captions(Runtime& runtime) {
    const auto text = runtime.store->read_if_present("translate/gui_text.tdf");
    oa::formats::tdf::OwnedDocument labels;
    if (text &&
        !labels.parse({reinterpret_cast<const char*>(text->bytes.data()), text->bytes.size()})) {
        fail(runtime, "The interface text could not be read.");
        return false;
    }
    for (auto& control : runtime.panel_root.children) {
        for (auto& line : control.texts) {
            auto& key = line.text.text;
            if (!labels.root() || key.size() < 2 || key.front() != '_' || key.back() != '_')
                continue;
            const auto* block = oa::formats::tdf::find_child(labels.root(), key.c_str());
            if (const auto* value = oa::formats::tdf::find_value(block, "English")) {
                key = value;
                line.text.length = static_cast<int32_t>(key.size());
            }
        }
    }
    return true;
}

void show_listing(Runtime& runtime) {
    const auto* row = runtime.lan->selection();
    auto& controls = runtime.panel_root.children;
    std::vector<oa::formats::gui::Widget> fields;
    for (auto& control : controls) {
        if (same_name(control.name.text, "GameList") && row) {
            for (auto& entry : control.children)
                if (same_name(entry.name.text, "GameInfoTemplate"))
                    for (auto& label : entry.children) {
                        if (same_name(label.name.text, "GameName"))
                            caption(label, row->game);
                        else if (same_name(label.name.text, "HostName"))
                            caption(label, row->host);
                        else
                            continue;
                        fields.push_back(std::move(label));
                    }
        } else if (same_name(control.name.text, "GameStatus"))
            caption(control, row ? "Open" : "No games");
        else if (row) {
            if (same_name(control.name.text, "Game"))
                caption(control, row->game);
            if (same_name(control.name.text, "Host"))
                caption(control, row->host);
            if (same_name(control.name.text, "MapName"))
                caption(control, row->map);
            if (same_name(control.name.text, "NumPlayers"))
                caption(control, std::to_string(row->current_players));
        }
    }
    for (auto& label : fields)
        controls.push_back(std::move(label));
}

bool list_maps(Runtime& runtime) {
    constexpr std::string_view extension = ".ota";
    constexpr std::string_view folder = "kmap/";
    auto& maps = runtime.maps;
    for (const auto& entry : runtime.store->find("maps\\*.ota")) {
        const auto& file = entry.name;
        if (file.size() <= extension.size())
            continue;
        const auto stem = file.substr(0, file.size() - extension.size());
        if (runtime.store->provider("maps/" + stem + ".tnt").kind != ProviderKind::none &&
            setup::map_within_played_side(*runtime.store, stem, runtime.played_side()))
            maps.push_back(stem);
    }
    for (const auto& root : runtime.store->loose_roots()) {
        for (const auto& path : kingdoms_map_packages(root)) {
            const auto opened = open_hpi_file(path);
            if (!opened.ok())
                continue;
            for (const auto& entry : opened.value->entries()) {
                const auto& file = entry.path;
                if (file.size() <= folder.size() + extension.size() ||
                    !same_archive_file_name(file.substr(0, folder.size()), folder) ||
                    !same_name(file.substr(file.size() - extension.size()), extension))
                    continue;
                const auto name =
                    file.substr(folder.size(), file.size() - folder.size() - extension.size());
                const auto ground = "kmap/" + name + ".tnt";
                const auto index = opened.value->lookup(ground);
                if (!index)
                    continue;
                const auto& node = opened.value->nodes()[*index];
                if (!node.directory() && setup::package_map_within_played_side(
                                             *opened.value, ground, node.size, runtime.played_side()
                                         ))
                    maps.push_back(name);
            }
        }
    }
    std::sort(maps.begin(), maps.end(), [](const auto& a, const auto& b) {
        return formats::tdf::compare_nocase(a.c_str(), b.c_str()) < 0;
    });
    maps.erase(std::unique(maps.begin(), maps.end(), same_name), maps.end());
    if (maps.empty() || maps.size() > INT32_MAX) {
        fail(runtime, "Could not list the installed skirmish maps.");
        return false;
    }
    auto& list = runtime.map_list;
    list.item_count = static_cast<int32_t>(maps.size());
    const auto start =
        std::ranges::find_if(maps, [](const auto& name) { return same_name(name, kSkirmishMap); });
    if (start != maps.end()) {
        *start = kSkirmishMap;
        list.selection = static_cast<int32_t>(start - maps.begin());
    }
    return true;
}

KingdomsMatchSettings& solo_rules(Runtime& runtime) {
    return runtime.room ? runtime.room->settings : runtime.skirmish_rules;
}

bool prepare_setup(Runtime& runtime) {
    const auto* room = runtime.in_room ? runtime.lan.get() : nullptr;
    const auto rules = room ? room->settings() : solo_rules(runtime);
    const auto source = runtime.store->read_if_present("gamedata/sidedata.tdf");
    data::defs_sides::SideTable sides;
    if (!source || source->bytes.size() > UINT32_MAX ||
        !data::defs_sides::load_text(
            reinterpret_cast<const char*>(source->bytes.data()),
            static_cast<uint32_t>(source->bytes.size()),
            &sides,
            nullptr
        ) ||
        rules.side < 0 || rules.side >= sides.count || rules.enemy_side < 0 ||
        rules.enemy_side >= sides.count) {
        fail(runtime, "The two skirmish sides could not be read.");
        return false;
    }

    if (!room && runtime.maps.empty() && !list_maps(runtime))
        return false;
    if (runtime.playable_sides.empty()) {
        for (int32_t i = 0; i < sides.count; ++i)
            if (sides.sides[i].commander[0])
                runtime.playable_sides.emplace_back(static_cast<uint8_t>(i), sides.sides[i].name);
        runtime.seats = {sides.sides[rules.side].name, sides.sides[rules.enemy_side].name};
        if (runtime.room) {
            const auto selected = std::ranges::find_if(runtime.maps, [&](const auto& name) {
                return same_name(name, runtime.room->map);
            });
            if (selected == runtime.maps.end()) {
                fail(runtime, "The completed skirmish map is missing.");
                return false;
            }
            runtime.map_list.selection = static_cast<int32_t>(selected - runtime.maps.begin());
        }
    }

    if (runtime.room) {
        // The lobby already populated these controls, including the players' own
        // names and colours.
        runtime.room->show_choices(
            runtime.panel_root, runtime.maps.at(runtime.map_list.selection), runtime.seats, sides
        );
    }
    auto& controls = runtime.panel_root.children;
    std::vector<oa::formats::gui::Widget> fields;
    for (auto& control : controls) {
        if (room &&
            same_name(
                control.name.text, room->info(room->game().local_seat).host ? "ViewMap" : "Map"
            ))
            continue;
        if (room && same_name(control.name.text, "MapName"))
            caption(control, room->host_info().map_name);
        if (room && same_name(control.name.text, "MapDescription"))
            caption(control, room->host_info().map_name);
        if ((!room || runtime.choosing_map()) && same_name(control.name.text, "MapList")) {
            if (auto error = append_list_rows(
                    control,
                    runtime.choosing_map() ? "MapName" : "MapNameTemplate",
                    runtime.map_list,
                    fields,
                    [&](size_t index) -> const std::string& { return runtime.maps.at(index); }
                );
                !error.empty()) {
                fail(runtime, std::move(error));
                return false;
            }
            append_list_bar(control, fields, &runtime.map_list);
            continue;
        }
        if (runtime.room && control.kind == oa::formats::gui::Kind::check_box) {
            if (const auto value = setup_rule(control.name.text, rules)) {
                namespace face = oa::boneyards::ops::face;
                control.state = *value ? face::checked_up : face::unchecked_up;
            } else
                control.kind = oa::formats::gui::Kind::window;
        }
        if (runtime.room || control.kind != oa::formats::gui::Kind::group_box) {
            fields.push_back(std::move(control));
            continue;
        }
        const bool first = control.name.text == "0";
        const bool second = control.name.text == "1";
        const uint8_t slot = first ? 0 : 1;
        const auto colour = std::ranges::find_if(control.children, [](const auto& child) {
            return same_name(child.name.text, "PlayerColor");
        });
        bool show_labels = false;
        for (const auto& child : control.children)
            if (same_name(child.name.text, "NumberOfUnits") ||
                (child.kind == oa::formats::gui::Kind::check_box &&
                 setup_rule(child.name.text, rules)))
                show_labels = true;
        for (auto& child : control.children) {
            if (same_name(child.name.text, "PlayerName") && (first || second))
                caption(child, room->game().players[slot].name);
            else if (same_name(child.name.text, "PlayerSide") && (first || second)) {
                const std::string side = sides.sides[first ? rules.side : rules.enemy_side].name;
                // The room has a narrower side column. Use the gap up to the colour swatch.
                if (colour != control.children.end() && colour->x > child.x)
                    child.width = colour->x - child.x;
                caption(child, side);
                if (child.state >= 0 && static_cast<size_t>(child.state) < child.texts.size()) {
                    const auto text = child.texts[static_cast<size_t>(child.state)].text;
                    for (auto& line : child.texts)
                        line.text = text;
                }
            } else if (same_name(child.name.text, "PlayerReady") && (first || second)) {
                namespace face = oa::boneyards::ops::face;
                child.hittable = first && !room->info(slot).host;
                constexpr uint8_t ready_flag = 0x20;
                child.state = (room->info(slot).session_flags & ready_flag) ? face::checked_up
                                                                            : face::unchecked_up;
            } else if (room && same_name(child.name.text, "PlayerTeam") && (first || second)) {
                child.enabled = true;
                child.hittable = first;
                const uint8_t clamped = std::min(room->seat_team(slot), ui::multiplayer::no_team);
                child.state = ui::multiplayer::team_stage_base + static_cast<int32_t>(clamped);
            } else if (same_name(child.name.text, "NumberOfUnits"))
                caption(child, std::to_string(rules.unit_modulus));
            else if (child.kind == oa::formats::gui::Kind::check_box) {
                const auto value = setup_rule(child.name.text, rules);
                if (!value)
                    continue;
                namespace face = oa::boneyards::ops::face;
                child.state = *value ? face::checked_up : face::unchecked_up;
            } else if (!show_labels || child.kind != oa::formats::gui::Kind::static_widget)
                continue;
            fields.push_back(std::move(child));
        }
    }
    controls = std::move(fields);
    return true;
}

bool take_setup_input(Runtime& runtime, const MenuEvent& event) {
    if (runtime.options_dialog)
        return take_options_dialog(runtime, event);
    auto& screen = *runtime.skirmish;
    const auto before = screen.page();
    if ((event.kind == MenuEvent::Kind::wheel || event.kind == MenuEvent::Kind::key) &&
        screen.navigate_maps([&](KingdomsListBox& list) {
            return choose_row(runtime, list, "MapNameTemplate", event);
        })) {
        runtime.last_list.reset();
        bind_setup(runtime);
        return true;
    }
    setup::Outcome result{};
    if (event.kind == MenuEvent::Kind::key) {
        runtime.last_list.reset();
        result = screen.key(setup_key(event.key));
    } else {
        const bool changed = runtime.menu->handle(event);
        const auto child = runtime.menu->take_setup_child();
        if (event.kind == MenuEvent::Kind::move && screen.move(event.x, event.y)) {
            bind_setup(runtime);
            return true;
        }
        if (event.kind == MenuEvent::Kind::release && screen.release()) {
            bind_setup(runtime);
            return true;
        }
        if (!child)
            return changed;
        // The installed options dialog owns this button when its screen is present.
        if (screen.page() == setup::Page::room && runtime.options_installed &&
            *child < screen.panel().children.size() &&
            screen.panel().children[*child].name.text == "Options") {
            open_installed_options(runtime);
            return true;
        }
        const bool twice = double_click(runtime, event, *child);
        if (event.kind != MenuEvent::Kind::press || !screen.press(*child, event.x, event.y))
            result = screen.click(*child, event.x, event.y, twice);
    }
    if (result == setup::Outcome::failed) {
        fail(runtime, "Could not load the selected dialog.");
        return false;
    }
    if (result == setup::Outcome::back || result == setup::Outcome::accepted ||
        result == setup::Outcome::cancelled) {
        if (result == setup::Outcome::accepted) {
            runtime.pending.push_back("Selected " + screen.selection() + ".");
            if (before == setup::Page::choose_map)
                runtime.network_map = screen.selection();
        }
        runtime.skirmish.reset();
        runtime.behind_dialog.reset();
        if (runtime.caller && result != setup::Outcome::back) {
            bind_caller(runtime);
            runtime.pending.push_back("Returned to " + runtime.caller->name.text + ".");
        } else {
            main_menu(runtime);
        }
        return true;
    }
    if (result == setup::Outcome::play)
        return start_skirmish(runtime);
    if (result == setup::Outcome::load) {
        open_chooser(runtime, "LoadGame");
        return true;
    }
    if (result == setup::Outcome::applied) {
        runtime.sound->apply(runtime.options);
        runtime.pending.emplace_back("Applied options.");
    }
    if (before != screen.page()) {
        if (screen.page() == setup::Page::room)
            runtime.behind_dialog.reset();
        else
            runtime.behind_dialog = runtime.composed;
        runtime.pending.push_back("Opened " + screen.panel().name.text + ".");
    }
    bind_setup(runtime);
    return true;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
