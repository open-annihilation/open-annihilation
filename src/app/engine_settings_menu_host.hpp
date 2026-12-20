// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu overlay in runtime_engine_settings_menu.cpp. The OA
// button and the game medallion both open Games in the Library. The
// Settings button beside the OA button opens Settings. Both screens use
// the OA layer (oa_layer.hpp, runtime_library.cpp), which also holds the
// buttons and draws them (OaLayer::front_buttons); this gives it where they
// stand and opens what they ask for.
#pragma once

#include "oa/app/runtime.hpp"
#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/kit/looks.hpp"

namespace oa::app {

struct Runtime::EngineSettingsMenuHost {
    /// Returns the game switch's square on a main menu with two games,
    /// or an empty square when this launch fixed the game.
    [[nodiscard]] static oa::ui::frontend_renderer::SourceRect switch_rect(const Runtime& runtime);

    /// Tells whether the main menu's buttons show: the menu's own panel is
    /// drawn, no package owns the frame, and the dialog's fonts are there.
    ///
    /// @param runtime the runtime
    /// @return true while the buttons show and answer the pointer
    [[nodiscard]] static bool button_shown(Runtime& runtime);

    /// Returns where the OA button, which opens the Library, stands on the
    /// main menu's picture: left of the Settings button, a quarter of a
    /// button's side from it.
    ///
    /// @param runtime the runtime
    /// @return the button's square, in source pixels
    [[nodiscard]] static oa::ui::frontend_renderer::SourceRect button_rect(const Runtime& runtime);

    /// Returns where the Settings button stands on the main menu's picture:
    /// its bottom-right corner, or its top-right corner while an extension's
    /// overlay stands over the main menu.
    ///
    /// @param runtime the runtime
    /// @return the button's square, in source pixels
    [[nodiscard]] static oa::ui::frontend_renderer::SourceRect
    settings_button_rect(const Runtime& runtime);

    /// Returns the settings icon the Settings button, the in-game menu's
    /// OA button and the Settings dialog's header draw: its visible part,
    /// decoded on first use (OaLayer::settings_icon).
    ///
    /// @param runtime the runtime
    /// @return the icon's pixels, which last as long as the runtime; an
    ///         empty picture, which draws the OA mark, when it cannot be decoded
    [[nodiscard]] static oa::ui::frontend_renderer::RgbaPicture settings_icon(Runtime& runtime);

    /// Returns the mods icon the Library button and the Library's header
    /// draw: its visible part, decoded on first use.
    ///
    /// @param runtime the runtime
    /// @return the icon's pixels, which last as long as the runtime; an
    ///         empty picture, which draws the OA mark, when it cannot be decoded
    [[nodiscard]] static oa::ui::frontend_renderer::RgbaPicture mods_icon(Runtime& runtime);

    /// The buttons overlay's input: hovering and pressing the OA button and
    /// the Settings button, and the shortcut.
    ///
    /// @param context the screen context, with the input
    /// @param state unused
    /// @return 1 when the input was taken
    static int button_event(oa::app::ScreenContext* context, void* state);

    /// Draws the OA button and the Settings button over the composed main menu.
    ///
    /// @param context the screen context, with the frame
    /// @param state unused
    static void button_draw(oa::app::ScreenContext* context, void* state);

    /// Returns what the main menu's OA button wears: the attention dot while
    /// updates can be installed, and in the bottom right how many packages
    /// the player has added (mods, map packs, language packs and downloaded
    /// expansions), or a spinner while that number is not final. The first
    /// call builds the Library's model when it has not been built yet, so a
    /// frame drawn before the Library's tick still shows the count the
    /// catalogues already hold. A catalogue being fetched over a list that
    /// is already in keeps the number; the spinner shows only while no list
    /// has arrived and a fetch is still running.
    ///
    /// @param runtime the runtime
    /// @return the dot and the badge
    [[nodiscard]] static oa::ui::kit::OaButtonMark library_mark(Runtime& runtime);
};

} // namespace oa::app
