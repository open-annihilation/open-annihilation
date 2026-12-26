// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the battle camera remembers (battle_camera.hpp). Only the controller,
// a game's runtime that still names these fields itself, and the tests
// include it.
#pragma once

#include "oa/app/shell/battle_camera.hpp"
#include "oa/app/shell/middle_pan.hpp"
#include "oa/ui/engine_settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace oa::app {

/// One battle's view: its place, its zoom, its turn, the drags under way and
/// what the host last told the controller. Presentation only: no saved game,
/// digest or message holds any of it.
struct BattleCamera::State {
    // The place.
    int32_t camera_x{};      ///< the map column the frame draws from
    int32_t camera_z{};      ///< the map row the frame draws from
    uint32_t camera_flags{}; ///< the flags set_position was last given

    /// The view's exact place, which the zoom, the scroll and a finger's pan
    /// move and the camera is taken from: the map point at the battlefield's
    /// top-left corner, past the map's edges where the view lies past them.
    /// A mover that sets the camera itself leaves it, and the view is then
    /// the camera's own map pixel.
    struct ExactView {
        bool held{};        ///< x and z are the place while the camera is the one below
        double x{};         ///< the map column at the battlefield's left edge
        double z{};         ///< the map row at its top edge
        int32_t camera_x{}; ///< the camera column taken from x
        int32_t camera_z{}; ///< the camera row taken from z
        /// Where the frames draw the view: x and z themselves on whole map
        /// pixels; between them, the map point on the screen pixel nearest
        /// x and z, counted from the map's corner at the zoom.
        double drawn_x{};
        double drawn_z{}; ///< as drawn_x, down the map
    };

    ExactView exact_view{};

    /// The centre of the view the limits last held, which they hold the next
    /// view from at View past the map's edge 50%: the frame's drawn view, or
    /// the view a zoom placed past the limits about a point of the map.
    struct ViewHold {
        bool held{};       ///< false before a battle's first frame
        double centre_x{}; ///< map pixels
        double centre_z{}; ///< map pixels
    };

    ViewHold view_hold{};
    bool between_pixels{};   ///< the last frame drew the view between map pixels
    bool on_scene_grid{};    ///< at the screen pixel nearest its exact place
    bool moved_by_card{};    ///< the card moved that picture on to the exact place
    bool camera_moved{};     ///< the view scrolled or its zoom eased this frame
    uint64_t scroll_clock{}; ///< the frame time the view last scrolled at; 0 before

    // The zoom.
    float zoom{1.0F};        ///< screen pixels a map pixel covers, as it eases
    float zoom_target{1.0F}; ///< the zoom it eases to

    /// The battlefield point the zoom eases about.
    struct ZoomFocus {
        bool follows_pointer{}; ///< the point is the pointer's, and moves with it
        float x{};              ///< frame column
        float y{};              ///< frame row
    };

    ZoomFocus zoom_focus{};
    /// Corner a minimap press is moving the whole map towards, in map pixels.
    std::optional<std::array<int32_t, 2>> minimap_target{};

    /// The wheel's steps since the zoom's target was last set by anything else.
    struct ZoomWheel {
        float from{}; ///< the target the steps began from
        /// The steps turned since in all, positive nearer, with a trackpad's
        /// fractions; up to a step past either end of the range.
        double steps{};
        float target{}; ///< the target they last set
    };

    ZoomWheel zoom_wheel{};
    uint64_t zoom_clock{};   ///< the frame time the zoom last eased at
    bool zoom_clock_valid{}; ///< false before the battle's first frame

    // The middle-click pan.
    middle_pan::State middle_pan{};      ///< the pan under way
    uint8_t middle_pan_swallow_button{}; ///< the button whose release a pan's end takes
    bool middle_pan_drop_text{};         ///< the next typed character is dropped

    // The pointer roles.
    /// One chord a pointer role answers.
    struct RoleChord {
        uint8_t modifiers{}; ///< binding modifier bits
        uint8_t button{};    ///< the chord's button, 1 to 8, or 0 for a wheel
        int8_t wheel{};      ///< 1 up, -1 down, or 0 for a button
        uint8_t kind{};      ///< key_bindings::TriggerKind
        uint8_t gesture{};   ///< key_bindings::Gesture
    };

    static constexpr std::size_t role_count = 16;      ///< the roles a battle asks
    static constexpr std::size_t role_chord_limit = 4; ///< the chords each may keep

    /// The chords of those roles, copied whenever the bindings are resolved.
    struct RoleTable {
        std::array<std::array<RoleChord, role_chord_limit>, role_count> chords{};
        std::array<uint8_t, role_count> counts{}; ///< how many chords each role kept
        bool ready{};                             ///< use_layout has filled the table
    };

    RoleTable roles{};

    // The turn.
    renderer_live_camera::State pose{};        ///< the turn, the tilt and the range
    renderer_live_camera::View view{};         ///< the focus the last frame was drawn about
    renderer_live_camera::Matrix projection{}; ///< that frame's whole transform
    bool drawn{};          ///< view and projection are a drawn frame's (note_drawn)
    bool pivot_held{};     ///< the turned frames keep the focus' height
    bool dragging{};       ///< a camera drag is under way
    bool orbiting{};       ///< that drag turns the view; otherwise it pans it
    uint8_t drag_button{}; ///< the button that began it, 0 for none
    /// A turn from a classic place past this zoom's limits pulled the view
    /// in. The classic place and the centre it remembered go back when the
    /// view turns back, unless the turned view has moved since.
    bool classic_kept{};
    double classic_x{};      ///< the classic place's column
    double classic_z{};      ///< the classic place's row
    ViewHold classic_hold{}; ///< the centre it remembered
    double pulled_x{};       ///< the column the turn pulled the view to
    double pulled_z{};       ///< the row the turn pulled the view to

    /// How the turned view last came within its limits. While it stays where
    /// that left it, under the same limits, each further move is at most half
    /// the one before, so that a view on any ground comes to rest.
    struct Settling {
        bool held{};                        ///< the view has been moved so
        bool drawn{};                       ///< by the ground the picture drew, not by the heights
        double x{};                         ///< the column it was left at
        double z{};                         ///< the row it was left at
        double move{};                      ///< how far it was moved, in map pixels
        float zoom{};                       ///< the zoom then
        renderer_live_camera::State pose{}; ///< the turn and the tilt then
        double share{};                     ///< the share let past the map's edge then
        std::array<int32_t, 2> field{};     ///< the battlefield's size then
    };

    Settling settling{};

    // What the host told the controller.
    /// The player's camera settings (configure).
    struct Settings {
        bool edge_scroll{true};       ///< the screen's edges scroll the view
        bool middle_click_pan{true};  ///< a middle click or drag pans it
        bool wheel_zoom{true};        ///< the wheel and the zoom keys zoom it
        bool allow_full_3d{true};     ///< the view may turn
        bool unlocked_camera{};       ///< a drag turns it through the wider range
        bool invert_pan{};            ///< a turned view's pan drags go the other way
        bool invert_rotation{};       ///< the orbit drags go the other way
        bool invert_zoom{};           ///< the wheel zooms the other way
        bool left_click_orders{true}; ///< the left button gives orders
        ui::engine_settings::ZoomInLimit max_zoom_in{ui::engine_settings::ZoomInLimit::four_times};
        ui::engine_settings::ZoomOutLimit max_zoom_out{
            ui::engine_settings::ZoomOutLimit::automatic
        };
        ui::engine_settings::ViewPastMapEdge past_map_edge{
            ui::engine_settings::ViewPastMapEdge::one_half
        };
    };

    Settings settings{};
    ui::key_bindings::Platform platform{}; ///< which key Primary means (use_layout)
    CameraRenderer renderer{};             ///< what the renderer can draw (use_renderer)

    /// One saved view the controller keeps itself.
    struct SavedView {
        bool held{}; ///< a view was stored
        int32_t x{}; ///< its map column
        int32_t z{}; ///< its map row
    };

    /// Used only while the adapter's store_view and recall_view are null.
    std::array<SavedView, 4> saved{};
};

} // namespace oa::app
