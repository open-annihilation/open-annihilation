// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's menus: opening an installation panel over the menu or the
// battle, the F2 pause menu, and closing or entering a panel.

#include "runtime_calls.hpp"

#include "oa/kingdoms/netgame/launch.hpp"

#include <algorithm>

namespace oa::kingdoms::app {

namespace runtime_calls {

bool open_panel(
    Runtime& runtime, const char* name, Destination next, oa::formats::gui::Widget* prepared
) {
    drop_message(runtime);
    runtime.slider_held.reset();
    const std::string left = runtime.panel_root.name.text;
    if (prepared) {
        // The menu has already loaded and initialized these controls.
        runtime.panel_root = std::move(*prepared);
    } else if (auto error = read_panel(*runtime.store, name, runtime.panel_root); !error.empty()) {
        fail(runtime, std::move(error));
        return false;
    }
    runtime.single_player = std::string_view(name) == "f2menusingleplayer";
    runtime.in_setup = false;
    const bool address = same_name(name, "entertcpipaddress");
    if (!address)
        runtime.lan_background.reset();
    else if (!runtime.lan_background)
        runtime.lan_background = runtime.composed;
    runtime.in_room = same_name(name, room_panel(runtime));
    runtime.in_multiplayer = runtime.in_room || address || same_name(name, "selectgame");
    if (runtime.in_multiplayer && !prepare_captions(runtime))
        return false;
    if (runtime.in_multiplayer && !runtime.in_room && !address && runtime.lan &&
        runtime.lan->stage() <= LanStage::listed)
        show_listing(runtime);
    if (runtime.in_room && !prepare_setup(runtime))
        return false;
    if (!runtime.in_multiplayer && next == Destination::pause && runtime.binding &&
        runtime.pause_mode == SaveMode::multiplayer && !runtime.binding->control_enabled()) {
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
    const bool reached = previous && previous->reached();
    if (previous) {
        pointer.x = previous->pointer_x();
        pointer.y = previous->pointer_y();
    }
    if (!runtime.covered_menu)
        runtime.covered_menu = std::move(runtime.menu);
    runtime.menu =
        std::make_unique<MenuInput>(runtime.panel_root, false, nullptr, runtime.sound.get());
    // A battle room is drawn on every frame, and the caret of its line of talk blinks.
    if (runtime.in_room && !runtime.war_room_launch_active)
        runtime.menu->wake_caret();
    if (!runtime.room_typed.empty())
        runtime.menu->set_chat(runtime.room_typed, {});
    if (runtime.room_open())
        runtime.menu->bind_room_rules();
    if (address) {
        if (!runtime.lan) {
            runtime.lan = new_room(runtime, false);
            runtime.lan->set_loadout(
                runtime.played_profile.get(), runtime.mutators, runtime.mutators_folder
            );
        }
        if (const auto given = oa::platform::environment_value("OA_KINGDOMS_JOIN_ADDRESS"))
            runtime.menu->set_address_text(*given);
        else
            runtime.menu->exchange_address(runtime.lan->state().game, runtime.options, true);
    }
    // A battle's own menu handles its Options and Game Information buttons.
    if (!runtime.in_multiplayer && runtime.options_installed && !runtime.binding)
        runtime.menu->enable_options();
    if (runtime.in_multiplayer) {
        // A panel made anew where it stood keeps the help under the pointer. A pointer that has
        // not moved since the panel came still has none.
        if (reached && same_name(left, runtime.panel_root.name.text))
            (void)runtime.menu->handle(pointer);
        else
            runtime.menu->arrive(pointer.x, pointer.y);
        runtime.pending.push_back(std::string("Multiplayer screen ") + name);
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
        // F2 previews the button under the pointer even before its first move.
        const auto name = runtime.menu->pointed_name();
        runtime.pause_mode = runtime.saves                     ? runtime.saves->mode
                             : same_name(name, "PlayComputer") ? SaveMode::skirmish
                             : same_name(name, "PlayPlayer")   ? SaveMode::multiplayer
                                                               : SaveMode::campaign;
    }
    if (runtime.showing_battle)
        runtime.paused = std::make_unique<PausedBattle>(runtime);
    return open_panel(runtime, menus::resource(runtime.pause_mode, Destination::pause));
}

void leave_battle_menu(Runtime& runtime) {
    if (!runtime.showing_battle || !runtime.battle || !battle_menu_open(*runtime.battle))
        return;
    close_battle_menu(*runtime.battle, runtime.pending);
    runtime.oa_screens->open_menu(battle_parent(runtime));
}

void close_panel(Runtime& runtime) {
    leave_online(runtime);
    // A battle that has just ended may have left no menu.
    const int32_t x = runtime.menu ? runtime.menu->pointer_x() : 0;
    const int32_t y = runtime.menu ? runtime.menu->pointer_y() : 0;
    if (runtime.in_setup || runtime.story || runtime.in_multiplayer)
        runtime.sound->prepare_menu();
    if (runtime.in_setup || runtime.in_multiplayer || runtime.story) {
        runtime.story.reset();
        close_campaign_packs(runtime);
        runtime.in_setup = false;
        runtime.playable_sides.clear();
        runtime.lan_background.reset();
        runtime.in_multiplayer = false;
        runtime.in_room = false;
        end_room(runtime);
        runtime.covered_menu = std::make_unique<MenuInput>(
            runtime.root, runtime.demo, runtime.panels.get(), runtime.sound.get()
        );
        if (runtime.options_installed)
            runtime.covered_menu->enable_options();
    }
    runtime.menu = std::move(runtime.covered_menu);
    runtime.menu->arrive(x, y);
    runtime.panel_root = oa::formats::gui::Widget{};
    runtime.oa_screens->open_menu(runtime.script.earlier_menu ? "mainmenu" : "mainmenu1");
}

void enter_panel(Runtime& runtime) {
    auto& panels = *runtime.panels;
    runtime.covered_menu = std::move(runtime.menu);
    runtime.menu = std::make_unique<MenuInput>(*panels.root, false, nullptr, runtime.sound.get());
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
