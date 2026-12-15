// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint tests, order targets, command rectangles, reclaim points and squad slots.
#pragma once

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/sim/features/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> placement_not_implemented = {};

/// Most cells one footprint probe stores: the border of the largest signed span.
inline constexpr int32_t k_placement_cell_limit = 2 * (32767 + 32767) - 4;

/// Nibble yard the footprint probe reads. The map record owns these fields.
struct YardGrid {
    int32_t width{};
    int32_t height{};
    const uint32_t* words{};
};

/// Cells gathered while a footprint is probed. The caller owns `storage`.
/// `begin` stays null until the first cell is stored. A full store ends the program.
struct PlacementCells {
    uint32_t* storage{};
    int32_t capacity{};
    uint32_t* begin{};
    uint32_t* end{};
    uint32_t* cap{};
};

#pragma pack(push, 1)

/// Sliding goal in a saved game. The prefix is ignored on load and saved as zero.
struct SeekGoalImage {
    uint8_t prefix[8]{};
    uint16_t unit_slot{};
    uint16_t flags{};
    map::CellPoint point{};
    map::CellPoint step{};
    uint16_t hold{};
    uint16_t heading{};
    uint16_t carried_after_heading{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(SeekGoalImage, 0x2a);
OA_ASSERT_OFFSET(SeekGoalImage, prefix, 0);
OA_ASSERT_OFFSET(SeekGoalImage, unit_slot, 8);
OA_ASSERT_OFFSET(SeekGoalImage, flags, 0xa);
OA_ASSERT_OFFSET(SeekGoalImage, point, 0xc);
OA_ASSERT_OFFSET(SeekGoalImage, step, 0x18);
OA_ASSERT_OFFSET(SeekGoalImage, hold, 0x24);
OA_ASSERT_OFFSET(SeekGoalImage, heading, 0x26);
OA_ASSERT_OFFSET(SeekGoalImage, carried_after_heading, 0x28);

/// Command area. A cursor is inside when it sits in the half-open padded span.
struct CommandArea {
    int32_t origin_x{};
    int32_t origin_y{};
    uint8_t block_after_origin[0x20]{};
    int32_t pad_x{};
    int32_t pad_y{};
    int32_t extent_x{};
    int32_t extent_y{};
};

OA_ASSERT_OFFSET(CommandArea, pad_x, 0x28);
OA_ASSERT_OFFSET(CommandArea, pad_y, 0x2c);
OA_ASSERT_OFFSET(CommandArea, extent_x, 0x30);
OA_ASSERT_OFFSET(CommandArea, extent_y, 0x34);
OA_ASSERT_SIZE(CommandArea, 0x38);

/// Arguments shared by a squad's orders. The target and point may each be absent.
struct SquadIssue {
    uint32_t command{};
    int32_t drop_gate{};
    KingdomsUnit* target{};
    const OrderPoint* point{};
    int32_t count{};
    int32_t extra{};
};

/// Match services used when saving and transmitting sliding goals. Each reached operation is required.
struct PlacementHooks {
    void* context{};

    /// Resolves the saved unit slot together with the flags in its high half.
    /// Returns a match reference, zero if there is no such unit.
    oa_ref32 (*unit_from_word)(void* context, uint32_t word, oa::data::save_bank::Bank& saved){};

    /// Looks up a nonzero flying unit reference when saving its goal.
    const KingdomsUnit& (*unit)(void* context, oa_ref32 ref){};

    /// Appends the low count bits of value to the writer.
    void (*write_bits)(void* context, void* writer, uint32_t value, int32_t count){};

    /// Reads count bits from the reader. Coordinates use the whole result.
    uint32_t (*read_bits)(void* context, void* reader, int32_t count){};
};

/// Checks a packed cell against a footprint with inclusive last row and column.
///
/// @param point cell with signed x in the low half and signed z in the high half
/// @param origin first cell of the footprint, in the same format
/// @param span signed dimensions in cells, x then z
/// @return 1 for a cell in the footprint, otherwise 0
uint8_t cell_inside(uint32_t point, uint32_t origin, uint32_t span) noexcept;

/// Walks from the open border of a footprint toward a second rectangle.
/// `origin`, `other` and `rect` pack x in the low half and z in the high half.
/// `span` packs the row count in the low half and the column count in the high half.
/// The low byte of `mode_word` selects the nibble test. The low byte of `limit_word`,
/// when nonzero, stops the walk once the step count passes three times the gap
/// between `origin` and `other`.
///
/// @param yard nibble yard
/// @param origin packed cell the span grows from
/// @param span packed row and column counts
/// @param other packed cell the walk heads toward
/// @param rect packed size passed with `other`
/// @param mode_word low byte selects the nibble test
/// @param limit_word low byte enables the step cap
/// @param[out] cells caller-owned store for the border, initially empty
/// @return 1 if either origin is inside the other rectangle or a walk reaches it, otherwise 0
uint8_t sim_probe_placement(
    const YardGrid& yard,
    uint32_t origin,
    uint32_t span,
    uint32_t other,
    uint32_t rect,
    uint32_t mode_word,
    uint32_t limit_word,
    PlacementCells& cells
);

/// Sets the common head shared by the linked and sliding goals.
/// @param[out] owner goal kind and order reference
/// @param order owning order reference, zero for a network goal
/// @return the same head
OrderTarget::Owner& order_target_base(OrderTarget::Owner& owner, oa_ref32 order);

/// Loads a sliding goal. A short read updates only its owner.
/// @param[in,out] goal sliding goal
/// @param order owning order
/// @param[in,out] saved bank open at the order's account
/// @param name name of the saved goal
/// @param hooks saved unit lookup
/// @return the goal
SeekGoal& seek_goal_read(
    SeekGoal& goal,
    const KingdomsOrder& order,
    oa::data::save_bank::Bank& saved,
    const char* name,
    const PlacementHooks& hooks
);

/// Saves a sliding goal, writing slot zero for a missing or dead unit.
/// @param goal sliding goal
/// @param[in,out] saved bank open at the order's account
/// @param name name of the saved goal
/// @param hooks unit lookup
/// @return one
uint32_t seek_goal_write(
    const SeekGoal& goal,
    oa::data::save_bank::Bank& saved,
    const char* name,
    const PlacementHooks& hooks
);

/// Sends the turn flag, point, step and optional heading in that order.
/// @param goal sliding goal
/// @param[in,out] writer outgoing bit stream
/// @param hooks bit writer
void seek_goal_pack(const SeekGoal& goal, void* writer, const PlacementHooks& hooks);

/// Reads a sliding goal and binds it to a unit.
/// @param[in,out] goal sliding goal
/// @param unit flying unit reference
/// @param[in,out] reader incoming bit stream
/// @param hooks bit reader
/// @return the goal
SeekGoal&
seek_goal_unpack(SeekGoal& goal, oa_ref32 unit, void* reader, const PlacementHooks& hooks);

/// Reads a sliding goal, preserving its unit reference.
/// @param[in,out] goal sliding goal
/// @param[in,out] reader incoming bit stream
/// @param hooks bit reader
/// @return the goal
SeekGoal& seek_goal_unpack_free(SeekGoal& goal, void* reader, const PlacementHooks& hooks);

/// Turns the sliding step toward a requested heading each tick.
/// @param[in,out] goal sliding goal
/// @param heading direction in turns of 65536
void seek_goal_set_heading(SeekGoal& goal, uint16_t heading);

/// Returns 1 in the low byte when the cursor is inside the padded command area.
/// The high 24 bits are the pad that was tested last: `pad_x` when x fails,
/// `pad_y` when x is inside.
///
/// @param rect command area
/// @param x cursor x
/// @param y cursor y
/// @return low byte 1 when inside, otherwise 0, with the pad in the high 24 bits
uint32_t command_rect_contains(const CommandArea& rect, int32_t x, int32_t y);

/// Finds a feature in the inclusive cell rectangle, measuring horizontal distance
/// to the acting unit. Equal distances keep the earlier point in row order.
///
/// @param unit unit looking for a feature
/// @param definition its reclaim, resurrection and animation capabilities
/// @param seat player whose sight bounds apply
/// @param los_bytes per-seat visibility bytes
/// @param sight periodic seats' visibility bits
/// @param feature_defs definitions indexed by each feature's anchor
/// @param animations resolved feature animations indexed by marked plots
/// @param game match supplying the feature count, map dimensions and periodic seat
/// @param plots row-major map cells
/// @param settings match settings selecting the sight grid
/// @param from first corner in 16.16 world units
/// @param to opposite corner
/// @param[out] out nearest visible point, untouched on failure
/// @return 1 for a match, otherwise 0
/// @quirk The two squared distances lose their low words separately before addition.
[[nodiscard]] int32_t nearest_reclaim_point(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer& seat,
    const uint8_t* los_bytes,
    const uint16_t* sight,
    const KingdomsFeature* feature_defs,
    const features::FeatureAnimation* animations,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    const KingdomsMatchSettings& settings,
    const map::CellPoint& from,
    const map::CellPoint& to,
    map::CellPoint& out
);

/// Chooses and queues an order separately for each live, unheld squad member.
///
/// @param window unit range with an inclusive last member, read again after each unit
/// @param squad squad index to match
/// @param issue command, target and order arguments
/// @param[in,out] env match, script choice tables, assist mode and order queues
void issue_squad_order(
    const map::UnitWindow& window, uint32_t squad, SquadIssue issue, OrderQueueEnv& env
);

/// Marks the slot dirty before changing the watched word. An equal word or
/// a rejected seat or slot leaves both fields alone.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param value word to compare and store
/// @param[in,out] slots table named by the seat
void sim_set_slot_watched(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Reads the slot's occupied word. Negative values also count as occupied.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param slots table named by the seat
/// @return the whole word, or zero for a rejected seat or slot
[[nodiscard]] int32_t
sim_slot_occupied(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the count of all ground units in this slot.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param value ground unit count
/// @param[in,out] slots table named by the seat
void sim_set_ground_roster(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Reads the count of all ground units in this slot.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param slots table named by the seat
/// @return the count, or zero for a rejected seat or slot
[[nodiscard]] int32_t
sim_ground_roster(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the count of ground units listed for withdrawal.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param value listed ground unit count
/// @param[in,out] slots table named by the seat
void sim_set_ground_listed(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Reads the count of ground units listed for withdrawal.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param slots table named by the seat
/// @return the count, or zero for a rejected seat or slot
[[nodiscard]] int32_t
sim_ground_listed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the total footprint area of all ground units in this slot.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param value footprint area in cells
/// @param[in,out] slots table named by the seat
void sim_set_ground_roster_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Reads the total footprint area of all ground units in this slot.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param slots table named by the seat
/// @return the area in cells, or zero for a rejected seat or slot
[[nodiscard]] int32_t
sim_ground_roster_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the total footprint area of ground units listed for withdrawal.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param value footprint area in cells
/// @param[in,out] slots table named by the seat
void sim_set_ground_listed_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
);

/// Reads the total footprint area of ground units listed for withdrawal.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param slots table named by the seat
/// @return the area in cells, or zero for a rejected seat or slot
[[nodiscard]] int32_t
sim_ground_listed_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots);

/// Stores the average position of all ground units in this slot.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param x average world x in 16.16
/// @param y average world height in 16.16
/// @param z average world z in 16.16
/// @param[in,out] slots table named by the seat
void sim_set_ground_roster_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
);

/// Copies the average position of all ground units in this slot.
///
/// @param[out] out average in 16.16, or three zeros for a rejected seat or slot
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param slots table named by the seat
/// @return `out` in both cases
[[nodiscard]] SquadPoint* sim_copy_ground_roster_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
);

/// Stores the average position of ground units listed for withdrawal.
///
/// @param seat seat that holds the table
/// @param slot signed slot index, 1 through 99
/// @param x average world x in 16.16
/// @param y average world height in 16.16
/// @param z average world z in 16.16
/// @param[in,out] slots table named by the seat
void sim_set_ground_listed_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
);

} // namespace oa::kingdoms::sim::orders
