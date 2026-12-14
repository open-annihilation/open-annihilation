// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Turns, piece positions, angles and queries, sea occupancy and flying pieces.
#pragma once

#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/sim/debris_pool.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::script::calls {

/// One script name, and the weapon slot as its second value.
inline constexpr const char* query_weapon_name = "QueryWeapon";

/// One script name, and the weapon slot as its second value.
inline constexpr const char* aim_from_name = "AimFrom";

/// Occupy code an air unit stores.
inline constexpr int32_t air_occupy_code = 5;

/// Steering bit that scales the turn limit by the definition's road multiplier.
inline constexpr uint16_t road_turn_scale = 0x800;

/// Steering bit that scales the turn limit by the water multiplier.
///
/// Used only when `road_turn_scale` is clear.
inline constexpr uint16_t water_turn_scale = 0x1000;

/// Set on the unit while a nonzero turn step is applied to its heading.
inline constexpr uint32_t heading_changed_bit = 0x4000;

/// Angle units in one degree. A full circle is 65536 units.
inline constexpr int32_t angle_units_per_degree = 182;

/// Bytes from the start of the script machine to the first piece.
inline constexpr uint32_t script_piece_array_offset = 0x1cc;

/// Turn step stored for one unit, and the degree count last given to TurnDirection.
///
/// The bytes before the two counts belong to the movement record that holds this
/// state. This record is that prefix.
#pragma pack(push, 1)

struct TurnStep {
    /// Bytes the movement record keeps in front of the step.
    uint8_t carried[0x24]{};
    /// Step applied to the heading, after the limit. A request of zero stores zero.
    int16_t clamped_step{};
    /// Degree count last passed to TurnDirection. Zero until the first start.
    int16_t started_degrees{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(TurnStep, 0x28);
OA_ASSERT_OFFSET(TurnStep, clamped_step, 0x24);
OA_ASSERT_OFFSET(TurnStep, started_degrees, 0x26);

/// One transformed vertex of a script piece. QueryBlood subtracts Z.
using ScriptVertex = map::CellPoint;

OA_ASSERT_SIZE(ScriptVertex, 0xc);
OA_ASSERT_OFFSET(ScriptVertex, x, 0);
OA_ASSERT_OFFSET(ScriptVertex, y, 4);
OA_ASSERT_OFFSET(ScriptVertex, z, 8);

/// One piece in the script machine, at `script_piece_array_offset` plus the index times the size.
#pragma pack(push, 1)

struct ScriptPiece {
    oa_ref32 model{};
    ScriptVertex offset{};
    /// Piece pitch, added to the unit pitch.
    int16_t pitch{};
    /// Piece heading, added to the unit heading.
    int16_t heading{};
    /// Piece bank, added to the unit bank.
    int16_t bank{};
    uint16_t carried{};
    ScriptVertex centre{};
    /// Reference to the first transformed vertex of this piece.
    oa_ref32 vertices{};
    uint16_t index{};
    uint16_t flags{};
    oa_ref32 sibling{};
    oa_ref32 child{};
    oa_ref32 parent{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(ScriptPiece, 0x38);
OA_ASSERT_OFFSET(ScriptPiece, model, 0);
OA_ASSERT_OFFSET(ScriptPiece, offset, 4);
OA_ASSERT_OFFSET(ScriptPiece, pitch, 0x10);
OA_ASSERT_OFFSET(ScriptPiece, heading, 0x12);
OA_ASSERT_OFFSET(ScriptPiece, bank, 0x14);
OA_ASSERT_OFFSET(ScriptPiece, centre, 0x18);
OA_ASSERT_OFFSET(ScriptPiece, vertices, 0x24);
OA_ASSERT_OFFSET(ScriptPiece, index, 0x28);
OA_ASSERT_OFFSET(ScriptPiece, flags, 0x2a);
OA_ASSERT_OFFSET(ScriptPiece, sibling, 0x2c);
OA_ASSERT_OFFSET(ScriptPiece, child, 0x30);
OA_ASSERT_OFFSET(ScriptPiece, parent, 0x34);

/// Piece angles after the unit's own angles are added. Each sum keeps sixteen bits.
#pragma pack(push, 1)

struct PackedPieceAngles {
    /// Piece bank plus the unit bank.
    int16_t bank{};
    /// Piece heading plus the unit heading.
    int16_t heading{};
    /// Piece pitch plus the unit pitch.
    int16_t pitch{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PackedPieceAngles, 0x6);
OA_ASSERT_OFFSET(PackedPieceAngles, bank, 0x0);
OA_ASSERT_OFFSET(PackedPieceAngles, heading, 0x2);
OA_ASSERT_OFFSET(PackedPieceAngles, pitch, 0x4);

/// A point in the world, three 16.16 coordinates.
using WorldVec = map::CellPoint;

/// Calls into the unit's script machine and model.
///
/// An unset hook ends the program and names the call when it is needed.
struct ScriptCallHooks {
    void* context{};

    /// Starts `name` on `script`. The turn and occupy calls pass no callback
    /// object, set run_now to 1 and pass one value followed by three zeros.
    /// Returns 1 on success or 0 when the unit has no such script. Both
    /// callers ignore the result.
    int32_t (*start_named_script)(
        void* context,
        oa_ref32 script,
        const char* name,
        oa_ref32 callback,
        int32_t run_now,
        int32_t argument_count,
        int32_t first,
        int32_t second,
        int32_t third,
        int32_t fourth
    ){};

    /// Runs `name` synchronously on `script`. Each pointer passes a value
    /// and receives its result. A null pointer passes zero without writeback.
    /// QueryBlood passes the address of -1 and three null pointers.
    /// Returns 1 on success or 0 without writing when the unit has no such
    /// script. QueryBlood ignores that return and tests the first value.
    int32_t (*query_script)(
        void* context,
        oa_ref32 script,
        const char* name,
        int32_t* first,
        int32_t* second,
        int32_t* third,
        int32_t* fourth
    ){};

    /// Rebuilds the unit's stale piece transforms before its vertices are read.
    void (*refresh_piece_transforms)(void* context, KingdomsUnit* unit){};

    /// Resolves the reference to the piece's transformed vertices after refresh.
    const ScriptVertex* (*resolve_vertices)(void* context, oa_ref32 vertices){};
};

/// A model piece's prefix. Its vertices are in model coordinates.
#pragma pack(push, 1)

struct PieceModel {
    uint32_t carried{};
    int32_t vertex_count{};
    uint8_t before_offset[8]{};
    ScriptVertex offset{};
    uint8_t before_vertices[8]{};
    oa_ref32 vertices{};
};

/// A request becomes the first part of the block. The spin order is bank, pitch, heading.
struct FlyingRequest {
    oa_ref32 unit{};
    int32_t piece_index{};
    int32_t spin_rate[3]{};
    map::CellPoint velocity{};
    int32_t lifetime{};
    uint32_t carried{};
    uint32_t flags{};
    map::CellPoint position{};
    ScriptVertex centre{};
    oa_ref32 piece{};
    oa_ref32 definition{};
    uint32_t seat{};
};

/// One of the two drawing surfaces released with a flying piece.
struct PieceSurface {
    uint8_t before_cache[8]{};
    oa_ref32 cache_user{};
    uint8_t before_resource[0x10]{};
    oa_ref32 resource{};
    uint8_t before_state[0x14]{};
    uint32_t state{};
    uint8_t tail[0x1c]{};
};

/// The machine prefix ends immediately before the array of pieces.
struct PieceMachine {
    int32_t piece_count{};
    uint32_t transforms_valid{};
    uint32_t refresh{};
    oa_ref32 unit{};
    uint8_t carried{};
    uint8_t active{};
    uint8_t active_second{};
    uint8_t active_third{};
    uint8_t before_scale[4]{};
    float scale{};
    uint8_t before_surfaces[8]{};
    PieceSurface first_surface{};
    PieceSurface second_surface{};
    uint8_t before_emitter[0xb4]{};
    oa_ref32 emitter{};
    uint8_t before_palette[0x38]{};
    oa_ref32 palette_slot{};
    uint8_t before_pieces[8]{};
    oa_ref32 pieces{};
};

/// The fixed part includes the root. More nodes and then vertex room follow it.
struct FlyingBlock {
    FlyingRequest request{};
    PieceMachine machine{};
    ScriptPiece root{};
};

/// The effects object's prefix through its last flying piece. A zero slot is free.
/// The pool scans exactly 100 slots. All copies together share the 100,000 bytes
/// reserved when the effects object creates its cache, including block headers.
inline constexpr int32_t flying_capacity = oa::sim::debris_pool::slot_count;
inline constexpr int32_t flying_cache_bytes = 100000;

struct FlyingPool {
    uint8_t effects[0x2b64]{};
    int32_t capacity{flying_cache_bytes};
    oa_ref32 storage{};
    int32_t cursor{};
    oa_ref32 held{};
    oa_ref32 slots[flying_capacity]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PieceModel, 0x28);
OA_ASSERT_OFFSET(PieceModel, vertex_count, 4);
OA_ASSERT_OFFSET(PieceModel, offset, 0x10);
OA_ASSERT_OFFSET(PieceModel, vertices, 0x24);
OA_ASSERT_SIZE(FlyingRequest, 0x50);
OA_ASSERT_OFFSET(FlyingRequest, unit, 0);
OA_ASSERT_OFFSET(FlyingRequest, piece_index, 4);
OA_ASSERT_OFFSET(FlyingRequest, spin_rate, 8);
OA_ASSERT_OFFSET(FlyingRequest, velocity, 0x14);
OA_ASSERT_OFFSET(FlyingRequest, lifetime, 0x20);
OA_ASSERT_OFFSET(FlyingRequest, carried, 0x24);
OA_ASSERT_OFFSET(FlyingRequest, flags, 0x28);
OA_ASSERT_OFFSET(FlyingRequest, position, 0x2c);
OA_ASSERT_OFFSET(FlyingRequest, centre, 0x38);
OA_ASSERT_OFFSET(FlyingRequest, piece, 0x44);
OA_ASSERT_OFFSET(FlyingRequest, definition, 0x48);
OA_ASSERT_OFFSET(FlyingRequest, seat, 0x4c);
OA_ASSERT_SIZE(PieceSurface, 0x54);
OA_ASSERT_OFFSET(PieceSurface, cache_user, 8);
OA_ASSERT_OFFSET(PieceSurface, resource, 0x1c);
OA_ASSERT_OFFSET(PieceSurface, state, 0x34);
OA_ASSERT_SIZE(PieceMachine, 0x1cc);
OA_ASSERT_OFFSET(PieceMachine, piece_count, 0);
OA_ASSERT_OFFSET(PieceMachine, transforms_valid, 4);
OA_ASSERT_OFFSET(PieceMachine, refresh, 8);
OA_ASSERT_OFFSET(PieceMachine, active, 0x11);
OA_ASSERT_OFFSET(PieceMachine, active_second, 0x12);
OA_ASSERT_OFFSET(PieceMachine, active_third, 0x13);
OA_ASSERT_OFFSET(PieceMachine, scale, 0x18);
OA_ASSERT_OFFSET(PieceMachine, first_surface, 0x24);
OA_ASSERT_OFFSET(PieceMachine, second_surface, 0x78);
OA_ASSERT_OFFSET(PieceMachine, emitter, 0x180);
OA_ASSERT_OFFSET(PieceMachine, palette_slot, 0x1bc);
OA_ASSERT_OFFSET(PieceMachine, pieces, 0x1c8);
OA_ASSERT_SIZE(FlyingBlock, 0x254);
OA_ASSERT_OFFSET(FlyingBlock, request, 0);
OA_ASSERT_OFFSET(FlyingBlock, machine, 0x50);
OA_ASSERT_OFFSET(FlyingBlock, root, 0x21c);
OA_ASSERT_SIZE(FlyingPool, 0x2d04);
OA_ASSERT_OFFSET(FlyingPool, capacity, 0x2b64);
OA_ASSERT_OFFSET(FlyingPool, storage, 0x2b68);
OA_ASSERT_OFFSET(FlyingPool, cursor, 0x2b6c);
OA_ASSERT_OFFSET(FlyingPool, held, 0x2b70);
OA_ASSERT_OFFSET(FlyingPool, slots, 0x2b74);

/// Projects the pool's nonzero references onto the live flags used by the shared scan.
struct FlyingSlot {
    bool live{};
    uint32_t flags{};
    oa_ref32 block{};
};

/// Takes the current slot order before a carve can invalidate an older block.
[[nodiscard]] inline std::array<FlyingSlot, flying_capacity>
live_slots(const FlyingPool& pool) noexcept {
    std::array<FlyingSlot, flying_capacity> slots{};
    for (size_t i = 0; i < slots.size(); ++i) {
        const oa_ref32 ref = pool.slots[i];
        slots[i] = FlyingSlot{.live = ref != 0, .block = ref};
    }
    return slots;
}

/// References in the cache are byte distances from its base. The owner
/// supplies the initialized cache named by storage, with capacity bytes.
struct FlyingStore {
    FlyingPool& pool;
    std::span<uint8_t> bytes;

    /// Gives up this view of the bounded cache. A null reference owns no bytes.
    /// @param storage current storage reference of the pool
    void release_storage(oa_ref32 storage) noexcept {
        if (storage != 0)
            bytes = {};
    }
};

/// Resolves parent, child and sibling links, model pieces and either set of vertices.
/// Each lookup used by a walk must return a live record or array.
struct PieceLinks {
    void* context{};
    ScriptPiece* (*piece)(void*, oa_ref32){};
    const PieceModel* (*model)(void*, oa_ref32){};
    const ScriptVertex* (*vertices)(void*, oa_ref32){};
};

/// Calls on the effects object, its emitter and its two surfaces.
/// An unset operation ends the program when reached.
struct FlyingHooks {
    void* context{};
    /// Queues an effect at the position. A negative delay leaves its timer off.
    void (*effect)(
        void*, FlyingPool&, const map::CellPoint& position, int32_t kind, int32_t delay
    ){};
    /// Reserves and constructs a spray emitter with the three blood colours
    /// starting at blood_1. Returns its reference, or zero if there is no room.
    oa_ref32 (*make_emitter)(void*, uint32_t capacity, const KingdomsUnitDef&, uint32_t colours){};
    /// Emits up to count particles at the unit position on the new emitter.
    void (*place_emitter)(
        void*, oa_ref32 emitter, uint32_t count, const map::CellPoint& position
    ){};
    /// Steps particles and removes dead ones. The low byte says whether any remain and is ignored.
    uint8_t (*step_emitter)(void*, oa_ref32 emitter){};
    /// Destroys the emitter and frees it when bit zero is set. Its returned reference is ignored.
    oa_ref32 (*drop_emitter)(void*, oa_ref32 emitter, uint8_t flags){};
    /// Unlinks the cache user, releases the surface resource and clears its state.
    void (*free_surface)(void*, PieceSurface& surface){};
};

/// Adds a piece, its children and siblings to two running totals.
///
/// @param root first piece to visit
/// @param[in,out] pieces number of pieces
/// @param[in,out] vertices number of model vertices
/// @param links source piece and model references
void count_piece_tree(
    const ScriptPiece& root, int32_t& pieces, int32_t& vertices, const PieceLinks& links
) noexcept;

/// Copies nodes in child-before-sibling order and reserves their transformed vertex room.
///
/// @param root first source node
/// @param[in,out] bytes storage carved for the whole tree
/// @param[in,out] pieces next node offset in the cache
/// @param[in,out] vertices next vertex offset in the cache
/// @param links source piece and model references
/// @quirk The next sibling also links back to the node that led to it.
void copy_piece_tree(
    const ScriptPiece& root,
    std::span<uint8_t> bytes,
    oa_ref32& pieces,
    oa_ref32& vertices,
    const PieceLinks& links
) noexcept;

/// Grows a box around model vertices, visiting children before siblings.
///
/// @param root first source node
/// @param[in,out] low lower corner
/// @param[in,out] high upper corner
/// @param links source pieces, models and vertices
/// @quirk A coordinate that lowers the minimum skips the maximum test.
void expand_piece_box(
    const ScriptPiece& root, ScriptVertex& low, ScriptVertex& high, const PieceLinks& links
) noexcept;

/// Clears the shown bit of each node in a piece tree.
///
/// @param[in,out] root first piece to hide
/// @param links child and sibling references
void hide_piece_tree(ScriptPiece& root, const PieceLinks& links) noexcept;

/// Finds the first free flying-piece slot.
/// @param pool effects object
/// @return slot index or -1 when all slots are taken
[[nodiscard]] int32_t find_flying_slot(const FlyingPool& pool) noexcept;

/// Drops the emitter and frees both surfaces before clearing the slot.
/// @param[in,out] store pool and cache
/// @param index occupied slot
/// @param hooks emitter and surface operations
void release_flying_slot(FlyingStore store, int32_t index, const FlyingHooks& hooks) noexcept;

/// Steps flying pieces in slot order. Expiry precedes water, then ground.
/// A survivor moves, spins, takes gravity when falling and steps its emitter.
///
/// @param[in,out] store pool and cache
/// @param game sea level, gravity and terrain dimensions
/// @param plots terrain cells
/// @param alternate nonzero selects the second splash
/// @param disabled nonzero suppresses splashes
/// @param hooks effects, emitters and surfaces
/// @quirk The ground test adds the two high words before comparing.
void tick_flying_pieces(
    FlyingStore store,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    int32_t alternate,
    int32_t disabled,
    const FlyingHooks& hooks
) noexcept;

/// Launches a piece and optionally its children. No space leaves the unit unchanged.
///
/// @param[in,out] store pool and cache
/// @param request launch motion, piece index and flags
/// @param unit unit named by the request
/// @param definition definition of the unit
/// @param[in,out] machine unit's script machine
/// @param[in,out] pieces unit's piece array
/// @param blood nonzero enables QueryBlood
/// @param links source piece and model references
/// @param scripts named query on the unit
/// @param hooks emitter construction and placement
/// @quirk The stored count is the request's; each tick lowers it first.
/// The box includes the source node's siblings even when only that node
/// flies.
void launch_flying_piece(
    FlyingStore store,
    const FlyingRequest& request,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    PieceMachine& machine,
    ScriptPiece* pieces,
    uint8_t blood,
    const PieceLinks& links,
    const ScriptCallHooks& scripts,
    const FlyingHooks& hooks
) noexcept;

/// The machine's piece array, limited to its piece count. A parent reference
/// resolves to another entry in this array.
struct PieceTable {
    std::span<const ScriptPiece> pieces{};
    PieceLinks links{};
};

/// Locates a piece relative to the model origin. Each parent rotates the point
/// before adding its own offset and translation. Only a root parent adds the
/// unit's angles. The final Z coordinate changes sign.
/// @param unit unit that owns the script machine, or null
/// @param table resolved machine pieces and their models
/// @param index piece to locate
/// @return the model position, or zero for a missing unit, machine or piece
[[nodiscard]] WorldVec
piece_model_position(const KingdomsUnit* unit, const PieceTable& table, int32_t index) noexcept;

/// Adds a piece's model position to the unit's world coordinates.
/// @param unit unit that owns the piece
/// @param table resolved machine pieces and their models
/// @param index piece to locate
/// @return the world position, or the unit position for a missing piece
[[nodiscard]] WorldVec
piece_world_position(const KingdomsUnit& unit, const PieceTable& table, int32_t index) noexcept;

/// Centres the box containing the origin and the piece's transformed vertices.
/// @param unit unit whose position is added to the centre
/// @param table resolved pieces, models and transformed vertices
/// @param index valid piece in the machine
/// @return the world centre, with all three coordinates added as given
[[nodiscard]] WorldVec
piece_box_center(const KingdomsUnit& unit, const PieceTable& table, int32_t index) noexcept;

/// Asks QueryWeapon for the weapon's piece.
/// @param unit owner of the script
/// @param slot its low byte is the second script argument
/// @param hooks synchronous script query
/// @return the first argument after the query, initially zero
[[nodiscard]] int32_t
sim_query_weapon(const KingdomsUnit& unit, uint32_t slot, const ScriptCallHooks& hooks) noexcept;

/// Places the supplied piece or asks QueryWeapon to select it.
/// @param unit owner of the script and pieces
/// @param table resolved machine pieces and their models
/// @param slot weapon slot, passed as a byte
/// @param index any negative value requests the weapon's piece
/// @param hooks synchronous script query when a piece must be selected
/// @return world position of the selected piece
[[nodiscard]] WorldVec query_weapon_world(
    const KingdomsUnit& unit,
    const PieceTable& table,
    uint32_t slot,
    int32_t index,
    const ScriptCallHooks& hooks
) noexcept;

/// Asks AimFrom for the aiming origin. When its answer stays -1, QueryWeapon
/// receives the original slot even if AimFrom wrote a different second argument.
/// @param unit owner of the script and pieces
/// @param table resolved machine pieces and their models
/// @param slot weapon slot, passed as a byte
/// @param hooks synchronous script queries
/// @return world position of the aiming piece
[[nodiscard]] WorldVec sim_query_aim_from(
    const KingdomsUnit& unit, const PieceTable& table, uint32_t slot, const ScriptCallHooks& hooks
) noexcept;

/// Asks SweetSpot for the piece to aim at, initially piece zero.
/// @param unit owner of the script and pieces
/// @param table resolved pieces, models and transformed vertices
/// @param hooks synchronous script query
/// @return world centre of the selected piece's box
[[nodiscard]] WorldVec sim_query_sweet_spot(
    const KingdomsUnit& unit, const PieceTable& table, const ScriptCallHooks& hooks
) noexcept;

/// Asks QueryNanoPiece for the construction point, initially piece zero.
/// @param unit owner of the script and pieces
/// @param table resolved machine pieces and their models
/// @param hooks synchronous script query
/// @return world position of the selected piece
[[nodiscard]] WorldVec sim_query_nano_piece(
    const KingdomsUnit& unit, const PieceTable& table, const ScriptCallHooks& hooks
) noexcept;

/// Lists the routines without a body.
/// @return an empty list
[[nodiscard]] constexpr std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

/// Clamps a requested turn, adds it to the heading, and starts TurnDirection when
/// the degree count changes sign.
///
/// A request of zero stores a clamped step of zero and leaves the heading and
/// `heading_changed_bit` as they were. Any other request is limited by the
/// definition's turn rate, or by the standing turn rate when `in_place` is not
/// zero. `steering` is the motion record's steering word: `road_turn_scale`
/// multiplies the rate by the road multiplier, and `water_turn_scale` multiplies
/// it by the water multiplier when the road bit is clear. The product is divided
/// by 65536 and truncated toward zero, and the low sixteen bits are the limit.
/// The limited step is then added to the heading, and `heading_changed_bit` is set.
///
/// TurnDirection is started when the new degree count and the stored one have
/// opposite signs, or when their product is zero and their sum is not. The degree
/// count is the requested step divided by `angle_units_per_degree`, toward zero,
/// including a request of zero. The seven values are 0, 1, 1, that count, 0, 0, 0.
/// The stored degree count is updated only after the start returns.
///
/// @param[in,out] turn step and the degree count last started
/// @param[in,out] unit unit whose heading and flags change
/// @param definition definition whose turn rates and multipliers limit the step
/// @param steering motion steering word, `road_turn_scale` and `water_turn_scale`
/// @param step requested change of heading, in angle units
/// @param in_place nonzero selects the standing turn rate
/// @param hooks start of a named script; required when TurnDirection starts
/// @quirk A zero request can still start TurnDirection, with a degree count of zero,
///        when the stored degree count is not zero.
/// @quirk TurnDirection receives the requested step in degrees, not the clamped step.
/// @quirk The road bit is used instead of the water bit when both are set.
/// @quirk The limit is the low sixteen bits of the truncated scale, read as unsigned.
///        Zero stores a step of zero for every nonzero request. A limit above 32767
///        leaves every signed sixteen-bit request unchanged, which includes a negative
///        scale whose truncated value is -1. An unscaled rate of 32767 changes a
///        request of -32768 to -32767.
void turn_direction(
    TurnStep& turn,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    uint16_t steering,
    int16_t step,
    int32_t in_place,
    const ScriptCallHooks& hooks
) noexcept;

/// Adds a piece's pitch, heading and bank to the unit's, and packs the three sums.
///
/// `pieces` is the array that begins `script_piece_array_offset` bytes into the
/// script machine. Each sum keeps the low sixteen bits.
///
/// @param[out] out packed sums, bank then heading then pitch
/// @param unit unit whose pitch, heading and bank are added
/// @param pieces piece array
/// @param piece_index index of the piece in `pieces`
/// @return the address of `out`
PackedPieceAngles* pack_piece_angles(
    PackedPieceAngles& out, const KingdomsUnit& unit, const ScriptPiece* pieces, int32_t piece_index
) noexcept;

/// Asks QueryBlood and, when a piece is named, returns that piece's world point
/// and direction.
///
/// A null unit returns false and writes nothing. The query starts its first value
/// at -1. A result of -1 returns false and does not refresh. Otherwise the piece
/// transforms are refreshed before resolving the piece's vertices. The world
/// point is the unit position plus vertex 0, with z subtracted. The direction
/// is the same move of vertex 1, minus the world point.
///
/// The result is the low byte: 0 or 1.
///
/// @param[in,out] unit unit that is asked, or null
/// @param pieces piece array, required when a piece is named
/// @param[out] point world point, written only on success
/// @param[out] direction direction, written only on success
/// @param hooks query, transform refresh and vertex resolution
/// @return true when a blood piece was named
[[nodiscard]] bool query_blood_point(
    KingdomsUnit* unit,
    const ScriptPiece* pieces,
    WorldVec& point,
    WorldVec& direction,
    const ScriptCallHooks& hooks
) noexcept;

/// Stores the occupy code for where the unit sits in the sea, and starts
/// setSFXoccupy when that code changes.
///
/// The layer is the low two bits of the unit flags. A ground unit above the
/// sea is 4. Below the sea the last band that holds is kept: 1 when the unit
/// is less than five world units down, 2 when the waterline plus the height
/// is exactly the sea, and 3 when the model top is below the sea. When none
/// of those holds, the stored code stays and the script is not started. An
/// air unit is `air_occupy_code` and the bands are not read. Any other layer
/// is 0.
///
/// Height is the high word of the unit's vertical position. The model top is
/// the high word of the definition's model extent. The waterline and the sea
/// level are unsigned bytes. setSFXoccupy is started with 0, 1, 1, the new
/// code, 0, 0, 0, and the code is stored after that start returns.
///
/// @param[in,out] unit unit whose occupy code may change
/// @param definition definition, for its waterline and model extent
/// @param sea_level map sea level, one unsigned byte of whole world units
/// @param hooks start of a named script; required when the code changes
/// @quirk A waterline that sits below the sea does not match. Only a waterline
///        that lands exactly on the sea does, and it wins over the surface band.
/// @quirk The script sees the previous occupy code. The new code is stored
///        after the start returns.
void update_sfx_occupy(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    uint8_t sea_level,
    const ScriptCallHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::script::calls
