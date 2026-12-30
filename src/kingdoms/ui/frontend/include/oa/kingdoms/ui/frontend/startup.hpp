// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's records and front-end startup.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"

#include <cstdint>
#include <memory>

namespace oa::kingdoms::ui::frontend {

/// Method table stored on the main menu after its file is loaded.
struct MainMenuMethods {};

/// Main menu. The method table is stored after the menu file is loaded and
/// before the skirmish choice.
struct MainMenu {
    const MainMenuMethods* methods = nullptr;
    uint8_t carried[153]{};
};

/// Battle menu opened after a game is joined.
struct BattleMenu {
    uint8_t carried[436]{};
};

/// What the front end keeps beside the match record.
///
/// `player_name` holds at most 16 characters. The two menus are owned here.
struct FrontendBootState {
    char player_name[17]{};
    std::unique_ptr<MainMenu> main_menu{};
    std::unique_ptr<BattleMenu> battle_menu{};
};

/// Calls the game list does not make itself when it returns to the main menu
/// or joins a listed game.
///
/// An unset call ends the program and names the call. `explain_join` returns 0
/// when the join failed. `construct_menu` is followed by the method table, then
/// `choose_skirmish`.
struct FrontendBootHooks {
    void* context = nullptr;
    int32_t (*explain_join)(
        void* context,
        uint32_t first,
        uint32_t second,
        uint32_t third,
        uint32_t fourth,
        uint32_t seat,
        int32_t tail
    ) = nullptr;
    void (*construct_menu)(void* context, MainMenu* menu, const char* file, int32_t flag) = nullptr;
    void (*choose_skirmish)(void* context, MainMenu* menu) = nullptr;
    void (*open_battle)(void* context, BattleMenu* menu, int32_t kind, int32_t flag) = nullptr;
};

/// Method table stored on the main menu.
///
/// @return the table
[[nodiscard]] const MainMenuMethods& main_menu_methods();

} // namespace oa::kingdoms::ui::frontend
