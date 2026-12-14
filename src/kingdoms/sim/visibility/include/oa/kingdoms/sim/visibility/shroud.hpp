// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shroud tint, the shroud texture, and the cell quads drawn over unseen ground.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::sim::map {
struct MinimapPicture;
struct MinimapDevice;
} // namespace oa::kingdoms::sim::map

namespace oa::kingdoms::sim::visibility {

/// The map owns the complete packed picture, 0x8000 pixel bytes followed
/// by the 34-byte Shroud tail. Texture operations take the whole picture.
using ShroudPicture = map::MinimapPicture;

/// Edge of the shroud texture, in texels.
inline constexpr int32_t shroud_texture_edge = 128;

/// Kind passed when the texture is created.
inline constexpr int32_t shroud_texture_kind = 3;

/// Argument of the device query. A result of 0 selects cell quads.
inline constexpr int32_t shroud_query_arg = 4;

/// Primitive set before any cell is classified.
inline constexpr int32_t shroud_primitive_begin = 7;

/// One run of cells no seat has seen.
inline constexpr int32_t shroud_primitive_unseen = 4;

/// One run of cells that were seen and are not visible now.
inline constexpr int32_t shroud_primitive_explored = 5;

/// One cell whose corners do not all agree.
inline constexpr int32_t shroud_primitive_mixed = 6;

/// Colour of a corner the periodic seat has not seen.
inline constexpr uint32_t shroud_unseen = 0xff000000u;

/// Colour of a corner that was seen while the per-seat map hides it.
inline constexpr uint32_t shroud_explored = 0x78000000u;

/// Colour of a corner the seat can see. A cell of four of these is not drawn.
inline constexpr uint32_t shroud_visible = 0;

/// Added to the view's vertical position before the window is measured.
inline constexpr int32_t shroud_view_bias = 0x40;

/// Half a cell. A remainder below this pulls the window back one cell.
inline constexpr int32_t shroud_half_cell = 16;

/// Pixels of one cell, added as an integer when a corner is placed.
inline constexpr int32_t shroud_cell_pixels = 32;

/// Pixels of one cell, added as a float after each column.
inline constexpr float shroud_cell_step = 32.f;

/// Stored into the shroud's six coefficients, as float bits.
inline constexpr uint32_t shroud_spread_bits = 0x41200000u;
inline constexpr uint32_t shroud_half_bits = 0x3f000000u;
inline constexpr uint32_t shroud_lift_bits = 0xbecccccdu;
inline constexpr uint32_t shroud_across_bits = 0x3e2e147bu;
inline constexpr uint32_t shroud_down_bits = 0x3de147aeu;
inline constexpr uint32_t shroud_rise_bits = 0x3e9eb852u;

/// Three flag bytes stored with the coefficients.
inline constexpr uint8_t shroud_flag_first = 0;
inline constexpr uint8_t shroud_flag_second = 1;
inline constexpr uint8_t shroud_flag_third = 1;

/// Picture and the two screen origins the cell drawer adds.
///
/// The picture and the origins sit in unnamed spans of the match record, so
/// the caller passes them here.
struct ShroudFrame {
    uint32_t picture{};
    int32_t origin_x{};
    int32_t origin_y{};
};

#pragma pack(push, 1)

/// Coefficients, tint and texture of the shroud.
struct Shroud {
    uint32_t texture{};
    float spread{};
    float half{};
    float lift{};
    float across{};
    float down{};
    float rise{};
    uint8_t flag_first{};
    uint8_t flag_second{};
    uint8_t flag_third{};
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
};

OA_ASSERT_SIZE(Shroud, 0x22);
OA_ASSERT_OFFSET(Shroud, texture, 0x0);
OA_ASSERT_OFFSET(Shroud, spread, 0x4);
OA_ASSERT_OFFSET(Shroud, half, 0x8);
OA_ASSERT_OFFSET(Shroud, lift, 0xc);
OA_ASSERT_OFFSET(Shroud, across, 0x10);
OA_ASSERT_OFFSET(Shroud, down, 0x14);
OA_ASSERT_OFFSET(Shroud, rise, 0x18);
OA_ASSERT_OFFSET(Shroud, flag_first, 0x1c);
OA_ASSERT_OFFSET(Shroud, flag_second, 0x1d);
OA_ASSERT_OFFSET(Shroud, flag_third, 0x1e);
OA_ASSERT_OFFSET(Shroud, red, 0x1f);
OA_ASSERT_OFFSET(Shroud, green, 0x20);
OA_ASSERT_OFFSET(Shroud, blue, 0x21);

#pragma pack(pop)

/// One corner of a shroud cell. Four of these are one quad.
struct ShroudCorner {
    float x{};
    float y{};
    float z{};
    float w{};
    uint32_t color{};
    uint32_t gap{};
    float s{};
    float t{};
};

OA_ASSERT_SIZE(ShroudCorner, 0x20);
OA_ASSERT_OFFSET(ShroudCorner, x, 0x0);
OA_ASSERT_OFFSET(ShroudCorner, y, 0x4);
OA_ASSERT_OFFSET(ShroudCorner, z, 0x8);
OA_ASSERT_OFFSET(ShroudCorner, w, 0xc);
OA_ASSERT_OFFSET(ShroudCorner, color, 0x10);
OA_ASSERT_OFFSET(ShroudCorner, gap, 0x14);
OA_ASSERT_OFFSET(ShroudCorner, s, 0x18);
OA_ASSERT_OFFSET(ShroudCorner, t, 0x1c);

/// Device calls the shroud uses. An unset call ends the program and names it.
///
/// Each lock and unlock fetches the same device manager.
struct ShroudDevice {
    void* context{};

    /// Returns the one device manager.
    void* (*manager)(void* context){};

    /// Locks the manager and returns the device.
    void* (*lock)(void* context, void* manager){};

    /// Releases the manager's lock.
    void (*unlock)(void* context, void* manager){};

    /// Query. shroud_query_arg is passed. A result of 0 selects cell quads;
    /// any other whole result selects the texture path.
    int (*query)(void* context, void* device, int32_t arg){};

    /// Creates a texture. The whole result is stored as the shroud texture.
    /// Arguments are kind, width, height, the shroud, and a trailing 0.
    uint32_t (*create_texture)(
        void* context,
        void* device,
        int32_t kind,
        int32_t width,
        int32_t height,
        ShroudPicture& picture,
        int32_t extra
    ){};

    /// Binds the texture. handle points at the shroud's texture field.
    void (*bind)(void* context, void* device, void* handle){};

    /// Selects the primitive kind for the following quads.
    void (*set_primitive)(void* context, void* device, int32_t kind){};

    /// Draws one quad. corners points at four ShroudCorner records.
    void (*draw)(void* context, void* device, uint32_t picture, const ShroudCorner* corners){};

    /// Side index for a player-info slot.
    ///
    /// The index is the byte immediately before the info record's colour.
    /// That byte is not a named field, so the info record's owner supplies it.
    /// The low eight bits are the side index used to read the side's fog colour.
    uint8_t (*side_index)(void* context, oa_ref32 player_info){};
};

/// Stores the shroud coefficients, the periodic seat's side's fog colour, and a texture
/// when the device allows one.
///
/// The six coefficients and the three flag bytes are constants. The tint is
/// the fog colour of the periodic seat's side, split into red, green and blue.
/// The device is queried with shroud_query_arg. A result of 0 clears the
/// texture. Any other result creates a texture of shroud_texture_edge on each
/// side and stores the handle.
///
/// @param picture pixels, coefficients, tint and texture
/// @param game match; periodic_seat selects the player, and the side's fog colour is read
/// @param device manager, lock, query, create, unlock, and the side index
/// @return the same shroud
ShroudPicture&
prepare_shroud(ShroudPicture& picture, const KingdomsGame& game, const ShroudDevice& device);

/// Binds the shroud texture when the handle is not 0.
///
/// A handle of 0 returns without touching the device.
///
/// @param picture holds the texture handle
/// @param device manager, lock, bind and unlock
void bind_shroud_texture(ShroudPicture& picture, const ShroudDevice& device);

/// Stores the three tint bytes.
///
/// @param shroud tint
/// @param red stored first
/// @param green stored second
/// @param blue stored third
void set_shroud_tint(Shroud& shroud, uint8_t red, uint8_t green, uint8_t blue) noexcept;

/// Splits a packed colour into the three tint bytes.
///
/// Red is bits 16–23, green is bits 8–15, and blue is the low byte. The high
/// byte is discarded.
///
/// @param shroud tint
/// @param color packed colour
void set_shroud_tint_packed(Shroud& shroud, uint32_t color) noexcept;

/// Draws shroud cells, or the texture shroud, from the device query.
///
/// The device is queried with shroud_query_arg. A result of 0 draws the cell
/// quads. Any other result draws the texture shroud. Either way the lock is
/// released afterwards.
///
/// @param picture passed to the texture path
/// @param game match window and sight words
/// @param settings los_on selects explored cells
/// @param seat periodic seat; pitch and row count bound the byte map
/// @param grid sight words
/// @param los seat bytes, read only when the per-seat map is on
/// @param frame picture and screen origins
/// @param device query and cell drawer
/// @param minimap texture states and quad drawing for the minimap
void draw_shroud(
    ShroudPicture& picture,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const ShroudFrame& frame,
    const ShroudDevice& device,
    const map::MinimapDevice& minimap
);

/// Draws quads for the sight cells under the view.
///
/// A corner whose sight bit is clear is unseen (shroud_unseen). A corner whose
/// bit is set is visible when the per-seat map is off or the seat's byte is
/// not 0, and explored (shroud_explored) when the map is on and the byte is 0.
/// A cell whose four corners are visible is skipped. A run of unseen cells is
/// one quad of kind shroud_primitive_unseen. A run of explored cells is one
/// quad of kind shroud_primitive_explored. Any other cell is one quad of kind
/// shroud_primitive_mixed. The sixth dword of each corner is not stored.
///
/// @param game view, tile counts and the map-origin bits added into the window
/// @param settings los_on selects explored cells
/// @param seat periodic seat
/// @param grid sight words, pitched by half the tile count
/// @param los seat bytes, pitched by the seat
/// @param frame picture and screen origins
/// @param device manager, lock, primitive, draw and unlock
void draw_shroud_cells(
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    const KingdomsPlayer& seat,
    const uint16_t* grid,
    const uint8_t* los,
    const ShroudFrame& frame,
    const ShroudDevice& device
);

} // namespace oa::kingdoms::sim::visibility
