// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order object and the queue on a unit.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/features/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/flying_goal.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace oa::data::save_bank {
struct Bank;
}

namespace oa::kingdoms::sim::orders {

// Tables of the routines the queue calls in other units of this module; their
// headers include this one.
struct IssueOrderHooks;
struct OrderChoiceHooks;
struct OrderChoiceView;
struct SeatPicture;
struct NearbyUnitList;
struct NearbyHooks;

/// Saved order routines with no body yet.
inline constexpr std::array<std::string_view, 0> order_queue_not_implemented{};

/// Bytes in one order.
inline constexpr uint32_t order_bytes = 0x72;

/// Bytes in one script-kind record.
inline constexpr std::size_t order_kind_bytes = 0x19;

/// Bytes in one saved order.
inline constexpr std::size_t saved_order_bytes = 0x52;

/// Bytes in one slot of the goal store: the largest goal an order holds is
/// 0x36 bytes, rounded up to a whole word.
inline constexpr uint32_t goal_slot_bytes = 0x38;

#pragma pack(push, 1)

/// One order. Pointers are 32-bit tokens: a unit token is the match's unit-array
/// base plus the unit's index times 0x138, and an order token is the store slot.
/// A goal token is the goal store's slot plus one. 0 is empty.
struct KingdomsOrder {
    uint32_t method{};
    uint8_t kind{};
    uint8_t state{};
    uint32_t pieces{};
    uint32_t wake_tick{};
    uint32_t bound{};
    uint32_t callback_method{};
    /// Unit token on the callback list.
    uint32_t target{};
    uint32_t link_next{};
    uint32_t self{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    int16_t mark_x{};
    int16_t mark_z{};
    uint32_t carried_pair{};
    int32_t span_a{};
    int32_t span_b{};
    int32_t span_c{};
    int32_t span_d{};
    int32_t span_e{};
    int32_t span_f{};
    int32_t count{};
    int32_t extra{};
    int32_t limit{};
    uint32_t marks{};
    uint32_t opened_tick{};
    uint32_t link_pad{};
    uint32_t next{};
    uint32_t tail_a{};
    uint32_t tail_b{};
};

/// One script kind. `handler` is the 32-bit code token at byte 4. `code` is the
/// standing-order id. `name` is an index into the environment's name table. The
/// record is 25 bytes.
struct ScriptKind {
    uint8_t carried_before_handler[4]{};
    uint32_t handler{};
    uint8_t carried_before_code[8]{};
    uint8_t code{};
    uint32_t marks{};
    uint32_t name{};
};

/// One saved order, 0x52 bytes, in the order the save reads and writes.
struct SavedOrder {
    uint16_t unit_slot{};
    uint16_t target_slot{};
    uint32_t goal_code{};
    uint8_t kind{};
    uint8_t state{};
    uint32_t pieces{};
    uint32_t wake_tick{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    uint32_t mark{};
    uint32_t carried_pair{};
    int32_t span_a{};
    int32_t span_b{};
    int32_t span_c{};
    int32_t span_d{};
    int32_t span_e{};
    int32_t span_f{};
    int32_t count{};
    int32_t extra{};
    int32_t limit{};
    uint32_t marks{};
    uint32_t tail_a{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(KingdomsOrder, order_bytes);
OA_ASSERT_OFFSET(KingdomsOrder, method, 0x0);
OA_ASSERT_OFFSET(KingdomsOrder, kind, 0x4);
OA_ASSERT_OFFSET(KingdomsOrder, state, 0x5);
OA_ASSERT_OFFSET(KingdomsOrder, pieces, 0x6);
OA_ASSERT_OFFSET(KingdomsOrder, wake_tick, 0xa);
OA_ASSERT_OFFSET(KingdomsOrder, bound, 0xe);
OA_ASSERT_OFFSET(KingdomsOrder, callback_method, 0x12);
OA_ASSERT_OFFSET(KingdomsOrder, target, 0x16);
OA_ASSERT_OFFSET(KingdomsOrder, link_next, 0x1a);
OA_ASSERT_OFFSET(KingdomsOrder, self, 0x1e);
OA_ASSERT_OFFSET(KingdomsOrder, pos_x, 0x22);
OA_ASSERT_OFFSET(KingdomsOrder, pos_y, 0x26);
OA_ASSERT_OFFSET(KingdomsOrder, pos_z, 0x2a);
OA_ASSERT_OFFSET(KingdomsOrder, mark_x, 0x2e);
OA_ASSERT_OFFSET(KingdomsOrder, mark_z, 0x30);
OA_ASSERT_OFFSET(KingdomsOrder, carried_pair, 0x32);
OA_ASSERT_OFFSET(KingdomsOrder, span_a, 0x36);
OA_ASSERT_OFFSET(KingdomsOrder, span_b, 0x3a);
OA_ASSERT_OFFSET(KingdomsOrder, span_c, 0x3e);
OA_ASSERT_OFFSET(KingdomsOrder, span_d, 0x42);
OA_ASSERT_OFFSET(KingdomsOrder, span_e, 0x46);
OA_ASSERT_OFFSET(KingdomsOrder, span_f, 0x4a);
OA_ASSERT_OFFSET(KingdomsOrder, count, 0x4e);
OA_ASSERT_OFFSET(KingdomsOrder, extra, 0x52);
OA_ASSERT_OFFSET(KingdomsOrder, limit, 0x56);
OA_ASSERT_OFFSET(KingdomsOrder, marks, 0x5a);
OA_ASSERT_OFFSET(KingdomsOrder, opened_tick, 0x5e);
OA_ASSERT_OFFSET(KingdomsOrder, link_pad, 0x62);
OA_ASSERT_OFFSET(KingdomsOrder, next, 0x66);
OA_ASSERT_OFFSET(KingdomsOrder, tail_a, 0x6a);
OA_ASSERT_OFFSET(KingdomsOrder, tail_b, 0x6e);
OA_ASSERT_SIZE(ScriptKind, order_kind_bytes);
OA_ASSERT_OFFSET(ScriptKind, carried_before_handler, 0x0);
OA_ASSERT_OFFSET(ScriptKind, handler, 0x4);
OA_ASSERT_OFFSET(ScriptKind, carried_before_code, 0x8);
OA_ASSERT_OFFSET(ScriptKind, code, 0x10);
OA_ASSERT_OFFSET(ScriptKind, marks, 0x11);
OA_ASSERT_OFFSET(ScriptKind, name, 0x15);
OA_ASSERT_SIZE(SavedOrder, saved_order_bytes);
OA_ASSERT_OFFSET(SavedOrder, goal_code, 0x4);
OA_ASSERT_OFFSET(SavedOrder, kind, 0x8);
OA_ASSERT_OFFSET(SavedOrder, pieces, 0xa);
OA_ASSERT_OFFSET(SavedOrder, pos_x, 0x12);
OA_ASSERT_OFFSET(SavedOrder, tail_a, 0x4e);

/// An older name of the feature-animation record, kept so units that use it
/// compile; new code names features::FeatureAnimation.
using FeatureAnimGate = oa::kingdoms::sim::features::FeatureAnimation;

/// Caller-owned order slots, one used byte per slot.
///
/// Slot 0 is never handed out, so a stored 0 means there is no order. A new
/// order takes the first free slot after the last one handed out, wrapping
/// past the end; a destroyed order's slot is free again. A store with no free
/// slot ends the program and names the list "order".
///
/// Every live order sits in one unit's primary or flagged queue, except at
/// most two that a routine of this unit holds while it builds them. The owner
/// therefore gives one slot for each order its units may have queued, plus two.
struct OrderStore {
    KingdomsOrder* orders{};
    /// Nonzero for a slot that holds a live order; `capacity` bytes.
    uint8_t* in_use{};
    uint32_t capacity{};
    /// Slot handed out last, never a spare one.
    uint32_t cursor{};
    /// Slots at the end that are handed out only when all the others hold an
    /// order, as when a player queues thousands of them.
    uint32_t spare{};
    /// Free slots that only the orders units give themselves may take. The
    /// newest order from a player, a computer or a mission is refused instead.
    uint32_t kept{};
};

/// Caller-owned goal slots of goal_slot_bytes each, one used byte per slot.
///
/// A goal takes the first free slot after the last one handed out, wrapping
/// past the end, and gives it back when the goal is released. The token is the
/// slot plus one. An order holds at most one goal, so the owner gives one slot
/// for each slot of the order store. A store with no free slot ends the
/// program and names the list "goal".
struct GoalStore {
    /// Fixed goal tags in the live navigation store.
    static constexpr oa_ref32 rectangle = 4;
    static constexpr oa_ref32 circle = 5;
    static constexpr oa_ref32 ring = 6;

    /// Resolves a one-based goal token. An unoccupied slot ends the match.
    /// @param token active goal in this store
    /// @return start of the goal's packed storage
    [[nodiscard]] uint8_t* slot(oa_ref32 token) const noexcept;

    /// Stores a circle, ring or rectangle with its owning order.
    /// @param token allocated slot
    /// @param kind live goal tag
    /// @param order owning order slot
    /// @param goal navigation data
    template <class Goal>
    void put_fixed(oa_ref32 token, oa_ref32 kind, oa_ref32 order, Goal& goal) const noexcept {
        const map::FlyingGoal::Owner link{kind, order};
        static_assert(sizeof link == sizeof goal.carried);
        static_assert(sizeof goal <= goal_slot_bytes);
        std::memcpy(goal.carried, &link, sizeof link);
        std::memcpy(slot(token), &goal, sizeof goal);
    }

    /// Reads a packed goal or its owner by value.
    /// @param token active goal in this store
    /// @return a copy of the requested record
    template <class Goal>
    [[nodiscard]] Goal read(oa_ref32 token) const noexcept {
        static_assert(sizeof(Goal) <= goal_slot_bytes);
        Goal goal{};
        std::memcpy(&goal, slot(token), sizeof goal);
        return goal;
    }

    uint8_t* bytes{};
    /// Nonzero for a slot that holds a goal; `slot_count` bytes.
    uint8_t* in_use{};
    uint32_t slot_count{};
    /// Slot handed out last.
    uint32_t cursor{};
};

/// Calls this unit does not own. A null call ends the program and names it.
/// Each note says which value is the whole register and which is one byte.
struct OrderQueueHooks {
    void* context{};

    /// Seat word to the player record. The whole reference goes in. A null
    /// player ends the program: the queue reads the player's first word.
    KingdomsPlayer* (*player_from_ref)(void* context, oa_ref32 seat){};

    /// Definition reference to the definition record. The whole reference goes in.
    const KingdomsUnitDef* (*unit_definition)(void* context, oa_ref32 def){};

    /// Kind byte to its script record. The program passes the address of the
    /// kind byte and returns the record. A null record ends the program.
    const ScriptKind* (*script_at)(void* context, uint8_t kind){};

    /// Resolves the complete stored word, including the upper half after the unit slot.
    /// Returns the live unit or null. A zero slot also goes through this lookup.
    KingdomsUnit* (*saved_unit)(void* context, uint32_t word, oa::data::save_bank::Bank& saved){};

    /// Returns the registered name for a script index when transferring an order.
    const char* (*script_name)(void* context, uint8_t kind){};

    /// Script name to a kind byte. The program writes that byte through an out
    /// pointer and returns the pointer; 0 is a miss. This returns the byte.
    uint8_t (*kind_for_name)(void* context, const char* name){};

    /// Replaces the order's goal. The new goal is a whole token, and 0 detaches.
    /// Stores the token at the goal field. When the token is nonzero, the order's
    /// tail word is masked with 0xffffc8ff. The program also requires a bound
    /// unit and its motion before it does those stores. A goal this replaces is
    /// released by the binder, which gives its slot back with goal_store_release.
    void (*replace_goal)(void* context, KingdomsOrder& order, uint32_t goal){};

    /// Resolves the current navigator from a live motion. A missing navigator is zero.
    oa_ref32 (*navigator_of)(void* context, oa_ref32 motion){};

    /// Binds a goal on that navigator. A zero goal detaches the old one.
    void (*bind_goal)(void* context, oa_ref32 navigator, uint32_t goal){};

    /// The goal the unit is moving to. The unit's motion word names an object;
    /// that object's first word names a second object, and the result is the
    /// second object's second word. Compared whole with the order's goal token.
    /// 0 means the unit has no goal.
    uint32_t (*motion_goal)(void* context, const KingdomsUnit& unit){};

    /// Releases a goal through its own first method. `flag` is the whole
    /// argument; destroy passes 1. The order queue gives the slot back after.
    void (*release_goal)(void* context, uint32_t goal, int32_t flag){};

    /// Frees the piece held in the order's link word. The word is passed whole.
    void (*release_piece)(void* context, uint32_t piece){};

    /// Script handler. `handler` is the script's code token, passed whole.
    /// `code` is 2 when an order is destroyed. A zero token ends the program.
    void (*script_piece)(
        void* context, uint32_t handler, KingdomsUnit* bound, KingdomsOrder& order, int32_t code
    ){};

    /// Weapon-slot signal. `code` is the whole argument. Code 3 means all three
    /// slots, walked as 0, then 1, then 2.
    void (*signal_effect)(void* context, KingdomsUnit& unit, int32_t code){};

    /// Drops queued orders. `flag` is the whole second argument; the issuer
    /// passes 0. The unit is the queue owner.
    void (*drop_marked_orders)(void* context, KingdomsUnit& unit, int32_t flag){};

    /// Nonzero when the save already holds `key`. The result is the whole
    /// register; zero means the key is absent.
    int32_t (*key_exists)(void* context, void* section, const char* key){};

    /// Saved text for `key`, or null. The program asks only when the value's
    /// type is text, and it passes the result straight on.
    const char* (*read_string)(void* context, void* section, const char* key){};

    /// Stores `value` under `key`.
    void (*store_string)(void* context, void* section, const char* key, const char* value){};

    /// Type index for a unit name. The whole register is returned. The only
    /// caller in this unit keeps the low 16 bits.
    uint32_t (*type_from_name)(void* context, const char* name){};

    /// Opens `name` inside the section. The section object is the first argument.
    void (*open_section)(void* context, void* section, const char* name){};

    /// Seeks the section to `offset`.
    void (*seek_section)(void* context, void* section, int32_t offset){};

    /// Reads `size` bytes. Returns the count actually read, whole register.
    int32_t (*read_section)(void* context, void* section, void* dest, int32_t size){};

    /// Writes `size` bytes.
    void (*write_section)(void* context, void* section, const void* src, int32_t size){};

    /// Unit saved in the packed word. The low 16 bits are the target slot and
    /// the high 16 bits are the low half of the goal code. Returns the unit,
    /// or null. The whole register is the pointer.
    KingdomsUnit* (*unit_from_saved)(void* context, uint32_t packed, void* section){};

    /// Restores a goal of `code` into `storage` (a goal token) of `bytes` bytes.
    /// Returns the goal token to keep, or 0. Codes are 2 (0x36 bytes), 3 (0x2c),
    /// 4 (0x14), 5 (0x18) and 6 (0x18).
    uint32_t (*restore_goal)(
        void* context,
        int32_t code,
        uint32_t storage,
        uint32_t bytes,
        KingdomsOrder& order,
        void* section,
        const char* key
    ){};

    /// Goal code, the whole register from the goal's third call. 0 if no goal.
    int32_t (*goal_code)(void* context, uint32_t goal){};

    /// Writes the goal. The goal's second call receives the order, the section
    /// and the key.
    void (*save_goal)(
        void* context, uint32_t goal, KingdomsOrder& order, void* section, const char* key
    ){};

    /// Circle goal. `storage` is the 0x14-byte token. Returns the goal token.
    /// Arguments are the order, the position x, the position z, and the extra word.
    uint32_t (*make_circle)(
        void* context, uint32_t storage, KingdomsOrder& order, int32_t x, int32_t z, uint32_t extra
    ){};

    /// Ring goal. `storage` is the 0x18-byte token. Returns the goal token.
    uint32_t (*make_ring)(
        void* context,
        uint32_t storage,
        KingdomsOrder& order,
        int32_t x,
        int32_t z,
        uint32_t radius,
        uint32_t extra
    ){};

    /// Rectangle goal. `storage` is the 0x18-byte token. Returns the goal token.
    /// The two words are passed whole.
    uint32_t (*make_rect)(
        void* context, uint32_t storage, KingdomsOrder& order, uint32_t first, uint32_t second
    ){};

    /// Finds a script by name among the unit's scripts. The program calls it on
    /// the unit's script object. The whole register is the index.
    int32_t (*find_script)(void* context, KingdomsUnit& unit, const char* name){};

    /// Starts one of the unit's scripts. The program calls it on the unit's
    /// script object. The eight arguments after the unit are the index, then 0,
    /// 0, 2, the caller's word, the mobile flag, 0, 0. Each is a whole register.
    void (*start_script)(
        void* context,
        KingdomsUnit& unit,
        int32_t index,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d,
        int32_t e,
        int32_t f,
        int32_t g
    ){};

    /// Sends the unit token, script index, argument count and four words.
    /// Named events use zero arguments. StartBuilding takes the heading
    /// and mobile flag. Required for both calls.
    void (*send_script_call)(
        void* context,
        uint32_t unit,
        int32_t index,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d,
        int32_t e
    ){};

    /// Selected weapon slot of a builder. It takes no argument besides the unit
    /// and returns 0, 1 or 2 in the whole register.
    uint32_t (*weapon_slot)(void* context, KingdomsUnit& unit){};
};

/// Match, stores and calls for the order queue.
struct OrderQueueEnv {
    KingdomsGame* game{};
    /// Units parallel to the match array. Index 0 is the unit at `unit_array_begin`.
    KingdomsUnit* units{};
    uint32_t unit_count{};
    const KingdomsUnitDef* unit_defs{};
    OrderStore* orders{};
    GoalStore* goals{};
    /// Calls of the activity change the queue makes when an order is put in
    /// front of another. A null table ends the program when it is needed.
    const IssueOrderHooks* activity_hooks{};
    /// Calls, sight words and feature table of the order choice. A null table
    /// ends the program when it is needed.
    const OrderChoiceHooks* choice_hooks{};
    const OrderChoiceView* choice_view{};
    /// The interface's click mode byte; nonzero is the assist click.
    uint8_t assist_mode{};
    /// The seats' pictures of nearby units, the caller's gather buffer and
    /// draw state, and the calls of the nearby pick. Null tables end the
    /// program when they are needed.
    SeatPicture* const* seats{};
    NearbyUnitList* gathered{};
    uint32_t* random_state{};
    /// Zero rejects an uncovered target in the nearby pick.
    uint8_t block_when_clear{};
    const NearbyHooks* nearby_hooks{};
    OrderQueueHooks hooks{};
};

/// Resolves a unit's order slot in the match queue.
///
/// @param env match owning the order slots
/// @param slot order reference, zero for an empty queue
/// @return the order or null for an absent or out-of-range slot
[[nodiscard]] KingdomsOrder* order_from_slot(const OrderQueueEnv& env, uint32_t slot) noexcept;

/// Resolves an order's script through the match's registered labels.
///
/// @param env match owning the order queue
/// @param kind index into the sorted label table
/// @return the matching script, ending the program for an invalid index
[[nodiscard]] const ScriptKind& order_script_at(const OrderQueueEnv& env, uint8_t kind) noexcept;

/// Takes the next free nonzero slot, clears it and advances the queue's cursor.
///
/// @param store the match's order store: the slots and their usage bytes
/// @return the reserved order, or ends the program if the store is full
[[nodiscard]] KingdomsOrder& order_store_take(OrderStore* store) noexcept;

/// Takes a slot of the queue's own order store, as the call above does.
[[nodiscard]] KingdomsOrder& order_store_take(OrderQueueEnv& env) noexcept;

/// Whether another order may be queued. The slots the units need for the orders
/// they give themselves do not count.
/// @param store the match's order store
/// @return false when only the kept slots are free
[[nodiscard]] bool order_store_has_room(const OrderStore& store) noexcept;

/// Returns a slot after its order has been destroyed. A second release is an error.
///
/// @param env match owning the slot
/// @param order destroyed order in that store
void order_store_release(OrderQueueEnv& env, const KingdomsOrder& order) noexcept;

/// Gives a goal's slot back to the store.
///
/// @param store goal store
/// @param token goal token; a token outside the store, or a free slot, ends
///        the program naming the goal token
void goal_store_release(GoalStore& store, uint32_t token) noexcept;

/// Reports whether the plot's feature definition allows bit 0x40.
///
/// A null plot returns 0. A feature below 0xfffa uses that index when it is
/// below the definition count. A continuation (0xfffe) steps back by the plot's
/// back cell and uses that feature. The definition allows the plot when its
/// flag byte at 0x13c has bit 0x40. When the plot's mark byte has bit 8, the
/// animation at the plot's back word is consulted, and bit 0x10 of its allow
/// byte must be set. A missing animation does not reject the plot. The result
/// is 0 or 1.
///
/// @param plot plot under the query, or null
/// @param game match; the tile stride and the definition count are read
/// @param defs feature definitions, one record of 0x140 bytes each
/// @param anims feature-animation records
/// @return 1 when the definition allows the plot, otherwise 0
/// @quirk A continuation builds the definition pointer without checking the
///        definition count. The animation path does check that count.
int32_t feature_low_byte_mark(
    const oa::kingdoms::sim::map::MapPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const oa::kingdoms::sim::features::FeatureAnimation* anims
) noexcept;

/// Reports whether the plot's feature definition allows bit 0x1000.
///
/// The walk matches feature_low_byte_mark. The definition test is the whole flag
/// word masked with 0x1000, and the animation allow bit is 0x40.
///
/// @param plot plot under the query, or null
/// @param game match
/// @param defs feature definitions
/// @param anims feature-animation records
/// @return 1 when the definition allows the plot, otherwise 0
int32_t feature_wide_mark(
    const oa::kingdoms::sim::map::MapPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const oa::kingdoms::sim::features::FeatureAnimation* anims
) noexcept;

/// Reports whether the plot's feature definition allows bit 0x800.
///
/// The walk matches feature_low_byte_mark. The plot mark is the word at byte 12
/// masked with 0x800, the definition test is the flag word masked with 0x800,
/// and the animation allow bit is 0x20.
///
/// @param plot plot under the query, or null
/// @param game match
/// @param defs feature definitions
/// @param anims feature-animation records
/// @return 1 when the definition allows the plot, otherwise 0
int32_t feature_flight_mark(
    const oa::kingdoms::sim::map::MapPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const oa::kingdoms::sim::features::FeatureAnimation* anims
) noexcept;

/// Fills `order` from a kind and returns it.
///
/// The kind's script supplies the marks. Spans are stored, then the first is
/// exchanged with the fourth when the fourth is smaller, and the third with
/// the sixth on the same test. A null position stores three zeros and clears
/// mark bit 0x400. A missing unit, a unit that is not alive, or a unit whose
/// flags include 0x1000 clears mark bit 0x200. The callback link is kept only
/// when bit 0x200 remains set.
///
/// @param order slot to fill; its store slot is written into the self field
/// @param kind kind byte
/// @param link_unit unit for the callback list, or null
/// @param position three words, or null
/// @param count count field
/// @param extra extra field
/// @param limit limit field
/// @param span_a first span
/// @param span_b second span
/// @param span_c third span
/// @param span_d fourth span
/// @param span_e fifth span
/// @param span_f sixth span
/// @param env match, store and script call
/// @return `order`
/// @quirk The two span pairs are exchanged only when the later span is smaller.
KingdomsOrder& order_construct(
    KingdomsOrder& order,
    uint8_t kind,
    KingdomsUnit* link_unit,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t limit,
    int32_t span_a,
    int32_t span_b,
    int32_t span_c,
    int32_t span_d,
    int32_t span_e,
    int32_t span_f,
    OrderQueueEnv& env
) noexcept;

/// Releases an order's piece, script, building, goal and callback link.
///
/// A zero kind skips the piece, the script handler and the building clear.
/// The goal is released, and its slot given back, when the bound unit's motion
/// goal is missing or is a different token; a matching goal is detached
/// through the goal replacement. The order's own slot is not given back here:
/// the routines that destroy an order do that after.
/// Effect code 3 is sent when the bound unit is set and mark bit 0x8000 is clear.
///
/// @param order order to release
/// @param env calls and the unit table
void order_destroy(KingdomsOrder& order, OrderQueueEnv& env) noexcept;

/// Stores `kind` and rebuilds the marks from that kind's script.
///
/// The kept marks are the old marks masked with 0x600. The script marks are
/// masked with 0xfffff9ff and combined with those.
///
/// @param order order to update
/// @param kind new kind byte
/// @param env script call
void order_set_kind(KingdomsOrder& order, uint8_t kind, OrderQueueEnv& env) noexcept;

/// Inserts `order` into the unit's queue, in front of `before`.
///
/// A null `before` appends. Mark bit 0x20000 selects the flagged list. A seat
/// that is empty or whose status is neither 1 nor 2 destroys the order, as does
/// a zero kind or a live unit whose flags include 0x1000. When `before` is set,
/// the order's marks omit 0x20020, and the unit's activity has bit 0x10,
/// `before` advances one link. The following order's bit 0x2000 is copied onto
/// the inserted order. When the inserted marks' low byte omits 0x60, the
/// following order's state and pieces are cleared, and net_send_unit_activity
/// turns activity bit 8 off when the unit's script bit 0 or activity bit 8 is
/// set.
///
/// @param unit queue owner
/// @param order order to insert; null does nothing once the seat has been accepted
/// @param before order that will follow the new one, or null to append
/// @param env seat, store and activity call
void order_insert_in_queue(
    KingdomsUnit& unit, KingdomsOrder* order, KingdomsOrder* before, OrderQueueEnv& env
) noexcept;

/// Removes `order` from its list and destroys it.
///
/// Mark bit 0x20000 selects the flagged list. An order that is not in the list
/// is left alone. Bit 0x8000 is set when the order was not the primary head,
/// including when it was removed from the flagged list.
///
/// @param unit queue owner
/// @param order order to remove
/// @param env store and destroy calls
void order_unlink_and_destroy(
    KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env
) noexcept;

/// Moves `order` to the end of the primary list.
///
/// A null order or a zero kind returns. The walk starts at the primary head
/// and does not look at the flagged list.
///
/// @param unit queue owner
/// @param order order to move, or null
/// @param env order store
void order_move_to_queue_tail(
    KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env
) noexcept;

/// Ensures the primary queue holds a parked order, then sets bit 0x4000.
///
/// When no queued order has bit 0x4000 and `order`'s kind is nonzero, a new
/// order of that kind is built at the unit's position and appended. A new
/// order whose kind comes back as 0 is destroyed and bit 0x4000 is not set.
///
/// @param unit queue owner
/// @param order order that records the parked mark
/// @param env store and calls
void order_ensure_parked(KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env) noexcept;

/// Queues `order` at the head of the list its marks select.
///
/// A zero kind destroys the order. Bit 0x20000 selects the flagged list.
///
/// @param unit queue owner
/// @param order order to queue, or null
/// @param env store and calls
void order_queue_at_head(KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env) noexcept;

/// Appends `order`, or destroys it when its kind is 0.
///
/// @param unit queue owner
/// @param order order to append, or null
/// @param env store and calls
void order_queue_front_or_drop(
    KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env
) noexcept;

/// Inserts `order` after the first primary order that has bit 0x1000.
///
/// The found order loses that bit. When none has it, the order is appended.
/// A bad seat, a zero kind, or a live unit with flag 0x1000 destroys the order.
/// The order's own marks gain bit 0x1000.
///
/// @param unit queue owner
/// @param order order to insert, or null
/// @param env seat, store and calls
void order_queue_interrupt(KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env) noexcept;

/// Builds an order and queues it.
///
/// A zero kind returns before any allocation, and so does a store with no room
/// left for another queued order: the newest order is refused and the unit keeps
/// those it has. A zero rectangle stores zero
/// spans and a zero limit. A nonzero rectangle requires both span pointers.
/// When `drop_gate` is 0 and the new marks omit bit 0x40, marked orders are
/// dropped. Unless bit 0x20000 is set, primary orders with bit 0x2000 are
/// removed from the head. The marks then gain bit 1, or become the previous
/// marks combined with 0x800001 when the rectangle is set. A queue mode of 0
/// with marks that omit 0x20020 interrupts; otherwise the order is queued at
/// the head.
///
/// @param kind kind byte
/// @param drop_gate nonzero skips the marked-order drop
/// @param queue_unit unit whose queue receives the order
/// @param link_unit unit stored on the callback link
/// @param position three words, or null
/// @param count count field
/// @param extra extra field
/// @param queue_mode nonzero queues at the head
/// @param rectangle nonzero reads the two spans and sets mark bit 0x800000
/// @param span_from three words, required when `rectangle` is nonzero
/// @param span_to three words, required when `rectangle` is nonzero
/// @param env store and calls
void order_issue_built(
    uint8_t kind,
    int32_t drop_gate,
    KingdomsUnit& queue_unit,
    KingdomsUnit* link_unit,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t queue_mode,
    int32_t rectangle,
    const int32_t* span_from,
    const int32_t* span_to,
    OrderQueueEnv& env
) noexcept;

/// Clear the mark set by the construction script when its order ends.
/// @param[in,out] order order whose building mark is released
void sim_clear_building(KingdomsOrder& order) noexcept;

/// Adds the navigator's event bits to the owning order when present.
void sim_or_child_flag(KingdomsOrder* order, uint32_t bits) noexcept;

/// Return the target of a worker's first order.
/// @param env live orders and units
/// @param worker worker to inspect, or null
/// @return null for a missing worker, empty queue or order without a target
[[nodiscard]] KingdomsUnit*
sim_worker_target(const OrderQueueEnv& env, const KingdomsUnit* worker) noexcept;

/// Sends an existing goal to the bound unit's navigator when its order becomes active.
/// An order without a goal needs neither a bound unit nor motion.
void sim_notify_bound_object(const KingdomsOrder& order, const OrderQueueEnv& env) noexcept;

/// Changes the goal owned by the order and updates its bound unit's navigator.
/// A unit without motion leaves the order untouched. A previous goal is detached
/// before it is released. The navigator can change during either call.
void sim_replace_bound_object(KingdomsOrder& order, uint32_t goal, OrderQueueEnv& env) noexcept;

/// Attaches a circle goal, or detaches the goal when the unit can fly.
///
/// The fly test is trait bit 0x800 on the bound unit's definition. The circle
/// is 0x14 bytes, taken from the goal store.
///
/// @param order order whose bound unit supplies the definition
/// @param position three words; x and z are passed on
/// @param extra extra word for the circle
/// @param env definition and goal calls
void order_attach_circle(
    KingdomsOrder& order, const int32_t* position, uint32_t extra, OrderQueueEnv& env
) noexcept;

/// Attaches a ring goal, or detaches the goal when the unit can fly.
///
/// The ring is 0x18 bytes, taken from the goal store.
///
/// @param order order whose bound unit supplies the definition
/// @param position three words; x and z are passed on
/// @param radius ring radius
/// @param extra extra word
/// @param env definition and goal calls
void order_attach_ring(
    KingdomsOrder& order,
    const int32_t* position,
    uint32_t radius,
    uint32_t extra,
    OrderQueueEnv& env
) noexcept;

/// Attaches a rectangle goal, or detaches the goal when the unit can fly.
///
/// The rectangle is 0x18 bytes, taken from the goal store.
///
/// @param order order whose bound unit supplies the definition
/// @param first first rectangle word
/// @param second second rectangle word
/// @param env definition and goal calls
void order_attach_rect(
    KingdomsOrder& order, uint32_t first, uint32_t second, OrderQueueEnv& env
) noexcept;

/// Moves an order callback from its old target to a live unit.
/// @param[in,out] order callback and target reference
/// @param[in,out] target new target or null to remove the callback
/// @param[in,out] env match order and unit stores
void order_rebind_target(KingdomsOrder& order, KingdomsUnit* target, OrderQueueEnv& env) noexcept;

/// Starts and announces the builder script with its two arguments.
/// @param[in,out] unit builder
/// @param word heading delta for a mobile builder or zero for a building
/// @param mobile one for a mobile builder and zero for a building
/// @param[in,out] env match unit array and script calls
void start_building_script(
    KingdomsUnit& unit, uint16_t word, int32_t mobile, OrderQueueEnv& env
) noexcept;

/// Sets the building mark after starting StartBuilding.
///
/// The script index is looked up by that name among the unit's scripts, the
/// script is started, and the call is sent with the unit. The order's marks
/// gain bit 0x200000.
///
/// @param unit unit whose script starts
/// @param order order that records the building
/// @param word word passed to the start and the send
/// @param env script calls
void sim_script_start_building(
    KingdomsUnit& unit, KingdomsOrder& order, uint16_t word, OrderQueueEnv& env
) noexcept;

/// Saves a build type's unit name once, for a nonzero index in the table.
///
/// @param[in,out] section open saved-game account
/// @param type_index index in the match's definition table
/// @param env definition table and match
void sim_save_unit_type_name(
    oa::data::save_bank::Bank& section, uint16_t type_index, const OrderQueueEnv& env
) noexcept;

/// Resolves a build type by saved name, or by position if the key is missing.
///
/// @param[in,out] section open saved-game account
/// @param type_index saved definition number
/// @param env definition table and match
/// @return definition id for a name match, or zero on a miss
/// @quirk Numbering skips downloadable definitions but a numbered match returns
///        its table index minus one, including the skipped entries.
[[nodiscard]] uint16_t sim_lookup_unit_type_name(
    oa::data::save_bank::Bank& section, uint16_t type_index, const OrderQueueEnv& env
) noexcept;

/// Fills `order` from a saved build script and returns it.
///
/// A null section, a null name, a name longer than 31 bytes, a short read, a
/// missing name key, a kind of 0, or a saved unit that is not `unit` returns
/// the cleared order. The packed target word is resolved and linked. A nonzero
/// target slot whose link stays empty returns before the fields are copied.
/// MobileBuild, VTOL_MobileBuild and BuildingBuild replace the count with the
/// resolved type. Goal codes 2 through 6 restore a goal; code 0 clears it;
/// any other code clears it and the kind.
///
/// @param order order to fill
/// @param unit unit the save must name, or null when the saved slot is 0
/// @param section save section
/// @param name script name; longer than 31 bytes is rejected
/// @param env save calls and stores
/// @return `order`
/// @quirk The goal key is the name plus one letter g. A 31-byte name needs 33
///        bytes and the original buffer holds 32. This writes into 33 bytes.
KingdomsOrder& sim_parse_build_script(
    KingdomsOrder& order,
    KingdomsUnit* unit,
    oa::data::save_bank::Bank* section,
    const char* name,
    OrderQueueEnv& env
) noexcept;

/// Writes `order` into the save under `name`.
///
/// Returns 0 when the bound unit's slot differs from `unit`'s slot, or the
/// section or the name is null, or the name is longer than 31 bytes. Returns 1
/// after the record, the script name and any goal have been written. The three
/// build-script names also save the count as a unit type.
///
/// @param order order to write; a missing bound unit ends the program
/// @param unit unit whose slot must match the bound unit
/// @param[in,out] section open saved-game bank
/// @param name script name
/// @param env save calls
/// @return 1 when the save was written, otherwise 0
int32_t sim_lookup_build_script(
    KingdomsOrder& order,
    const KingdomsUnit& unit,
    oa::data::save_bank::Bank* section,
    const char* name,
    OrderQueueEnv& env
) noexcept;

/// Issues a pickup, or drops one that is already queued.
///
/// A zero kind returns 0. When `search` is nonzero, a queued order of the same
/// kind whose link matches `target` (or `target` is null) and whose x and z are
/// within 0x100000 of `position` is removed when `keep` is 0, and the call
/// returns 1. `keep` nonzero returns 0 instead of removing it. When `footprint`
/// is nonzero, a same-kind order whose footprint overlaps is removed when
/// `keep` is 0. The new order is then issued on `queue_unit`, linked to
/// `target`. GROUND_PICKUP and VTOL_PICKUP also issue Move_Seek_Pickup on the
/// target, linked back to `queue_unit`. The call returns 0 after issuing.
///
/// @param kind kind byte
/// @param search nonzero searches the queue before issuing
/// @param queue_mode passed on as the issue queue mode
/// @param queue_unit unit that receives the pickup
/// @param target linked unit, and the unit that receives the seek order
/// @param position three words, or null
/// @param type_index footprint definition of the new order, also the issue count
/// @param extra extra field
/// @param keep nonzero refuses a matching queued order instead of removing it
/// @param footprint nonzero also compares footprints
/// @param env store and calls
/// @return 1 when an existing order was removed, otherwise 0
int32_t sim_issue_pickup(
    uint8_t kind,
    int32_t search,
    int32_t queue_mode,
    KingdomsUnit& queue_unit,
    KingdomsUnit* target,
    const int32_t* position,
    int32_t type_index,
    int32_t extra,
    int32_t keep,
    int32_t footprint,
    OrderQueueEnv& env
) noexcept;

/// Queues the chosen order for `unit` against `other`.
///
/// sim_choose_order_script picks the kind with command 3 for the other unit,
/// and the maneuver with command 2 at the unit's own position. Returns 0 when the two units are the same, when no move flag is set and both
/// `engage` and `force` are 0, when no fire flag is set and `engage` is 0, or
/// when the chosen kind is 0. The maneuver path runs when `force` is nonzero,
/// or the move flags are exactly 0x10000 and `engage` is 0, and the unit has
/// motion. That path queues a mode-2 order first, then the chosen order with
/// the maneuver leash stored as the limit. Otherwise one order is queued.
/// Returns 1 when the chosen order is queued.
///
/// @param unit unit that is choosing
/// @param other the other unit
/// @param engage nonzero satisfies the move and fire gates
/// @param position optional position; a nonzero value selects the maneuver position
/// @param counted nonzero is stored as the chosen order's extra
/// @param force nonzero selects the maneuver path when the unit has motion
/// @param env store and the script choice
/// @return 1 when an order was queued, otherwise 0
int32_t sim_queue_chosen_order(
    KingdomsUnit& unit,
    KingdomsUnit& other,
    int32_t engage,
    const int32_t* position,
    int32_t counted,
    int32_t force,
    OrderQueueEnv& env
) noexcept;

/// Picks a nearby unit when the unit is armed and its fire order is 0x80000.
///
/// Any other flags return 0. Otherwise the selected weapon slot is asked for
/// and sim_pick_nearby_slot picks with that slot, without the weapon range.
///
/// @param unit armed unit
/// @param env weapon call and the nearby pick's tables
/// @return the picked unit's token, or 0 when the flags do not match or no
///         unit is picked
uint32_t order_pick_nearby_builder(KingdomsUnit& unit, OrderQueueEnv& env) noexcept;

/// Notifies the orders watching a departing unit and drops unchanged links.
/// @param[in,out] env match order store and unit window
/// @param[in,out] unit departing unit
/// @param notify activity dispatch for a live watcher
void sim_clear_unit_callbacks(
    OrderQueueEnv& env, KingdomsUnit& unit, void (*notify)(void*, oa_ref32, int32_t)
);

} // namespace oa::kingdoms::sim::orders
