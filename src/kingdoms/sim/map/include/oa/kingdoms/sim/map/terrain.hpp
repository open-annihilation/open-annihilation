// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Plot lookup, ground height, metal nibbles, placement, area damage and the
// terrain and segment pictures.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::data::save_bank {
struct Bank;
}

namespace oa::kingdoms::sim::movement {
struct Motion;
}

namespace oa::kingdoms::sim::map {

/// Two cell coordinates, each a signed short.
struct CellIndex {
    int16_t x{};
    int16_t z{};
};

using TerrainTexel = KingdomsTerrainTexel;
using TerrainTile = KingdomsTerrainTile;

/// One corner of a terrain quad. The picture leaves the specular word unset;
/// stored quads write 0 there.
using TerrainVertex = KingdomsDrawVertex;

/// Wave amplitude, the depth multiplier, and whether detailed water is drawn.
struct WaveSettings {
    double amplitude{};
    int32_t depth_scale{};
    uint8_t detail{};
};

/// The point a tracker follows, the move since the last sample, and the heading.
///
/// This is the tail of the tracker: the point, then the three moves, then the
/// heading. The tracked object and the unit sit ahead of the point and are
/// passed beside this record.
struct TrackedPoint {
    CellPoint point{};
    int32_t delta_x{};
    int32_t delta_y{};
    int32_t delta_z{};
    uint16_t heading{};
};

/// The three positions a segment picture reads.
///
/// The definition, the key and the drawn object are passed beside this record.
/// Eight bytes lie between the second end and the key.
struct SegmentEnds {
    CellPoint hud{};
    CellPoint first{};
    CellPoint second{};
};

/// Address passed into the hud key. The picture does not read it.
struct SegmentMark {
    int32_t key{};
};

/// Piece settle used when a placed unit is neither upright nor a floater.
struct SettleHooks {
    void* context{};
    /// The unit is the only argument.
    void (*settle_pieces)(void* context, KingdomsUnit& unit){};
};

/// Calls a tracked point makes. An unset call ends the program and names it.
///
/// `write_point` replaces the point. `cruise_kind` returns every bit; 3 selects
/// the cruise height, and it is called only when the distance is at most
/// 0xa00000. `hold_heading` receives the heading word and returns every bit. It
/// is called only when the distance is at most 0x1400000. Zero lets a distance
/// above 0x100000 rewrite the heading. The heading itself is
/// `sim_heading_between_points`; only its low sixteen bits are stored.
/// `notice` receives the unit and returns every bit. Nonzero emits code 0x100.
/// `notice_done` returns every bit; zero then calls `release` with 0.
struct TrackHooks {
    void* context{};
    void (*write_point)(void* context, CellPoint& point){};
    int32_t (*cruise_kind)(void* context){};
    int32_t (*hold_heading)(void* context, uint16_t* heading){};
    int32_t (*notice)(void* context, const KingdomsUnit& unit){};
    void (*emit_notice)(void* context, int32_t code){};
    int32_t (*notice_done)(void* context){};
    void (*release)(void* context, int32_t code){};
};

/// A direct hit scores at scale 1. A wider hit uses the same match context
/// and score as it visits the affected units.
using ImpactScore = int32_t (*)(void* context, KingdomsShot& shot, KingdomsUnit& unit, float scale);

struct ImpactHooks;

/// Calls an area impact makes. An unset call ends the program and names it.
///
/// `shake_visible` returns every bit. Zero halves the shake magnitude toward
/// zero. `play_sound` and `play_class` take channel 4. `play_class` receives a
/// null body, or the unit definition's body type when a unit is present.
/// `sim_play_weighted_named_sound` takes the place as `SoundPlace` plus a group
/// table, hooks and playback, while this call passes a sound class, a body and
/// a cell position, so `play_class` stays a hook.
struct ImpactEffects {
    int32_t (*shake_visible)(void* context, const CellPoint& pos){};
    void (*shake)(void* context, int32_t radius, int32_t duration){};
    void (*play_sound)(void* context, uint16_t sound, int32_t channel, const CellPoint& pos){};
    void (*play_class)(
        void* context, int32_t sound_class, const char* body, int32_t channel, const CellPoint& pos
    ){};
    void (*mark_flash)(void* context, const CellPoint& pos, int32_t kind){};
    void (*spawn_effect)(void* context, const CellPoint& pos, int32_t effect, int32_t lightmap){};
    /// The area walk passes the same hooks and score to each unit's attribution.
    void (*scatter_wide)(const ImpactHooks& hooks, KingdomsShot& shot, ImpactScore score){};
};

/// The effects, score and attribution calls share the match context.
/// `scatter` returns the damage. The mark keeps its low sixteen bits,
/// zero-extended. Matching seat bytes pass 0 then the value to `mark` on
/// the owner's seat group. Different seat bytes pass the value then 0.
struct ImpactHooks : ImpactEffects {
    void* context{};
    void (*prepare)(void* context, KingdomsShot& shot){};
    int32_t (*scatter)(void* context, KingdomsShot& shot, KingdomsUnit& unit, float scale){};
    void (*mark)(
        void* context, oa_ref32 squad_group, KingdomsShot& shot, int32_t second, int32_t third
    ){};
};

/// Device and scene calls for a terrain picture. An unset call ends the program
/// and names it.
///
/// `device` is asked once. A null device ends the program. `begin_pass` is 7
/// for the terrain and the same object serves every later call. `detail_ready`
/// is asked with 4 and returns every bit; nonzero, together with the detail
/// byte, selects the water picture. `draw_vertices` is called with kind 6 and
/// four vertices. `draw_textured` draws one merged quad. `clock_ratio` is the
/// fraction multiplied by 1000, chopped toward zero. The low 32 bits of that
/// count are multiplied by 0.001.
struct TerrainDrawHooks {
    void* context{};
    void (*begin_scene)(void* context){};
    void* (*device)(void* context){};
    void (*begin_pass)(void* context, int32_t pass){};
    int32_t (*detail_ready)(void* context, int32_t query){};
    void (*set_state)(void* context, int32_t state, int32_t value){};
    void (*draw_vertices)(
        void* context, int32_t kind, const TerrainVertex* vertices, int32_t count
    ){};
    void (*draw_textured)(void* context, int32_t texture, const TerrainVertex* vertices){};
    double (*clock_ratio)(void* context){};
    void (*end_scene)(void* context){};
};

/// Calls a segment picture makes. An unset call ends the program and names it.
///
/// `endpoint_visible` returns every bit. Zero means that end is hidden. Both
/// ends hidden skips the picture. Each end is then tested with
/// `local_seat_sees_point`. `begin_pass` is 5. `draw_object` draws the object
/// supplied beside the segment.
struct SegmentHooks {
    void* context{};
    int32_t (*endpoint_visible)(void* context, const CellPoint& pos){};
    int32_t (*hud_key)(void* context, const SegmentMark* mark){};
    void (*draw_hud)(
        void* context, int32_t key, int32_t dx, int32_t dy, int32_t a, int32_t b, int32_t c
    ){};
    void (*begin_scene)(void* context){};
    void* (*device)(void* context){};
    void (*begin_pass)(void* context, int32_t pass){};
    void (*draw_object)(void* context){};
    void (*end_scene)(void* context){};
};

/// Returns the value it was given.
///
/// @param value the value to return
/// @return `value`
[[nodiscard]] uint32_t keep_passed_value(uint32_t value) noexcept;

/// Plot at cell `x`, `z`, or null when that cell is off the map.
///
/// The index is the map width times `z`, plus `x`. A cell that is on the map
/// but outside `plots` ends the program and names the plot.
///
/// @param game match whose tile counts bound the cell
/// @param plots row-major cells
/// @param x column
/// @param z row
/// @return the cell, or null off the map
[[nodiscard]] const MapPlot*
map_plot_cell(const KingdomsGame& game, std::span<const MapPlot> plots, int32_t x, int32_t z);

/// Plot under a 16.16 position. The cell is the arithmetic high half of x and
/// of z, shifted down by one world cell.
///
/// @param game match whose tile counts bound the cell
/// @param plots row-major cells
/// @param pos world position
/// @return the cell, or null off the map
[[nodiscard]] const MapPlot* map_plot_cell_at_world(
    const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos
);

/// Plot under a 16.16 position. A continuation feature steps back by the cell's
/// back_x and back_z and returns that cell, including when its feature is
/// itself a sentinel.
///
/// @param game match whose tile counts bound the cell
/// @param plots row-major cells
/// @param pos world position
/// @return the cell, the parent cell, or null off the map
/// @quirk The parent is not followed a second time.
[[nodiscard]] const MapPlot* map_plot_cell_follow_feature(
    const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos
);

/// Height byte of a cell named by two shorts, or 0 when the cell is off the map.
///
/// @param game match whose tile counts bound the cell
/// @param plots row-major cells
/// @param cell column and row
/// @return the height byte, or 0 off the map
[[nodiscard]] int32_t
map_cell_height_byte(const KingdomsGame& game, std::span<const MapPlot> plots, CellIndex cell);

/// Bilinear height under a 16.16 position.
///
/// The cell is the arithmetic shift of each high half by four. The low four
/// bits are the fraction. The neighbour cell to the east and the neighbour row
/// to the south must also lie on the map. Each fraction multiplies the height
/// difference and divides by 16 toward zero.
///
/// @param game match whose tile counts and plots bound the sample
/// @param plots row-major cells
/// @param pos world position
/// @return the height, or -1 when a sample cell is off the map
/// @quirk A negative high half stays negative. It is not pulled toward zero,
///        so a position just west of cell 0 is off the map.
[[nodiscard]] int32_t
map_ground_height(const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos);

/// Samples the higher of the ground and the supplied water level.
/// @param game map dimensions
/// @param plots row-major cells
/// @param pos world position
/// @param sea minimum height in whole world units
/// @return the sampled height in whole world units
[[nodiscard]] int32_t sampled_height(
    const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos, int32_t sea
);

/// Average of a cell's high and low corner bytes, or -1 off the map.
///
/// The cell is each high half divided by 16 toward zero.
///
/// @param game match whose tile counts bound the cell
/// @param plots row-major cells
/// @param pos world position
/// @return the average, or -1 off the map
/// @quirk A high half of -1 lands on cell 0. The ground height treats that
///        same half as off the map.
[[nodiscard]] int32_t map_average_cell_bytes(
    const KingdomsGame& game, std::span<const MapPlot> plots, const CellPoint& pos
);

/// Writes a cell's position. Off the map, `pos` is left unchanged.
///
/// The three words are cleared. The high half of x becomes the column times
/// 16, the high half of y becomes the height byte, and the high half of z
/// becomes the row times 16. Each stored half keeps its low sixteen bits.
///
/// @param game match whose tile counts bound the cell
/// @param plots row-major cells
/// @param x column
/// @param z row
/// @param[out] pos position written when the cell exists
void map_write_cell_position(
    const KingdomsGame& game, std::span<const MapPlot> plots, int32_t x, int32_t z, CellPoint& pos
);

/// Pulls x and z onto the map. y is left unchanged.
///
/// A negative axis becomes 0. An axis at or past the map size shifted up by 16
/// becomes `(map size + 0xffff)` shifted up by 16, wrapping in 32 bits.
///
/// @param game match whose pixel counts bound the axes
/// @param[in,out] pos position whose x and z are pulled in
/// @quirk The stored upper value is not the last position on the map. A map
///        one pixel wide stores 0 for an axis that has reached the limit.
void map_clamp_xz_to_pixels(const KingdomsGame& game, CellPoint& pos) noexcept;

/// Picks a 16.16 point whose projected height meets a pixel.
///
/// The pixel is pulled into `0 .. map size - 1`. The walk starts one half-cell
/// past the pixel's z with its low nibble cleared, and steps one cell north
/// while the projected sample stays above the pixel. The step count starts at
/// 128 and falls by 16. A sample above the sea is read twice. The last step is
/// interpolated when the query lies between the two projections. A zero run
/// ends the program.
///
/// @param game match whose sea level and pixel counts are read
/// @param plots row-major cells
/// @param pixel_x horizontal pixel
/// @param pixel_z depth pixel
/// @param[out] pos picked position
void map_pick_point_on_height(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    int32_t pixel_x,
    int32_t pixel_z,
    CellPoint& pos
);

/// Sets the unit's vertical position from the ground, or from the sea when a
/// hover unit is over deeper water.
///
/// Without the hover trait the ground height is shifted up by 16, including
/// when that height is -1. With the trait, the water line is `sea_level` minus
/// the definition's waterline, as bytes. The ground is used when it is above
/// that line, and it is read again for the stored height. Otherwise the water
/// line is shifted up by 16.
///
/// @param game match whose sea level is read
/// @param plots row-major cells
/// @param[in,out] unit unit whose position is read and whose height is stored
/// @param def definition whose hover trait and waterline are read
/// @quirk The ground is read twice when it wins over the water line.
void map_set_hover_or_ground_height(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def
);

/// Ticks for a hovering unit to stop bobbing after its last move.
inline constexpr uint32_t hover_rest_ticks = 60;

/// Fits the unit to the ground under the four corners of the model's selection face.
/// A unit without a selection face or with any corner outside the grid keeps its pose.
/// @param game grid, water level and current tick
/// @param plots height samples
/// @param[in,out] unit position and orientation to settle
/// @param def unit type supplying slope scales and hover traits
/// @param corners selection face in vertex index order, empty when absent
/// @param motion movement for hover bobbing, required only for a live, free hover unit
/// @param context display clock owner
/// @param clock display time read once per hovering corner
void map_settle_pieces(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    std::span<const KingdomsPoint> corners,
    const movement::Motion* motion,
    void* context,
    uint32_t (*clock)(void*)
);

/// Settles a placed unit and clears the settle flag.
///
/// Returns at once, reading and writing nothing further, when the settle flag
/// is clear and the definition cannot hover. Otherwise the flag is cleared,
/// even if the unit then does not move. A moving ground unit that is upright
/// takes the hover height. A floater stores `(waterline * 0xffff + sea_level)`
/// shifted up by 16, wrapping in 32 bits. Any other moving ground unit asks
/// `settle_pieces`. The occupy test uses the flags from before the clear.
///
/// @param game match whose sea level is read
/// @param plots row-major cells
/// @param[in,out] unit unit whose flags, motion and height are used
/// @param def definition whose traits and waterline are read
/// @param hooks piece settle; unset ends the program when that path is taken
void map_settle_placed_height(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const SettleHooks& hooks
);

/// Multiplies `target.armor_work` by a distance falloff.
///
/// Skipped when the type indexes match, or when the source's low two flag bits
/// are clear. Applied when the seats are allied and the adjustment does not
/// affect enemies, or when they are not allied and it does. The distance is
/// the horizontal gap divided by 65536 and by the radius. The edge blends that
/// distance. A kind of 0 multiplies by the adjustment; any other kind blends
/// the adjustment toward 1. A radius of 0 does not produce a finite scale.
///
/// @param source unit whose position, type and flags are read
/// @param[in,out] target unit whose armor and seat are used
/// @param adjust radius, edge, adjustment, kind and who it affects
/// @param source_seat seat whose alliance byte is indexed by the target
/// @param target_seat seat whose index selects that byte
/// @quirk The type test compares the type indexes, not which unit object.
void sim_scale_armor_work_by_distance(
    const KingdomsUnit& source,
    KingdomsUnit& target,
    const KingdomsAdjust& adjust,
    const KingdomsPlayer& source_seat,
    const KingdomsPlayer& target_seat
);

/// Multiplies `target.attack_work` by the same falloff as the armor scale.
///
/// Also skipped unless the target is alive and its flags lack the attack-scale
/// skip bit.
///
/// @param source unit whose position, type and flags are read
/// @param[in,out] target unit whose attack, flags and seat are used
/// @param adjust radius, edge, adjustment, kind and who it affects
/// @param source_seat seat whose alliance byte is indexed by the target
/// @param target_seat seat whose index selects that byte
void sim_scale_attack_work_by_distance(
    const KingdomsUnit& source,
    KingdomsUnit& target,
    const KingdomsAdjust& adjust,
    const KingdomsPlayer& source_seat,
    const KingdomsPlayer& target_seat
);

/// Samples a tracked point, stores the move, and may set the cruise height and
/// the heading.
///
/// A null tracked object returns at once. The distance is the horizontal gap
/// from the unit to the updated point, chopped toward zero, keeping the low 32
/// bits. Above 0xa00000, or when the cruise kind is 3, the tracked point's
/// height becomes the cruise altitude plus either the sea level or
/// `cruise_byte`, shifted up by 16. The unit's height is not written. The
/// signed cruise trait selects the sea level. Above 0x1400000 the heading is
/// rewritten without asking the hold. At or below that, a hold of zero
/// rewrites it only when the distance is above 0x100000. The heading is taken
/// from the unit's own position to the point, so it sees the unit's height and
/// the point's new height. A notice then emits 0x100, and a finished notice
/// releases with 0.
///
/// @param game match whose sea level is read
/// @param unit unit whose position is read and not written
/// @param def definition whose cruise altitude and traits are read
/// @param cruise_byte byte added when the cruise trait is not signed
/// @param tracked null skips the sample
/// @param[in,out] point point, move and heading
/// @param hooks point, cruise, heading and notice calls
/// @quirk `cruise_byte` is the byte one past the pointer stored in the unnamed
///        block after the unit's sight record. That block is not indexed here.
void sim_refresh_tracked_point(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    uint8_t cruise_byte,
    const void* tracked,
    TrackedPoint& point,
    const TrackHooks& hooks
);

/// Packs plot metal into nibbles and writes them as Plotmap under PlayerFeatures.
///
/// The count is the signed product of the tile counts divided by 2. The
/// account open is not tested. A null buffer is an allocation failure and
/// writes nothing, after the account is opened. A short buffer ends the
/// program and names the buffer. Each byte stores the first metal shifted up
/// by four, then the next metal. The first metal's bits above 15 are lost in
/// that eight-bit store. The next metal's bits above 15 spill into the high
/// nibble. A count that is not positive skips the pack and still writes the
/// buffer. The blob open is not tested.
///
/// @param game match whose tile counts are read
/// @param plots cells whose metal bytes are packed
/// @param packed caller buffer; null skips the write, short ends the program
/// @param bank saved-game bank; the account is PlayerFeatures and the blob is Plotmap
void map_save_plot_nibbles(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    std::span<uint8_t> packed,
    oa::data::save_bank::Bank* bank
);

/// Reads Plotmap and unpacks nibbles into the plot metal bytes.
///
/// The account must already exist and the blob must already hold data. The
/// blob size is compared as 32 bits with the signed tile product divided by 2,
/// and the read must return at least that many bytes, compared unsigned.
/// Otherwise the metals are left unchanged. Each byte's high nibble is the
/// first metal and the low nibble is the next, so a saved metal above 15 comes
/// back as its low four bits. An odd tile product drops the last cell. A null
/// or short buffer leaves the metals unchanged.
///
/// @param game match whose tile counts are read
/// @param[in,out] plots cells whose metal bytes are replaced
/// @param packed caller buffer
/// @param bank saved-game bank; the account is PlayerFeatures and the blob is Plotmap
void map_load_plot_nibbles(
    const KingdomsGame& game,
    std::span<MapPlot> plots,
    std::span<uint8_t> packed,
    oa::data::save_bank::Bank* bank
);

/// Attributes one impact value to the shot's owner.
///
/// A null score asks `scatter` at scale 1. The low sixteen bits of that value
/// are kept. When the shot has an owner, matching seat bytes mark 0 and the
/// value; different seat bytes mark the value and 0. The mark is made on the
/// owner's seat group. A missing seat, when the owner reference is set, ends
/// the program.
///
/// @param shot shot whose owner reference and owner byte are read
/// @param unit unit whose seat byte is compared
/// @param owner_seat seat of the owner; required when the owner reference is set
/// @param score null selects `scatter`
/// @param hooks scatter and mark
void sim_attribute_impact_value(
    KingdomsShot& shot,
    KingdomsUnit& unit,
    const KingdomsPlayer* owner_seat,
    ImpactScore score,
    const ImpactHooks& hooks
);

/// Resolves a weapon impact: shake, sound, effect, then area damage.
///
/// The point is underwater when the plot exists and its high corner is below
/// the sea. A nonzero `prepare` runs first. A suppressed underwater miss with
/// no unit returns, running `prepare` a second time only when `prepare` is
/// set. A shake duration asks whether the point is visible and halves the
/// magnitude when it is not. Underwater with no unit plays the water sound and
/// uses the water effect. Otherwise a hit class of none plays the hit sound,
/// and any other class plays that class with the unit's body type. The flash
/// flag marks the point and skips the effect. The effect is spawned only when
/// it is not none and `spawn` is 1. Damage runs when the owner byte is not the
/// empty seat and the seat is empty or its status is not 3. An area below 17
/// with a unit attributes the value; anything else scatters wide.
///
/// @param game match whose sea, seats and tile counts are read
/// @param plots row-major cells
/// @param shot shot whose live position and owner byte are read
/// @param weapon weapon whose shake, sounds, effect and area are read
/// @param unit unit hit, or null
/// @param def definition of `unit`, required when a hit class needs the body
/// @param owner_seat seat used if the value is attributed
/// @param mission_suppress nonzero suppresses an underwater miss with no unit
/// @param prepare low byte; nonzero runs the prepare call
/// @param spawn low byte; 1 spawns the effect
/// @param score score passed to the attribute or the wide scatter
/// @param hooks shake, sound, effect and damage calls
/// @quirk The underwater test reads the high corner, not the centre height.
/// @quirk `mission_suppress` is the word at the unnamed offset of the mission.
///        The mission record is not indexed here.
void sim_resolve_area_impact(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    KingdomsShot& shot,
    const KingdomsWeapon& weapon,
    KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const KingdomsPlayer* owner_seat,
    int32_t mission_suppress,
    uint8_t prepare,
    uint8_t spawn,
    ImpactScore score,
    const ImpactHooks& hooks
);

/// Draws the terrain quads under the view.
///
/// The view origin is the screen size minus the view's remainder modulo 32.
/// The first and last graphic cell divide the view, and the map origin minus
/// one plus the view, by 32 toward zero. `map_x` and `map_y` are read as signed
/// whole numbers. Detailed water runs when the detail byte is set and the
/// device accepts query 4. Each graphic cell asks for the plot at twice the
/// column and twice the row, then reads the other three heights from that
/// plot's index plus 2, plus twice the map width, and plus both. An index
/// outside the plot list ends the program and names the plot. All four at or
/// above the sea draw one white quad. Any corner below the sea draws a grey
/// quad, then a quad whose underwater corners take a two-sine colour and whose
/// dry corners take the flat colour. The merged picture, used when detail is
/// off, joins a run of texels with the same tile and the next sample, and
/// draws that run as one white quad. A tile is looked up when its quad is
/// drawn. Each merged texture edge is one conversion of the unrounded
/// products. Sample scales come from the first tile of the row. A period below
/// 32 ends the picture here. That choice is this engine's: the divisor is 0,
/// and the division yields an infinite sample scale. A missing texel, tile or
/// wave sample ends the program and names it.
///
/// @param game match whose view, map origin, sea and tile counts are read
/// @param plots row-major cells
/// @param texels texel grid, one per graphic cell
/// @param tiles tile records
/// @param wave_a first sine table, 171 floats
/// @param wave_b second sine table, 171 floats
/// @param waves amplitude, depth multiplier and the detail byte
/// @param screen_w screen width, from the unnamed block before the map origin
/// @param screen_h screen height, from that same block
/// @param hooks scene, device and draw calls
/// @quirk The second sine adds the first table's product, not the corner index.
/// @quirk The clock keeps the low 32 bits of `ratio * 1000` chopped toward zero,
///        then multiplies by 0.001.
/// @quirk A row's sample scales stay with the first tile of that row.
/// @quirk A texel run does not join a horizontal sample of 255 to the next 0.
void map_draw_terrain(
    const KingdomsGame& game,
    std::span<const MapPlot> plots,
    std::span<const TerrainTexel> texels,
    std::span<const TerrainTile> tiles,
    std::span<const float> wave_a,
    std::span<const float> wave_b,
    const WaveSettings& waves,
    int32_t screen_w,
    int32_t screen_h,
    const TerrainDrawHooks& hooks
);

/// Draws a segment when at least one end is visible to the periodic seat.
///
/// Both ends hidden returns before the seat is tested. Each end is then
/// tested, including the second when the first is hidden. `settings.los_on`
/// selects the seat's bytes when it is not zero, and the seat's word grid when
/// it is zero. The cell is the high half of x shifted down by 5, and the high
/// half of z minus half the high half of y, shifted down by 5. A negative cell
/// fails the unsigned bound. A column equal to the pitch misses. The stride is
/// the pitch. A nonzero scene mark draws the hud from the high halves of the
/// hud position minus the view, with three trailing zeros. The draw then opens
/// a pass of 5 and draws the object.
///
/// @param game match whose periodic seat and view are read
/// @param ends hud position and the two ends
/// @param settings match settings; `los_on` selects the byte map
/// @param sight_words sight words, used when `los_on` is zero
/// @param sight_bytes sight bytes, used when `los_on` is not zero
/// @param scene_mark nonzero draws the hud
/// @param mark key passed to the hud; not read here
/// @param hooks visibility, hud and draw calls
void map_draw_segment_if_visible(
    const KingdomsGame& game,
    const SegmentEnds& ends,
    const KingdomsMatchSettings& settings,
    std::span<const uint16_t> sight_words,
    std::span<const uint8_t> sight_bytes,
    int32_t scene_mark,
    const SegmentMark* mark,
    const SegmentHooks& hooks
);

/// Names of the terrain routines declared here that have no body yet.
///
/// @return those names; every routine here has a body, so the list is empty
[[nodiscard]] std::span<const std::string_view> terrain_not_implemented() noexcept;

} // namespace oa::kingdoms::sim::map
