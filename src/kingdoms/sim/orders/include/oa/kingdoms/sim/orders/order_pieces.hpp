// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The piece on a unit's order queue: allocating it, stepping it, and dropping it.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Earlier names still used by units that share these records.
using OrderPiece = KingdomsOrder;
using OrderScript = ScriptKind;

/// Bit 12 of KingdomsUnit::flags. While it is set, the order is not stepped.
/// The unit record does not name this bit yet.
inline constexpr uint32_t k_unit_orders_held = 0x00001000u;

/// Move-order value that queues a maneuver before the chosen script.
inline constexpr uint32_t k_move_order_maneuver = 0x00010000u;

/// Move-order value that queues the chosen script without a maneuver piece.
inline constexpr uint32_t k_move_order_script = 0x00020000u;

/// Script-record mark. Set when the piece list is the unit's flagged list.
inline constexpr uint32_t k_script_flagged_list = 0x00020000u;

/// Piece mark. A drop with a zero flag keeps a piece whose low byte has this.
inline constexpr uint32_t k_piece_keep = 0x4u;

/// Piece mark. Set when a dropped piece was not the original primary head.
inline constexpr uint32_t k_piece_not_head = 0x8000u;

/// Piece mark. Set when a piece is queued from a type byte.
inline constexpr uint32_t k_piece_typed = 0x2000u;

/// Piece mark. The low byte's bit 3. The target is returned when it is set.
inline constexpr uint32_t k_piece_gated = 0x8u;

/// Piece mark. Cleared by the piece-bit clear. Callers ignore the returned marks.
inline constexpr uint32_t k_piece_clear = 0x00200000u;

/// Piece mark. Set when a step result asks for the following piece.
inline constexpr uint32_t k_piece_follow = 0x00400000u;

/// Low bit of a piece gate. Sleep sets it.
inline constexpr uint32_t k_gate_sleep = 0x1u;

/// Wake tick stored once the sim tick has reached the previous wake.
inline constexpr uint32_t k_wake_passed = 0xffffffffu;

/// Largest piece amount. A larger sum is stored as this value.
inline constexpr int32_t k_amount_cap = 10000000;

/// Negative amount at or below this removes every matching piece.
inline constexpr int32_t k_amount_force = -10000000;

/// Handler calls one primary step will make. The next call drops the queue.
inline constexpr int32_t k_step_limit = 100;

/// Draw bound for a sleep, then the added ticks.
inline constexpr uint32_t k_sleep_span = 30;
inline constexpr uint32_t k_sleep_add = 15;

/// Seat status values that may receive a mission when the queue is empty.
inline constexpr uint8_t k_seat_status_active = 1;
inline constexpr uint8_t k_seat_status_allied = 2;

/// Command codes for helping a unit and moving to a point.
inline constexpr uint32_t k_help_command = 8;
inline constexpr uint32_t k_move_command = 2;

/// Kind byte of a posted self-destruct line.
inline constexpr uint32_t k_posted_line_kind = 1;

/// Handler results. The two steppers do not treat a result the same way.
inline constexpr int32_t k_result_reset = 0;
inline constexpr int32_t k_result_advance = 1;
inline constexpr int32_t k_result_again = 2;
inline constexpr int32_t k_result_sleep = 3;
inline constexpr int32_t k_result_repeat = 4;
inline constexpr int32_t k_result_unlink = 5;
inline constexpr int32_t k_result_shift = 6;
inline constexpr int32_t k_result_clear = 7;
inline constexpr int32_t k_result_remove = 8;
inline constexpr int32_t k_result_follow = 9;

/// Budget 120,003 slots for the match. Ten seats at the highest unit modulus
/// share the pool. Use the match runtime's reserve of four orders per unit, allowing two
/// pieces per command (move then help), two under construction and slot
/// zero for null. A unit can use more than its share. The game allocates
/// each piece on the heap without a queue limit and can keep going when
/// the engine ends the program on a full store.
inline constexpr uint32_t order_piece_slots =
    OA_KINGDOMS_PLAYER_COUNT * OA_KINGDOMS_UNIT_MODULUS_MAX * 4 * 2 + 2 + 1;

/// Slots and allocation bytes supplied by the match. Capacity includes slot
/// zero. A smaller store can be supplied for a smaller match.
using OrderPieceStore = OrderStore;

/// One seat can select at most its own units. The game's selection grows
/// on the heap. At capacity the engine ends where that list could grow.
inline constexpr uint32_t selected_unit_slots = OA_KINGDOMS_UNIT_MODULUS_MAX;

/// Selection scratch space, one pointer per unit of the local seat.
struct SelectedUnits {
    KingdomsUnit** units{};
    uint32_t capacity{};
    uint32_t count{};
};

/// Ends the program because `name` cannot take another entry.
[[noreturn]] inline void end_list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

/// Appends one selected unit. A full buffer ends the program naming the list.
inline void selection_push(SelectedUnits& selected, KingdomsUnit* unit) noexcept {
    if (selected.units == nullptr) {
        std::fputs("missing selected unit array\n", stderr);
        std::abort();
    }
    if (selected.count >= selected.capacity || selected.count >= selected_unit_slots) {
        end_list_full("selected units");
    }
    selected.units[selected.count++] = unit;
}

/// Calls into the script table, unit tables, selection and chat.
///
/// An unset call ends the program and names the call. It does not skip.
struct OrderPieceHooks {
    void* context{};

    /// Script record for a kind byte. The program always returns a record.
    /// A null record ends the program naming this call.
    const ScriptKind* (*script_by_kind)(void* context, uint8_t kind){};

    /// Script id for a name, or 0 when the name is absent. The low byte is the id.
    uint8_t (*script_id_by_name)(void* context, const char* name){};

    /// Runs the script's handler. The result is the value the handler returns.
    ///
    /// `argument` is the piece's handler argument. `mask` is the bits that woke
    /// the piece, or 0 when the flagged list is stepping. The call passes the
    /// argument, the piece, and the mask, and the handler consumes all three.
    int32_t (*run_handler)(
        void* context,
        const ScriptKind& script,
        uint32_t argument,
        KingdomsOrder& piece,
        uint32_t mask
    ){};

    /// Resolves a nonzero carrier slot in the match's unit table.
    /// A missing unit ends the program.
    KingdomsUnit* (*unit_for_ref)(void* context, oa_ref32 carrier){};

    /// Definition named by a unit's def slot. A null definition ends the program
    /// naming this call, because the mission and the distances are read from it.
    const KingdomsUnitDef* (*definition)(void* context, oa_ref32 def){};

    /// Player named by a unit's seat slot. A null player ends the program naming
    /// this call, because the seat is dereferenced.
    const KingdomsPlayer* (*player_for_seat)(void* context, oa_ref32 seat){};

    /// Reports each selected unit to append(output, unit) in list order.
    /// The output and callback are valid only during this call.
    using AppendSelected = void (*)(void* output, KingdomsUnit* unit);
    void (*fill_selected)(void* context, void* output, AppendSelected append){};

    /// Text looked up by key. The returned pointer is posted. One argument.
    const char* (*lookup_text)(void* context, const char* key){};

    /// Posts a line to the message ring. The low byte of kind selects the
    /// channel, the low word of code identifies a unit and seat is the sender.
    void (*post_text)(
        void* context, const char* text, uint32_t kind, uint32_t code, uint8_t seat
    ){};
};

/// Posts a message about a live unit belonging to the local player.
/// @param game current match and local seat
/// @param unit unit reporting the event
/// @param key message label to look up
/// @param chat_level zero to turn off unit chatter
/// @param hooks label lookup and message ring
void sim_send_local_unit_chat(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    const char* key,
    uint8_t chat_level,
    const OrderPieceHooks& hooks
);

/// Match, piece store, generator state, and calls for one order step.
///
/// The match record does not carry the generator state yet. The caller passes
/// the state the tick owns. A sleep with no state ends the program naming
/// `draw_state`.
struct OrderPieceEnv {
    /// The match owns a single order pool, cursor and usage table for both lists.
    OrderQueueEnv* queue{};
    uint32_t* draw_state{};
    OrderPieceHooks hooks{};
    /// Choice inputs for the help and move commands.
    OrderChoiceHooks choice{};
    OrderChoiceView view{};
    uint8_t assist_mode{};
    /// Match tables, work lists and second generator used when issuing SELFDESTRUCT.
    /// The issue hooks and tables use this same queue and its nodes.
    const IssueTables* issue_tables{};
    const IssueOrderHooks* issue_hooks{};
    UnitList* collected{};
    UnitList* local_units{};
    uint32_t* crt_seed{};
};

/// Clears the piece-clear mark when it is set.
///
/// The first argument is not read. The returned marks are what remains; callers
/// do not read them.
///
/// @param piece piece whose marks are tested
/// @return the marks after the clear
uint32_t sim_clear_piece_bit(uint32_t /*ignored*/, KingdomsOrder& piece) noexcept;

/// Returns the marks of the primary piece, or 0 when the unit or that piece is absent.
///
/// @param unit unit, or null
/// @param store slots the unit's list indexes
/// @return the primary piece's marks, or 0
[[nodiscard]] uint32_t
sim_current_piece_flags(const KingdomsUnit* unit, const OrderPieceStore& store) noexcept;

/// Returns the target of the primary piece when its marks' low byte has the gated bit.
///
/// @param unit unit, or null
/// @param store slots the unit's list indexes
/// @return the target, or 0 when the bit is clear or there is no piece
[[nodiscard]] uint32_t
sim_piece_value_if_bit(const KingdomsUnit* unit, const OrderPieceStore& store) noexcept;

/// ORs the sleep bit into the gate and stores the sim tick plus `delay` as the wake.
///
/// The gate is a dword. The wake is a dword. The sum wraps at 32 bits.
///
/// @param piece piece to put to sleep
/// @param delay ticks added to the sim tick
/// @param game match whose sim tick is read
void sim_sleep_piece(KingdomsOrder& piece, uint32_t delay, const KingdomsGame& game) noexcept;

/// Checks whether an order code may run. Only the low byte is compared.
///
/// @param code order code; codes 5, 10, and 14 do not pass
/// @return 0 when the code does not pass, and 1 otherwise
[[nodiscard]] uint32_t sim_order_code_passes(uint32_t code) noexcept;

/// Finds the first piece of `type_word`'s low byte on the list the script record selects.
///
/// @param unit unit whose lists are walked
/// @param type_word kind in the low byte
/// @param env script table and piece store
/// @return the piece, or null when none matches
[[nodiscard]] KingdomsOrder*
sim_find_piece(KingdomsUnit& unit, uint32_t type_word, const OrderPieceEnv& env);

/// Returns the count a unit that is to destroy itself has left.
///
/// @param unit the unit
/// @param definition the unit's definition
/// @param env the order lists and the script lookup
/// @return the steps left with the one running; 0 without the order
[[nodiscard]] int32_t self_destruct_count(
    KingdomsUnit& unit, const KingdomsUnitDef& definition, const OrderPieceEnv& env
);

/// Drops primary pieces. A zero flag keeps a piece whose marks' low byte has the
/// keep bit, and a piece that was not the original head gains the not-head mark.
/// A nonzero flag also unlinks the flagged list until its head is gone.
///
/// @param unit unit whose lists are walked
/// @param flag zero keeps marked pieces; any other value also clears the flagged list
/// @param env match queue and its order store
void sim_drop_order_pieces(KingdomsUnit& unit, uint32_t flag, OrderPieceEnv& env);

/// Adds `amount` to the last matching piece, or removes pieces for a negative amount.
///
/// A positive change checks the last piece of that kind. A piece already
/// at the cap suppresses the request even if its parameter differs. Otherwise
/// a missing piece or a different parameter issues a new order. A matching
/// piece adds the change with 32-bit wrap, then clamps sums above the cap.
/// A negative amount takes from the last piece of that kind and parameter. A
/// piece whose amount is already negative is removed and the request continues.
/// A request at or below the force amount, or a stored amount already at the cap,
/// removes every remaining match.
///
/// @param unit unit whose list is walked
/// @param type_word kind in the low byte; a zero byte returns without a call
/// @param parameter parameter the existing piece must hold
/// @param amount signed change; zero returns without a call
/// @param env script table and match queue
void sim_adjust_piece_count(
    KingdomsUnit& unit, uint32_t type_word, uint32_t parameter, int32_t amount, OrderPieceEnv& env
);

/// Submits the chosen order. A seat can reject it after construction.
///
/// The order script is chosen first. A zero id returns 0. With no move-order
/// bits and a zero extra, a move piece is queued at the unit position and then
/// the order, whose distance is the sign-extended sight. With the maneuver
/// move-order and a motion reference, the distance is the zero-extended maneuver
/// leash. With the script move-order, only the order is queued. The two-piece paths
/// copy the high words of x and z to the order. The order alone keeps
/// the coordinates set during construction. Any other
/// move-order, a zero motion on the maneuver path, or a nonzero extra returns 0.
///
/// @param unit unit that receives the piece
/// @param target unit to help, or null when no unit is targeted
/// @param extra nonzero returns 0 after the first choice
/// @param env choices and match queue
/// @return 1 when the constructed order was submitted to the queue, otherwise 0
[[nodiscard]] uint32_t sim_queue_chosen_script(
    KingdomsUnit& unit, KingdomsUnit* target, uint32_t extra, OrderPieceEnv& env
);

/// Drops the unit's pieces and queues BECARRIED when it has a carrier.
///
/// A zero carrier returns before the drop. The keep bit is honored. The new
/// piece's second word is the carrier reference.
///
/// @param unit unit that may be carried
/// @param env script table and match queue
void sim_queue_becarried(KingdomsUnit& unit, OrderPieceEnv& env);

/// Queues a piece of the given kind and sets the typed mark.
///
/// A zero low byte returns without allocating. The other constructor words are zero.
///
/// @param unit unit that receives the piece
/// @param type_word kind in the low byte; the constructor receives this byte
/// @param env match queue
void sim_queue_typed_piece(KingdomsUnit& unit, uint32_t type_word, OrderPieceEnv& env);

/// Steps the primary piece while the unit is alive and its orders are not held.
///
/// A sleeping piece whose wake is still ahead returns. Otherwise the gate bits
/// that are also set on the wake marks or the unit's dirty bits are cleared from
/// both, the gate is cleared, and the handler runs. One hundred handler calls
/// are allowed. The next one drops every piece. Result 9 sets the follow mark
/// and, when the piece is the tail, resets its step and sleeps. An empty list
/// queues the definition's mission when the seat is occupied and its status is
/// active or allied.
///
/// @param unit unit being stepped
/// @param env match, store, generator state, and calls
void sim_step_order(KingdomsUnit& unit, OrderPieceEnv& env);

/// Steps the flagged list. A sleeping piece is skipped until its wake.
///
/// Results 6 and 7 unlink the piece and return. There is no call cap: a handler
/// that keeps returning 0, 1, 2, or 4 is called again on the head and does not
/// return to the caller. After any other handled result the walk starts again
/// at the head.
///
/// @param unit unit whose flagged list is walked
/// @param env match, store, generator state, and calls
void sim_step_queued_pieces(KingdomsUnit& unit, OrderPieceEnv& env);

/// Unlinks SELFDESTRUCT on the selected units, or posts that it is engaged.
///
/// An empty selection returns. When any selected unit has the piece, those
/// pieces are unlinked and nothing is posted. Otherwise the order is issued at
/// the match mouse with its current modifiers. The engaged line goes to the local seat. The first
/// argument is not read.
///
/// @param selected buffer the fill call appends to; the count is cleared first
/// @param env match, store, and calls
void sim_order_self_destruct(uint32_t /*ignored*/, SelectedUnits& selected, OrderPieceEnv& env);

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> order_pieces_not_implemented{};

} // namespace oa::kingdoms::sim::orders
