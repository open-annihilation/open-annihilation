// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The piece on a unit's order queue: allocating it, stepping it, and dropping it.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Bytes in one order piece. Slot 0 of a store is never handed out, so a list
/// index of 0 means there is no piece.
inline constexpr std::size_t order_piece_bytes = 0x72;

/// Bytes in one order script. The handler pointer does not fit a host pointer,
/// so the script record published here is the part this unit reads.
inline constexpr std::size_t order_script_bytes = 0x19;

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

/// Piece mark. The low byte's bit 3. The gated value is returned when it is set.
inline constexpr uint32_t k_piece_gated = 0x8u;

/// Piece mark. Cleared by the piece-bit clear. Callers ignore the returned marks.
inline constexpr uint32_t k_piece_clear = 0x00200000u;

/// Piece mark. Set when a step result asks for the following piece.
inline constexpr uint32_t k_piece_follow = 0x00400000u;

/// Low bit of a piece gate. Sleep sets it.
inline constexpr uint32_t k_gate_sleep = 0x1u;

/// Low bit of the wake marks. Set when the sim tick reaches the wake.
inline constexpr uint32_t k_wake_reached = 0x1u;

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

/// Order codes that do not pass.
inline constexpr uint8_t k_order_code_hold = 5;
inline constexpr uint8_t k_order_code_build = 10;
inline constexpr uint8_t k_order_code_stop = 14;

/// Script-choice kinds. 8 asks for the order. 2 asks for the move.
inline constexpr uint32_t k_choose_order = 8;
inline constexpr uint32_t k_choose_move = 2;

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

#pragma pack(push, 1)

/// One order piece. Lists store the slot index, and 0 means the end.
struct OrderPiece {
    uint8_t carried_before_kind[4]{};
    uint8_t kind{};
    uint8_t step{};
    uint32_t gate{};
    uint32_t wake_tick{};
    uint32_t handler_arg{};
    uint8_t carried_after_arg[4]{};
    uint32_t gated_value{};
    uint8_t carried_before_anchor[0x14]{};
    uint16_t anchor_x{};
    uint16_t anchor_z{};
    uint8_t carried_after_anchor[4]{};
    uint8_t carried_before_parameter[0x18]{};
    uint32_t parameter{};
    int32_t amount{};
    uint8_t carried_after_amount[4]{};
    uint32_t marks{};
    uint8_t carried_after_marks[8]{};
    uint32_t next{};
    uint32_t wake_marks{};
    uint8_t carried_tail[4]{};
};

OA_ASSERT_SIZE(OrderPiece, order_piece_bytes);
OA_ASSERT_OFFSET(OrderPiece, kind, 0x4);
OA_ASSERT_OFFSET(OrderPiece, step, 0x5);
OA_ASSERT_OFFSET(OrderPiece, gate, 0x6);
OA_ASSERT_OFFSET(OrderPiece, wake_tick, 0xa);
OA_ASSERT_OFFSET(OrderPiece, handler_arg, 0xe);
OA_ASSERT_OFFSET(OrderPiece, gated_value, 0x16);
OA_ASSERT_OFFSET(OrderPiece, anchor_x, 0x2e);
OA_ASSERT_OFFSET(OrderPiece, anchor_z, 0x30);
OA_ASSERT_OFFSET(OrderPiece, parameter, 0x4e);
OA_ASSERT_OFFSET(OrderPiece, amount, 0x52);
OA_ASSERT_OFFSET(OrderPiece, marks, 0x5a);
OA_ASSERT_OFFSET(OrderPiece, next, 0x66);
OA_ASSERT_OFFSET(OrderPiece, wake_marks, 0x6a);

/// Script record. `code` is the standing-order id. `marks` bit 9 selects the
/// excluded unit, and bit 1 moves the target toward the unit. `marks` also
/// selects the flagged list when its flagged bit is set.
struct OrderScript {
    uint8_t carried_before_code[0x10]{};
    uint8_t code{};
    uint32_t marks{};
    uint8_t carried_name[4]{};
};

OA_ASSERT_SIZE(OrderScript, order_script_bytes);
OA_ASSERT_OFFSET(OrderScript, code, 0x10);
OA_ASSERT_OFFSET(OrderScript, marks, 0x11);

#pragma pack(pop)

/// Caller-owned piece slots. The program grows a heap and names no cap; the
/// caller bounds the store. The 100-step limit is a call cap, not a pool size.
/// Slot 0 is never allocated.
struct OrderPieceStore {
    OrderPiece* pieces{};
    uint8_t* used{};
    uint32_t capacity{};
};

/// Words passed to the piece constructor. Only the low byte of `kind` is stored.
/// This unit leaves both zero groups at zero.
struct OrderConstruct {
    uint32_t kind{};
    /// Command for an order piece, or the carrier reference for BECARRIED.
    uint32_t command_or_carrier{};
    const int32_t* position{};
    uint32_t parameter{};
    int32_t amount{};
    /// Sign-extended sight, zero-extended maneuver leash, or zero.
    uint32_t distance{};
    uint32_t first_zeros[3]{};
    uint32_t second_zeros[3]{};
};

/// Selected units for one self-destruct. The program grows a heap and names no
/// cap; the caller bounds the buffer.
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
    if (selected.count >= selected.capacity) {
        end_list_full("selected units");
    }
    selected.units[selected.count++] = unit;
}

/// Calls into the order queue, the script table, and the chat line.
///
/// An unset call ends the program and names the call. It does not skip.
struct OrderPieceHooks {
    void* context{};

    /// Script record for a kind byte. The program always returns a record.
    /// A null record ends the program naming this call.
    const OrderScript* (*script_by_kind)(void* context, uint8_t kind){};

    /// Script id for a name, or 0 when the name is absent. The low byte is the id.
    uint8_t (*script_id_by_name)(void* context, const char* name){};

    /// Runs the script's handler. The result is the value the handler returns.
    ///
    /// `argument` is the piece's handler argument. `mask` is the bits that woke
    /// the piece, or 0 when the flagged list is stepping. The call passes the
    /// argument, the piece, and the mask, and the handler consumes all three.
    int32_t (*run_handler)(
        void* context,
        const OrderScript& script,
        uint32_t argument,
        OrderPiece& piece,
        uint32_t mask
    ){};

    /// Builds a piece in `storage` and returns that same piece. A null return
    /// ends the program naming this call. The caller treats a zero kind byte as
    /// failure and destroys the piece.
    OrderPiece* (*construct_piece)(
        void* context, OrderPiece& storage, const OrderConstruct& words
    ){};

    /// Drops the piece's script and target. The caller then returns the slot.
    /// Does not unlink the piece.
    void (*destroy_piece)(void* context, OrderPiece& piece){};

    /// Queues the piece. A zero kind is the caller's failure path and is not
    /// passed here. The piece's marks choose the flagged or the primary list.
    void (*queue_piece)(void* context, KingdomsUnit& unit, OrderPiece& piece){};

    /// Unlinks the piece, sets the not-head mark when it was not the head, and
    /// destroys it. The list head is the following piece when the head was removed.
    void (*unlink_piece)(void* context, KingdomsUnit& unit, OrderPiece& piece){};

    /// Moves the piece to the tail of the primary list.
    void (*move_piece_to_tail)(void* context, KingdomsUnit& unit, OrderPiece& piece){};

    /// Issues a built piece. The words are the type, a one, the unit, two zeros,
    /// the parameter, the amount, and four zeros.
    void (*issue_built)(
        void* context,
        uint32_t type_word,
        uint32_t count,
        KingdomsUnit& unit,
        uint32_t zero_a,
        uint32_t zero_b,
        uint32_t parameter,
        int32_t amount,
        uint32_t zero_c,
        uint32_t zero_d,
        uint32_t zero_e,
        uint32_t zero_f
    ){};

    /// Chooses a script id. Returns 0 when none applies. `kind` is the order
    /// choice or the move choice. `position` is the unit position, or null.
    /// The last word is 0.
    uint8_t (*choose_script)(
        void* context,
        uint32_t kind,
        KingdomsUnit& unit,
        uint32_t command,
        const int32_t* position,
        uint32_t trailing
    ){};

    /// Definition named by a unit's def slot. A null definition ends the program
    /// naming this call, because the mission and the distances are read from it.
    const KingdomsUnitDef* (*definition)(void* context, oa_ref32 def){};

    /// Player named by a unit's seat slot. A null player ends the program naming
    /// this call, because the seat is dereferenced.
    const KingdomsPlayer* (*player_for_seat)(void* context, oa_ref32 seat){};

    /// Writes the selected units through selection_push.
    void (*fill_selected)(void* context, SelectedUnits& selected){};

    /// Issues a build or a move at `mouse`, which is the match mouse position.
    /// The other words are zero except `script_id`.
    void (*issue_build_or_move)(
        void* context,
        int32_t* mouse,
        uint32_t zero_a,
        uint32_t script_id,
        uint32_t zero_b,
        uint32_t zero_c,
        uint32_t zero_d,
        uint32_t zero_e
    ){};

    /// Text looked up by key. The returned pointer is posted. One argument.
    const char* (*lookup_text)(void* context, const char* key){};

    /// Posts one line. `kind` is the posted-line kind, `zero` is 0, and `seat`
    /// is the local seat byte.
    void (*post_text)(
        void* context, const char* text, uint32_t kind, uint32_t zero, uint8_t seat
    ){};
};

/// Match, piece store, generator state, and calls for one order step.
///
/// The match record does not carry the generator state yet. The caller passes
/// the state the tick owns. A sleep with no state ends the program naming
/// `draw_state`.
struct OrderPieceEnv {
    KingdomsGame* game{};
    OrderPieceStore* store{};
    uint32_t* draw_state{};
    OrderPieceHooks hooks{};
};

/// Clears the piece-clear mark when it is set.
///
/// The first argument is not read. The returned marks are what remains; callers
/// do not read them.
///
/// @param piece piece whose marks are tested
/// @return the marks after the clear
uint32_t sim_clear_piece_bit(uint32_t /*ignored*/, OrderPiece& piece) noexcept;

/// Marks of the primary piece, or 0 when the unit or that piece is absent.
///
/// @param unit unit, or null
/// @param store slots the unit's list indexes
/// @return the primary piece's marks, or 0
[[nodiscard]] uint32_t
sim_current_piece_flags(const KingdomsUnit* unit, const OrderPieceStore& store) noexcept;

/// Gated value of the primary piece when its marks' low byte has the gated bit.
///
/// @param unit unit, or null
/// @param store slots the unit's list indexes
/// @return the gated value, or 0 when the bit is clear or there is no piece
[[nodiscard]] uint32_t
sim_piece_value_if_bit(const KingdomsUnit* unit, const OrderPieceStore& store) noexcept;

/// ORs the sleep bit into the gate and stores the sim tick plus `delay` as the wake.
///
/// The gate is a dword. The wake is a dword. The sum wraps at 32 bits.
///
/// @param piece piece to put to sleep
/// @param delay ticks added to the sim tick
/// @param game match whose sim tick is read
void sim_sleep_piece(OrderPiece& piece, uint32_t delay, const KingdomsGame& game) noexcept;

/// Whether an order code may run. Only the low byte is compared.
///
/// @param code order code; codes 5, 10, and 14 do not pass
/// @return 0 when the code does not pass, and 1 otherwise
[[nodiscard]] uint32_t sim_order_code_passes(uint32_t code) noexcept;

/// First piece of `type_word`'s low byte on the list the script record selects.
///
/// @param unit unit whose lists are walked
/// @param type_word kind in the low byte
/// @param env script table and piece store
/// @return the piece, or null when none matches
[[nodiscard]] OrderPiece*
sim_find_piece(KingdomsUnit& unit, uint32_t type_word, const OrderPieceEnv& env);

/// Drops primary pieces. A zero flag keeps a piece whose marks' low byte has the
/// keep bit, and a piece that was not the original head gains the not-head mark.
/// A nonzero flag also unlinks the flagged list until its head is gone.
///
/// @param unit unit whose lists are walked
/// @param flag zero keeps marked pieces; any other value also clears the flagged list
/// @param env piece store and the destroy and unlink calls
void sim_drop_order_pieces(KingdomsUnit& unit, uint32_t flag, OrderPieceEnv& env);

/// Adds `amount` to the last matching piece, or removes pieces for a negative amount.
///
/// A positive amount adds to the last piece of that kind whose parameter matches,
/// and a sum past the cap is stored as the cap. The add wraps at 32 bits, and a
/// wrapped sum that is still at or under the cap is kept. A piece already at the
/// cap is left alone. A different parameter, or no piece, issues a new one.
/// A negative amount takes from the last piece of that kind and parameter. A
/// piece whose amount is already negative is removed and the request continues.
/// A request at or below the force amount, or a stored amount already at the cap,
/// removes every remaining match.
///
/// @param unit unit whose list is walked
/// @param type_word kind in the low byte; a zero byte returns without a call
/// @param parameter parameter the existing piece must hold
/// @param amount signed change; zero returns without a call
/// @param env script table, store, and the issue and unlink calls
void sim_adjust_piece_count(
    KingdomsUnit& unit, uint32_t type_word, uint32_t parameter, int32_t amount, OrderPieceEnv& env
);

/// Queues the chosen order. Returns 1 when a piece is queued, and 0 otherwise.
///
/// The order script is chosen first. A zero id returns 0. With no move-order
/// bits and a zero extra, a move piece is queued at the unit position and then
/// the order, whose distance is the sign-extended sight. With the maneuver
/// move-order and a motion reference, the distance is the zero-extended maneuver
/// leash. With the script move-order, only the order is queued. That path still
/// copies the high half of the unit position into the piece. Any other
/// move-order, a zero motion on the maneuver path, or a nonzero extra returns 0.
///
/// @param unit unit that receives the piece
/// @param command command word stored on the order piece
/// @param extra nonzero returns 0 after the first choice
/// @param env choices, store, and the construct and queue calls
/// @return 1 when the order piece was queued, otherwise 0
[[nodiscard]] uint32_t
sim_queue_chosen_script(KingdomsUnit& unit, uint32_t command, uint32_t extra, OrderPieceEnv& env);

/// Drops the unit's pieces and queues BECARRIED when it has a carrier.
///
/// A zero carrier returns before the drop. The keep bit is honored. The new
/// piece's second word is the carrier reference.
///
/// @param unit unit that may be carried
/// @param env store and the script, construct, and queue calls
void sim_queue_becarried(KingdomsUnit& unit, OrderPieceEnv& env);

/// Queues a piece of the given kind and sets the typed mark.
///
/// A zero low byte returns without allocating. The other constructor words are zero.
///
/// @param unit unit that receives the piece
/// @param type_word kind in the low byte; the full word is passed to the constructor
/// @param env store and the construct and queue calls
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
/// the match mouse and the engaged line is posted to the local seat. The first
/// argument is not read.
///
/// @param selected buffer the fill call appends to; the count is cleared first
/// @param env match, store, and calls
void sim_order_self_destruct(uint32_t /*ignored*/, SelectedUnits& selected, OrderPieceEnv& env);

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> order_pieces_not_implemented{};

} // namespace oa::kingdoms::sim::orders
