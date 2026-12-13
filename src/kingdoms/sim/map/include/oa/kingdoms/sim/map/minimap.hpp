// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The minimap picture, the view point shifted by half the map, and the match
// record created for a new game.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/sim/visibility/shroud.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::map {

/// Bytes of the minimap picture that sit in front of the shroud tail.
inline constexpr std::size_t minimap_picture_bytes = 0x8000;

#pragma pack(push, 1)

/// Minimap texels and the shroud tail drawn over them.
///
/// The tail begins at the end of the texel bytes. Callers that already hold a
/// shroud pass the bytes immediately in front of it as this picture.
struct MinimapPicture {
    uint8_t pixels[minimap_picture_bytes]{};
    oa::kingdoms::sim::visibility::Shroud shroud;
};

#pragma pack(pop)

OA_ASSERT_SIZE(MinimapPicture, 0x8022);
OA_ASSERT_OFFSET(MinimapPicture, shroud, 0x8000);

/// Names of this unit that have no body yet.
///
/// @return the names; this unit has none
[[nodiscard]] std::span<const std::string_view> minimap_not_implemented() noexcept;

/// Blends four sight bytes into one texel.
///
/// Each byte keeps its low eight bits. The low nibble and the high nibble are
/// blended on their own: the first byte weighs 19, the next two weigh 5, and
/// the last weighs 3. Each sum is divided by 32 toward zero. The texel is the
/// high nibble once, then the low nibble three times.
///
/// @param first weight 19
/// @param second weight 5
/// @param third weight 5
/// @param fourth weight 3
/// @return the packed texel
[[nodiscard]] uint16_t
map_blend_sight_nibbles(uint32_t first, uint32_t second, uint32_t third, uint32_t fourth) noexcept;

/// Fills one corner of a minimap quad from two corners.
///
/// The corner starts as a copy of `from`. Horizontal position and the
/// horizontal texture coordinate move toward `to` by `across`. Vertical
/// position and the vertical texture coordinate move by `down`. Depth, the
/// homogeneous weight, the colour and the unused dword stay with `from`.
///
/// @param dest corner that is written
/// @param from corner at weight 0
/// @param to corner at weight 1
/// @param across horizontal weight, 0 at `from` and 1 at `to`
/// @param down vertical weight, 0 at `from` and 1 at `to`
/// @return `dest`
oa::kingdoms::sim::visibility::ShroudCorner& util_lerp_quad_corner(
    oa::kingdoms::sim::visibility::ShroudCorner& dest,
    const oa::kingdoms::sim::visibility::ShroudCorner& from,
    const oa::kingdoms::sim::visibility::ShroudCorner& to,
    float across,
    float down
) noexcept;

/// Paints one minimap corner with the wave colour.
///
/// Three sines are taken from the shroud coefficients, the corner, the view
/// and the time. Their product is lifted into 0..1 and multiplied by the
/// shroud's red, green and blue. Each channel is chopped toward zero and
/// packed as 0xFFRRGGBB.
///
/// @param wave coefficients and the three colour bytes
/// @param corner position in, colour out
/// @param view_x view origin, world units
/// @param view_y view origin, world units
/// @param time seconds
void map_pack_wave_rgb(
    const oa::kingdoms::sim::visibility::Shroud& wave,
    oa::kingdoms::sim::visibility::ShroudCorner& corner,
    int32_t view_x,
    int32_t view_y,
    double time
) noexcept;

/// Adds the horizontal wave to one corner.
///
/// The same three sines as the wave colour, with the time advanced before the
/// third sine, are multiplied by the shroud's spread and added to the
/// corner's horizontal position.
///
/// @param wave coefficients, including the spread
/// @param corner horizontal position
/// @param view_x view origin, world units
/// @param view_y view origin, world units
/// @param time seconds
void map_add_wave_offset_x(
    const oa::kingdoms::sim::visibility::Shroud& wave,
    oa::kingdoms::sim::visibility::ShroudCorner& corner,
    int32_t view_x,
    int32_t view_y,
    double time
) noexcept;

/// Adds the vertical wave to one corner.
///
/// The horizontal wave with the first two sines swapped. The product is added
/// to the corner's vertical position.
///
/// @param wave coefficients, including the spread
/// @param corner vertical position
/// @param view_x view origin, world units
/// @param view_y view origin, world units
/// @param time seconds
void map_add_wave_offset_y(
    const oa::kingdoms::sim::visibility::Shroud& wave,
    oa::kingdoms::sim::visibility::ShroudCorner& corner,
    int32_t view_x,
    int32_t view_y,
    double time
) noexcept;

/// Calls that move the view. An unset call ends the program and names itself.
///
/// `effect` returns the object that projects a saved point. `project` writes
/// the world point for the match pointer: horizontal is
/// ((mouse_x - margin_x - origin_x) * screen_div_x) / divisor_x, and vertical
/// uses mouse_y, margin_y, origin_y, screen_div_y and divisor_y. Both
/// divisions are signed. Those six fields belong to the effect's owner.
///
/// `place_view` stores the point. A nonzero aim stores it as the view target
/// and then recentres. A zero aim stores it as the view, clamps that view to
/// the map, and copies the clamped view into the targets. The clamp and the
/// recentre belong to the view's owner.
///
/// `clear_focus` stores 0 in view_hold, focus_unit and focus_object.
struct ViewShiftHooks {
    void* context{};

    /// Effect object. The whole result is that object.
    void* (*effect)(void* context){};

    /// World point under the match pointer.
    ///
    /// @param effect object returned by `effect`
    void (*project)(
        void* context, void* effect, const KingdomsGame& game, int32_t& out_x, int32_t& out_y
    ){};

    /// Stores a world point as the view or as its target.
    ///
    /// @param aim_at_target nonzero stores the target; zero stores the view
    void (*place_view)(
        void* context, KingdomsGame& game, int32_t x, int32_t y, int32_t aim_at_target
    ){};

    /// Clears the held view and both focus slots.
    void (*clear_focus)(void* context, KingdomsGame& game){};
};

/// Moves a world point by half the map, toward zero, and stores it.
///
/// Half of each map origin is subtracted. The origins are the whole numbers
/// stored in map_x and map_y. The shifted point is handed to place_view.
///
/// @param game map origins, and the view the hook stores
/// @param x horizontal world position
/// @param y vertical world position
/// @param aim_at_target nonzero aims the target; zero aims the view
/// @param hooks place_view
void map_shift_point_by_half_map(
    KingdomsGame& game, int32_t x, int32_t y, int32_t aim_at_target, const ViewShiftHooks& hooks
);

/// Projects the match pointer, shifts it by half the map, and clears the focus.
///
/// The effect object is taken first. The projection writes the world point.
/// That point, minus half of each map origin, is stored as the view. The held
/// view and both focus slots are then cleared.
///
/// @param game pointer, map origins, view and focus
/// @param hooks effect, project, place_view and clear_focus, in that order
void map_shift_saved_point_by_half_map(KingdomsGame& game, const ViewShiftHooks& hooks);

/// Calls that build a match record. An unset call ends the program and names
/// itself.
///
/// `allocate` returns a zeroed match record, or null when the record cannot
/// be made. The record is the match size. A time-derived gap in front of that
/// record stays with the allocator and is not part of the match.
///
/// `build_labels` stores the two texts shown for the build: the date
/// "Feb 17 2000" and the time "17:45:38", each as a reference.
///
/// `prepare_seat` is called once per seat record, eleven times, from the
/// first seat. It clears the seat's occupied flag, squad list, sight bytes,
/// sight pitch, sight rows and sight size, stores status 0 and index 10, and
/// allocates the seat's info block. The info block's owner fills the mark,
/// the version word and the six label characters.
///
/// `touch_base_dir` receives the match's base directory and writes nothing.
///
/// `reset_phase_timer` stores 1 and 0 in the two words before the phase
/// samples, clears the sampling flag and every held slot, stores 1 and -1 in
/// the two words after the phase marks, and clears the twelve timing words
/// the phase timer's owner keeps beside the match. The words in those gaps
/// are not named fields, so this hook writes them.
struct MatchAllocHooks {
    void* context{};

    /// Zeroed match record, or null.
    KingdomsGame* (*allocate)(void* context){};

    /// Build date and build time references.
    void (*build_labels)(void* context, oa_ref32& date, oa_ref32& time){};

    /// One seat, already inside the match record.
    void (*prepare_seat)(void* context, KingdomsPlayer& seat){};

    /// The match's base directory. The call writes nothing.
    void (*touch_base_dir)(void* context, char* base_dir){};

    /// Phase timer brought back to the state a new match starts from.
    void (*reset_phase_timer)(void* context, KingdomsPhaseTimer& timer){};
};

/// Builds the match record for a new game.
///
/// A null record from allocate returns null and writes nothing. Otherwise the
/// build texts are stored, each of the eleven seats is prepared, the base
/// directory is touched, the phase timer is reset, and the unit grid reference
/// and both of its sizes are cleared.
///
/// @param hooks allocate, the build texts, the seats, the directory and the timer
/// @return the match record, or null when it could not be made
/// @quirk The bytes at the start of the gaps after the selected weapon and
///        after the animation list are left as the zeroed record has them.
///        The creation step stores an unset byte there.
[[nodiscard]] KingdomsGame* sim_alloc_game_object(const MatchAllocHooks& hooks);

/// Device calls for the minimap. An unset call ends the program and names itself.
///
/// enter returns a token. open's result is the device the later calls use.
/// leave takes the token from the enter that immediately precedes it. The
/// draw takes a kind, four corners and a count. set_pass is the single
/// argument that brackets the draw. set_state's first argument is the state
/// and its second is the value. time returns seconds.
struct MinimapDevice {
    void* context{};

    /// Opens the device lock. The whole result is the token.
    void* (*enter)(void* context){};

    /// Device for the token. The whole result is the device.
    void* (*open)(void* context, void* token){};

    /// Closes the lock opened by the preceding enter.
    void (*leave)(void* context, void* token){};

    /// One value that brackets the textured draw.
    void (*set_pass)(void* context, void* device, int32_t pass){};

    /// One device state and the value stored for it.
    void (*set_state)(void* context, void* device, int32_t state, int32_t value){};

    /// Binds the shroud texture handle.
    void (*bind_texture)(void* context, void* device, uint32_t handle){};

    /// Draws one quad. corners points at four corners.
    void (*draw)(
        void* context,
        void* device,
        int32_t kind,
        const oa::kingdoms::sim::visibility::ShroudCorner* corners,
        int32_t count
    ){};

    /// Seconds used for every wave sample of this draw.
    double (*time)(void* context){};
};

/// Draws the minimap for the periodic seat.
///
/// Sight words under the view are classed unseen, explored or visible. Explored
/// cells are those the seat has seen while line of sight is on and the seat's
/// byte is 0. The classes are blended into the picture, the picture's edges
/// are repeated, and a six-by-six grid of quads is drawn with the shroud
/// texture. A set third flag paints each corner with the wave colour; otherwise
/// the shroud's three colour bytes are packed. A set second flag adds the wave
/// offset on the borders of that grid. The first flag selects the opening
/// blend state: 2 when the flag is clear, 1 when it is set.
///
/// The sight words are pitched by half the tile count. The seat bytes are
/// pitched by the seat. Both are passed beside the match because those fields
/// are references, not addresses.
///
/// @param picture texels and the shroud tail
/// @param game view, map origins, tile counts and the periodic seat
/// @param settings los_on selects explored cells
/// @param grid sight words
/// @param los seat bytes, read only when the per-seat map is on
/// @param device lock, states, texture, clock and the quad draw
/// @quirk A window pulled down onto row 0 keeps the vertical texture
///        coordinate it already had. The horizontal coordinate is pulled back
///        when the window is pulled onto column 0.
/// @quirk The sixth dword of each base corner is stored as 0. The draw leaves
///        that dword unset.
void map_draw_minimap(
    MinimapPicture& picture,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const uint16_t* grid,
    const uint8_t* los,
    const MinimapDevice& device
);

} // namespace oa::kingdoms::sim::map
