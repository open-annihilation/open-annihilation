// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat order slots, flyer build and repair, and the console commands that
// issue an order at a point or store a sound category.
#pragma once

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
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Seat order slots, flyer build and repair, and the two console commands.
/// Every routine here has a body.
inline constexpr std::array<std::string_view, 0> seat_orders_not_implemented{};

/// Storage and calls for issuing the console's build or move command.
struct CommandIssue {
    IssueTables tables{};
    UnitList collected{};
    UnitList local_units{};
    uint32_t* crt_seed{}; ///< the C runtime generator's seed itself, which the match keeps
    IssueOrderHooks hooks{};
};

/// Calls supplied by the owners of movement, scripts, placement and the console.
///
/// An unset call ends the program and names the call. It does not skip.
/// The generator state lives beside the order queue in SeatEnv.
///
/// The match binds the calls as follows.
/// - `motion_from`, `set_heading`, and `clear_heading` belong to movement.
///   Resolve the unit's motion reference for turning and takeoff. The heading
///   uses its low 16 bits. Clearing it takes no stack argument.
/// - `script_id`: the order-name lookup writes one byte through its object
///   pointer and returns that pointer. This call gives the byte, zero on a miss.
/// - `follow_near`: the order queue returns the full result for a limit of 10.
///   A result of 1 also posts activity 8 with value 1.
/// - `attach_goal` replaces the order's goal with the marked goal's slot plus one.
/// - `start_line` asks the script unit to play a name with arguments 0 and 1.
/// - `cell_open` and `prepare_site`: the map. `cell_open` takes the definition,
///   a zero, the packed cell pair (x in the low word, z in the high word, each
///   sign-extended when it was stored), then two marks. Nonzero means the cell
///   is open. `prepare_site` may rewrite the three goal words before placement.
/// - `place_unit`: sim_place_unit in sim/core/units.hpp. The seat argument is the low byte. The type
///   argument is the low 16 bits. The return is the new unit's reference.
///   Zero means nothing was placed.
/// - `rebind`: the order link. The object is `order.callback_method`. The argument is the
///   unit reference, or 0 to clear it. The call may write `order.target`.
/// - `blocked_count` and `report_blocked`: the computer player. The seat is a byte
///   and the type is a word. `report_blocked` returns the whole register.
///   Nonzero posts the no-more-units line.
/// - `clear_weapons`: combat clears weapons with 3.
/// - `repair_allowed`: the order_text unit returns a full integer. Zero refuses the repair.
/// - `advance_build`: the build-progress owner. The float is the worker time
///   scaled by the worker fraction, or the amount times -1/2. A nonzero
///   return posts the two sparks.
/// - `apply_repair`: combat. The last integer is 1. The return is ignored.
/// - `emit_spark`: the effect on the unit's script machine. The code is 0 for
///   the worker and 1 for the subject. The last integer is 0.
/// - `say`: the unit chatter line. The text is the line name.
/// - `definition_of`, `definition_at`, `unit_from`, `player_from`, and
///   `pool_from`: the owners of those records. Zero is absent and is not
///   passed. A reference that does not resolve ends the program.
///   `definition_at` indexes the definition table by the type index.
/// - `token_count`, `token_text`, and `token_int`: the console. The count is
///   the console's token-count word; the console owner should name it.
///   `token_text` is called with index 1 and an empty fallback. `token_int`
///   is called with a fallback of 0. Both return the whole register.
/// - `store_category`: audio. A null token stores category 0. Otherwise the
///   token pointer is stored. The call cleans its one argument.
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
    /// Movement resolves the unit links and supplies the link constructor,
    /// weapon, carry, activity and script calls for takeoff.
    movement::UnitLinks links{};
    movement::GoalHooks goal_hooks{};
    movement::GroundHooks ground_hooks{};
    movement::ClassMotionHooks class_hooks{};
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

/// Releases occupied helpers in slot order and clears all one hundred slots.
///
/// @param[in,out] table squad table to clear
/// @param[in,out] store helpers to reclaim for this seat
/// @param bindings resolver for occupied slots and base helper operations
void sim_free_seat_orders(
    BuildSquadTable& table, SeatSquadStore& store, const SeatSquadBindings& bindings
);

/// Averages the positions of the helper's units across all categories.
///
/// @param helper squad whose members to average
/// @param[in,out] out three world coordinates, unchanged when no unit qualifies
/// @param hooks squad state and member lookups
void sim_call_order_zero(const BuildSquad& helper, int32_t out[3], const BuilderSquadHooks& hooks);

/// Locates a value word in the helper's squad state.
///
/// @param helper squad whose state holds the value
/// @param index zero-based value index
/// @return the word's reference, with invalid indices selecting the first word
[[nodiscard]] oa_ref32 sim_order_dword_slot(const BuildSquad& helper, int32_t index) noexcept;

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
/// The script byte for token 1 gates the issue. The program passes that
/// byte with the console pointer's upper three bytes. The engine passes it
/// zero-extended. The mouse buttons supply the gesture and the two parsed
/// coordinates follow the null target point.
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
