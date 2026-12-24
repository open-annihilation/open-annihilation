// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The skirmish setup room: its captions and map list, the solo rules, the
// computer players' seats and sides, opening the setup and its input.
//
// Also the match behind the room, and the interface and map script rules a
// battle starts with.

#include "match_setup.hpp"

#include "campaign.hpp"
#include "input_script.hpp"
#include "menu_controls.hpp"
#include "picture_pace.hpp"
#include "runtime.hpp"
#include "runtime_calls.hpp"
#include "skirmish.hpp"
#include "unit_ceiling.hpp"

#include "oa/app/brain_match.hpp"
#include "oa/boneyards/controls.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/sim/script_vm.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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
    menu->hold_caret();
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
        ui::screens_skirmish::name_brain(
            *runtime.setup_battle, static_cast<std::size_t>(seat), piece
        );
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
    runtime.setup_battle->unit_ceiling = settings_unit_ceiling();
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
        runtime.oa_screens->open_menu("battlemenusingle");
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
    // The words in a group, such as a room's unit limit, are looked up too.
    ui::gui::panel::word_captions(runtime.panel_root, [&](const char* written) {
        const std::string_view key = written;
        if (!labels.root() || key.size() < 2 || key.front() != '_' || key.back() != '_')
            return written;
        const auto* block = oa::formats::tdf::find_child(labels.root(), written);
        const auto* value = oa::formats::tdf::find_value(block, "English");
        return value ? value : written;
    });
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
                            ui::gui::panel::caption_existing(label, row->game);
                        else if (same_name(label.name.text, "HostName"))
                            ui::gui::panel::caption_existing(label, row->host);
                        else
                            continue;
                        fields.push_back(std::move(label));
                    }
        } else if (same_name(control.name.text, "GameStatus"))
            ui::gui::panel::caption_existing(control, row ? "Open" : "No games");
        else if (row) {
            if (same_name(control.name.text, "Game"))
                ui::gui::panel::caption_existing(control, row->game);
            if (same_name(control.name.text, "Host"))
                ui::gui::panel::caption_existing(control, row->host);
            if (same_name(control.name.text, "MapName"))
                ui::gui::panel::caption_existing(control, row->map);
            if (same_name(control.name.text, "NumPlayers"))
                ui::gui::panel::caption_existing(control, std::to_string(row->current_players));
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

bool list_room_maps(Runtime& runtime) {
    auto& maps = runtime.room_maps;
    maps = setup::map_names(*runtime.store, false, runtime.played_side(), runtime.user_folder);
    if (maps.empty() || maps.size() > INT32_MAX) {
        fail(runtime, "Could not list the installed maps.");
        return false;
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

    // A room's map chooser uses the same list box for its own maps.
    if (!room && runtime.map_list.item_count != static_cast<int32_t>(runtime.maps.size()))
        runtime.maps.clear();
    if (!room && runtime.maps.empty() && !list_maps(runtime))
        return false;
    std::string row_title;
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
    if (room && !runtime.computer_names) {
        // Each machine shuffles the names by its own player's id, so two rarely agree.
        uint32_t seed = room->game().players[room->game().local_seat].directplay_id;
        runtime.computer_names = std::make_unique<ui::screens_skirmish::ComputerNames>();
        runtime.computer_names->load(*runtime.store, seed);
    }
    auto& controls = runtime.panel_root.children;
    std::vector<oa::formats::gui::Widget> fields;
    // A slider the room moves itself has its arrows and its thumb after it.
    const auto add_with_parts = [&](oa::formats::gui::Widget& control) {
        oa::formats::gui::Widget flat;
        ui::gui::panel::append(flat, std::move(control));
        std::ranges::move(flat.children, std::back_inserter(fields));
    };
    for (auto& control : controls) {
        if (room && same_name(control.name.text, room->may_choose_map() ? "ViewMap" : "Map"))
            continue;
        if (room && same_name(control.name.text, "MapName"))
            ui::gui::panel::caption_existing(
                control, setup::shown_map_name(room->host_info().map_name)
            );
        if (room && same_name(control.name.text, "MapDescription"))
            ui::gui::panel::caption_existing(
                control, setup::shown_map_name(room->host_info().map_name)
            );
        if ((!room || runtime.choosing_map()) && same_name(control.name.text, "MapList")) {
            if (auto error = append_list_rows(
                    control,
                    runtime.choosing_map() ? "MapName" : "MapNameTemplate",
                    runtime.map_list,
                    fields,
                    [&](size_t index) -> const std::string& {
                        if (!runtime.choosing_map())
                            return runtime.maps.at(index);
                        row_title = setup::shown_map_name(runtime.room_maps.at(index));
                        return row_title;
                    }
                );
                !error.empty()) {
                fail(runtime, std::move(error));
                return false;
            }
            append_list_bar(control, fields, &runtime.map_list);
            continue;
        }
        if (room && same_name(control.name.text, "UserChat")) {
            // The list makes its own rows, so the layout's example is left out.
            std::erase_if(control.children, [](const auto& part) {
                return same_name(part.name.text, "ChatTemplate");
            });
            add_with_parts(control);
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
        // Each player's row is a group named by its number. An option row can have one
        // of the same names, but holds no player's name.
        const auto slot = static_cast<uint8_t>(
            control.name.text.size() == 1 ? control.name.text[0] - '0' : OA_KINGDOMS_PLAYER_COUNT
        );
        const bool row =
            room && slot < OA_KINGDOMS_PLAYER_COUNT &&
            std::ranges::any_of(
                control.children,
                [](const auto& child) { return same_name(child.name.text, "PlayerName"); }
            );
        const bool seated = row && room->game().players[slot].occupied;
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
            if (row && same_name(child.name.text, "PlayerName")) {
                // A click on an empty row seats a computer player there.
                ui::gui::panel::caption_existing(
                    child, seated ? room->player_name(slot) : runtime.computer_names->label("Empty")
                );
                child.hittable = !seated || room->own_seat(slot);
            } else if (row && !seated && !same_name(child.name.text, "NumberOfUnits")) {
                continue;
            } else if ((row || (!room && slot < 2)) && same_name(child.name.text, "PlayerSide")) {
                const int32_t played = room        ? room->info(slot).side
                                       : slot == 0 ? rules.side
                                                   : rules.enemy_side;
                if (played >= sides.count)
                    continue;
                const std::string side = room ? setup::side_caption(sides.sides[played].name)
                                              : std::string(sides.sides[played].name);
                // The room has a narrower side column. Use the gap up to the colour swatch.
                if (colour != control.children.end() && colour->x > child.x)
                    child.width = colour->x - child.x;
                ui::gui::panel::caption_existing(child, side);
                if (child.state >= 0 && static_cast<size_t>(child.state) < child.texts.size()) {
                    const auto text = child.texts[static_cast<size_t>(child.state)].text;
                    for (auto& line : child.texts)
                        line.text = text;
                }
            } else if (row && same_name(child.name.text, "PlayerReady")) {
                namespace face = oa::boneyards::ops::face;
                child.hittable = slot == room->game().local_seat && !room->info(slot).host;
                constexpr uint8_t ready_flag = 0x20;
                // The host waits for the others and has nothing to be ready for.
                child.state = room->info(slot).host || (room->info(slot).session_flags & ready_flag)
                                  ? face::checked_up
                                  : face::unchecked_up;
            } else if (row && same_name(child.name.text, "PlayerPing")) {
                child.enabled = true;
                child.hittable = false;
                ui::gui::panel::caption_existing(
                    child, std::to_string(room->game().players[slot].clock_delta)
                );
            } else if (row && same_name(child.name.text, "PlayerColor")) {
                const auto& info = room->info(slot);
                // The host has not given a player who just came in a colour yet.
                if (info.colour >= OA_KINGDOMS_PLAYER_COUNT || info.side >= sides.count)
                    continue;
                child.enabled = true;
                child.hittable = room->own_seat(slot);
                ui::gui::panel::show_logo(child, sides.sides[info.side].nameprefix, info.colour);
            } else if (row && same_name(child.name.text, "PlayerTeam")) {
                child.enabled = true;
                child.hittable = room->own_seat(slot);
                const uint8_t clamped = std::min(room->seat_team(slot), ui::multiplayer::no_team);
                child.state = ui::multiplayer::team_stage_base + static_cast<int32_t>(clamped);
            } else if (same_name(child.name.text, "NumberOfUnits"))
                ui::gui::panel::caption_existing(child, std::to_string(rules.unit_modulus));
            else if (same_name(child.name.text, "MaxUnits")) {
                if (room->may_choose_units())
                    add_with_parts(child);
                continue;
            } else if (child.kind == oa::formats::gui::Kind::check_box) {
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
    if (room && room->may_choose_units())
        ui::gui::panel::place_slider(
            runtime.panel_root,
            room->unit_ceiling() - OA_KINGDOMS_UNIT_MODULUS_MIN,
            rules.unit_modulus - OA_KINGDOMS_UNIT_MODULUS_MIN,
            units_slider_name
        );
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

uint8_t skirmish_map_sweep(const sim::scenario::ActiveMapScript& script) noexcept {
    if (script.kind != scenario::MapScriptKind::plain &&
        script.kind != scenario::MapScriptKind::cob)
        records::not_implemented("scenario map defeat");
    return 0;
}

bool tick_skirmish_map(
    const sim::scenario::ActiveMapScript& script, oa::sim::script_vm::Vm* machine
) {
    if (script.kind == scenario::MapScriptKind::plain)
        return true;
    return script.kind == scenario::MapScriptKind::cob && machine && machine->tick(1).ok();
}

void reset_skirmish_interface(ui::frontend::messages::InterfaceSettings& options) noexcept {
    options.chat_level = 1;
    options.use_left_click = 1;
    options.use_default_alt = 1;
    options.display_clock = 0;
    options.text_scroll_time = 10;
    options.max_text_lines = 10;
    options.scroll_speed = 32;
    options.game_speed = platform::default_game_speed;
}

bool SkirmishMatch::load_sides(const AssetStore& store) {
    auto sides = std::make_unique<data::defs_sides::SideTable>();
    if (!read_table(store, "gamedata/sidedata.tdf", *sides, data::defs_sides::load_text))
        return false;
    data::defs_sides::store(&game, sides.get());
    return true;
}

void SkirmishMatch::open_seats(int32_t local, int32_t opponent) {
    rules.side = local;
    rules.enemy_side = opponent;
    mission.header.kind = skirmish_kind;
    game.mission = 1;
    game.finish_clock = -1;
    for (KingdomsPlayer& player : game.players)
        player.index = OA_KINGDOMS_PLAYER_COUNT;
    for (uint8_t index = 0; index < occupied_seats; ++index) {
        auto& player = game.players[index];
        player.occupied = 1;
        player.index = index;
        player.status = index == 0 ? tick::seat_mode_local : tick::seat_mode_remote;
        player.player_info = index + 1u;
        auto& details = info[index];
        details.side = static_cast<uint8_t>(index == 0 ? local : opponent);
        details.colour = index;
    }
}

void SkirmishMatch::resume(const AssetStore& store, const SkirmishFinish& match) {
    if (!load_sides(store))
        throw std::runtime_error("Could not read the side definitions.");
    auto installed_side = [&](const std::string& prefix) {
        for (int32_t i = 0; i < game.side_count; ++i)
            if (same_name(game.sides[i].nameprefix, prefix))
                return i;
        throw std::runtime_error("Unknown skirmish side " + prefix + ".");
    };
    const auto side = installed_side(match.side);
    if (game.side_count < 2)
        throw std::runtime_error("The skirmish needs two installed sides.");
    open_seats(
        side, match.players ? installed_side((*match.players)[1].side) : (side == 0 ? 1 : 0)
    );
    game.sim_tick = match.tick;
    game.players[0].unit_limit = match.local_units;
    game.players[1].unit_limit = match.enemy_units;
    if (!match.players)
        return;
    if (installed_side(match.players->front().side) != side)
        throw std::runtime_error("The local player's side differs from the skirmish side.");
    for (size_t i = 0; i < match.players->size(); ++i) {
        auto& seat = game.players[i];
        const auto& row = (*match.players)[i];
        if (row.name.size() >= sizeof seat.name || row.colour >= OA_KINGDOMS_PLAYER_COUNT)
            throw std::runtime_error("Invalid skirmish name or colour.");
        std::memcpy(seat.name, row.name.c_str(), row.name.size() + 1);
        info[i].colour = row.colour;
        seat.units_built = row.built;
        seat.losses = static_cast<uint16_t>(row.losses);
        seat.kills = static_cast<uint16_t>(row.kills);
        seat.score = static_cast<uint32_t>(row.score);
        seat.pos_tick = static_cast<int32_t>(row.ticks);
    }
}

} // namespace oa::kingdoms::app
