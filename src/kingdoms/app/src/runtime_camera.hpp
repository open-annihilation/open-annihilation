// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms battle's view: the middle-button pan, the wheel's zoom and the
// camera chords, all through the battle camera both games share.
#pragma once

#include "match_turned.hpp"
#include "run_keys.hpp"
#include "oa/app/shell/battle_camera.hpp"
#include "oa/app/shell/past_edge.hpp"
#include "oa/app/shell/live_picture.hpp"
#include "oa/kingdoms/present/core/packed_models.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/key_bindings/loader.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::kingdoms::app {

struct BattleKeyboard;
struct LiveBattle;
struct MenuEvent;

/// What the player chose for the battle's camera and its keys.
struct CameraChoices {
    oa::ui::engine_settings::EngineSettings settings{}; ///< the Controls settings
    oa::ui::key_bindings::LoadedKeys keys{};            ///< the key layouts in use
    oa::ui::key_bindings::Platform platform{};          ///< which key Primary means
    /// What the player's keys print, with Shift and without.
    oa::ui::key_bindings::KeyboardMap keyboard{oa::ui::key_bindings::KeyboardMap::us()};
};

/// Reads the player's camera settings and key layouts.
///
/// @param preferences the preferences file, or nothing for the defaults
/// @param keys_folder the folder the key layouts are installed in
/// @param mod the mod played, whose own choice of layout comes first, or empty
/// @param run_keys the layout the command line chose
/// @return the settings and the layouts
[[nodiscard]] CameraChoices read_camera_choices(
    const std::optional<std::filesystem::path>& preferences,
    const std::filesystem::path& keys_folder,
    std::string_view mod = {},
    const RunKeys& run_keys = {}
);

/// Tells whether a battle's camera has been given the player's choices.
///
/// @param battle the running battle
[[nodiscard]] bool battle_camera_ready(const LiveBattle& battle);

/// Gives a battle's camera the player's choices, at once.
///
/// @param[in,out] battle the running battle
/// @param choices the settings and the layout
/// @param services the run's, which store what a key changes and outlive the battle
void set_battle_camera(
    LiveBattle& battle,
    const CameraChoices& choices,
    const oa::ui::game_switch::GameServices& services
);

/// Reads the game's key table again for a running battle. The battle answers
/// the new keys once it is given its camera choices, which hold the layout.
///
/// @param[in,out] battle the running battle
/// @param store the game's files
void read_battle_keys(LiveBattle& battle, const AssetStore& store);

/// Tells what is open in a battle, which a binding's contexts are tested by.
///
/// @param battle the running battle
/// @return the contexts and the conditions
[[nodiscard]] oa::ui::key_bindings::Contexts battle_key_contexts(const LiveBattle& battle);

namespace match_calls {

struct Setup;

/// Returns a device event as a chord is matched against it, with the
/// modifiers held. The caller sets what kind of event it is.
///
/// @param keyboard the control keys held
/// @param event the device event
[[nodiscard]] oa::ui::key_bindings::InputEvent
chord_event(BattleKeyboard& keyboard, const MenuEvent& event);

/// Where a battle's view stands, and how much of the picture shows it.
struct CameraStand {
    present::core::PictureRect area{};           ///< the battlefield, both far edges inclusive
    oa::app::renderer_live_camera::State pose{}; ///< the view's turn
    std::array<double, 2> corner{};              ///< the map pixel at its top left
    float zoom{1};                               ///< picture pixels to a map pixel
    float zoom_target{1};                        ///< the zoom it is easing to
};

/// One battle's shared camera, and the scale its zoom gives the playfield.
///
/// While the view is zoomed, the match's play area, visible spans and sort
/// rows describe the map pixels in view. The world is drawn at that size and
/// then scaled into the playfield, so every renderer shows the same zoom.
class MatchCamera {
  public:

    /// @param state the match, which owns this camera
    /// @param keep_unlocked stores the Unlocked camera setting a key has changed
    MatchCamera(Setup& state, std::function<void(bool on)> keep_unlocked);

    /// Takes the player's settings and layout.
    void choose(const CameraChoices& choices);

    /// Returns the shared camera, which knows the button each pointer role has, by the
    /// interface the battle is played in now.
    ///
    /// @return the camera
    [[nodiscard]] const oa::app::BattleCamera& roles();

    /// Starts the battle's view, once, where this camera is made.
    void start_battle();

    /// Offers a device event to the shared camera.
    ///
    /// @param event the device event
    /// @return true when the event must not reach the battle
    bool take(const MenuEvent& event);

    /// Pans and eases the zoom by one display frame.
    void step();

    /// Moves the map with a finger, or with two. Nothing moves it behind a box over the battle
    /// or while a mission holds the view.
    ///
    /// @param dx frame pixels the fingers moved to the right
    /// @param dy frame pixels they moved down
    void drag_by(float dx, float dy);

    /// Zooms at once about a frame point, as two fingers do, a turned view too.
    ///
    /// @param factor how much the fingers spread, above 0
    /// @param x the frame column that stays where it is
    /// @param y the frame row that stays where it is
    void pinch(float factor, float x, float y);

    /// @return true while the playfield does not show one pixel for each map pixel
    [[nodiscard]] bool zoomed() const;

    /// Tells once, at the first frame a new zoom or turn has come to rest at.
    ///
    /// @return true for that frame
    [[nodiscard]] bool came_to_rest() noexcept;

    /// @return the current zoom, screen pixels a map pixel covers
    [[nodiscard]] float zoom() const;

    /// @return the view's turn and tilt
    [[nodiscard]] const oa::app::renderer_live_camera::State& pose() const;

    /// @return true while the view is turned or tilted off the classic view
    [[nodiscard]] bool turned() const;

    /// @return the turned view's transform, counted from the map's corner
    [[nodiscard]] std::optional<oa::app::renderer_live_camera::Matrix> projection() const;

    /// Works out the picture of the turned view as the camera is now, and takes
    /// it as the drawn one, which projection() and pick() then answer for.
    ///
    /// @param live the renderer that will draw it
    /// @param terrain the map
    void prepare_turned(
        const oa::app::LivePictureHooks& live, const oa::present::scene::TerrainSource& terrain
    );

    /// Moves the turned picture's corner without moving the match's camera.
    ///
    /// The pose, zoom and pivot stay. The match is not written, and the view
    /// is not settled or noted as drawn.
    ///
    /// @param live the renderer that will draw it
    /// @param terrain the map
    /// @param shift the map pixels from the corner prepare_turned drew at
    void show_moved(
        const oa::app::LivePictureHooks& live,
        const oa::present::scene::TerrainSource& terrain,
        std::array<double, 2> shift
    );

    /// Works out the picture of the view from above, in the places the card
    /// scene draws it, for a renderer that draws any side.
    ///
    /// @param live the renderer that will draw it
    /// @param terrain the map
    /// @param corner the map pixel at the picture's top left
    /// @return the geometry, or nothing where the view is turned or no turned
    ///     view can be drawn
    [[nodiscard]] std::optional<oa::app::LiveCamera> above(
        const oa::app::LivePictureHooks& live,
        const oa::present::scene::TerrainSource& terrain,
        std::pair<int32_t, int32_t> corner
    ) const;

    /// Returns the geometry prepare_turned worked out.
    ///
    /// @return the turned picture's geometry, or null where the view shows none
    [[nodiscard]] const oa::app::LiveCamera* turned_camera() const noexcept {
        return turned_camera_ ? &*turned_camera_ : nullptr;
    }

    /// @return true while the card draws the view turned or zoomed, so that a
    ///     map point lies elsewhere than the view from above has it
    [[nodiscard]] bool places_points() const noexcept;

    /// Returns how the card draws the view while places_points.
    ///
    /// @return the zoom, the map it shows and its size on the screen; nothing
    ///     while the view lies pixel on pixel
    [[nodiscard]] std::optional<CardAim> card_aim() const;

    /// Finds where the card's picture shows a map point.
    ///
    /// @param point the point, 16.16
    /// @param[in,out] at its frame pixel, wherever it lies; unchanged unless
    ///     places_points
    /// @return true for a pixel of the battlefield
    bool screen_place(const sim::map::CellPoint& point, present::core::PicturePoint& at) const;

    /// Finds where Software's picture shows a pixel of the world it drew whole
    /// and scaled into the battlefield.
    ///
    /// @param world the pixel before the zoom
    /// @return its frame pixel; the same one while the view lies pixel on pixel
    [[nodiscard]] present::core::PicturePoint
    scaled_place(const present::core::PicturePoint& world) const;

    /// Finds where the picture last drawn shows the middle of the map, at no
    /// height.
    ///
    /// @return its frame pixel, with its fraction, wherever it lies
    [[nodiscard]] std::array<double, 2> shown_map_middle() const;

    /// Drops that geometry, for a frame drawn from above.
    void forget_turned() noexcept { turned_camera_.reset(); }

    /// Notes that the turned view was drawn as it is now, for return_to_drawn.
    ///
    /// @return whether it was last drawn from another angle, place or zoom
    bool keep_turned();

    /// Puts the view back to where its turned picture was last drawn, after
    /// one that needs more room than the renderer holds.
    ///
    /// @return false when none was drawn, or the view is there already
    bool return_to_drawn();

    /// Turns the view for a check that moves no camera, unless it is turned.
    void turn_for_check();

    /// Turns the view to an angle at a zoom, for a check that turns it all the
    /// way round.
    ///
    /// @param yaw_degrees the turn
    /// @param pitch_degrees the tilt
    /// @param zoom the scale, held within the player's limits
    /// @return false where the view does not turn
    bool turn_for_check(float yaw_degrees, float pitch_degrees, float zoom);

    /// @return whether the player has a map's sun cast shadows
    [[nodiscard]] bool sun_shadows() const noexcept { return settings_.sun_shadows; }

    /// @return whether an aircraft's shadow is the soft one on the water
    [[nodiscard]] bool new_unit_shadows() const noexcept { return settings_.new_unit_shadows; }

    /// @return how strongly an explosion's flash lights the ground under it
    [[nodiscard]] oa::ui::engine_settings::ExplosionFlash explosion_flash() const noexcept {
        return settings_.explosion_flash;
    }

    /// @return coloured weapon lighting, in percent from 0 to 200
    [[nodiscard]] uint32_t weapon_lighting() const noexcept { return settings_.weapon_lighting; }

    /// @return heat distortion, in percent from 0 to 200
    [[nodiscard]] uint32_t heat_distortion() const noexcept { return settings_.heat_distortion; }

    /// @return true when Fog of war is Smooth
    [[nodiscard]] bool smooth_fog() const noexcept {
        return settings_.fog_of_war == oa::ui::engine_settings::FogOfWar::smooth;
    }

    /// @return 5 when units are dots past After zoom at this zoom, else 0
    [[nodiscard]] float unit_marker_pixels(float zoom) const noexcept {
        return oa::app::far_unit_marker_pixels(
            settings_.zoomed_out_units == oa::ui::engine_settings::ZoomedOutUnits::dots,
            zoom,
            oa::ui::engine_settings::zoomed_out_zoom(settings_.zoomed_out_after)
        );
    }

    /// @return whether a far unit is drawn with a simpler body
    [[nodiscard]] bool lighter_far_units() const noexcept { return settings_.lighter_far_units; }

    /// @return the settings this view was opened with
    [[nodiscard]] const oa::ui::engine_settings::EngineSettings& settings() const noexcept {
        return settings_;
    }

    /// Finds the ground under a frame point of the turned view.
    [[nodiscard]] std::optional<oa::app::GroundPoint> pick(float x, float y) const;

    /// How far the shown ground's corner lies inside the match's view, in map pixels.
    ///
    /// A turned view keeps the whole playfield's corner in the match, while the
    /// shared camera places the corner of the ground its zoom shows.
    /// @return the distance on each axis, zero in the classic view
    [[nodiscard]] std::array<int32_t, 2> shown_corner_inset() const;

    /// Places the match's view, its top-left corner at a whole map pixel.
    void set_position(int32_t x, int32_t z);

    /// Moves the view from the ground it shows, by whole map pixels.
    ///
    /// At the map's edge the match's view stops before a turned and zoomed
    /// picture does, so a step counts from the picture.
    void move_by(int32_t x, int32_t z);

    /// Centres the view on a map point, in 16.16 units.
    void centre_on(int32_t x, int32_t z);

    /// Keeps the rows that change while a battle is showing, without reloading keys.
    void apply_battle_settings(const oa::ui::engine_settings::EngineSettings& settings);

    /// Notes the map pixel the shared camera asked to show, once the match
    /// has held its view on the map.
    void note_asked_view(int32_t x, int32_t y) noexcept;

    /// The black margin past the map for the view last asked for.
    ///
    /// There is none in a turned view, which draws past the map itself, with
    /// the view kept on the map, or once the match has moved its view since.
    [[nodiscard]] oa::app::PastEdgeMargin past_margin() const;

    /// Shows the battlefield on `area` and fits the view into it.
    void show_on(const present::core::PictureRect& area);

    /// Tells the shared camera whether a turned view can be drawn.
    void set_turned_drawable(bool drawable);

    /// Puts the classic view back where a turned frame could not be drawn.
    void refuse_turn();

    /// Notes the view from before a chase tick, keeping its glide and shake.
    void note_chase(int32_t before_x, int32_t before_z);

    /// Drops the chase state, when a scroll ends the follow.
    void clear_chase() noexcept;

    /// The point the view follows from the last chase tick, or nothing.
    [[nodiscard]] std::optional<oa::app::GroundPoint> followed_point() const;

    /// The shake from the last chase tick, in map pixels.
    [[nodiscard]] std::array<int32_t, 2> shake_offset() const;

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

    // -- Photo mode ------------------------------------------------------------

    /// @return where the view stands
    [[nodiscard]] CameraStand stand() const;

    /// Puts the view where it stood, or the battlefield on a picture of
    /// another size.
    /// @param stand the place, which is held to the map as every place is
    void take_stand(const CameraStand& stand);

    /// Eases the zoom and moves the view by held keys, for a picture that
    /// shows the battlefield alone: neither its edges nor the match move it.
    /// @param time_ns the frame's time
    /// @param pan_x -1 left, 1 right, 0 neither
    /// @param pan_z -1 up, 1 down, 0 neither
    void step_alone(uint64_t time_ns, int32_t pan_x, int32_t pan_z);

    /// Moves the view with a pointer that has hold of it, even while a box covers the battle.
    /// @param x picture pixels the pointer moved to the right
    /// @param z picture pixels it moved down
    void drag_picture(float x, float z);

    /// Eases to a zoom about the view's middle.
    /// @param zoom picture pixels to a map pixel
    void ease_to(float zoom);

    /// Zooms by steps of the wheel about the view's middle.
    /// @param steps above 0 closer
    void zoom_by(float steps);

    /// Zooms at once about a point of the picture, which stays where it is, even while a box
    /// covers the battle.
    /// @param factor above 1 closer
    /// @param x the point
    /// @param y the point
    void pinch_picture(float factor, float x, float y);

    /// Turns and tilts the view.
    /// @param yaw degrees to the right
    /// @param pitch degrees up
    /// @return false where no turned view can be drawn
    bool turn_by(float yaw, float pitch);

    /// Straightens the view.
    void straighten();

    /// Tells whether a button and what is held with it are bound to an action.
    /// @param event the button's press
    /// @param action the action's id
    [[nodiscard]] bool pressed_for(const MenuEvent& event, std::string_view action) const;

    /// @return farthest out and closest in the view may go now
    [[nodiscard]] std::array<float, 2> zoom_limits() const { return camera_.zoom_limits(); }

    /// @return whether a turned view can be drawn, and 3D camera is on
    [[nodiscard]] bool turns() const noexcept { return turned_drawable_; }

    /// Tells which part of the picture shows a part of the map.
    /// @param x its left map pixel
    /// @param z its top map row
    /// @param width map pixels across
    /// @param height map pixels down
    /// @return left, top, width and height on the picture; the view is not turned
    [[nodiscard]] std::array<int32_t, 4>
    place_of(int32_t x, int32_t z, int32_t width, int32_t height) const;

    /// Finds the map pixel a point of the picture shows, for a view that is
    /// not turned.
    [[nodiscard]] std::array<int32_t, 2> map_at(float x, float y) const;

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

    /// Matches the playfield's map spans to the zoom.
    void fit();

    /// Tells whether a box over the battle, the typed line too, holds the view still.
    [[nodiscard]] bool covered() const;

    /// Prints the shared camera's pose line to the match report.
    void report_pose();

    /// The camera action this event matches in the layout in use, or empty.
    [[nodiscard]] std::string_view matched_action(const MenuEvent& event) const;

    /// @return whether the turned view was last drawn as it is now
    [[nodiscard]] bool at_drawn() const;

    /// @return the current frame's time in nanoseconds
    [[nodiscard]] uint64_t frame_time();

    Setup& state_;
    std::function<void(bool on)> keep_unlocked_;
    present::core::PictureRect screen_{};
    present::core::PictureRect field_{screen_}; ///< the part of screen_ that shows the map
    /// The black before the map on each axis, in map pixels: none while the
    /// map fills the battlefield.
    present::core::PicturePoint beside_{};
    oa::app::BattleCamera camera_;
    oa::ui::key_bindings::Platform platform_{};
    oa::ui::engine_settings::EngineSettings settings_{};
    std::optional<present::surface::Frame> world_{};
    std::optional<std::pair<int32_t, int32_t>> native_pointer_{};
    int32_t chase_glided_x_{};
    int32_t chase_glided_z_{};
    int32_t chase_shake_x_{};
    int32_t chase_shake_z_{};
    bool chase_active_{};
    float pointer_x_{};
    float pointer_y_{};
    std::array<int32_t, 2> asked_view_{}; ///< the map pixel the camera asked to show
    std::array<int32_t, 2> held_view_{};  ///< the match's view when it was asked

    /// A turned view that was drawn.
    struct TurnedPlace {
        oa::app::renderer_live_camera::State pose{};
        std::array<double, 2> corner{};
        float zoom{1};
    };

    std::optional<oa::app::LiveCamera> turned_camera_{};
    std::optional<TurnedPlace> turned_drawn_{};
    float shown_zoom_{1.0F};
    float told_zoom_{1.0F};     ///< the scale the report last named
    float pictured_zoom_{1.0F}; ///< the scale of the last picture it named
    oa::app::renderer_live_camera::State pictured_pose_{}; ///< and its turn
    bool turned_drawable_{};                               ///< a turned view can be drawn
    bool told_refusal_{}; ///< the report names the turn this battle cannot show
    bool was_turned_{};
    bool refit_{};  ///< the battlefield's size changed since fit() last ran
    bool fitted_{}; ///< fit() has seen the battlefield's first size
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

/// The size of a desktop picture whose playfield shows a whole area at map scale.
///
/// @param area the playfield, in map pixels
/// @return width and height, with the panels beside and below it
[[nodiscard]] present::core::PicturePoint world_frame_size(const present::core::PictureRect& area);

/// The playfield's rectangle on the screen.
[[nodiscard]] const present::core::PictureRect& battle_screen_area(const Setup& state);

/// The playfield's rectangle at the scale the pointer is at now.
[[nodiscard]] const present::core::PictureRect& battle_pointer_area(const Setup& state);

/// Tells whether the pointer is at the playfield's map scale, where the radar is not under it.
[[nodiscard]] bool battle_pointer_mapped(const Setup& state);

} // namespace match_calls

} // namespace oa::kingdoms::app
