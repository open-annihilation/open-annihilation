// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Issuing a build or a move, the drag that picks the units, and the activity
// bits an order sets.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/radar.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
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

/// Rectangle the cursor must lie in before the unit under it is looked for.
///
/// Four integers inside the match record's unnamed block after the mission
/// script, at byte 0x19e44. The test is inclusive on all four sides.
#pragma pack(push, 1)

struct CommandRect {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
};

#pragma pack(pop)

static_assert(sizeof(CommandRect) == 0x10, "command rectangle");
static_assert(offsetof(CommandRect, top) == 4, "command rectangle top");
static_assert(offsetof(CommandRect, right) == 8, "command rectangle right");
static_assert(offsetof(CommandRect, bottom) == 0xc, "command rectangle bottom");

/// The order picker reads the expanded state of the live radar.
using CursorObject = sim::core::tick::Radar;

/// Orders clear the radius and sequence of the model's ring.
using ScriptMachineMarks = KingdomsModelObject;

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
/// `units_begin` and `units_end` are addresses in that same space unless
/// `seat_slots` is set, in which case they index the unit pool directly.
/// `KingdomsUnit::def` and `KingdomsUnit::script_machine` are indexes into
/// `definitions` and `machines`. `KingdomsUnit::node_list` is an index into
/// `nodes`, and zero means the unit has no order. A script id indexes
/// `scripts` when present, otherwise the order queue's registered labels.
/// An invalid reference ends the program and names the table.
struct IssueTables {
    KingdomsUnit* units{};
    uint32_t unit_count{};
    const KingdomsUnitDef* definitions{};
    uint32_t definition_count{};
    PlotMark* plots{};
    uint32_t plot_capacity{};
    const uint16_t* hot_ids{};
    uint32_t hot_capacity{};
    KingdomsOrder* nodes{};
    uint32_t node_count{};
    std::span<const ScriptKind> scripts{};
    const CommandRect* command_rect{};
    ScriptMachineMarks* machines{};
    uint32_t machine_count{};
    bool seat_slots{};
    /// When set, resolves a unit's script machine for owners whose machines
    /// are not one array; `machines` is not read then.
    ScriptMachineMarks& (*machine)(void* context, oa_ref32 ref){};
    void* machine_context{};
};

namespace seat_selection {

/// Resolves a byte reference within the inclusive unit pool.
///
/// @param game match holding the first and last positions
/// @param tables live pool and its capacity
/// @param address position of one whole unit record
/// @return resolved unit, ending the match on an invalid reference
[[nodiscard]] KingdomsUnit&
unit_at(const KingdomsGame& game, const IssueTables& tables, uint32_t address);

/// Sets first and count to the local seat's inclusive run, or returns false for an empty run.
[[nodiscard]] bool seat_run(
    const KingdomsGame& game, const IssueTables& tables, KingdomsUnit*& first, uint32_t& count
);

} // namespace seat_selection

struct OrderCommandWorld;
struct OrderCommandHooks;
struct OrderChoiceHooks;
struct OrderChoiceView;
struct OrderSoundHooks;
struct VtolBuildHooks;

/// What the routines of other units that this unit calls need to run.
///
/// The routines are called directly. Each one's own environment is the
/// caller's, as in the unit that owns it. A null environment that a path needs
/// ends the program and names it.
struct IssueRoutineEnvs {
    /// World and calls of the no-target command test.
    const OrderCommandWorld* command_world{};
    const OrderCommandHooks* command_hooks{};
    /// Calls and view of the script choice. `choice_assist` is the assist byte.
    const OrderChoiceHooks* choice_hooks{};
    const OrderChoiceView* choice_view{};
    uint8_t choice_assist{};
    /// Store and calls of the order queue.
    OrderQueueEnv* queue{};
    /// Calls of the build footprint probe.
    const VtolBuildHooks* footprint_hooks{};
    /// Cue player, and the two values the order sound reads outside the unit:
    /// a sound class that overrides the definition's when it is not negative,
    /// and the voice byte, zero for the default cue. A negative `sound_override`
    /// plays the definition's class.
    const OrderSoundHooks* sound_hooks{};
    int32_t sound_override{};
    int32_t sound_voice{};
};

/// Calls these routines make that no other unit declares. An unset call ends
/// the program and names the hook.
///
/// The routines other units declare are called directly through `envs`.
struct IssueOrderHooks {
    void* context{};
    IssueRoutineEnvs envs{};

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

    /// Writes the id of the script called `name` into `out_id`; zero means the
    /// name is absent. This module's own routine, not yet laid out in the
    /// module's table; the caller binds it.
    void (*script_id)(void* context, uint8_t* out_id, const char* name){};

    /// Seat the reference names, or null. The seat record binds this.
    KingdomsPlayer* (*player_from_ref)(void* context, oa_ref32 ref){};

    /// Unit under the hover id, or null. The desktop binds this.
    KingdomsUnit* (*hover_unit)(void* context, KingdomsGame& game){};

    /// Nonzero when `unit` is in sight of `player`. The call reads the player.
    /// The sight test binds this.
    int32_t (*unit_in_sight)(void* context, const KingdomsPlayer* player, KingdomsUnit* unit){};

    /// Battle selection slot. The low 16 bits are a unit id. Zero means none.
    /// The command display binds this.
    uint32_t (*battle_slot)(void* context){};

    /// Draws the marks of one unit's queued orders that `mask` selects. `cursor`
    /// is the pointer the caller passed. The effects unit binds this.
    void (*mark_order)(
        void* context,
        KingdomsUnit* unit,
        uint32_t mask,
        KingdomsUnit** cursor,
        int32_t a,
        int32_t b
    ){};

    /// The cursor object. It is created on first use and the same object comes
    /// back every time. No arguments. The cursor object binds this.
    const CursorObject* (*cursor_object)(void* context){};

    /// Nonzero when the point `x`, `y` lies in the object's rectangle. The low
    /// byte is the result. The placement unit binds this.
    int32_t (*inside_command_rect)(
        void* context, const CursorObject& object, int32_t x, int32_t y
    ){};

    /// Nonzero when `unit` should be scored at `mouse`. `mouse` points at the
    /// horizontal position, and the vertical position is the next integer. The
    /// view binds this: it projects the unit to the screen.
    int32_t (*cursor_hits_unit)(void* context, KingdomsUnit* unit, const int32_t* mouse){};

    /// Nonzero when the drag has been held long enough. The desktop binds this.
    int32_t (*drag_held)(void* context, KingdomsGame& game){};

    /// Value the desktop call takes for `command` and `flag`. The desktop binds
    /// this; this module's own routine, not yet laid out in the module's table.
    int32_t (*command_result)(void* context, uint32_t command, int32_t flag){};

    /// Desktop call with the value `command_result` returned. The desktop binds this.
    void (*show_command)(void* context, int32_t value){};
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
/// A unit that is `*cursor` (read again for every unit), the battle slot, or
/// the hover unit is marked with 0x3f and two ones. Another selected unit is marked with 0x3f, zero, and one.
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
/// The cursor must lie in the command rectangle for the cursor object to be
/// asked; a miss asks for the object only to test the point against its
/// rectangle. A hit with cursor mode 0 walks the hot ids and keeps the lowest
/// score. Any other result walks the plot marks and keeps a squared distance below 4
/// that is also below the best so far. A chosen unit whose low two flag bits
/// are clear is replaced by its carrier when that carrier is live and not held,
/// and by 0 otherwise. A chosen unit that fails those tests keeps its slot.
///
/// @param game match
/// @param tables units, definitions, plots, and hot ids
/// @param hooks cursor object, rectangle test, and the hit test
/// @return slot index, or 0
[[nodiscard]] uint16_t
unit_under_cursor(KingdomsGame& game, const IssueTables& tables, const IssueOrderHooks& hooks);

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
/// @param collected storage for the drag collection; the caller owns it
/// @param hooks the calls this routine makes
void issue_command_at_point(
    KingdomsGame& game,
    const IssueTables& tables,
    int32_t* point,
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
/// @param script_id script id; the routine's own copy has its low byte replaced
///        when a script is chosen
/// @param point target, or null
/// @param param_5 passed through to the issue call
/// @param param_6 passed through, and set to -1 for a queued move in mode 2
/// @param param_7 zero uses the hover unit as the excluded unit when the command asks
/// @param collected storage for one drag collection
/// @param local_units storage for the seat's units inside the drag
/// @param random_state generator state for a picked target
/// @param crt_seed the C runtime generator's seed, which the match clock keeps;
///        one draw is made after the count, only when the count is not zero
/// @param hooks the calls this routine makes
void sim_issue_build_or_move(
    KingdomsGame& game,
    const IssueTables& tables,
    const OrderGesture& gesture,
    uint32_t command,
    uint32_t script_id,
    int32_t* point,
    int32_t param_5,
    int32_t param_6,
    int32_t param_7,
    UnitList& collected,
    UnitList& local_units,
    uint32_t& random_state,
    uint32_t& crt_seed,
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
/// @param crt_seed the C runtime generator's seed
/// @param hooks the calls this routine makes
void issue_move_when_command_armed(
    KingdomsGame& game,
    const IssueTables& tables,
    const OrderGesture& gesture,
    UnitList& collected,
    UnitList& local_units,
    uint32_t& random_state,
    uint32_t& crt_seed,
    const IssueOrderHooks& hooks
);

} // namespace oa::kingdoms::sim::orders
