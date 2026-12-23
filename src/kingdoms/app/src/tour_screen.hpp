// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The welcome tour as a screen of the OA layer over Kingdoms' main menu. Its
// steps, their words and their input are oa/ui/first_run. The buttons step
// dims the menu itself and leaves both OA buttons showing.
#pragma once

#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/oa_layer.hpp"

#include <cstdint>
#include <functional>

namespace oa::kingdoms::app {

/// The welcome tour over the main menu: online features, then the OA buttons.
class TourScreen final : public oa::ui::oa_layer::LayerScreen {
  public:

    /// What the tour asks of the game under it.
    struct Host {
        std::function<bool()> windowed;          ///< a title bar names the game
        std::function<uint32_t()> now;           ///< the clock, in milliseconds
        std::function<void(bool)> choose_online; ///< Next kept this choice of online features
        std::function<void()> finish;            ///< Skip or Start playing ended the tour
    };

    /// Makes the tour on its first step.
    ///
    /// @param layer the layer it is pushed on, which outlives it
    /// @param host what it asks of the game; every member set
    /// @param online_on Turn on online features is chosen as it opens
    TourScreen(const oa::ui::oa_layer::OaLayer& layer, Host host, bool online_on);

    /// Returns the step on screen.
    ///
    /// @return the step
    [[nodiscard]] oa::ui::first_run::Step step() const noexcept { return session_.model.step; }

    /// Returns the screen's name.
    ///
    /// @return "first-run"
    [[nodiscard]] std::string_view name() const override { return "first-run"; }

    /// Returns where the tour shows: over the whole picture.
    ///
    /// @param view what it is placed on
    /// @return its place, at the scale its frame is fitted to
    [[nodiscard]] oa::ui::oa_layer::LayerPlacement
    placement(const oa::ui::oa_layer::LayerView& view) const override;

    /// Tells whether the tour takes every input.
    ///
    /// @return true
    [[nodiscard]] bool modal() const override { return true; }

    /// Tells whether the menu under the tour darkens.
    ///
    /// @return true but on the buttons step, which darkens it itself
    [[nodiscard]] bool backdrop() const override { return opaque(); }

    /// Tells whether the tour covers its place.
    ///
    /// @return true but on the buttons step, which leaves the OA buttons showing
    [[nodiscard]] bool opaque() const override {
        return step() != oa::ui::first_run::Step::buttons;
    }

    /// Lays the step out for a view.
    ///
    /// @param view what it is placed on
    void lay_out(const oa::ui::oa_layer::LayerView& view) override;

    /// Draws the step.
    ///
    /// @param canvas a picture of its place, at its scale
    void draw(const oa::ui::kit::Canvas& canvas) const override;

    /// Returns the fonts the step was laid out in.
    ///
    /// @return the fonts; null before the first layout
    [[nodiscard]] const oa::ui::kit::Fonts* drawing_fonts() const override;

    /// Takes the pointer.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button, 1 for the left; 0 for a move
    /// @param at the pointer, in the tour's points
    /// @param finger_reach how far a finger's press may lie from a control; 0 for a mouse
    /// @return what the tour did
    oa::ui::oa_layer::LayerAnswer pointer(
        oa::app::ScreenInputKind kind, uint8_t button, oa::ui::kit::Point at, int32_t finger_reach
    ) override;

    /// Takes a key's press.
    ///
    /// @param pressed the key, as the kit names it
    /// @param sdl_key the key's SDL keycode
    /// @return what the tour did
    oa::ui::oa_layer::LayerAnswer key(oa::ui::kit::Key pressed, uint32_t sdl_key) override;

    /// Takes a turn of the wheel.
    ///
    /// @param at the pointer, in the tour's points
    /// @param notches how far the wheel turned; positive away from the player
    /// @return what the tour did
    oa::ui::oa_layer::LayerAnswer wheel(oa::ui::kit::Point at, float notches) override;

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

    /// Moves the buttons step's pulse by the time since the last frame.
    ///
    /// @return what the tour did
    oa::ui::oa_layer::LayerAnswer tick() override;

    /// Returns a number that changes with what the tour shows.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// Tells whether the revision covers all the tour draws.
    ///
    /// @return true
    [[nodiscard]] bool revision_covers_drawing() const override { return true; }

    /// Closes nothing: only the tour's own buttons end it.
    void close(bool /*by_key*/) override {}

  private:

    /// Lays the step out again in the frame it has.
    void lay_out_step();
    /// Does what the player asked.
    oa::ui::oa_layer::LayerAnswer take(const oa::ui::first_run::Outcome& outcome);

    const oa::ui::oa_layer::OaLayer& layer_;
    Host host_;
    oa::ui::first_run::Session session_{};
    oa::ui::first_run::Scene scene_{};
    oa::ui::kit::Frame frame_{};
    const oa::ui::kit::Fonts* fonts_{}; ///< the fonts it was laid out in
    uint32_t ticked_{};                 ///< the clock at the last frame
    uint32_t waited_ms_{};              ///< time since the pulse was last drawn
    uint64_t revision_{};
};

} // namespace oa::kingdoms::app
