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
#include "oa/data/map_pack/map_name.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/app/hook_call.hpp"
#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/ui/toolkit/controls.hpp"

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

/// Binds the desktop to the current setup page, preserving the pointer when pages change.
void bind_setup(Runtime& runtime) {
    auto menu = std::make_unique<MenuInput>(
        runtime.skirmish->panel(), false, nullptr, runtime.sound.get(), false, true
    );
    menu->hold_caret();
    if (runtime.skirmish->page() == setup::Page::room)
        menu->bind_skirmish(runtime.setup_battle->rules);
    // The list of maps and the map stand over a network room.
    const auto page = runtime.skirmish->page();
    if (runtime.in_room && (page == setup::Page::choose_map || page == setup::Page::view_map))
        menu->stand_over(sounds_named(runtime.panel_root));
    // The main menu goes under the room before the room has a menu of its own.
    const auto& previous = runtime.menu ? runtime.menu : runtime.covered_menu;
    menu->handle({MenuEvent::Kind::move, previous->pointer_x(), previous->pointer_y()});
    runtime.menu = std::move(menu);
}

/// Makes the owner of the setup's pages, none of them open.
void make_setup(Runtime& runtime) {
    runtime.last_list.reset();
    runtime.skirmish = std::make_unique<setup::Setup>(
        *runtime.store,
        *runtime.setup_battle,
        runtime.player_profiles,
        runtime.options,
        [&runtime](const formats::gui::Widget& label, std::string& text) {
            wrap_caption(*runtime.store, *runtime.frame, runtime.pictures, label, text);
        },
        runtime.played_side(),
        runtime.user_folder
    );
    const auto packages = packages_folder(runtime);
    const bool expansion = iron_plague_installed(runtime);
    runtime.skirmish->set_pack_maps(
        pack_maps(packages, expansion), [&runtime, packages, expansion](std::string_view name) {
            return select_pack_map(*runtime.store, packages, name, expansion);
        }
    );
}

/// Copies `--brain-match` library specs onto the room's seats. Empty pieces are skipped, and
/// so is a room a battle returns to, which has its brains.
void seat_launch_brains(Runtime& runtime) {
    if (runtime.launch == nullptr || runtime.launch->brain_match.empty() || !runtime.setup_battle ||
        runtime.setup_battle->played_row)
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
    runtime.player_profiles.folder = player_saves_folder(runtime);
    if (page != setup::Page::room && !runtime.caller &&
        !open_caller(
            runtime,
            page == setup::Page::players ? "bod" : "battlemenumulti",
            page == setup::Page::view_map
        ))
        return false;
    const auto units = unit_range(runtime.services, runtime.profile.get());
    runtime.setup_battle->unit_ceiling = units.most;
    runtime.setup_battle->unit_floor = units.least;
    runtime.setup_battle->unit_start = units.start;
    runtime.setup_battle->computer_name_format = computer_name_format(runtime);
    make_setup(runtime);
    const auto& current = page == setup::Page::players ? runtime.player_profiles.current
                          : page == setup::Page::room  ? runtime.setup_battle->map
                                                       : runtime.network_map;
    if (!runtime.skirmish->open(page, current)) {
        fail(runtime, "Could not open " + std::string(name) + ".");
        return false;
    }
    if (page != setup::Page::room)
        runtime.behind_dialog = runtime.composed;
    if (page == setup::Page::room) {
        runtime.in_setup = true;
        // The room covers the main menu and its moving figures.
        if (runtime.menu)
            runtime.covered_menu = std::move(runtime.menu);
        runtime.oa_screens->open_menu("battlemenusingle");
    }
    bind_setup(runtime);
    runtime.menu->arrive(runtime.menu->pointer_x(), runtime.menu->pointer_y());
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
    data::languages::TranslationTable words{};
    if (!data::languages::load_translation_table(
            &words, *runtime.store, runtime.options.language().c_str()
        )) {
        fail(runtime, "The interface text could not be read.");
        return false;
    }
    // The network room names its headings and its Units label by ids of their own, whose words
    // are short enough for their places. The War Room's room has the same narrow places and
    // the full words' ids, which German, Italian and Spanish do not fit.
    const bool narrow = runtime.in_room && runtime.war_room_launch_active;
    // The words in a group, such as a room's unit limit, are looked up too.
    ui::gui::panel::word_captions(runtime.panel_root, [&](const char* written) {
        if (narrow) {
            const std::string id = "_MP" + std::string(written) + '_';
            if (const char* brief = data::languages::translate(&words, id.c_str()); id != brief)
                return brief;
        }
        return data::languages::translate(&words, written);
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

bool open_room_map(Runtime& runtime) {
    const auto* map = runtime.lan->host_info().map_name;
    if (runtime.skirmish) {
        runtime.skirmish->update_viewed_map(map);
        bind_setup(runtime);
        return report_missing_map(runtime);
    }
    const bool chooses = runtime.lan->may_choose_map();
    const char* name = chooses ? "choosemap" : "viewmap";
    if (runtime.menu && runtime.menu->chatting())
        runtime.room_typed = runtime.menu->edit_text();
    if (!rest_screen(runtime))
        return false;
    runtime.behind_dialog = runtime.composed;
    runtime.map_box_pointer = {runtime.menu->pointer_x(), runtime.menu->pointer_y()};
    make_setup(runtime);
    if (!runtime.skirmish->open(chooses ? setup::Page::choose_map : setup::Page::view_map, map)) {
        fail(runtime, "Could not open " + std::string(name) + ".");
        return false;
    }
    bind_setup(runtime);
    runtime.menu->arrive(runtime.menu->pointer_x(), runtime.menu->pointer_y());
    runtime.pending.push_back(std::string("Multiplayer screen ") + name);
    runtime.oa_screens->open_menu(name);
    return true;
}

bool room_map_present(const Runtime& runtime, std::string_view name) {
    // The host can play only the maps in the room list. A guest can also receive a
    // loose map after joining, without choosing it from that list.
    if (runtime.lan && runtime.lan->info(runtime.lan->game().local_seat).host)
        return runtime.lan->installed(name);
    if (!oa::data::map_pack::split_pack_map_name(name))
        return setup::network_map_present(*runtime.store, name, runtime.user_folder);
    return std::ranges::any_of(runtime.room_maps, [&](const auto& item) {
        return same_archive_file_name(item, name);
    });
}

bool list_room_maps(Runtime& runtime) {
    // Choose Map also lists the packs' maps that cannot be played now. The room has none.
    auto packs = pack_maps(packages_folder(runtime), iron_plague_installed(runtime));
    std::erase_if(packs, [](const auto& map) { return map.blocked; });
    auto maps =
        setup::map_names(*runtime.store, false, runtime.played_side(), runtime.user_folder, packs);
    if (maps.empty() || maps.size() > INT32_MAX) {
        fail(runtime, "Could not list the installed maps.");
        return false;
    }
    runtime.room_maps = std::move(maps);
    return true;
}

void refresh_room_maps(Runtime& runtime) {
    const auto room = shown_room(runtime);
    if (room == BattleRoom::network) {
        if (list_room_maps(runtime)) {
            runtime.lan->set_maps(runtime.room_maps);
            runtime.room_map.clear();
        }
    } else if (room == BattleRoom::skirmish) {
        make_setup(runtime);
        if (!runtime.skirmish->open(setup::Page::room, runtime.setup_battle->map)) {
            fail(runtime, "Could not refresh the skirmish maps.");
            return;
        }
        bind_setup(runtime);
    }
}

void bind_map_scripts(Runtime& runtime, LanRoom& room) {
    room.bind_map_scripts([&runtime](std::string_view map) {
        if (!oa::data::map_pack::split_pack_map_name(map))
            return map_has_script(*runtime.store, map, runtime.user_folder);
        if (!select_pack_map(
                 *runtime.store, packages_folder(runtime), map, iron_plague_installed(runtime)
            )
                 .empty())
            return false;
        const bool script = map_has_script(*runtime.store, map, runtime.user_folder);
        std::ignore = runtime.store->unmount_pack_layer();
        return script;
    });
}

/// Shows a network room in the panel just read.
///
/// The network room and the War Room's room have the same rows and settings,
/// which the skirmish room shares.
///
/// @param[in,out] runtime the run, with the panel's groups still nested
/// @param room the open room
/// @param sides the installed sides
void prepare_room(Runtime& runtime, const LanRoom& room, const data::defs_sides::SideTable& sides) {
    using formats::gui::Kind;
    using formats::gui::Widget;
    namespace face = ui::gui::toolkit_ops::face;
    namespace panel = ui::gui::panel;
    auto& root = runtime.panel_root;
    const auto& players = room.game().players;
    const auto& own = room.info(room.game().local_seat);
    if (!runtime.computer_names) {
        // Each machine shuffles the names by its own player's id, so two rarely agree.
        uint32_t seed = players[room.game().local_seat].directplay_id;
        runtime.computer_names = std::make_unique<ui::screens_skirmish::ComputerNames>();
        runtime.computer_names->load(*runtime.store, seed);
    }

    for (uint8_t slot = 0; slot < OA_KINGDOMS_PLAYER_COUNT; ++slot) {
        auto* row = setup::seat_row(root, slot);
        if (row == nullptr)
            continue;
        constexpr uint8_t ready_flag = 0x20;
        const auto& info = room.info(slot);
        const bool seated = players[slot].occupied != 0;
        setup::SeatRow shown{
            .name = seated ? room.player_name(slot)
                           : runtime.computer_names->label(room.closed(slot) ? "Blocked" : "Empty"),
            .seated = seated,
            .ping = std::to_string(room.round_trip(slot)),
            // The host waits for the others and has nothing to be ready for, nor has a computer.
            .ready = info.host || room.computer(slot) || (info.session_flags & ready_flag) != 0,
            .team = room.seat_team(slot),
        };
        if (room.watching(slot))
            shown.name = runtime.computer_names->label("Watching");
        if (room.computer(slot))
            shown.help = runtime.computer_names->label(
                room.own_seat(slot) ? "LOCALLY_HOSTED_AI" : "REMOTELY_HOSTED_AI"
            );
        if (info.side < sides.count) {
            shown.side = sides.sides[info.side].name;
            if (!sim::core::phases::unowned_seat(sides.sides[info.side], info))
                shown.logo = sides.sides[info.side].nameprefix;
        }
        if (info.colour < OA_KINGDOMS_PLAYER_COUNT)
            shown.colour = info.colour;
        setup::show_seat(*row, shown);
        for (auto& part : row->children) {
            const auto& name = part.name.text;
            // A watcher's own row keeps just the name and the ready lamp.
            if (slot == room.game().local_seat && room.watching(slot) &&
                !same_name(name, "PlayerName") && !same_name(name, "PlayerReady"))
                part.enabled = false;
            if (same_name(name, "PlayerName"))
                part.hittable = !seated || room.own_seat(slot) || room.may_reject(slot);
            else if (same_name(name, "PlayerReady"))
                part.hittable = slot == room.game().local_seat && !info.host;
            else if (same_name(name, "PlayerPing"))
                part.hittable = false;
            else if (same_name(name, "PlayerColor") || same_name(name, "PlayerTeam"))
                part.hittable = room.own_seat(slot);
        }
    }

    // A guest's box for the monarch rule is out of use from the start.
    if (auto* box = panel::find_deep(root, "MonarchDeath"); box != nullptr && !own.host)
        box->state = face::disabled;
    const auto rules = room.settings();
    const auto units = setup::show_rules(root, rules, room.unit_ceiling(), room.unit_floor(), true);

    constexpr int32_t lamp_gap = 1; // between a setting's words and its lamp
    std::vector<Widget> fields;
    // A slider the room moves itself has its arrows and its thumb after it.
    const auto add_with_parts = [&](Widget& control) {
        Widget flat;
        panel::append(flat, std::move(control));
        std::ranges::move(flat.children, std::back_inserter(fields));
    };
    for (auto& control : root.children) {
        const auto& name = control.name.text;
        if (same_name(name, room.may_choose_map() ? "ViewMap" : "Map"))
            continue;
        if (same_name(name, "PrivateChat")) {
            if (!runtime.war_room.dialogue)
                continue;
            control.hittable = true;
            control.state = runtime.public_chat ? face::checked_up : face::unchecked_up;
        }
        if (same_name(name, "MapName"))
            panel::caption_existing(control, setup::map_title(room.host_info().map_name));
        else if (same_name(name, "ViewMap")) {
            const auto* map = room.host_info().map_name;
            control.state = room_map_present(runtime, map) ? face::unpressed : face::disabled;
        } else if (same_name(name, "Play"))
            control.state = room.may_start() ? face::unpressed : face::disabled;
        if (same_name(name, "UserChat")) {
            // The layout's example says how a line of talk looks.
            const auto example = std::ranges::find_if(control.children, [](const auto& part) {
                return same_name(part.name.text, "ChatTemplate");
            });
            runtime.talk_row.clear();
            if (example != control.children.end()) {
                runtime.talk_row = std::move(example->children);
                control.children.erase(example);
            }
            add_with_parts(control);
            continue;
        }
        // The bar of the list of people moves its rows.
        if (same_name(name, "PeopleList") && runtime.war_room.dialogue) {
            add_with_parts(control);
            continue;
        }
        if (control.kind != Kind::group_box) {
            if (control.kind == Kind::check_box && setup::rule_ticked(rules, name))
                control.hittable = room.may_choose_rules();
            fields.push_back(std::move(control));
            continue;
        }
        const auto holds = [&](std::string_view part) {
            return std::ranges::any_of(control.children, [&](const auto& child) {
                return same_name(child.name.text, part);
            });
        };
        const bool row = holds("PlayerName");
        // Slow Game stands behind the unit limit, which took its place.
        const bool option = !holds("SlowGame") &&
                            (holds("NumberOfUnits") ||
                             std::ranges::any_of(control.children, [&](const auto& child) {
                                 return setup::rule_ticked(rules, child.name.text).has_value();
                             }));
        // A setting's words may take all the room before its lamp: the places the War Room's
        // layout gives them are too narrow for some.
        const auto lamp = std::ranges::find(control.children, Kind::check_box, [](const auto& c) {
            return c.kind;
        });
        if (option && lamp != control.children.end())
            for (auto& child : control.children)
                if (child.kind == Kind::static_widget && child.x < lamp->x)
                    child.width = std::max(child.width, lamp->x - lamp_gap - child.x);
        for (auto& child : control.children) {
            const auto& part = child.name.text;
            const bool player = part.starts_with("Player");
            if (row ? !player || !child.enabled : !option)
                continue;
            if (setup::rule_ticked(rules, part))
                child.hittable = room.may_choose_rules();
            add_with_parts(child);
        }
    }
    root.children = std::move(fields);
    panel::place_slider(
        root, units.range, units.position, units_slider_name, room.may_choose_units()
    );
    // A guest reads the host's number: the track stays lit and the rest is out of use.
    if (auto* track = panel::find(root, units_slider_name); track != nullptr && units.range > 0)
        track->state = face::normal;
}

bool prepare_setup(Runtime& runtime) {
    const auto rules = runtime.lan->settings();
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

    if (runtime.playable_sides.empty()) {
        for (int32_t i = 0; i < sides.count; ++i)
            if (sides.sides[i].commander[0])
                runtime.playable_sides.emplace_back(static_cast<uint8_t>(i), sides.sides[i].name);
    }
    prepare_room(runtime, *runtime.lan, sides);
    return true;
}

bool take_setup_input(Runtime& runtime, const MenuEvent& event) {
    if (runtime.options_dialog)
        return take_options_dialog(runtime, event);
    auto& screen = *runtime.skirmish;
    const auto before = screen.page();
    if (event.kind == MenuEvent::Kind::wheel) {
        const bool moved = screen.scroll(event.x, event.y, [&](int32_t first, int32_t last) {
            constexpr int32_t rows_per_notch = 3;
            return oa::ui::kit::wheel_offset(
                runtime.list_wheel, event.notches, rows_per_notch, first, last
            );
        });
        if (moved)
            bind_setup(runtime);
        return moved;
    }
    if (event.kind == MenuEvent::Kind::key && screen.navigate_maps([&](KingdomsListBox& list) {
            return choose_row(runtime, list, "MapNameTemplate", event);
        })) {
        runtime.last_list.reset();
        bind_setup(runtime);
        return true;
    }
    setup::Outcome result{};
    if (event.kind == MenuEvent::Kind::key) {
        runtime.last_list.reset();
        runtime.menu->sound_key(event.key);
        result = screen.key(setup_key(event.key), {event.shift, event.primary});
    } else {
        const bool named =
            event.kind == MenuEvent::Kind::move && point_at_room_brain(runtime, event.x, event.y);
        const bool changed = runtime.menu->handle(event) || named;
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
        else if (
            const auto& taken = screen.panel().children[*child];
            taken.kind == formats::gui::Kind::scroll_button
        )
            runtime.sound->press(taken);
    }
    if (result == setup::Outcome::failed) {
        fail(runtime, "Could not load the selected dialog.");
        return false;
    }
    if (result == setup::Outcome::back || result == setup::Outcome::accepted ||
        result == setup::Outcome::cancelled) {
        if (result == setup::Outcome::accepted) {
            runtime.pending.push_back("Selected " + screen.selection() + ".");
            if (before == setup::Page::choose_map && !runtime.in_room)
                runtime.network_map = screen.selection();
        }
        const auto map = screen.selection();
        const std::array pointer{runtime.menu->pointer_x(), runtime.menu->pointer_y()};
        const bool on_box = ui::gui::panel::stands_at(screen.panel(), pointer[0], pointer[1]);
        runtime.skirmish.reset();
        runtime.behind_dialog.reset();
        if (runtime.in_room) {
            if (result == setup::Outcome::accepted && before == setup::Page::choose_map)
                if (auto error = runtime.lan->choose_map(map); !error.empty())
                    return connection_error(runtime, std::move(error));
            if (!open_room(runtime))
                return false;
            if (on_box && pointer != runtime.map_box_pointer)
                runtime.menu->arrive(pointer[0], pointer[1]);
            else
                (void)runtime.menu->handle({MenuEvent::Kind::move, pointer[0], pointer[1]});
            return true;
        }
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
    if (result == setup::Outcome::refused)
        return show_message(
            runtime, {"ok", std::string(screen.refusal()), runtime.options.language()}
        );
    return true;
}

} // namespace runtime_calls

uint8_t skirmish_map_sweep(const sim::scenario::ActiveMapScript& script) noexcept {
    // Only a scenario's own rules end its match, and a seat they defeat loses its units.
    if (script.kind == scenario::MapScriptKind::scenario)
        return 1;
    if (script.kind != scenario::MapScriptKind::plain &&
        script.kind != scenario::MapScriptKind::cob)
        records::not_implemented("map defeat");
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
