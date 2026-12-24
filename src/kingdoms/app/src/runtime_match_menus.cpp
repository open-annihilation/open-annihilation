// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's menus: opening an installation panel over the menu or the
// battle, the F2 pause menu, and closing or entering a panel.

#include "runtime_calls.hpp"

#include "oa/kingdoms/netgame/launch.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

bool open_panel(
    Runtime& runtime, const char* name, Destination next, oa::formats::gui::Widget* prepared
) {
    drop_message(runtime);
    runtime.slider_held.reset();
    if (runtime.room && same_name(name, kSkirmishScreen))
        runtime.panel_root = runtime.room->panel;
    else if (prepared) {
        // The menu has already loaded and initialized these controls.
        runtime.panel_root = std::move(*prepared);
    } else if (auto error = read_panel(*runtime.store, name, runtime.panel_root); !error.empty()) {
        fail(runtime, std::move(error));
        return false;
    }
    runtime.single_player = std::string_view(name) == "f2menusingleplayer";
    runtime.in_setup = same_name(name, kSkirmishScreen);
    runtime.map_picture.reset();
    runtime.viewing_map = same_name(name, "viewmap");
    const bool choosing_map = same_name(name, "choosemap");
    const bool map_dialog = choosing_map || runtime.viewing_map;
    const bool address = same_name(name, "entertcpipaddress");
    if (!map_dialog && !address)
        runtime.lan_background.reset();
    const bool opening = !runtime.lan_background && (map_dialog || address);
    if (opening)
        runtime.lan_background = runtime.composed;
    if (opening && choosing_map) {
        const auto& maps = runtime.room_maps;
        const auto current = std::ranges::find_if(maps, [&](const auto& item) {
            return same_name(item, runtime.lan->host_info().map_name);
        });
        runtime.map_list = {};
        runtime.map_list.item_count = static_cast<int32_t>(maps.size());
        if (current != maps.end())
            runtime.map_list.selection = static_cast<int32_t>(current - maps.begin());
    }
    runtime.in_room = map_dialog || same_name(name, room_panel(runtime));
    runtime.in_multiplayer = runtime.in_room || address || same_name(name, "selectgame");
    if ((runtime.in_setup || runtime.in_multiplayer) && !prepare_captions(runtime))
        return false;
    if (runtime.in_multiplayer && !runtime.in_room && !address && runtime.lan &&
        runtime.lan->stage() <= LanStage::listed)
        show_listing(runtime);
    if ((runtime.in_setup || runtime.in_room) && !prepare_setup(runtime))
        return false;
    if (map_dialog)
        runtime.map_picture.emplace().read(
            *runtime.store,
            runtime.viewing_map ? std::string(runtime.lan->host_info().map_name)
                                : runtime.room_maps.at(runtime.map_list.selection),
            runtime.played_side(),
            runtime.user_folder
        );
    if (!runtime.in_setup && !runtime.in_multiplayer && next == Destination::pause &&
        runtime.binding && runtime.pause_mode == SaveMode::multiplayer &&
        !runtime.binding->control_enabled()) {
        for (auto& widget : runtime.panel_root.children) {
            if (widget.name.text == "Control") {
                widget.state = 0;
                widget.enabled = false;
                widget.hittable = false;
            }
        }
    }
    if (next == Destination::confirm_exit) {
        auto& children = runtime.panel_root.children;
        const auto message = std::find_if(children.begin(), children.end(), [](const auto& child) {
            return child.name.text == "Message";
        });
        if (message == children.end() ||
            static_cast<size_t>(message->state) >= message->texts.size()) {
            fail(runtime, "The exit question has no message field.");
            return false;
        }
        auto& caption = message->texts[static_cast<size_t>(message->state)];
        set_hover_text(
            caption,
            cross_platform_caption(ui::language::wording(nullptr, "SURRENDER_BATTLE_TO_WINDOWS"))
        );
        runtime.pending.push_back(caption.text.text);
    }
    runtime.dialog = next;
    // The room's panel is made again whenever the other player changes a setting.
    if (runtime.menu && runtime.menu->chatting())
        runtime.room_typed = runtime.menu->edit_text();
    if (!runtime.in_room)
        runtime.room_typed.clear();
    // A panel can replace another over the same covered menu. The pointer is
    // where the last live panel left it. A paused battle has neither menu.
    const auto* previous = runtime.menu ? runtime.menu.get() : runtime.covered_menu.get();
    MenuEvent pointer{MenuEvent::Kind::move};
    if (previous) {
        pointer.x = previous->pointer_x();
        pointer.y = previous->pointer_y();
    }
    if (!runtime.covered_menu)
        runtime.covered_menu = std::move(runtime.menu);
    if (map_dialog)
        runtime.menu = std::make_unique<MenuInput>(
            runtime.panel_root,
            nullptr,
            nullptr,
            runtime.sound.get(),
            false,
            runtime.lan->host_info().map_name,
            runtime.viewing_map ? std::string_view{}
                                : std::string_view(runtime.room_maps.at(runtime.map_list.selection))
        );
    else
        runtime.menu =
            std::make_unique<MenuInput>(runtime.panel_root, nullptr, nullptr, runtime.sound.get());
    // The room of an online battle is drawn on every frame, and its caret blinks.
    if (runtime.in_room && !runtime.war_room_launch_active)
        runtime.menu->hold_caret();
    if (!runtime.room_typed.empty())
        runtime.menu->set_chat(runtime.room_typed, {});
    if (runtime.in_setup)
        runtime.menu->bind_skirmish(solo_rules(runtime));
    if (address) {
        if (!runtime.lan) {
            runtime.lan = std::make_unique<LanRoom>(false, std::cout);
            runtime.lan->set_loadout(
                runtime.profile.get(), runtime.mutators, runtime.mutators_folder
            );
        }
        if (const auto given = oa::platform::environment_value("OA_KINGDOMS_JOIN_ADDRESS"))
            runtime.menu->set_address_text(*given);
        else
            runtime.menu->exchange_address(runtime.lan->state().game, runtime.options, true);
    }
    // A battle's own menu handles its Options and Game Information buttons.
    if (!runtime.in_setup && !runtime.in_multiplayer && runtime.options_installed &&
        !runtime.binding)
        runtime.menu->enable_options();
    if (runtime.in_setup || runtime.in_multiplayer) {
        (void)runtime.menu->handle(pointer);
        runtime.pending.push_back(
            runtime.in_multiplayer ? std::string("Multiplayer screen ") + name
                                   : "Skirmish setup: " + runtime.seats.player + " against " +
                                         runtime.seats.computer + "."
        );
    }
    runtime.oa_screens->open_menu(name);
    return true;
}

bool open_pause(Runtime& runtime) {
    if (runtime.showing_battle) {
        auto& menus = live_battle_menus(*runtime.battle, *runtime.launch);
        // A tournament's host cannot change the rules once it is played.
        menus.restrict_control = netgame::launch::net_get_online_launch_block()->tournament != 0;
        runtime.binding.emplace(menus);
    }
    if (runtime.binding) {
        if (!runtime.binding->open(runtime.pause_mode)) {
            fail(runtime, "The battle desktop could not open F2.");
            return false;
        }
    } else {
        const auto hover = runtime.menu->hover_name();
        runtime.pause_mode = runtime.saves                      ? runtime.saves->mode
                             : same_name(hover, "PlayComputer") ? SaveMode::skirmish
                             : same_name(hover, "PlayPlayer")   ? SaveMode::multiplayer
                                                                : SaveMode::campaign;
    }
    if (runtime.showing_battle)
        runtime.paused = std::make_unique<PausedBattle>(runtime);
    return open_panel(runtime, menus::resource(runtime.pause_mode, Destination::pause));
}

void close_panel(Runtime& runtime) {
    leave_online(runtime);
    if (runtime.in_setup || runtime.story || runtime.in_multiplayer)
        runtime.sound->prepare_menu();
    if (runtime.in_setup || runtime.in_multiplayer || runtime.story) {
        runtime.story.reset();
        runtime.in_setup = false;
        runtime.playable_sides.clear();
        runtime.maps.clear();
        runtime.map_list = {};
        runtime.lan_background.reset();
        runtime.in_multiplayer = false;
        runtime.in_room = false;
        runtime.lan.reset();
        runtime.covered_menu = std::make_unique<MenuInput>(
            runtime.root, nullptr, runtime.panels.get(), runtime.sound.get()
        );
        if (runtime.options_installed)
            runtime.covered_menu->enable_options();
        // A score panel returns to a fresh main menu, including its pointer.
        if (runtime.room)
            runtime.room.reset();
        else
            (void)runtime.covered_menu->handle(
                {MenuEvent::Kind::move, runtime.menu->pointer_x(), runtime.menu->pointer_y()}
            );
    }
    runtime.menu = std::move(runtime.covered_menu);
    runtime.panel_root = oa::formats::gui::Widget{};
    runtime.oa_screens->open_menu(runtime.script.earlier_menu ? "mainmenu" : "mainmenu1");
}

void enter_panel(Runtime& runtime) {
    auto& panels = *runtime.panels;
    runtime.covered_menu = std::move(runtime.menu);
    runtime.menu = std::make_unique<MenuInput>(*panels.root, nullptr, nullptr, runtime.sound.get());
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
