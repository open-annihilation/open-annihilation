// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The first-run setup and the welcome tour as a screen of the OA layer over a
// game's main menu. The steps, their words and their input are
// oa/ui/first_run. The game gives the walk it opens on and, through the host,
// what its own steps do and what is stored.
#pragma once

#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/oa_layer.hpp"

#include <cstdint>
#include <functional>
#include <string_view>

namespace oa::ui::oa_layer {

/// The name the first-run setup has on the layer.
inline constexpr std::string_view first_run_screen_name = "first-run";

/// The first-run setup over a game's main menu. It walks the steps of the
/// walk it was given, frames them on the window, and points the buttons step
/// at the menu's own OA buttons.
class FirstRunScreen final : public LayerScreen {
  public:

    /// What the setup asks of the game under it. A game without steps of its
    /// own leaves every member but choose_online and finish unset.
    struct Host {
        /// Next kept this choice of online features, which is not the one the
        /// setup opened on or was last told here. Next on that one stores nothing.
        std::function<void(bool on)> choose_online{};
        /// Skip, or the last step's button, ended the setup.
        std::function<void()> finish{};

        /// Returns the clock, in milliseconds. Unset, the system's.
        std::function<uint64_t()> now{};
        /// The least time between two pictures of the buttons step's pulse,
        /// in milliseconds; 0 draws it on every frame.
        uint32_t pulse_frame_ms{};

        /// Fills what the game's own steps show: the cards, the catalogue's
        /// note, the Library's count and a copy's progress. Returns true when
        /// any of it changed.
        std::function<bool(oa::ui::first_run::Session& session)> fill{};
        /// Continue was pressed on a step other than online features and the
        /// buttons. Returns false to stay on it. Unset, every step goes on.
        std::function<bool(oa::ui::first_run::Session& session)> leave_step{};
        /// The walk moved to another step, forward or back.
        std::function<void(oa::ui::first_run::Session& session, bool back)> entered{};
        /// Does what a control of the game's own steps asks. Skip and Quit
        /// are told here too, before the setup closes.
        std::function<
            void(oa::ui::first_run::Session& session, const oa::ui::first_run::Outcome& outcome)>
            ask{};
        /// A step was laid out for the window.
        std::function<void(oa::ui::first_run::Step step)> laid_out{};
        /// Makes ready the fonts a step's words need, before each drawing.
        std::function<void(const oa::ui::first_run::Session& session)> prepare_fonts{};
        /// The setup left the layer.
        std::function<void()> closed{};
    };

    /// Makes the setup.
    ///
    /// @param layer the layer it is pushed on, which outlives it
    /// @param opening the walk, the step it opens on, the online features
    ///     choice that is stored, and what else the game chose before it opened
    /// @param host what it asks of the game; choose_online and finish set
    FirstRunScreen(const OaLayer& layer, oa::ui::first_run::Model opening, Host host);

    /// Returns the step on screen.
    ///
    /// @return the step
    [[nodiscard]] oa::ui::first_run::Step step() const noexcept { return session_.model.step; }

    /// Returns the walk its steps are counted on.
    ///
    /// @return the walk
    [[nodiscard]] oa::ui::first_run::Walk walk() const noexcept { return session_.model.walk; }

    /// The welcome uses the game's sounds as the player walks its steps.
    ///
    /// @return true
    [[nodiscard]] bool button_sounds() const override { return true; }

    /// Returns the screen's name.
    ///
    /// @return first_run_screen_name
    [[nodiscard]] std::string_view name() const override { return first_run_screen_name; }

    /// Returns the room the step fills: the front end's, to the window's
    /// edges, or the match gallery's.
    ///
    /// @param view what the screen is placed on
    /// @return its place, at the scale its frame is fitted to
    [[nodiscard]] LayerPlacement placement(const LayerView& view) const override;

    /// Tells that the setup takes every input.
    ///
    /// @return true
    [[nodiscard]] bool modal() const override { return true; }

    /// Tells whether the menu under the setup darkens. The buttons step draws
    /// its own dim, with holes over both OA buttons.
    ///
    /// @return false on the buttons step
    [[nodiscard]] bool backdrop() const override { return opaque(); }

    /// Tells whether the setup covers its place.
    ///
    /// @return false on the buttons step, which leaves the menu showing
    ///     through the holes
    [[nodiscard]] bool opaque() const override {
        return step() != oa::ui::first_run::Step::buttons;
    }

    /// Lays the step out for the view, and keeps what it shows current.
    ///
    /// @param view what the screen is placed on
    void lay_out(const LayerView& view) override;

    /// Draws the step.
    ///
    /// @param canvas a picture of its place, at its scale
    void draw(const oa::ui::kit::Canvas& canvas) const override;

    /// Returns the fonts of the step's own size class, which it is laid out in.
    ///
    /// @return the fonts; null without any
    [[nodiscard]] const oa::ui::kit::Fonts* drawing_fonts() const override;

    /// Takes a pointer as one press.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the setup's points
    /// @param finger_reach a finger's reach; 0 for a mouse
    /// @return what the setup did
    LayerAnswer pointer(
        oa::app::ScreenInputKind kind, uint8_t button, oa::ui::kit::Point at, int32_t finger_reach
    ) override;

    /// Takes a pointer, including a double-click.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the setup's points
    /// @param finger_reach a finger's reach; 0 for a mouse
    /// @param clicks how many presses landed as one
    /// @return what the setup did
    LayerAnswer pointer_with_clicks(
        oa::app::ScreenInputKind kind,
        uint8_t button,
        oa::ui::kit::Point at,
        int32_t finger_reach,
        uint8_t clicks
    ) override;

    /// Takes a key. Escape does nothing on the language step. On the buttons
    /// step Escape and Enter finish the walk.
    ///
    /// @param pressed the key, as the kit names it
    /// @param sdl_key the key's SDL keycode
    /// @return what the setup did
    LayerAnswer key(oa::ui::kit::Key pressed, uint32_t sdl_key) override;

    /// On the language step, the next and previous focus actions move the
    /// carousel. On the game step they move between the places the game was
    /// found.
    ///
    /// @param action the gamepad action
    /// @return what the setup did; pass lets the action become a key
    LayerAnswer pad_action(oa::ui::pad_controls::Action action) override;

    /// Takes a turn of the wheel, which moves the carousel or scrolls a list
    /// that does not fit.
    ///
    /// @param at the pointer, in the setup's points
    /// @param notches how far the wheel turned; positive away from the player
    /// @return what the setup did
    LayerAnswer wheel(oa::ui::kit::Point at, float notches) override;

    /// Returns the step's controls.
    ///
    /// @return the step's display list
    [[nodiscard]] oa::ui::kit::DisplayList display_list() const override { return scene_.list; }

    /// Returns what the pointer and the keys are on.
    ///
    /// @return the hovered, pressed and focused controls
    [[nodiscard]] oa::ui::kit::Interaction interaction() const override {
        return session_.interaction;
    }

    /// Advances the carousel, the buttons step's pulse and a finished copy's
    /// countdown, and follows what the game's own steps show.
    ///
    /// @return redraw when what it draws changed
    LayerAnswer tick() override;

    /// Returns a number that changes with what the setup shows.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// Tells whether the revision covers all the setup draws. Fonts a game
    /// makes ready as it draws are outside it.
    ///
    /// @return true for a host without prepare_fonts
    [[nodiscard]] bool revision_covers_drawing() const override { return !host_.prepare_fonts; }

    /// Tells the host. Leaving without Skip or the last step's button stores
    /// nothing, so the setup returns.
    ///
    /// @param by_key the player closed it with a key
    void close(bool by_key) override;

    /// Follows what the game's own steps show, and lays the step out again
    /// when it moved.
    void refresh();

  private:

    /// Reads the clock.
    [[nodiscard]] uint64_t now() const;
    /// Fills what the step shows. Returns true when any of it changed.
    bool refill(const LayerView& view);
    /// Lays the step out again in the frame it has.
    void relayout();
    /// Moves to a step, whose focus is placed anew.
    void move_to(oa::ui::first_run::Step next, bool back);
    /// Does Continue on the step shown. Returns true when the setup is over.
    bool advance();
    /// Does what the player asked. Automatic progress stays quiet.
    LayerAnswer take(const oa::ui::first_run::Outcome& outcome, bool automatic = false);

    const OaLayer& layer_;
    Host host_;
    oa::ui::first_run::Session session_{}; ///< the step, what it shows and the focus
    oa::ui::first_run::Scene scene_{};     ///< the laid-out step
    oa::ui::kit::Frame frame_{};           ///< the frame it is laid out on
    const oa::ui::kit::Fonts* fonts_{};    ///< the fonts it was laid out in
    /// The step last laid out.
    oa::ui::first_run::Step laid_step_{oa::ui::first_run::Step::language};
    bool online_kept_{};   ///< the online features choice that is stored
    uint64_t ticked_{};    ///< the clock at the last tick
    uint32_t waited_ms_{}; ///< time since the step was last laid out
    uint64_t revision_{};  ///< counts the layouts
};

} // namespace oa::ui::oa_layer
