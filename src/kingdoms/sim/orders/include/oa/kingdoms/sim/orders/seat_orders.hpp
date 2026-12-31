// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat order slots, flyer build and repair, and the console commands that
// issue an order at a point or store a sound category.
#pragma once

#include "oa/data/match_rules.hpp"
#include "oa/kingdoms/sim/orders/build_queue.hpp"
#include "oa/kingdoms/sim/orders/builder_tick.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::sim::orders {

/// Storage and calls for issuing the console's build or move command.
struct CommandIssue {
    IssueTables tables{};
    UnitList collected{};
    UnitList local_units{};
    uint32_t* crt_seed{}; ///< the C runtime generator's seed itself, which the match keeps
    IssueOrderHooks hooks{};
};

/// Calls the flying builder's orders and the two console commands make into the rest of the match.
///
/// An unset call ends the program and names the call. The caller passes the generator state in
/// SeatEnv, beside the order queue.
///
/// - `motion_from`: the motion record a unit's reference names.
/// - `set_heading` and `clear_heading`: set and release the heading the unit turns to. The turn
///   order calls them.
/// - `script_id`: the script index of an order name, zero on a miss.
/// - `follow_near`: 1 when the unit's script is ready to build. Otherwise the order waits for the
///   events in `limit` and the result is 2. A result of 1 also sets activity bit 8.
/// - `attach_goal`: replaces the order's goal. `goal_token` is one past the goal's slot in the
///   store.
/// - `start_line`: starts the script `name`. `zero` is 0, for no callback, and `one` is 1, which
///   runs the script at once.
/// - `cell_open`: nonzero when a unit of `def` can stand on the cells. `cells` holds x in the low
///   half and z in the high half. `zero` names no unit that may already hold them. `mark` is 1,
///   which walks the cells. A nonzero `which` accepts a cell held by a unit that can move.
/// - `clear_site`: sends the player's own units off the building's cells
///   (orders.build-site-kickout).
/// - `prepare_site`: snaps the goal to the cells the building stands on and to the ground height
///   there.
/// - `place_unit`: places a unit as sim_place_unit does and returns its reference. Zero means
///   nothing was placed.
/// - `rebind`: makes the unit `subject_ref` names the order's target. Zero clears the target.
/// - `blocked_count`: the seat's units of the type, counting those under construction.
/// - `report_blocked`: tells whether a seat with `count` units of the type may build another. Zero
///   refuses.
/// - `clear_weapons`: marks a weapon slot ready. `code` is 3, all three slots.
/// - `free_weapons`: lets a weapon slot choose its own targets. `code` is 3, all three slots. Asked
///   for only under orders.weapons-free-while-busy.
/// - `repair_allowed`: nonzero when the unit can repair the target.
/// - `advance_build`: applies one build step. The amount is the worker time scaled by the worker
///   fraction, or the amount times -1/2. A nonzero return emits the two sparks.
/// - `apply_repair`: applies one repair step. `mark` is 1, which charges the unit's seat.
/// - `emit_spark`: emits sparks at a unit's model. `code` is 0 at the worker and 1 at the subject.
///   `extra` is 0, for the side's own picture.
/// - `say`: shows the unit's chatter line `text` to its player.
/// - `definition_of`, `unit_from`, `player_from` and `pool_from`: the record a reference names.
///   Zero is absent and is not passed. A reference that names nothing ends the program.
/// - `definition_at`: the definition at a type index.
/// - `token_count`, `token_text` and `token_int`: the words of the console command. Both reads give
///   their fallback for a missing word.
/// - `store_category`: stores the sound category. A null token stores none.
struct SeatHooks {
    void* context{};
    movement::Motion* (*motion_from)(void* context, uint32_t motion){};
    void (*set_heading)(void* context, uint32_t motion, uint16_t heading){};
    void (*clear_heading)(void* context, uint32_t motion){};
    uint8_t (*script_id)(void* context, const char* name){};
    int32_t (*follow_near)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t limit
    ){};
    void (*attach_goal)(void* context, KingdomsOrder& order, uint32_t goal_token){};
    void (*start_line)(
        void* context, uint32_t script_ref, const char* name, int32_t zero, int32_t one
    ){};
    int32_t (*cell_open)(
        void* context,
        const KingdomsUnitDef& def,
        int32_t zero,
        uint32_t cells,
        int32_t mark,
        int32_t which
    ){};
    void (*clear_site)(
        void* context, KingdomsUnit& unit, const KingdomsUnitDef& built, uint32_t cells
    ){};
    void (*prepare_site)(void* context, const KingdomsUnitDef& def, map::CellPoint& goal){};
    uint32_t (*place_unit)(
        void* context,
        uint8_t seat,
        uint16_t type,
        int32_t x,
        int32_t y,
        int32_t z,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d,
        int32_t e
    ){};
    void (*rebind)(void* context, KingdomsOrder& order, uint32_t subject_ref){};
    uint32_t (*blocked_count)(void* context, uint8_t seat, uint16_t type){};
    int32_t (*report_blocked)(void* context, uint8_t seat, uint16_t type, uint32_t count){};
    void (*clear_weapons)(void* context, KingdomsUnit& unit, int32_t code){};
    void (*free_weapons)(void* context, KingdomsUnit& unit, int32_t code){};
    int32_t (*repair_allowed)(void* context, KingdomsUnit& unit, KingdomsUnit& target){};
    int32_t (*advance_build)(
        void* context, KingdomsUnit& unit, KingdomsUnit& subject, float amount
    ){};
    void (*apply_repair)(
        void* context, KingdomsUnit& unit, KingdomsUnit& subject, float amount, int32_t mark
    ){};
    void (*emit_spark)(void* context, uint32_t machine_ref, int32_t code, int32_t extra){};
    void (*say)(void* context, KingdomsUnit& unit, const char* text){};
    const KingdomsUnitDef* (*definition_of)(void* context, uint32_t ref){};
    const KingdomsUnitDef* (*definition_at)(void* context, uint32_t table, int32_t index){};
    KingdomsUnit* (*unit_from)(void* context, uint32_t ref){};
    KingdomsPlayer* (*player_from)(void* context, uint32_t ref){};
    const KingdomsPlayerPool* (*pool_from)(void* context, uint32_t ref){};
    int32_t (*token_count)(void* context, void* console){};
    const char* (*token_text)(void* context, void* console, int32_t index, const char* fallback){};
    int32_t (*token_int)(void* context, void* console, int32_t index, int32_t fallback){};
    void (*store_category)(void* context, const char* token){};
};

/// Generator state and the calls above.
struct SeatEnv {
    uint32_t* random_state{};
    SeatHooks hooks{};
    /// Order and goal stores, script tables and activity calls of this match.
    OrderQueueEnv queue{};
    /// Movement resolves the unit links and supplies the calls that make a link
    /// and the weapon, carry, activity and script calls for takeoff.
    movement::UnitLinks links{};
    movement::GoalHooks goal_hooks{};
    movement::GroundHooks ground_hooks{};
    movement::ClassMotionHooks class_hooks{};
    /// The match's rules (orders.*). Left unset, the orders run as in 4.0BB.
    oa::data::match_rules::MatchRulesView rules{};
};

/// Turns the unit toward the heading stored on the order.
///
/// Returns 7 when the unit has no motion, the turn step is zero, or the order
/// has left its first phase. Returns 5 when the reason's low bit 1 is set, or
/// the unit already faces that heading; both clear the motion heading. Returns
/// 2 after the heading is requested and the order waits one tick. The wait
/// sets the low bit of the order flags, which were stored as 2, so the flags
/// end as 3.
///
/// A road move scales the in-place rate by the road multiplier. A water move
/// scales it by the water multiplier. Any other move uses the rate unchanged.
/// The scaled step is truncated toward zero and only its low 16 bits are
/// tested. The heading written is the order's low 16 bits, not the step.
///
/// @param unit unit being ordered
/// @param[in,out] order order whose heading and phase are read
/// @param reason low bit 1 stops the turn
/// @param game match whose tick the one-tick wait is added to
/// @param env motion calls
/// @return 7, 5, or 2
int32_t sim_order_turn(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t reason,
    const KingdomsGame& game,
    SeatEnv& env
);

/// A seat creates exactly 98 squad helpers. The two end slots stay empty.
/// Its links resolve consecutive tokens from first to the helpers in this store.
struct SeatSquadStore {
    std::array<BuildSquad, 98> helpers{};
    uint32_t count{};
    oa_ref32 first{1};
};

/// Squad table and operation references supplied by the computer player's binder.
struct SeatSquadBindings {
    SquadLinks links{};
    oa_ref32 table{};
    oa_ref32 builder{};
    oa_ref32 strike{};
    oa_ref32 backup{};
    oa_ref32 vtol{};
    oa_ref32 helper{};
};

/// Fills a seat's squad table in slot order, leaving the first and last slots empty.
///
/// @param[out] table squad table at bindings.table
/// @param seat reference to the player
/// @param player seat that owns the squad states
/// @param[in,out] store helpers allocated to this seat
/// @param game match whose rival seats determine builder budgets
/// @param[in,out] random_state shared state for builder quotas and budgets
/// @param bindings squad links and operation references
/// @return the filled table
BuildSquadTable& sim_init_seat_orders(
    BuildSquadTable& table,
    oa_ref32 seat,
    const KingdomsPlayer& player,
    SeatSquadStore& store,
    KingdomsGame& game,
    uint32_t& random_state,
    const SeatSquadBindings& bindings
);

/// Steps a flyer's build order.
///
/// Returns 5 when the reason's low bit 1 is set. A dropped or dead subject,
/// a reason low bit 3, or a subject that has gone missing after phase 2,
/// either ends the construction line or, when the tag is at least 10000000,
/// clears the link and waits one tick. At the altitude limit the flyer is
/// pushed back inside the map and the call returns 0. A stage byte at or
/// above 8 queues a step-out. The other phases plant the build, wait for a
/// clear cell, place the unit, orbit, and apply worker time.
///
/// @param unit flyer
/// @param[in,out] order build order
/// @param reason low bit 1 stops, low bit 3 cancels, bit 9 refuses the cell wait
/// @param game match limits, tick, and definition table
/// @param env calls listed on SeatHooks
/// @return an order result: 0, 1, 2, 4, 5, 7, or 8
int32_t sim_order_vtol_build(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t reason, KingdomsGame& game, SeatEnv& env
);

/// Steps a flyer's repair order.
///
/// Returns 5 when the reason's low bit 1 is set. A missing, dead, or dropped
/// subject posts the unsuccessful line and returns 8. A subject outside the
/// order leash returns 5. A subject whose low two flag bits are not 1 posts
/// the unsuccessful line and returns 5. At the altitude limit the flyer is
/// pushed back inside the map. A stage byte at or above 8 queues a step-out.
/// The other phases fly to the subject, orbit, and apply the repair.
///
/// @param unit flyer
/// @param[in,out] order repair order
/// @param reason low bit 1 stops, bit 9 leaves phase 2 without a weapon clear
/// @param game match limits and tick
/// @param env calls listed on SeatHooks
/// @return an order result: 0, 1, 4, 5, 7, or 8
int32_t sim_order_vtol_repair(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t reason, KingdomsGame& game, SeatEnv& env
);

/// Issues an order at the two coordinates named by the console.
///
/// Word 1 names the order's script, and nothing is issued without it. The mouse
/// buttons supply the gesture. Words 1 and 2, read as numbers, are passed as
/// the count and the extra of an order with no target point.
///
/// @param console console whose tokens are read
/// @param[in,out] game match whose mouse buttons supply the gesture
/// @param env token calls and draw state
/// @param[in,out] issue match tables, working lists, seed and issue calls
void sim_command_order_at(void* console, KingdomsGame& game, SeatEnv& env, CommandIssue& issue);

/// Stores the sound category named by the console.
///
/// A token count at or below 1 stores a null category. A larger count stores
/// token 1, using an empty string when that token is absent.
///
/// @param console console whose token count and token 1 are read
/// @param env token and category calls
void sim_command_order_token(void* console, SeatEnv& env);

/// Stores the order mode and clears two command bits.
///
/// The mode byte is stored. Command bit 3 is cleared, then command bit 10 is
/// cleared. The two clears are separate writes.
///
/// @param game match whose mode and command flags are written
/// @param mode mode byte
void sim_set_order_mode(KingdomsGame& game, uint8_t mode) noexcept;

/// Scales a build amount by -1/2 and advances the same unit with it.
///
/// The advance is called with the unit as both the worker and the subject.
/// The return is ignored.
///
/// @param unit unit whose build advances
/// @param amount amount before the scale
/// @param env build advance
void sim_scale_build_progress(KingdomsUnit& unit, int32_t amount, SeatEnv& env);

} // namespace oa::kingdoms::sim::orders
