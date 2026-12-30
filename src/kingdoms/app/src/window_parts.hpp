// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The parts of the Kingdoms window that window.cpp and window_events.cpp both
// reach: SDL's window and cursor, the renderer host and the frame's texture,
// the pads, the devices the pushed events hold, and the menu's display.
#pragma once

#include "window.hpp"

#include "device_events.hpp"

#include "oa/app/shell/full_screen.hpp"
#include "oa/app/shell/game_window.hpp"
#include "oa/app/shell/hardware_cursor.hpp"
#include "oa/app/shell/memory_guard.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/app/shell/video_capture.hpp"
#include "oa/platform/render_probe.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/settings/settings.hpp"
#include "oa/ui/touch_gestures.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace oa::kingdoms::app {

struct Window::Parts {
    oa::app::GameWindow game{};
    SDL_Window* window{};
    /// The mode Alt+Enter last asked for and the Screen size full screen uses.
    oa::app::FullScreenSwitch full_screen{};
    /// The system cursors made from the game's cursor frames, kept until the
    /// window closes.
    oa::app::HardwareCursorCache cursors{};
    oa::app::RendererHost host{};
    oa::app::TiledTexture texture{};
    /// What draws over the frame, and where the frame last lay.
    WindowLayer layer{};
    PresentedFrame shown{};
    /// The game's cursor over the layer.
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> pointer{
        nullptr, SDL_DestroyTexture
    };
    /// Where the last pointer event was, in the window's own pixels.
    std::optional<oa::ui::kit::Point> pointer_at{};
    /// The pad placed the system pointer here. The mouse move that reports it is not the player's.
    bool drop_warp{};
    float warp_x{};
    float warp_y{};
    /// Counts taps across pumps without changing the menus' double-click flag.
    oa::ui::touch_gestures::Recogniser taps{};
    /// SDL subsystems opened by this window, including those shared with the shell.
    SDL_InitFlags subsystems{};
    /// True from open() until quit_sdl() finishes the session this window started.
    bool sdl_started{};
    bool uploaded{};
    /// Where each frame shown is copied to; null for nowhere.
    oa::ui::frontend_renderer::Surface* copy_into{};
    /// The devices an input file drives.
    oa::app::automation::ScriptedDevices scripted{};
    /// Whether the renderer's pixel-art scale mode works, once probed.
    std::optional<bool> pixelart{};
    /// A reader's button press in the menu's own points, for the next pump.
    std::optional<oa::ui::kit::Point> reader_press{};
    /// The system changed the keyboard's layout since take_keyboard_change().
    bool keyboard_changed{};
    /// The window gained or lost the input focus since take_focus_change().
    std::optional<bool> focus_note{};
    oa::ui::settings::MenuDisplay display{};
    uint64_t last_present{};
    uint64_t present_wait{}; ///< nanoseconds the last present waited to be due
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
    /// The window cannot present the turned view from the card in this run,
    /// so its pictures are read back.
    bool card_presentation_refused{};
    /// What the probe found of the renderer the window presents the turned
    /// view through, while it does.
    std::optional<oa::platform::render_probe::AdapterFacts> card_facts{};
    /// The renderer that drew the last battle frame shown.
    std::optional<oa::ui::engine_settings::Renderer> last_drawn{};
    /// The run's video (--capture-video), while it is captured.
    std::unique_ptr<oa::app::VideoCapture> capture{};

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

    /// Makes the window present through the device the turned view draws on
    /// while that view shows, and through the walk's renderer otherwise. The
    /// textures go with the old renderer, and each is made again as it is
    /// drawn.
    ///
    /// @param turned the next frame shows the turned view, drawn by a card
    void follow_card(bool turned);

    /// Has the turned view's pictures read back for the rest of the run, as
    /// they are where the window cannot present them from the card.
    ///
    /// @param reason why
    void refuse_card_presentation(const std::string& reason);

    /// Opens the battle's card on the window's renderer.
    ///
    /// @return CardStop::none once it can draw
    [[nodiscard]] CardResult open_card();

    /// Takes a failure of the battle's card. One that comes while the window
    /// presents the turned view from the card puts the window back on the
    /// walk's renderer, where the next frame is drawn; any other stops the
    /// card (drop_card).
    ///
    /// @param failure why it failed
    /// @return true when the window left the card's renderer
    bool take_card_failure(const CardResult& failure);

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

    /// Draws the game's cursor over the layer, in the window's pixels.
    ///
    /// @param over the cursor
    /// @param frame where the frame is drawn, in the window's pixels
    /// @param frame_width the frame's width, in its own pixels
    void draw_cursor_over(const CursorOver& over, const SDL_FRect& frame, int frame_width);

    /// Shows a frame, as Window::present is asked to; `over` is the cursor over the screens in front.
    void show(
        const oa::kingdoms::present::surface::Frame& frame,
        bool changed,
        const std::filesystem::path* snapshot,
        const CursorOver* over,
        const BattleShown* battle
    );

    /// Copies the window's picture into copy_into, before it is shown.
    ///
    /// @param placed where the frame lies, in the window's pixels
    void copy_picture(const SDL_FRect& placed);

    /// Destroys every texture made on the renderer.
    void drop_textures() noexcept;

    /// Lets go of what the turned view made on the host's device, which may go.
    void release_live() noexcept;

    /// Makes the renderer again after a lost device, with a new texture.
    void remake();
};

} // namespace oa::kingdoms::app
