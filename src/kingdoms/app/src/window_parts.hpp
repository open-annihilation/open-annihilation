// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The parts of the Kingdoms window that window.cpp and window_events.cpp both
// reach: SDL's window and cursor, the renderer host and the frame's texture,
// the pads, the devices the pushed events hold, and the menu's display.
#pragma once

#include "window.hpp"

#include "device_events.hpp"

#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/hardware_cursor.hpp"
#include "oa/app/shell/memory_guard.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/settings/settings.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace oa::kingdoms::app {

struct Window::Parts {
    SDL_Window* window{};
    /// The mode Alt+Enter last asked for and the Screen size full screen uses.
    oa::app::FullScreenSwitch full_screen{};
    /// The system cursors made from the game's cursor frames, kept until the
    /// window closes.
    oa::app::HardwareCursorCache cursors{};
    oa::app::RendererHost host{};
    oa::app::TiledTexture texture{};
    /// The dialog's picture, and the revision of it the texture holds.
    oa::app::TiledTexture dialog{};
    std::optional<uint64_t> dialog_revision{};
    /// The game's cursor over a dialog.
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> pointer{
        nullptr, SDL_DestroyTexture
    };
    /// Where the last pointer event was, in the window's own pixels.
    std::optional<oa::ui::kit::Point> pointer_at{};
    /// SDL subsystems opened by this window, including those shared with the shell.
    SDL_InitFlags subsystems{};
    /// True from open() until SDL_Quit() finishes the session this window started.
    bool sdl_started{};
    /// Pads connected while this menu is open.
    std::map<SDL_JoystickID, std::unique_ptr<SDL_Gamepad, decltype(&SDL_CloseGamepad)>> pads{};
    bool uploaded{};
    /// The keys, buttons and pointer the pushed events hold.
    oa::app::automation::HeldDevices held{};
    /// The typed text the events of the last push point at.
    std::deque<std::string> typed{};
    /// Whether the renderer's pixel-art scale mode works, once probed.
    std::optional<bool> pixelart{};
    /// A reader's button press in the menu's own points, for the next pump.
    std::optional<oa::ui::kit::Point> reader_press{};
    oa::ui::settings::MenuDisplay display{};
    uint64_t last_present{};
    /// The machine's physical memory in bytes; 0 when the system does not say.
    uint64_t memory{};
    /// The renderer the battle asks for; null for the game's default.
    const oa::app::BattleRendererChoice* battle_renderer{};
    /// Says whether the machine has room for the card's pictures.
    oa::app::render_policy::MemoryGuard guard{};
    /// The battle's card. It goes before the renderer it is open on.
    BattleCard card{};
    /// The packed frame over the card's picture.
    oa::app::TiledTexture over_card{};
    uint32_t card_frames{}; ///< battle frames the card was given
    /// The renderer that drew the last battle frame shown.
    std::optional<oa::ui::engine_settings::Renderer> last_drawn{};

    /// Fills what the window knows of the tier's facts.
    ///
    /// @param[in,out] inputs the host's facts
    /// @param asked the renderer the battle asks for
    void fill_tier(
        oa::app::render_policy::TierInputs& inputs, oa::ui::engine_settings::Renderer asked
    ) const;

    /// Tells whether the card may draw the next battle frame, opening it the
    /// first time (CardPort::ready).
    bool card_ready();

    /// Stops the card for the run: strikes a failed call against the driver,
    /// ends the stage of its first frames and gives its pictures back.
    ///
    /// @param failure why it stops
    /// @param drop the same for the render policy
    void drop_card(const CardResult& failure, oa::app::render_policy::FullDrop drop);

    /// Draws the card's picture and the packed frame over it.
    ///
    /// @param frame the packed frame
    /// @param battle the battlefield in it
    /// @param scale_mode how both are scaled to the window
    void draw_over_card(
        const oa::kingdoms::present::surface::Frame& frame,
        const BattleShown& battle,
        SDL_ScaleMode scale_mode
    );

    /// Whether the pixel-art scale mode works, probed once on a renderer
    /// that is not SDL's software renderer.
    bool pixelart_works();

    /// Draws a dialog and the cursor over the frame, in the window's pixels.
    ///
    /// @param layer the dialog
    /// @param frame where the frame is drawn, in the window's pixels
    /// @param frame_width the frame's width, in its own pixels
    void draw_dialog(const DialogLayer& layer, const SDL_FRect& frame, int frame_width);

    /// Destroys every texture made on the renderer.
    void drop_textures() noexcept;

    /// Makes the renderer again after a lost device, with a new texture.
    void remake();
};

} // namespace oa::kingdoms::app
