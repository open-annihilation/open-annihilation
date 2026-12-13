// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The minimap picture, the view point shifted by half the map, and the match
// record created for a new game.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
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
/// @param[out] dest corner that is written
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
/// and the time. Each angle is rounded to a 53-bit significand before the
/// game sine, and the sine keeps a 64-bit significand. The first sine is
/// multiplied by the second, and that product by the third; each product is
/// rounded to a 53-bit significand. The result is lifted into 0..1 and
/// multiplied by the shroud's red, green and blue. Each channel is chopped
/// toward zero and packed as 0xFFRRGGBB.
///
/// With the standard coefficients, the time angle grows by half a radian
/// per second and reaches 2^31 radians at a phase time of 2^32 seconds. The other two
/// angles also include the scaled position. At magnitudes of 2^31 radians
/// and above the game sine returns zero.
///
/// @param wave coefficients and the three colour bytes
/// @param[in,out] corner position in, colour out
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
/// Advances time by 1.2 seconds for the third sine only. The first two
/// sines are multiplied together, then by the third. Each product is
/// rounded to a 53-bit significand. The result
/// is multiplied by the shroud's spread and added to the corner's horizontal
/// position.
///
/// With the standard coefficients, the time angle grows by half a radian
/// per second and reaches 2^31 radians at a phase time of 2^32 seconds. The other two
/// angles also include the scaled position. At magnitudes of 2^31 radians
/// and above the game sine returns zero.
///
/// @param wave coefficients, including the spread
/// @param[in,out] corner horizontal position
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
/// Samples the horizontal place with lift, then the vertical place with
/// across, then the time sine with a 1.2 second advance. The
/// first sine is multiplied by the second, and that product by the third;
/// each product is rounded to a 53-bit significand. The product times the spread
/// is added to the corner's vertical position.
///
/// With the standard coefficients, the time angle grows by half a radian
/// per second and reaches 2^31 radians at a phase time of 2^32 seconds. The other two
/// angles also include the scaled position. At magnitudes of 2^31 radians
/// and above the game sine returns zero.
///
/// @param wave coefficients, including the spread
/// @param[in,out] corner vertical position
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
/// Half of each map origin is subtracted, wrapping at 32 bits. The origins are
/// the whole numbers stored in map_x and map_y. The shifted point is handed
/// to place_view.
///
/// @param[in,out] game map origins, and the view the hook stores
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
/// That point, minus half of each map origin, is stored as the view. The
/// subtraction wraps at 32 bits. The held view and both focus slots are then
/// cleared.
///
/// @param[in,out] game pointer, map origins, view and focus
/// @param hooks effect, project, place_view and clear_focus, in that order
void map_shift_saved_point_by_half_map(KingdomsGame& game, const ViewShiftHooks& hooks);

/// Calls that build a match record. An unset call ends the program and names
/// itself.
///
/// The record itself comes from the zeroed tail in the caller's store. The
/// pad in front of it is taken from the clock and is not part of the match.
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
/// `reset_phase_timer` stores 1 and 0 in the two words before the phase
/// samples, clears the sampling flag and every held slot, stores 1 and -1 in
/// the two words after the phase marks, and clears the twelve timing words
/// the phase timer's owner keeps beside the match.
struct MatchAllocHooks {
    void* context{};

    /// Build date and build time references.
    void (*build_labels)(void* context, oa_ref32& date, oa_ref32& time){};

    /// One seat, already inside the match record.
    void (*prepare_seat)(void* context, KingdomsPlayer& seat){};

    /// The match owner supplies the cycle totals. The reset returns its clock.
    /// Binding it here keeps the map library independent of its caller.
    decltype(&core::phases::sim_reset_phase_timer) reset_phase_timer{
        core::phases::sim_reset_phase_timer
    };
};

struct TailStore;
struct TailClockHooks;

/// Builds the match record for a new game.
///
/// The return value represents the single current match pointer, which is
/// null if no record was allocated. A full tail store ends the game.
/// The match keeps the build labels and prepares eleven seats in order.
/// The base directory stays empty and the phase clock and cycle totals reset.
///
/// The block after the selected weapon holds three groups, and the block
/// after the animation list holds one. Each has an unset byte and three
/// zero words of 32 bits. After the phase reset, ten more words are zero:
/// the height reference, columns, rows and one following word, then the unit
/// grid reference, columns, rows and three following words.
///
/// @param[in,out] store storage for the match and clock padding
/// @param clock supplies seconds for the padding
/// @param[out] snapshots cycle totals kept beside the match
/// @param hooks build labels, seat preparation and phase reset
/// @return the new match pointer
[[nodiscard]] KingdomsGame* sim_alloc_game_object(
    TailStore& store,
    const TailClockHooks& clock,
    core::phases::CycleSnapshots& snapshots,
    const MatchAllocHooks& hooks
);

/// Device calls for the minimap. An unset call ends the program and names itself.
///
/// enter returns a token. open's result is the device the later calls use.
/// leave takes the token from the enter that immediately precedes it. The
/// draw takes a kind, four corners and a count. set_pass is the single
/// argument that brackets the draw. set_state's first argument is the state
/// and its second is the value. time returns seconds.
struct MinimapDevice {
    void* context{};

    /// Gets the device lock object. The whole result is the token.
    void* (*enter)(void* context){};

    /// Acquires the token lock and returns its device.
    void* (*open)(void* context, void* token){};

    /// Releases the lock on the token.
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
/// offset along each axis except at the outer edges of that axis. The first
/// flag selects opening blend state 2 when clear and 1 when set.
///
/// The sight words are pitched by half the tile count. The seat bytes are
/// pitched by the seat. Both are passed beside the match because those fields
/// are references, not addresses.
///
/// @param[in,out] picture texels and the shroud tail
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
