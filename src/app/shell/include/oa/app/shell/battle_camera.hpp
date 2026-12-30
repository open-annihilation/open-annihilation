// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle camera every game shares, and the record a game fills so the
// camera can serve it. The controller owns the view: its place, its scroll,
// its zoom, its turn and its saved views. It never asks which game it serves.
// docs/development/battle-camera.md says what a new game supplies.
#pragma once

#include "oa/present/live_camera.hpp"
#include "oa/ui/key_bindings/input.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

namespace oa::ui::engine_settings {
struct EngineSettings;
} // namespace oa::ui::engine_settings

namespace oa::ui::key_bindings {
struct Resolved;
} // namespace oa::ui::key_bindings

namespace oa::app {

/// The battlefield's rectangle in the frame, in frame pixels.
struct CameraArea {
    int32_t left{};
    int32_t top{};
    int32_t width{};
    int32_t height{};
};

/// A point of the map, in map pixels with 16 fraction bits. y is the height.
struct GroundPoint {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// Finds where a picture shows a point of the map at no height, with its
/// fraction of a pixel.
///
/// @param through the picture's transform
/// @param x the point's column, in map pixels
/// @param z the point's row, in map pixels
/// @return its column and row in the battlefield, wherever they lie
[[nodiscard]] inline std::array<double, 2>
flat_point_shown(const renderer_live_camera::Matrix& through, double x, double z) noexcept {
    const auto along = [&](std::size_t row) {
        return static_cast<double>(through[row]) * x + static_cast<double>(through[row + 2]) * z +
               static_cast<double>(through[row + 3]);
    };
    return {along(0), along(4)};
}

/// The view the controller drew from, its shake included, as a game's record
/// keeps it.
struct PlacedView {
    int32_t x{};      ///< the map column at the view's left edge, held on the map
    int32_t z{};      ///< the map row at its top edge, held on the map
    uint32_t flags{}; ///< the flags set_position was given; 0 for every other move
    /// The view went where followed_point put it. False for a scroll, a pan,
    /// a jump or a zoom, after which a game drops its own glide target.
    bool followed{};
};

/// What the pointer did, beside the key_bindings::InputEvent of the same
/// moment. That event carries no place, no motion, no loss of focus and only
/// whole wheel notches, which is all a chord needs; the camera needs the rest.
struct CameraPointer {
    float x{};         ///< the pointer's frame column
    float y{};         ///< the pointer's frame row
    float dx{};        ///< frame pixels moved to the right since the last event
    float dy{};        ///< frame pixels moved down since the last event
    float wheel{};     ///< exact notches away from the player, a trackpad's fractions kept
    bool moved{};      ///< the pointer moved; x, y, dx and dy are its motion
    bool focus_lost{}; ///< the window lost the keyboard's focus
};

/// What the renderer in use can draw. The host gives it again when it changes.
struct CameraRenderer {
    bool turned_drawable{};    ///< a turned view can be drawn, so a drag may turn it
    float furthest_zoom{0.5F}; ///< the furthest zoom out its detail allows
};

/// What one frame holds that no event carries.
struct CameraFrame {
    uint64_t time_ns{}; ///< the frame's time; the scroll and the zoom ease by it
    int32_t pan_x{};    ///< the pan actions held: -1 left, 1 right, 0 neither
    int32_t pan_z{};    ///< the pan actions held: -1 up, 1 down, 0 neither
    float pointer_x{};  ///< the pointer's frame column, for a middle pan
    float pointer_y{};  ///< the pointer's frame row, for a middle pan
    /// The pointer's place for the edge scroll, or nothing while it is
    /// outside the window and touches no edge of the screen.
    std::optional<std::array<float, 2>> edge_point{};
    int32_t edge_depth{1};  ///< how many frame pixels deep the edge is
    int32_t frame_width{};  ///< the whole frame's width, panels included
    int32_t frame_height{}; ///< the whole frame's height, panels included

    /// Combines the requests to scroll along one axis.
    /// @param negative left or up is requested
    /// @param positive right or down is requested
    /// @return -1 toward the start, 1 toward the end or 0 at rest
    /// @quirk In both games left wins over right and up wins over down.
    static int32_t scroll_direction(bool negative, bool positive) noexcept;
};

/// What a press on the minimap does.
enum class MinimapRole : uint8_t {
    none,   ///< the press keeps its button's own role, such as an order
    jump,   ///< `pointer.minimap-jump`: the view goes to the point pressed
    scroll, ///< `pointer.minimap-scroll`: goes there and follows the pointer held
};

/// The facts only a game knows. The controller keeps a copy of the record.
/// The first five members are required. A null optional member is handled as
/// that member's comment says.
struct CameraAdapter {
    void* context{}; ///< passed back to every member

    /// Required. The battlefield's rectangle in the frame.
    CameraArea (*play_area)(void* context){};

    /// Required. The width and height in map pixels of the part of the map
    /// the view may reach; zero before a map is loaded, and no input then
    /// moves the view and no limit holds it.
    std::array<int32_t, 2> (*shown_map)(void* context){};

    /// Required. The ground's height in map pixels at a map pixel, as the
    /// game's simulation reads it.
    float (*height_at)(void* context, int32_t map_x, int32_t map_z){};

    /// Required. The map pixels a scroll covers in a frame that took
    /// elapsed_ns, at the game's scroll speed: its preference, or what its
    /// console set.
    double (*scroll_distance)(void* context, uint64_t elapsed_ns){};

    /// Required. The map pixel at the view's top-left corner as the battle
    /// starts, by the game's own rule. Nothing leaves the view where it is.
    std::optional<std::array<int32_t, 2>> (*start_view)(void* context){};

    /// The game's own key table binds this key, so it keeps the key from a
    /// camera action. Null: no key is kept.
    bool (*game_key_claims)(void* context, const ui::key_bindings::InputEvent& event){};

    /// Moves the game's own report cycling on to its next report. The view
    /// then goes where followed_point says, or where the game calls
    /// centre_on. Null: `camera.next-report` is not taken.
    void (*next_report)(void* context){};

    /// Takes the view the controller placed, for game code that reads the
    /// camera from a record. Null: nothing is told, and the game reads
    /// view_camera().
    void (*view_placed)(void* context, const PlacedView& view){};

    /// Writes saved view `slot`, 0 to 3, to the game's record. Supplied with
    /// recall_view or not at all. Null: the controller keeps four saved views
    /// for the battle, which no saved game holds.
    void (*store_view)(void* context, int32_t slot, int32_t x, int32_t z){};

    /// Reads saved view `slot`, 0 to 3, or nothing for an empty one. Null: as
    /// store_view says.
    std::optional<std::array<int32_t, 2>> (*recall_view)(void* context, int32_t slot){};

    /// The shake this frame, in map pixels right and down. It is added to the
    /// view drawn, which view_placed is given, and never to the place the
    /// view rests at: a shake that ends leaves nothing behind. Null: no shake.
    std::array<int32_t, 2> (*shake_offset)(void* context){};

    /// The ground the drawn picture shows at a frame point, or nothing off the
    /// ground. Null, and nothing while no ground has been drawn: the turned
    /// pick steps down height_at.
    std::optional<GroundPoint> (*ground_hit)(void* context, float x, float y){};

    /// The transform of the picture ground_hit answers for, or nothing while
    /// none has been drawn. The view may have moved since. Null: the ground
    /// drawn does not say what lies in the turned view's middle.
    std::optional<renderer_live_camera::Matrix> (*ground_projection)(void* context){};

    /// The view is held where it is, such as while a picture is copied.
    /// Null: never held.
    bool (*view_held)(void* context){};

    /// A script or a film moves the view, so no input does. Null: never.
    bool (*scripted)(void* context){};

    /// A question, a menu or text entry owns the pointer and the keys; a
    /// camera drag under way ends. Null: never owned.
    bool (*input_owned)(void* context){};

    /// An order or a building is armed, so the select button places it and
    /// starts no camera drag. Null: never armed.
    bool (*order_armed)(void* context){};

    /// The point the view follows this frame, such as a unit's or the next
    /// step of a glide. Null, or nothing: no follow.
    std::optional<GroundPoint> (*followed_point)(void* context){};

    /// A scroll, a pan, a saved view or a zoom of the turned view ended the
    /// follow. Null: nothing is told.
    void (*follow_stopped)(void* context){};

    /// The least and the greatest zoom while the game offers another range
    /// than the player's settings, such as a photo's; nothing otherwise.
    /// Null: the settings' range.
    std::optional<std::array<float, 2>> (*zoom_range)(void* context){};
};

/// The one controller of a battle's view, for every game and renderer.
///
/// The host passes each event in the order its own panels allow: take_drag,
/// take_middle_pan, take_wheel, then take_action for each action the layout
/// fired. Each frame it calls ease_zoom, then, unless the battle is paused,
/// scroll and follow, and settle as it draws. Buttons are numbered as chords
/// number them: left 1, right 2, middle 3. Not safe for concurrent use.
class BattleCamera {
  public:

    /// Everything the controller remembers (battle_camera_state.hpp).
    struct State;

    /// Makes a camera at the classic view, zoom 1, at the map's corner.
    ///
    /// Throws std::invalid_argument when a required member is null, or when
    /// only one of store_view and recall_view is supplied.
    ///
    /// @param adapter the game's record, which is copied
    explicit BattleCamera(const CameraAdapter& adapter);

    /// Frees what the controller remembers. It calls no member of the adapter.
    ~BattleCamera();

    BattleCamera(const BattleCamera&) = delete;
    BattleCamera& operator=(const BattleCamera&) = delete;
    BattleCamera(BattleCamera&&) = delete;
    BattleCamera& operator=(BattleCamera&&) = delete;

    /// Takes the player's camera settings: edge scroll, middle-click pans,
    /// wheel zoom, the zoom limits, the view past the map's edge, the three
    /// inversions, Full 3D and its unlocked camera, and left_click_orders,
    /// which the stock chords of the command and minimap roles follow.
    ///
    /// @param settings the settings in effect
    void configure(const ui::engine_settings::EngineSettings& settings);

    /// Copies the pointer roles out of the bindings in use.
    ///
    /// @param resolved the bindings just resolved
    /// @param platform which physical key Primary means
    void use_layout(
        const ui::key_bindings::Resolved& resolved, const ui::key_bindings::Platform& platform
    );

    /// Takes what the renderer can draw. A drag that turned the view ends
    /// where a turned view can no longer be drawn.
    ///
    /// @param renderer the renderer in use
    void use_renderer(const CameraRenderer& renderer);

    /// Starts a battle's view: the classic view at zoom 1, no saved views of
    /// the controller's own, and the place start_view answers.
    void start_battle();

    /// Puts the turn back to the classic view, ends its drag and forgets the
    /// last frame drawn, leaving the place and the zoom. The renderer calls it
    /// when it lets its scene go, and when it makes one.
    void reset_pose();

    /// Starts, moves or ends an orbit or camera-pan drag, and zooms a turned
    /// view about the ground under the pointer.
    ///
    /// @param event the button or wheel event; null for a motion or lost focus
    /// @param pointer where the pointer is and what it did
    /// @return true when the camera took the event
    bool take_drag(const ui::key_bindings::InputEvent* event, const CameraPointer& pointer);

    /// Tells whether a button press asks to turn the view: with 3D camera
    /// on, a press on the battlefield that take_drag would begin an orbit
    /// with, were a turned view drawable, and that places no armed order. A
    /// renderer that refuses the turn tells the player so by it.
    ///
    /// @param event the event
    /// @param pointer where the pointer is
    /// @return true for such a press
    [[nodiscard]] bool
    asks_orbit(const ui::key_bindings::InputEvent& event, const CameraPointer& pointer) const;

    /// Starts, moves or ends a middle-click pan.
    ///
    /// @param event the key, button or wheel event; null for a motion or lost focus
    /// @param pointer where the pointer is and what it did
    /// @param may_start the pointer is on open battlefield, where a pan may begin
    /// @return true when the event must not reach the game
    bool take_middle_pan(
        const ui::key_bindings::InputEvent* event, const CameraPointer& pointer, bool may_start
    );

    /// Ends a middle-click pan at once, as a pause or the battle's end does.
    void end_middle_pan();

    /// Tells, once, that the key which ended a middle-click pan also types a
    /// character, which the host then drops.
    ///
    /// @return true when the next typed character is dropped
    bool take_dropped_text();

    /// Zooms the classic view by a wheel turn the zoom roles answer.
    ///
    /// @param event the wheel event
    /// @param pointer where the pointer is, and the exact turn
    /// @return true when the camera took the wheel
    bool take_wheel(const ui::key_bindings::InputEvent& event, const CameraPointer& pointer);

    /// Does a camera action that a key fired: the zoom keys, the zoom reset,
    /// `camera.classic-view`, `camera.unlocked`, the saved views and
    /// `camera.next-report`. Actions about the game's units stay the game's,
    /// which calls centre_on. `camera.unlocked` changes the player's setting,
    /// which the host then keeps.
    ///
    /// @param id the action id
    /// @param event the key that fired it, or null when no key did
    /// @return true when the camera took the action
    bool take_action(std::string_view id, const ui::key_bindings::InputEvent* event);

    /// Eases the zoom by one frame. It runs while the battle is paused too.
    ///
    /// @param frame the frame
    void ease_zoom(const CameraFrame& frame);

    /// Scrolls by one frame: the middle-click pan, or the pan actions held
    /// and the screen's edges.
    ///
    /// @param frame the frame
    /// @return true when the player asked for a scroll, though the view may
    ///         already lie at its limit
    bool scroll(const CameraFrame& frame);

    /// Centres the view on followed_point's whole map pixel, when there is one.
    void follow();

    /// Takes how the frame being drawn lays the view between map pixels.
    ///
    /// @param between the frame draws the view between map pixels
    /// @param on_grid at the screen pixel nearest its exact place
    /// @param moved_by_card the card moves the picture on to the exact place
    /// @return view_offset() for that frame
    std::array<double, 2> settle(bool between, bool on_grid, bool moved_by_card);

    /// Takes the camera a frame was drawn through, which projection() and the
    /// turned pick use until the next one.
    ///
    /// @param view the focus the frame was drawn about
    /// @param projection the frame's whole transform
    void note_drawn(
        const renderer_live_camera::View& view, const renderer_live_camera::Matrix& projection
    );

    /// Places the view's top-left corner at an exact map point, within the
    /// limits. A column or a row the view is at already stays as it is, even
    /// past the limits.
    ///
    /// @param x the map column, in map pixels
    /// @param z the map row, in map pixels
    void place(double x, double z);

    /// Places the view's top-left corner at an exact map point, which the
    /// caller has held within whatever limits it wants.
    ///
    /// @param x the map column, in map pixels
    /// @param z the map row, in map pixels
    void place_as_given(double x, double z);

    /// Tells the game the view again, where it lies. A game whose own record
    /// is held by how much of the map shows calls it once that has changed.
    void tell_view();

    /// Notes the view placed at an exact map point as the one the limits
    /// hold the next view from (View past the map's edge at 50%).
    ///
    /// @param x the map column at the view's left edge
    /// @param z the map row at its top edge
    void remember_view(double x, double z);

    /// Places the view's top-left corner at a whole map pixel, within the
    /// limits. It says nothing of a follow: a caller whose jump ends one ends
    /// it itself.
    ///
    /// @param x the map column
    /// @param z the map row
    /// @param flags the game's own flags, returned in PlacedView::flags
    void set_position(int32_t x, int32_t z, uint32_t flags);

    /// Moves to a minimap choice, easing the move when the whole map is in view.
    ///
    /// @param x map column at the left of the new view
    /// @param z map row at its top
    /// @param flags the game's own camera flags
    void move_from_minimap(int32_t x, int32_t z, uint32_t flags);

    /// Centres the view on a map point, within the limits.
    ///
    /// @param x the map column, with 16 fraction bits
    /// @param z the map row, with 16 fraction bits
    void centre_on(int32_t x, int32_t z);

    /// Moves the view by a distance on the screen, along the ground when
    /// turned, and ends a follow. A turned view being dragged stays.
    ///
    /// @param dx frame pixels to the right
    /// @param dy frame pixels down
    void scroll_by(double dx, double dy);

    /// Zooms at once about a frame point, as two fingers do, or about the
    /// battlefield's centre while the view follows a point.
    ///
    /// @param factor what the zoom is multiplied by; 0 or less does nothing
    /// @param x the frame column that stays where it is
    /// @param y the frame row that stays where it is
    void zoom_about(float factor, float x, float y);

    /// Eases the zoom about a frame point by wheel steps, or about the
    /// battlefield's centre while the view follows a point.
    ///
    /// @param steps the wheel's steps, positive nearer
    /// @param x the frame column, on the battlefield, or nothing happens
    /// @param y the frame row, on the battlefield, or nothing happens
    /// @param follow_pointer the point moves with the pointer (move_pointer)
    void zoom_by_steps(float steps, float x, float y, bool follow_pointer);

    /// Eases the zoom about the battlefield's centre by wheel steps, as the
    /// zoom keys do.
    ///
    /// @param steps the steps, positive nearer
    void zoom_by_steps(float steps);

    /// Eases the zoom to a scale about the battlefield's centre.
    ///
    /// @param zoom the scale, held within the range in use
    void ease_zoom_to(float zoom);

    /// Takes the zoom at once to the furthest the range in use offers, where
    /// it lies past it, about the battlefield's centre. Only a range of the
    /// game's own (zoom_range) does this; the settings' range is eased to.
    void take_offered_zoom();

    /// Moves the point a zoom under way eases about, where that point is the
    /// pointer's.
    ///
    /// @param x the pointer's frame column
    /// @param y the pointer's frame row
    void move_pointer(float x, float y);

    /// Turns and tilts the view by angles, as an orbit drag does, and ends a
    /// drag. The camera's own limits hold the result.
    ///
    /// @param yaw_degrees the turn to add
    /// @param pitch_degrees the tilt to add
    void turn_by(float yaw_degrees, float pitch_degrees);

    /// Turns and tilts the view to angles, held by the wider range, and ends
    /// a drag. A turn from a classic place past this zoom's limits pulls the
    /// view in, and turning back puts that place back.
    ///
    /// @param yaw_degrees the turn
    /// @param pitch_degrees the tilt
    /// @return true when the view is then turned or tilted
    bool turn_to(float yaw_degrees, float pitch_degrees);

    /// Puts back a turn the host kept, with the place it kept beside it. A
    /// drag under way goes on, and the next frame pulls the view in.
    ///
    /// @param pose the turn, the tilt and the range that holds them
    void restore_turn(const renderer_live_camera::State& pose);

    /// Pulls a turned view within this zoom's limits, or puts back the place
    /// a turn pulled in once the view is classic again. The renderer calls it
    /// before it takes the view a frame is drawn from.
    void settle_turn();

    /// Puts the classic view and its place back where a turned frame could
    /// not be drawn.
    void refuse_turn();

    /// Puts the classic view back as the host lets the turned view go, with
    /// the place a turn pulled in when the view shows that turn.
    /// `camera.classic-view` keeps the middle of the view instead.
    void show_classic();

    /// Returns the least and the greatest zoom of the player's settings.
    [[nodiscard]] std::array<float, 2> zoom_limits() const;

    /// Returns the exact map point at the view's top-left corner.
    [[nodiscard]] std::array<double, 2> view_place() const;

    /// Returns the exact place nearest a map point that this zoom's limits
    /// allow the view's top-left corner, with no earlier view widening them,
    /// or nothing before a map is loaded.
    ///
    /// @param x the map column, in map pixels
    /// @param z the map row, in map pixels
    [[nodiscard]] std::optional<std::array<double, 2>> within_limits(double x, double z) const;

    /// Returns the whole map pixel the frame draws from. It may lie past the
    /// map's edge.
    [[nodiscard]] std::array<int32_t, 2> view_camera() const;

    /// Returns the whole map pixel the view rests at: view_camera() without
    /// the shake.
    [[nodiscard]] std::array<int32_t, 2> limited_camera() const;

    /// Returns how far past view_camera() the view is drawn, in map pixels.
    [[nodiscard]] std::array<double, 2> view_offset() const;

    /// Returns how far the card moves the drawn picture, in screen pixels.
    [[nodiscard]] std::array<double, 2> view_shift() const;

    /// Returns the screen pixels a map pixel covers now, as the zoom eases.
    [[nodiscard]] float zoom() const;

    /// Returns the view's turn and tilt, and whether its range is unlocked.
    [[nodiscard]] const renderer_live_camera::State& pose() const;

    /// Returns whether the view is turned or tilted off the classic view.
    [[nodiscard]] bool turned() const;

    /// Returns the transform from map pixels, counted from the map's corner,
    /// and height to frame pixels: the last frame's (note_drawn), or one made
    /// from the place, the zoom, the pose and the ground's height at the
    /// view's centre where no renderer has told one.
    ///
    /// @return the transform, or nothing before a map is loaded
    [[nodiscard]] std::optional<renderer_live_camera::Matrix> projection() const;

    /// Finds the ground under a frame point of the turned view: ground_hit, or
    /// where that answers nothing, the point found by stepping down height_at.
    ///
    /// @param x the frame column
    /// @param y the frame row
    /// @return the map point, or nothing off the map or in the classic view
    [[nodiscard]] std::optional<GroundPoint> pick(float x, float y) const;

    /// Returns the button a pointer role holds, or the stock one when the
    /// layout gave it none. Pan view stays unbound when cleared.
    ///
    /// @param role the role's action id, such as `pointer.select`
    /// @return the chord's button number, or 0 when the role has no button
    [[nodiscard]] uint8_t role_button(std::string_view role) const;

    /// Returns whether the modifiers of one of a role's mouse chords are held.
    ///
    /// @param role the role's action id
    /// @param modifiers the physical modifiers held, as InputEvent holds them
    [[nodiscard]] bool role_modifiers_held(std::string_view role, uint8_t modifiers) const;

    /// Returns how closely a press answers a role: by one of its press
    /// chords, or on the second click of a pair by a double-click chord too.
    /// More modifiers than a chord names may be held.
    ///
    /// @param role the role's action id
    /// @param button the chord's button number
    /// @param modifiers the physical modifiers held, as InputEvent holds them
    /// @param clicks the press's click count, 2 for a double-click
    /// @return how many modifiers the fullest chord it answers names; -1 for
    ///     a press that answers none, as every press of an unbound role does
    [[nodiscard]] int
    role_press(std::string_view role, uint8_t button, uint8_t modifiers, uint8_t clicks) const;

    /// Returns what a press on the minimap does.
    ///
    /// @param button the chord's button number
    /// @param modifiers the physical modifiers held, as InputEvent holds them
    /// @return the role; a minimap role the player unbound answers no press
    [[nodiscard]] MinimapRole minimap_role(uint8_t button, uint8_t modifiers) const;

    /// Returns what the controller remembers, for the game whose runtime
    /// still names those fields itself and for tests.
    [[nodiscard]] State& state();

    /// Returns what the controller remembers, to read only.
    [[nodiscard]] const State& state() const;

  private:

    /// Which way a camera drag goes.
    enum class Drag : uint8_t { none, orbit, pan };

    struct Chords;   ///< the chords one role answers
    struct Viewport; ///< the battlefield and the map as one move reads them

    /// Returns the battlefield, the map and what the zoom shows of it now.
    [[nodiscard]] Viewport viewport() const;

    /// Returns whether the game holds the view where it is.
    [[nodiscard]] bool held() const;

    /// Returns whether a script or a film moves the view.
    [[nodiscard]] bool scripted() const;

    /// Returns whether the frame draws the view turned: the setting, the
    /// renderer and the pose all have it so.
    [[nodiscard]] bool shows_turn() const;

    /// Returns the point the game has the view follow, or nothing.
    [[nodiscard]] std::optional<GroundPoint> followed() const;

    /// Tells the game that a camera input ended its follow.
    void end_follow();

    /// Tells the game the view the controller placed, its shake included.
    ///
    /// @param flags the flags the move was made with
    /// @param followed whether a follow put the view there
    void tell_placed(uint32_t flags, bool followed);

    /// Puts the view's corner on a whole map pixel, held by the limits alone.
    ///
    /// @param x the map column
    /// @param z the map row
    /// @param flags kept with the camera, for the game that asked
    /// @param followed whether a follow asks
    void put_camera(int32_t x, int32_t z, uint32_t flags, bool followed);

    /// Puts the view at an exact place, as given, and takes the camera the
    /// frame draws from it. A held view stays.
    ///
    /// @param x the map column, in map pixels
    /// @param z the map row, in map pixels
    void put_exact(double x, double z);

    /// Returns the shake the game gives for this frame, or none.
    [[nodiscard]] std::array<int32_t, 2> shake() const;

    /// Returns whether the frame draws the exact place between map pixels.
    [[nodiscard]] bool draws_exact_view() const;

    /// Returns the share of the view that may lie past the map's edge.
    [[nodiscard]] double edge_share() const;

    /// Returns the centre the limits widen from along an axis, or nothing where
    /// the setting allows no view past them.
    ///
    /// @param centre the axis's centre of the view last held
    /// @return that centre, or nothing
    [[nodiscard]] std::optional<double> hold_from(double centre) const;

    /// Holds a place within the limits, an axis that does not move left alone.
    ///
    /// @param x the map column asked for
    /// @param z the map row asked for
    /// @return the place the view may take
    [[nodiscard]] std::array<double, 2> held_place(double x, double z) const;

    /// Holds a place a drag, a scroll or a zoom of the turned view asks for.
    /// A turned view is held by the limits of its zoom alone.
    ///
    /// @param x the map column asked for
    /// @param z the map row asked for
    /// @return the place the view may take
    [[nodiscard]] std::array<double, 2> held_turned_place(double x, double z) const;

    /// Returns the nearest place at which a turned view lies within its zoom's
    /// limits and the classic view can show the ground in its middle there
    /// too, so that Reset view moves nothing. Uneven ground puts the middle
    /// off the height the view turned about.
    ///
    /// @param x the map column asked for
    /// @param z the map row asked for
    /// @return the place, or nothing before a map is loaded
    [[nodiscard]] std::optional<std::array<double, 2>>
    within_turned_limits(double x, double z) const;

    /// Returns where a turned view about to be drawn lies: settled_place, or
    /// where it is once a view that rests would only be moved to and fro.
    ///
    /// @param from the view's place
    /// @return the place, the same where the view is within its limits
    [[nodiscard]] std::array<double, 2> settled_turn(const std::array<double, 2>& from);

    /// Returns where the limits put a turned view: within_turned_limits, or
    /// near the limits by the ground the last picture drew in its middle.
    ///
    /// @param from the view's place
    /// @param[out] by_picture whether the drawn ground decided it
    /// @return the place, the same where the view is within its limits
    [[nodiscard]] std::array<double, 2>
    settled_place(const std::array<double, 2>& from, bool& by_picture) const;

    /// Returns the classic view's place with a ground point in its middle.
    ///
    /// @param ground the point's column, height and row, in map pixels
    /// @return the view's corner, in map pixels, whatever the limits
    [[nodiscard]] std::array<double, 2> classic_place(const std::array<double, 3>& ground) const;

    /// Returns the least and the most zoom an input may reach: the game's own
    /// range where it gives one, or the settings'.
    [[nodiscard]] std::array<float, 2> zoom_range() const;

    /// Makes the battlefield's centre the point a zoom keeps in place.
    void focus_on_centre();

    /// Zooms about the focus, drawing the map towards the middle on the
    /// way out to Whole map.
    ///
    /// @param zoom screen pixels a map pixel covers
    /// @param focus_x frame pixels from the battlefield's left edge
    /// @param focus_y frame pixels from its top edge
    /// @param step fraction of the remaining travel this frame, zero for an immediate zoom
    void zoom_view(float zoom, double focus_x, double focus_y, double step = 0.0);

    /// Counts the wheel's steps toward the zoom's target, so that as many back
    /// return it exactly.
    ///
    /// @param steps notches, positive to zoom in
    /// @return the target the steps reach
    [[nodiscard]] float step_target(float steps);

    /// Pulls a turned view whose centre lies past the limits within them, and
    /// remembers the classic place it left.
    void pull_place();

    /// Puts a view turned back to the classic angles where it was before the
    /// turn pulled it, unless something moved it since.
    void restore_place();

    /// Puts the classic view back about the ground in the middle of the
    /// turned one, within this zoom's limits, as `camera.classic-view` does.
    void straighten();

    /// Finds the ground the last picture drew in the middle of the view.
    ///
    /// @return the map point, or nothing where the view has moved, turned or
    ///         zoomed since, or the middle shows no ground
    [[nodiscard]] std::optional<GroundPoint> drawn_middle() const;

    /// Finds the ground in the middle of the turned view as it lies now: what
    /// the last picture drew there, or the point found by stepping down
    /// height_at. Past the map's edge the ground goes on at the edge's height.
    ///
    /// @param as_drawn whether to take the picture's ground where it has one
    /// @return the map point, or nothing where the view has no projection
    [[nodiscard]] std::optional<GroundPoint> middle_ground(bool as_drawn) const;

    /// Finds the ground under a frame point by stepping down height_at.
    ///
    /// @param matrix the transform from the map to the battlefield's pixels
    /// @param x the frame column
    /// @param y the frame row
    /// @param height the height the first step takes, in map pixels
    /// @param past_edge whether the ground goes on past the map's edge, at the
    ///        edge's height
    /// @return the map point, or nothing off the map
    [[nodiscard]] std::optional<GroundPoint> step_to_ground(
        const renderer_live_camera::Matrix& matrix, float x, float y, float height, bool past_edge
    ) const;

    /// Ends the camera drag, its button no longer waited for.
    void end_drag();

    /// Returns the angles to the classic view, and ends a drag.
    void classic_pose();

    /// Turns and tilts the view, its place pulled in as it first turns and
    /// restored as it turns back.
    ///
    /// @param yaw_degrees degrees to turn by
    /// @param pitch_degrees degrees to tilt by
    void turn_pose(float yaw_degrees, float pitch_degrees);

    /// Scrolls the turned view along the ground.
    ///
    /// @param dx frame pixels across
    /// @param dy frame pixels down
    /// @return whether the turned view took the scroll; false with no projection
    [[nodiscard]] bool scroll_turned(double dx, double dy);

    /// Moves the drag in hand by the pointer's motion.
    ///
    /// @param pointer the motion's place and distance
    void drag_to(const CameraPointer& pointer);

    /// Takes a wheel turn in the turned view.
    ///
    /// @param event the wheel turn, for the modifiers held
    /// @param pointer where the pointer is and how far the wheel turned
    void zoom_turned(const ui::key_bindings::InputEvent& event, const CameraPointer& pointer);

    /// Keeps the ground under a point in a turned frame.
    ///
    /// @param zoom new scale
    /// @param x pointer column in the frame
    /// @param y pointer row in the frame
    void place_turned_zoom(float zoom, float x, float y);

    /// The view made from a place, the zoom and the height the turned frames
    /// keep, or the ground's height at the view's centre where no frame has
    /// been drawn.
    ///
    /// @param from the view's corner, in map pixels
    [[nodiscard]] renderer_live_camera::View undrawn_view(const std::array<double, 2>& from) const;

    /// Returns the chords a role answers: the player's, or the scheme's stock
    /// chords where the layout gave none.
    ///
    /// @param role the role's row in the table
    /// @return its chords
    [[nodiscard]] Chords chords_of(std::size_t role) const;

    /// Returns whether the player's layout leaves a role with no chord.
    ///
    /// @param role the role's row in the table
    /// @return true once a layout is read and gave the role none
    [[nodiscard]] bool unbound(std::size_t role) const;

    /// Returns whether the modifiers a chord names are all held; more may be.
    ///
    /// @param chord the modifiers the chord names
    /// @param held the physical modifiers held
    /// @return true when the chord answers
    [[nodiscard]] bool modifiers_match(uint8_t chord, uint8_t held) const;

    /// Returns how many modifiers the fullest chord of a role names, of those
    /// a press answers.
    ///
    /// @param role the role's row in the table
    /// @param button the button pressed, as chords number it
    /// @param modifiers the physical modifiers held
    /// @param clicks the press's click count; from 2 a double-click chord answers too
    /// @return the count, or -1 when no chord answers the press
    [[nodiscard]] int
    press_modifiers(std::size_t role, uint8_t button, uint8_t modifiers, uint8_t clicks = 1) const;

    /// Returns the camera drag a button starts, by the chord naming the most
    /// modifiers.
    ///
    /// @param button the button pressed, as chords number it
    /// @param modifiers the physical modifiers held
    /// @return the drag, or none
    [[nodiscard]] Drag drag_for(uint8_t button, uint8_t modifiers) const;

    /// Returns the notches a wheel turn zooms by, by the zoom's own chords and
    /// Invert mouse zoom.
    ///
    /// @param turn notches turned, a trackpad's fraction included
    /// @param modifiers the physical modifiers held
    /// @return notches, positive to zoom in; 0 when no zoom chord answers
    [[nodiscard]] float zoom_amount(float turn, uint8_t modifiers) const;

    CameraAdapter adapter_{};
    std::unique_ptr<State> state_;
};

} // namespace oa::app
