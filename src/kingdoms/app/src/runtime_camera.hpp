// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms battle's view: the middle-button pan, the wheel's zoom and the
// camera chords, all through the battle camera both games share.
#pragma once

#include "oa/app/shell/battle_camera.hpp"
#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/kingdoms/present/live/battle_camera.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/key_bindings/layout.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

struct LiveBattle;
struct MenuEvent;

/// What the player chose for the battle's camera.
struct CameraChoices {
    oa::ui::engine_settings::EngineSettings settings{}; ///< the Controls settings
    oa::ui::key_bindings::Resolved layout{};            ///< the active key layout's bindings
    oa::ui::key_bindings::Platform platform{};          ///< which key Primary means
    std::string problem{}; ///< why the chosen layout is not the one in use, or empty
};

/// Reads the player's camera settings and key layout.
///
/// @param preferences the preferences file, or nothing for the defaults
/// @param user_folder the folder that holds the installed key layouts
/// @return the settings and the resolved layout
[[nodiscard]] CameraChoices read_camera_choices(
    const std::optional<std::filesystem::path>& preferences,
    const std::filesystem::path& user_folder
);

/// Tells whether a battle's camera has been given the player's choices.
///
/// @param battle the running battle
[[nodiscard]] bool battle_camera_ready(const LiveBattle& battle);

/// Gives a battle's camera the player's choices, at once.
///
/// @param[in,out] battle the running battle
/// @param choices the settings and the layout
void set_battle_camera(LiveBattle& battle, const CameraChoices& choices);

namespace match_calls {

struct Setup;

/// One battle's shared camera, and the scale its zoom gives the playfield.
///
/// While the view is zoomed, the match's play area, visible spans and sort
/// rows describe the map pixels in view. The world is drawn at that size and
/// then scaled into the playfield, so every renderer shows the same zoom.
class MatchCamera {
  public:

    /// @param state the match, which owns this camera
    explicit MatchCamera(Setup& state);

    /// Takes the player's settings and layout.
    void choose(const CameraChoices& choices);

    /// Offers a device event to the pan and the zoom.
    ///
    /// @param event the device event
    /// @param io the same event as the battle's camera chords read it
    /// @return true when the event must not reach the battle
    bool take(const MenuEvent& event, const present::live::BattleIo& io);

    /// Pans and eases the zoom by one display frame.
    void step();

    /// @return true while the playfield does not show one pixel for each map pixel
    [[nodiscard]] bool zoomed() const noexcept { return shown_zoom_ != 1.0F; }

    /// @return the camera chords of the active layout
    [[nodiscard]] const std::vector<present::live::ResolvedChord>& chords() const noexcept {
        return chords_;
    }

    /// @return which physical key Primary means
    [[nodiscard]] const oa::ui::key_bindings::Platform& platform() const noexcept {
        return platform_;
    }

    /// @return the playfield's rectangle on the screen, whatever the zoom
    [[nodiscard]] const present::core::PictureRect& screen_area() const noexcept { return screen_; }

    /// Returns a wheel turn as the player's settings have it.
    ///
    /// @param notches the wheel's travel, positive away from the player
    [[nodiscard]] float wheel(float notches) const noexcept;

    /// Hands a zoomed view to the live picture, which can also turn it.
    void hand_to_live();

    /// Puts the pointer at the map scale the playfield is drawn at.
    ///
    /// @return true when it was moved, and release_pointer must follow
    bool map_pointer();

    /// Puts the pointer back on the screen.
    void release_pointer();

    /// @return true between map_pointer and release_pointer
    [[nodiscard]] bool pointer_mapped() const noexcept { return native_pointer_.has_value(); }

    /// Starts a zoomed frame's world on a picture of the map pixels in view.
    void begin_world();

    /// Scales the drawn world into the playfield of the screen's picture.
    void finish_world();

  private:

    /// Names the view a pan started or ended at, on every return of one event.
    struct PanReport {
        const MatchCamera& camera;
        bool panned{}; ///< a pan was running before the event

        /// Writes the line when the pan started or ended.
        ~PanReport();
    };

    /// @return true while a middle-button pan runs
    [[nodiscard]] bool panning() const;

    /// Takes a view the battle moved itself, by a key, an edge or the radar.
    void follow_battle();

    /// Matches the playfield's map spans to the zoom.
    void fit();

    /// Moves the battle's view where the camera placed it.
    void place(int32_t x, int32_t z);

    /// The pointer as the middle-button pan reads it, along the ground of a turned view.
    [[nodiscard]] std::pair<float, float> pan_pointer() const;

    /// @return true when the live picture is turned, tilted or zoomed
    [[nodiscard]] bool live_view() const;

    /// @return the current frame's time in nanoseconds
    [[nodiscard]] uint64_t frame_time();

    Setup& state_;
    present::core::PictureRect screen_{};
    oa::app::BattleCamera camera_;
    std::vector<present::live::ResolvedChord> chords_{};
    oa::ui::key_bindings::Platform platform_{};
    oa::ui::engine_settings::EngineSettings settings_{};
    std::optional<present::surface::Frame> world_{};
    std::optional<std::pair<int32_t, int32_t>> native_pointer_{};
    int32_t placed_x_{};
    int32_t placed_z_{};
    float pointer_x_{};
    float pointer_y_{};
    float shown_zoom_{1.0F};
    float told_zoom_{1.0F}; ///< the scale the report last named
    uint64_t frames_{};
    bool focused_{true};
};

/// Keeps the pointer at the playfield's map scale for as long as it lives.
class MapPointer {
  public:

    /// @param state the match whose pointer is read
    explicit MapPointer(Setup& state);

    /// Puts the pointer back on the screen when this object moved it.
    ~MapPointer();
    MapPointer(const MapPointer&) = delete;
    MapPointer& operator=(const MapPointer&) = delete;

  private:

    MatchCamera* camera_{};
};

/// Takes one device event for the camera.
///
/// @return true when the event must not reach the battle
bool take_camera_input(Setup& state, const MenuEvent& event);

/// The playfield's rectangle on the screen.
[[nodiscard]] const present::core::PictureRect& battle_screen_area(const Setup& state);

/// The playfield's rectangle at the scale the pointer is at now.
[[nodiscard]] const present::core::PictureRect& battle_pointer_area(const Setup& state);

/// Tells whether the pointer is at the playfield's map scale, where the radar is not under it.
[[nodiscard]] bool battle_pointer_mapped(const Setup& state);

} // namespace match_calls

} // namespace oa::kingdoms::app
