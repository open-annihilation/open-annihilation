// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a build or a move, the drag that picks the units, and the activity
// bits an order sets.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> issue_orders_not_implemented = {};

/// Selected flag. The unit record does not name this bit yet.
inline constexpr uint32_t k_order_selected = 0x10u;

/// Unit skipped by an order walk. The unit record does not name this bit yet.
inline constexpr uint32_t k_order_held = 0x1000u;

/// Low two flag bits. Set, the cursor keeps the unit it already chose.
inline constexpr uint32_t k_order_occupancy = 0x3u;

/// Four bytes sent when a networked seat's activity changes.
#pragma pack(push, 1)

struct ActivityNotice {
    /// Record kind. An activity change stores 0x11.
    uint8_t kind{};
    /// Unit slot.
    uint16_t slot{};
    /// Activity after the change.
    uint8_t activity{};
};

#pragma pack(pop)

static_assert(sizeof(ActivityNotice) == 4, "activity notice");
static_assert(offsetof(ActivityNotice, slot) == 1, "activity slot");
static_assert(offsetof(ActivityNotice, activity) == 3, "activity byte");

/// One plotted cursor mark. Ten bytes: an id and two positions.
#pragma pack(push, 1)

struct PlotMark {
    uint16_t id{};
    int32_t x{};
    int32_t z{};
};

#pragma pack(pop)

static_assert(sizeof(PlotMark) == 10, "plot mark");
static_assert(offsetof(PlotMark, x) == 2, "plot x");
static_assert(offsetof(PlotMark, z) == 6, "plot z");

/// Build node an order walks. The node owner should name these fields.
/// `script_id` is the node's script. `progress` is compared with 10000000.
/// `next` is the next node's index, or zero when the walk ends.
#pragma pack(push, 1)

struct BuildNode {
    uint8_t before_script[4]{};
    uint8_t script_id{};
    uint8_t before_progress[0x4d]{};
    int32_t progress{};
    uint8_t before_next[0x10]{};
    oa_ref32 next{};
};

#pragma pack(pop)

static_assert(offsetof(BuildNode, script_id) == 4, "node script");
static_assert(offsetof(BuildNode, progress) == 0x52, "node progress");
static_assert(offsetof(BuildNode, next) == 0x66, "node next");
static_assert(sizeof(BuildNode) == 0x6a, "build node");

/// Two words an order clears on the script machine. The script module owns
/// the machine. These are the words at 0x188 and 0x194.
#pragma pack(push, 1)

struct ScriptMachineMarks {
    uint8_t before_first[0x188]{};
    uint32_t first{};
    uint8_t between[8]{};
    uint32_t second{};
};

#pragma pack(pop)

static_assert(offsetof(ScriptMachineMarks, first) == 0x188, "machine first");
static_assert(offsetof(ScriptMachineMarks, second) == 0x194, "machine second");

/// Flags at byte 8 choose a group order and a shifted order.
#pragma pack(push, 1)

struct OrderGesture {
    uint8_t before_flags[8]{};
    uint32_t flags{};
};

#pragma pack(pop)

static_assert(offsetof(OrderGesture, flags) == 8, "gesture flags");

/// One pointer per unit the walk can accept. The caller owns the storage.
/// A full list ends the program and names the list.
struct UnitList {
    KingdomsUnit** units{};
    int32_t count{};
    int32_t capacity{};
};

/// Live units and the records an order indexes.
///
/// `unit_array_begin` and `unit_array_end` are 32-bit addresses. `units[slot]`
/// is the unit at `unit_array_begin + slot * sizeof(KingdomsUnit)`. A seat's
/// `units_begin` and `units_end` are addresses in that same space.
/// `KingdomsUnit::def` and `KingdomsUnit::script_machine` are indexes into
/// `definitions` and `machines`. `KingdomsUnit::node_list` is an index into
/// `nodes`, and zero means the unit has no build node. A reference those
/// tables do not hold ends the program and names the table.
struct IssueTables {
    KingdomsUnit* units{};
    uint32_t unit_count{};
    const KingdomsUnitDef* definitions{};
    uint32_t definition_count{};
    PlotMark* plots{};
    uint32_t plot_capacity{};
    const uint16_t* hot_ids{};
    uint32_t hot_capacity{};
    BuildNode* nodes{};
    uint32_t node_count{};
    ScriptMachineMarks* machines{};
    uint32_t machine_count{};
};

/// Calls these routines make. An unset call ends the program and names the hook.
///
/// `random_bounded` is called directly and is not a hook. The caller owns that
/// generator's state. `runtime_rand` is the other draw: it returns a value
/// from 0 through 0x7fff.

/// Script record owned by the piece queue. `code` and `marks` are the fields
/// an issue reads.
struct ScriptKind;
using OrderScript = ScriptKind;

struct IssueOrderHooks {
    void* context{};

    /// Starts a script. `script` is the unit's script reference and may be zero.
    /// The two integers are 0 and 1. The return is ignored.
    /// The script module binds this.
    void (*start_script)(
        void* context, oa_ref32 script, const char* name, int32_t zero, int32_t one
    ){};

    /// Walks the unit's callback list with `code`. The order-text unit binds this.
    void (*walk_callbacks)(void* context, KingdomsUnit& unit, int32_t code){};

    /// Sends the four-byte notice to `destination`, the seat's network id.
    /// The network records bind this.
    void (*send_notice)(void* context, uint32_t destination, const ActivityNotice& notice){};

    /// Writes the script id of `name` into `out_id`. The script module binds this.
    void (*script_id)(void* context, uint8_t* out_id, const char* name){};

    /// Script record for the id byte `id` points at. The script module binds this.
    OrderScript* (*script_record)(void* context, uint8_t* id){};

    /// Nonzero when `command` is accepted before a target is chosen.
    /// The order-command unit binds this.
    int32_t (*command_mark)(void* context, uint32_t command){};

    /// Nonzero when `command` may be issued with no target.
    /// The order-command unit binds this.
    int32_t (*command_allowed)(void* context, uint32_t command){};

    /// Seat the reference names, or null. The seat record binds this.
    KingdomsPlayer* (*player_from_ref)(void* context, oa_ref32 ref){};

    /// Unit under the hover id, or null. The desktop binds this.
    KingdomsUnit* (*hover_unit)(void* context, KingdomsGame& game){};

    /// Chooses a script. Returns a pointer whose first byte is the id.
    /// `point` may be null. The order-choice unit binds this.
    uint8_t* (*choose_script)(
        void* context,
        uint8_t* out_id,
        uint32_t command,
        KingdomsUnit* selected,
        KingdomsUnit* target,
        int32_t* point,
        int32_t trailing
    ){};

    /// Issues one script on `selected`. The order-queue unit binds this.
    void (*issue_script)(
        void* context,
        uint32_t script_id,
        int32_t group_bits,
        int32_t shift_bit,
        KingdomsUnit* selected,
        KingdomsUnit* target,
        int32_t* point,
        int32_t param_5,
        int32_t param_6,
        int32_t tail_a,
        int32_t tail_b
    ){};

    /// Issues one script over the two drag corners. The order-queue unit binds this.
    void (*issue_area)(
        void* context,
        uint32_t script_id,
        int32_t group_bits,
        KingdomsUnit* unit,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d,
        int32_t shift_bit,
        int32_t one,
        int32_t* corner_0,
        int32_t* corner_1
    ){};

    /// Applies the script record's code byte to the unit. The order unit that
    /// owns that call binds this.
    void (*apply_script_code)(void* context, KingdomsUnit* unit, uint32_t code){};

    /// Nonzero when `unit` is in sight of `player`. The call reads the player.
    /// The sight test binds this.
    int32_t (*unit_in_sight)(void* context, const KingdomsPlayer* player, KingdomsUnit* unit){};

    /// Battle selection slot. The low 16 bits are a unit id. Zero means none.
    /// The command display binds this.
    uint32_t (*battle_slot)(void* context){};

    /// Writes one unit's order mark. `cursor` is the pointer the caller passed.
    /// The order-mark unit binds this.
    void (*mark_order)(
        void* context,
        KingdomsUnit* unit,
        uint32_t mask,
        KingdomsUnit** cursor,
        int32_t a,
        int32_t b
    ){};

    /// Nonzero when the probe at `grid` hits `x`, `y`. The cursor probe binds this.
    /// `grid` is the unnamed match field this routine used to read. The match
    /// record does not name it, so the caller passes it.
    int32_t (*cursor_probe)(void* context, void* grid, int32_t x, int32_t y){};

    /// Byte at 0x4e of the cursor object. Zero selects the hot-id walk when the
    /// probe also hit. The cursor object binds this.
    uint8_t (*cursor_mode)(void* context){};

    /// Object the rectangle test reads for the point `x`, `y`.
    void* (*cursor_at)(void* context, int32_t x, int32_t y){};

    /// Nonzero when the point lies in that object's rectangle. The low byte is
    /// the result. The placement unit binds this.
    int32_t (*inside_command_rect)(void* context, void* object){};

    /// Nonzero when `unit` should be scored at `mouse`. `mouse` points at the
    /// horizontal position, and the vertical position is the next integer.
    int32_t (*cursor_hits_unit)(void* context, KingdomsUnit* unit, const int32_t* mouse){};

    /// Snaps the build cursor. No arguments. The build-footprint unit binds this.
    void (*probe_footprint)(void* context){};

    /// Nonzero when the drag has been held long enough. The desktop binds this.
    int32_t (*drag_held)(void* context, KingdomsGame& game){};

    /// Value the desktop call takes for `command` and `flag`. The desktop binds this.
    int32_t (*command_result)(void* context, uint32_t command, int32_t flag){};

    /// Desktop call with the value `command_result` returned. The desktop binds this.
    void (*show_command)(void* context, int32_t value){};

    /// Draw from 0 through 0x7fff. No engine generator owns this draw.
    int32_t (*runtime_rand)(void* context){};
};

/// Sets or clears activity bits, then starts the scripts those bits name.
///
/// A nonzero `value` turns on every bit of `mask` in the low byte. A zero
/// `value` turns those bits off. The low byte is stored even when it does not
/// change. A change starts Activate or Deactivate for bit 0, StopBuilding when
/// bit 3 turns off, and walks callbacks with 0x20 when bit 2 turns on. A seat
/// whose first word is nonzero and whose status is 1 or 2 is sent the new byte.
///
/// @param unit unit whose activity changes
/// @param mask bits to change, in the low byte
/// @param value nonzero turns the mask bits on
/// @param hooks start, callback walk, and send
void net_send_unit_activity(
    KingdomsUnit& unit, uint32_t mask, uint32_t value, const IssueOrderHooks& hooks
);

/// Writes the drag rectangle in screen pixels, ordered so left is not right of
/// right and top is not below bottom.
///
/// Each corner's high word is the pixel. The vertical pixel subtracts half of
/// the height word, arithmetic, and the view origin.
///
/// @param game match, for the corners and the view
/// @param left smaller horizontal pixel
/// @param right larger horizontal pixel
/// @param top smaller vertical pixel
/// @param bottom larger vertical pixel
void order_drag_rectangle(
    const KingdomsGame& game, int32_t& left, int32_t& right, int32_t& top, int32_t& bottom
);

/// Returns 1 when the local seat has a live selected unit whose first weapon
/// is present, and 0 otherwise.
///
/// The walk is the seat's inclusive unit window. A held unit is skipped.
///
/// @param game match
/// @param tables unit addresses and definitions
/// @return 1 when one such unit is present
[[nodiscard]] int32_t selection_has_weapon(const KingdomsGame& game, const IssueTables& tables);

/// Returns 1 when the local seat has a live selected unit that can reclaim,
/// resurrect, or animate, and 0 otherwise.
///
/// @param game match
/// @param tables unit addresses and definitions
/// @return 1 when one such unit is present
[[nodiscard]] int32_t
selection_has_reclaim_or_animate(const KingdomsGame& game, const IssueTables& tables);

/// Returns 1 when the local seat has exactly one live selected unit that can
/// carry other units, and 0 otherwise.
///
/// A nonzero `skip_weapon` ignores a unit whose first weapon is present. A
/// count above one returns 0 at once.
///
/// @param game match
/// @param tables unit addresses and definitions
/// @param skip_weapon nonzero skips a unit that has its first weapon
/// @return 1 when the count is exactly one
[[nodiscard]] int32_t selection_is_single_transport(
    const KingdomsGame& game, const IssueTables& tables, int32_t skip_weapon
);

/// Clears `out` and appends the local seat's live units inside the rectangle.
///
/// The rectangle is inclusive. A held unit is skipped. The list must hold one
/// pointer per unit in the seat window. A full list ends the program and names
/// `local_units`.
///
/// @param game match
/// @param tables unit addresses
/// @param out cleared, then filled
/// @param left smaller horizontal pixel
/// @param right larger horizontal pixel
/// @param top smaller vertical pixel
/// @param bottom larger vertical pixel
void append_units_in_drag(
    const KingdomsGame& game,
    const IssueTables& tables,
    UnitList& out,
    int32_t left,
    int32_t right,
    int32_t top,
    int32_t bottom
);

/// Clears `out` and appends live units inside the rectangle.
///
/// The walk starts at the second unit and runs through `unit_array_end`. A
/// held unit is skipped. A unit whose owner's alliance byte on the local seat
/// is nonzero is skipped. A unit the sight test rejects is skipped. The list
/// must hold one pointer per unit in that walk. A full list ends the program
/// and names `drag_units`.
///
/// @param game match
/// @param tables unit addresses
/// @param hooks seat lookup and the sight test
/// @param out cleared, then filled
/// @param left smaller horizontal pixel
/// @param right larger horizontal pixel
/// @param top smaller vertical pixel
/// @param bottom larger vertical pixel
void sim_collect_units(
    const KingdomsGame& game,
    const IssueTables& tables,
    const IssueOrderHooks& hooks,
    UnitList& out,
    int32_t left,
    int32_t right,
    int32_t top,
    int32_t bottom
);

/// Rewrites order marks for the local seat's live units.
///
/// A unit that is `*cursor`, the battle slot, or the hover unit is marked with
/// 0x3f and two ones. Another selected unit is marked with 0x3f, zero, and one.
/// A unit with neither a build list nor reclaim has two script-machine words
/// cleared. Any other unit is marked with reclaim in bit 5 and the build list
/// in bit 0, then one and zero.
///
/// @param game match
/// @param tables units, definitions, and script machines
/// @param cursor pointer to the cursor unit; the pointed unit may be null
/// @param hooks battle slot, hover unit, and the mark call
void refresh_selected_order_marks(
    KingdomsGame& game,
    const IssueTables& tables,
    KingdomsUnit** cursor,
    const IssueOrderHooks& hooks
);

/// Returns the slot under the cursor, or 0 when none is accepted.
///
/// A probe hit with cursor mode 0 walks the hot ids and keeps the lowest score.
/// Any other result walks the plot marks and keeps a squared distance below 4
/// that is also below the best so far. A chosen unit whose low two flag bits
/// are clear is replaced by its carrier when that carrier is live and not held,
/// and by 0 otherwise. A chosen unit that fails those tests keeps its slot.
///
/// @param game match
/// @param tables units, definitions, plots, and hot ids
/// @param probe cursor probe object; the match record does not name this field
/// @param hooks probe, cursor mode, rectangle, and the hit test
/// @return slot index, or 0
[[nodiscard]] uint16_t unit_under_cursor(
    KingdomsGame& game, const IssueTables& tables, void* probe, const IssueOrderHooks& hooks
);

/// Issues the command the order mode names, or the default 0x13.
///
/// Command-flag bit 1, or a cursor that sits in the command rectangle while
/// mode is 0x0e, probes the footprint and shows 0x13. Otherwise a clear
/// command-flag bit 2 shows 0x13. A drag that has not been held shows the mode
/// with flag 0. Mode 1 then picks 3, 6, or 0x0c from the weapon, reclaim, and
/// transport tests, and from whether the drag collected any unit.
///
/// @param game match
/// @param tables units and definitions
/// @param point two integers the rectangle test reads; not modified
/// @param probe cursor probe object
/// @param collected storage for the drag collection; the caller owns it
/// @param hooks the calls this routine makes
void issue_command_at_point(
    KingdomsGame& game,
    const IssueTables& tables,
    int32_t* point,
    void* probe,
    UnitList& collected,
    const IssueOrderHooks& hooks
);

/// Issues a build or a move for each live selected unit of the local seat.
///
/// The centre of those units is the average of their position high words,
/// multiplied by 65536 and truncated toward zero. A target whose squared
/// distance has a high half above the unit count times 3000 keeps the original
/// point. A closer target is moved by the unit's offset from that centre. The
/// countdown that applies a script code steps once per unit in the seat window,
/// including units that are not selected. A target taken from the drag list
/// replaces the excluded unit for the rest of the walk.
///
/// @param game match
/// @param tables units, definitions, nodes, and script machines
/// @param gesture flags at byte 8
/// @param command command word; the low byte selects the path
/// @param script_id script id; the low byte is replaced when a script is chosen
/// @param point target, or null
/// @param param_5 passed through to the issue call
/// @param param_6 passed through, and set to -1 for a queued move in mode 2
/// @param param_7 zero uses the hover unit as the excluded unit when the command asks
/// @param collected storage for one drag collection
/// @param local_units storage for the seat's units inside the drag
/// @param random_state generator state for a picked target
/// @param hooks the calls this routine makes
void sim_issue_build_or_move(
    KingdomsGame& game,
    const IssueTables& tables,
    const OrderGesture& gesture,
    uint32_t command,
    uint32_t& script_id,
    int32_t* point,
    int32_t param_5,
    int32_t& param_6,
    int32_t param_7,
    UnitList& collected,
    UnitList& local_units,
    uint32_t& random_state,
    const IssueOrderHooks& hooks
);

/// Issues a move when order mode is 1, the local seat has a selected unit, and
/// command 1 is allowed with no target.
///
/// The issue is called with command 1, a zero script id, a null point, param 5
/// zero, param 6 one, and param 7 one.
///
/// @param game match
/// @param tables units and definitions
/// @param gesture flags at byte 8; this is the pointer the caller passed
/// @param collected storage for one drag collection
/// @param local_units storage for the seat's units inside the drag
/// @param random_state generator state
/// @param hooks selected-count stand-in is not a hook; the allow and issue calls are
void issue_move_when_command_armed(
    KingdomsGame& game,
    const IssueTables& tables,
    const OrderGesture& gesture,
    UnitList& collected,
    UnitList& local_units,
    uint32_t& random_state,
    const IssueOrderHooks& hooks
);

} // namespace oa::kingdoms::sim::orders
