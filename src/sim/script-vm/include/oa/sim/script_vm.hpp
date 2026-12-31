// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "oa/sim/script_state.hpp"

namespace oa::sim::script_vm {

namespace opcode {
inline constexpr uint32_t sleep = 0x10013000U;
inline constexpr uint32_t move = 0x10001000U;
inline constexpr uint32_t turn = 0x10002000U;
inline constexpr uint32_t spin = 0x10003000U;
inline constexpr uint32_t stop_spin = 0x10004000U;
inline constexpr uint32_t show = 0x10005000U;
inline constexpr uint32_t hide = 0x10006000U;
inline constexpr uint32_t cache = 0x10007000U;
inline constexpr uint32_t dont_cache = 0x10008000U;
inline constexpr uint32_t move_now = 0x1000b000U;
inline constexpr uint32_t turn_now = 0x1000c000U;
inline constexpr uint32_t shade = 0x1000d000U;
inline constexpr uint32_t dont_shade = 0x1000e000U;
inline constexpr uint32_t emit_sfx = 0x1000f000U;
inline constexpr uint32_t wait_turn = 0x10011000U;
inline constexpr uint32_t wait_move = 0x10012000U;
inline constexpr uint32_t push_constant = 0x10021001U;
inline constexpr uint32_t push_local = 0x10021002U;
inline constexpr uint32_t push_static = 0x10021004U;
inline constexpr uint32_t stack_alloc = 0x10022000U;
inline constexpr uint32_t pop_local = 0x10023002U;
inline constexpr uint32_t pop_static = 0x10023004U;
inline constexpr uint32_t pop_stack = 0x10024000U;
inline constexpr uint32_t add = 0x10031000U;
inline constexpr uint32_t subtract = 0x10032000U;
inline constexpr uint32_t multiply = 0x10033000U;
inline constexpr uint32_t divide = 0x10034000U;
inline constexpr uint32_t bit_and = 0x10035000U;
inline constexpr uint32_t bit_or = 0x10036000U;
inline constexpr uint32_t bit_xor = 0x10037000U;
inline constexpr uint32_t bit_not = 0x10038000U;
inline constexpr uint32_t random = 0x10041000U;
inline constexpr uint32_t less = 0x10051000U;
inline constexpr uint32_t less_equal = 0x10052000U;
inline constexpr uint32_t greater = 0x10053000U;
inline constexpr uint32_t greater_equal = 0x10054000U;
inline constexpr uint32_t equal = 0x10055000U;
inline constexpr uint32_t not_equal = 0x10056000U;
inline constexpr uint32_t logical_and = 0x10057000U;
inline constexpr uint32_t logical_or = 0x10058000U;
inline constexpr uint32_t logical_xor = 0x10059000U;
inline constexpr uint32_t logical_not = 0x1005a000U;
inline constexpr uint32_t discard_call = 0x10063000U;
inline constexpr uint32_t start_script = 0x10061000U;
inline constexpr uint32_t call_script = 0x10062000U;
inline constexpr uint32_t jump = 0x10064000U;
inline constexpr uint32_t return_ = 0x10065000U;
inline constexpr uint32_t jump_if_false = 0x10066000U;
inline constexpr uint32_t signal = 0x10067000U;
inline constexpr uint32_t set_signal_mask = 0x10068000U;
inline constexpr uint32_t explode = 0x10071000U;
inline constexpr uint32_t get_unit_value = 0x10042000U;
inline constexpr uint32_t get = 0x10043000U;
inline constexpr uint32_t set_unit_value = 0x10082000U;
inline constexpr uint32_t attach_unit = 0x10083000U;
inline constexpr uint32_t drop_unit = 0x10084000U;
// A piece instruction the game ignores: an inline piece and two popped values.
inline constexpr uint32_t ignored_piece_op = 0x10009000U;
inline constexpr uint32_t dont_shadow = 0x1000a000U;
inline constexpr uint32_t is_carrying_unit = 0x10044000U;
inline constexpr uint32_t carrier_unit_id = 0x10045000U;
} // namespace opcode

inline constexpr std::size_t context_count = 8;
// Child word of a CALL_SCRIPT that found no free context; no RETURN or SIGNAL
// wakes a caller waiting on it.
inline constexpr std::size_t no_child_context = 0xffffffffU;
// Stack and local slots the game's context record holds, and the slots a
// saved state keeps of each context.
inline constexpr std::size_t stack_capacity = 32;
inline constexpr std::size_t piece_axis_count = 3;

namespace limit {
inline constexpr std::size_t code_words = 1U << 20;
inline constexpr std::size_t scripts = 1U << 16;
inline constexpr std::size_t statics = 1U << 16;
inline constexpr std::size_t pieces = 4096;
// Slots a context's stack may hold. 3.1c's PUSH never checks its 32-slot
// record: a deeper expression writes over the contexts after it and runs on.
// Devolution's beacon tests a unit's type with a chain of 75 comparisons
// whose partial results all wait on the stack, 78 slots deep. A VM gives
// each context the slots its program's deepest script needs (Vm::stack_slots),
// the record's 32 at least and this many at most; a save keeps the first 32.
inline constexpr std::size_t stack_slots = 4096;
// Instructions one unit's contexts may run in one tick before the tick stops
// with instruction_limit. 3.1c has no such bound: a script may walk every unit
// slot without sleeping, and one that loops forever never returns. The bound
// lets a script visit all 65536 slots with a few hundred instructions each
// and still stops one that never sleeps.
inline constexpr std::size_t instructions_per_tick = std::size_t{1} << 24;
// Script faults one VM notes (Vm::script_faults); a faulty piece instruction
// past these runs as the others do, and a script that ends past these ends
// as the others do, unnoted.
inline constexpr std::size_t script_faults = 4;
} // namespace limit

namespace unit {
inline constexpr int32_t milliseconds_per_second = 1000;
inline constexpr uint32_t angle_units_per_revolution = 0x10000U;
inline constexpr uint32_t angle_mask = angle_units_per_revolution - 1U;
inline constexpr uint32_t continuous_spin_target = 0xffffffffU;
} // namespace unit

/// What a caller-supplied opcode does. The word it replaces is the caller's.
enum class OpcodeEffect : uint8_t {
    none = 0,
    /// Inline piece, pops nothing, asks the piece-flag hook to set the shadow bit.
    set_shadow,
    /// Inline piece, pops nothing, asks the piece-flag hook to clear the shadow bit.
    clear_shadow,
    /// Pops two values and pushes the left shifted by the right, masked to five bits.
    shift_left,
    /// Pops two values and pushes the arithmetic right shift of the left by the right.
    shift_right,
    /// Pops two values and pushes the signed remainder. A zero divisor and
    /// the overflow case are refused, as signed division is.
    signed_remainder,
    /// Inline string index, pops a volume and pushes the hook's result.
    play_sound,
    /// Inline string index and argument count, pops that many values and
    /// pushes the hook's result. The first pushed value is argument 0.
    mission_command,
    /// Inline piece and string index. Pops and pushes nothing.
    piece_and_string,
    /// Inline piece. The hook is called and its result is not pushed.
    piece_query,
};

/// One opcode word a game runs as OpcodeEffect instead of the built-in case.
///
/// A word of zero is unused. The first matching binding wins. A binding
/// replaces the built-in case for that word, including the stack effect
/// measured when the program is prepared.
struct OpcodeBinding {
    uint32_t word = 0;
    OpcodeEffect effect = OpcodeEffect::none;
};

/// Bindings one program or one machine holds. The capacity is not a list of words.
inline constexpr std::size_t opcode_binding_limit = 8;

/// Selectors both games share, through the armored state. A game that sets
/// a unit-value hook names how far past this its own selectors go.
inline constexpr int32_t common_unit_value_last = 20;

/// Most threads one machine accepts. A count of zero or above this keeps
/// context_count threads and reports invalid_state. The saved state holds
/// the same number of records.
inline constexpr std::size_t thread_limit = 16;
static_assert(thread_limit == sim::script_state::context_limit);

/// Code and entry points of one unit script, shared by every VM that runs it.
///
/// `code` and `entry_points` view words the caller already holds. `owner`
/// keeps that storage alive when it is a loaded script or storage a test
/// allocated. A null owner means the spans are empty, or the caller keeps
/// the words alive for every VM that runs them. prepare_program validates
/// once and does not copy the words.
struct Program {
    /// Words of the script. Empty when prepare_program refused the program.
    std::span<const uint32_t> code{};
    /// First word of each script. Empty when the program was refused.
    std::span<const uint32_t> entry_points{};
    std::size_t static_count = 0;
    std::size_t piece_count = 0;
    /// Slots each context is given. Zero means prepare_program has not run.
    /// A prepared program with no code uses stack_capacity.
    std::size_t stack_slots = 0;
    /// True once prepare_program has validated this program and recorded
    /// stack_slots. A prepared program is not changed again.
    bool prepared = false;
    /// Why prepare_program refused this program. Null when it was accepted.
    /// A refused program is cleared, so a VM that shares it starts no script.
    /// The text is a static message, the same ones the VM's other refusals use.
    const char* refusal = nullptr;
    /// Keeps the words `code` and `entry_points` refer to alive. Null when
    /// those spans are empty, or when the caller keeps the words alive.
    std::shared_ptr<const void> owner{};
    /// Opcode words counted while measuring the stack. Empty unless a caller
    /// supplied bindings. A word of zero is unused.
    std::array<OpcodeBinding, opcode_binding_limit> opcodes{};
    /// A thread that would reach outside its unit stops, and the tick goes on.
    ///
    /// Every instruction is checked before it runs. A stack word outside a
    /// thread's own 32 is the word 3.1c has there, on the thread's header, the
    /// other threads' records or the unit's script fields; past those the thread
    /// stops as at a word that is no instruction. So does one that names a piece,
    /// axis, static or operand kind the script lacks, and one that jumps back ten
    /// million times without waiting. A division by zero gives 1000. A move or
    /// turn of a piece the model lacks arrives at the next step.
    ///
    /// Set before the program is prepared, for the shared machine's opcodes and
    /// eight threads only.
    bool hardened = false;
    /// The word after the code in the script's file is zero, so a hardened
    /// thread may go on to it, and ends there. Read only with `hardened`.
    bool zero_after_code = false;
    /// For a hardened program, one byte for each code word: sound_bit with the
    /// stack words the instruction takes and gives, or 0 for one that needs
    /// more checks than of those. Null when the program is not sound throughout.
    std::shared_ptr<const uint8_t[]> sound_words{};
    static constexpr uint32_t sound_bit = 0x80;
    static constexpr uint32_t sound_pops_mask = 0x07;
    static constexpr uint32_t sound_push_shift = 3;
};

/// Validates a program, records the stack its deepest script needs, and
/// returns a program any number of VMs can share.
///
/// The returned program views the words the argument's spans already refer
/// to and keeps `owner` alive. It does not copy those words. An empty
/// program, one past the limit namespace, or one whose entry point lies
/// outside its code is cleared and comes back refused: its spans are empty,
/// its refusal says why, and it starts no script. A program that was already
/// prepared is shared as it is. The code of a prepared program is never written.
/// Bindings in `opcodes` are copied onto a program that is not yet prepared,
/// and the stack walk counts them. A prepared program keeps the bindings it
/// already has.
///
/// @param program code and entry-point views, their owner, and the counts
/// @param opcodes bindings copied when the program is not yet prepared; empty
///        leaves bindings already on the program
/// @return a shared program VMs keep alive for as long as they run it
[[nodiscard]] std::shared_ptr<const Program>
prepare_program(Program program, std::span<const OpcodeBinding> opcodes = {});

/// Finds a script by exact, case-sensitive name in a COB name table.
///
/// @param script_names the COB function-name table; its length is the script count
/// @param name name looked for
/// @return index of the first match, or -1; a null query, or a null table entry
///         met before a match, also gives -1
[[nodiscard]] int32_t
find_script(std::span<const char* const> script_names, const char* name) noexcept;

class Host {
  public:

    virtual ~Host() = default;

    /// Returns how many pieces the posed model has. A hardened program asks it.
    ///
    /// @return pieces a script may move, show and place effects at; 0 for no model
    [[nodiscard]] uint32_t model_piece_count() const noexcept { return model_pieces_; }

    /// Returns a piece's current offset along one axis.
    ///
    /// @param piece piece index
    /// @param axis 0 = x, 1 = y, 2 = z
    /// @return the offset in model-position units
    virtual int32_t piece_position(uint32_t piece, uint32_t axis) const = 0;
    /// Returns a piece's current angle about one axis.
    ///
    /// @param piece piece index
    /// @param axis 0 = x, 1 = y, 2 = z
    /// @return binary angle, 65536 per turn, in the low 16 bits
    virtual int32_t piece_angle(uint32_t piece, uint32_t axis) const = 0;
    /// Returns a piece's raw visibility flag word.
    ///
    /// @param piece piece index
    /// @return nonzero when shown
    virtual uint32_t piece_visible(uint32_t piece) const = 0;
    /// Returns a piece's raw cache flag word.
    ///
    /// @param piece piece index
    /// @return nonzero when cached
    virtual uint32_t piece_cached(uint32_t piece) const = 0;
    /// Returns a piece's raw shade flag word.
    ///
    /// @param piece piece index
    /// @return nonzero when shaded
    virtual uint32_t piece_shaded(uint32_t piece) const = 0;
    /// Sets a piece's offset along one axis.
    ///
    /// @param piece piece index
    /// @param axis 0 = x, 1 = y, 2 = z
    /// @param value offset in model-position units
    virtual void set_piece_position(uint32_t piece, uint32_t axis, int32_t value) = 0;
    /// Sets a piece's angle about one axis.
    ///
    /// @param piece piece index
    /// @param axis 0 = x, 1 = y, 2 = z
    /// @param value binary angle, 65536 per turn
    virtual void set_piece_angle(uint32_t piece, uint32_t axis, uint32_t value) = 0;
    /// Sets a piece's visibility flag word (SHOW, HIDE, save restore).
    ///
    /// @param piece piece index
    /// @param visible raw flag word
    virtual void set_piece_visible(uint32_t piece, uint32_t visible) = 0;
    /// Sets a piece's cache flag word (CACHE, DONT_CACHE, save restore).
    ///
    /// @param piece piece index
    /// @param cached raw flag word
    virtual void set_piece_cached(uint32_t piece, uint32_t cached) = 0;
    /// Sets a piece's shade flag word (SHADE, DONT_SHADE, save restore).
    ///
    /// @param piece piece index
    /// @param shaded raw flag word
    virtual void set_piece_shaded(uint32_t piece, uint32_t shaded) = 0;
    /// Emits a special effect at a piece (EMIT_SFX).
    ///
    /// @param piece piece index
    /// @param effect effect type popped from the stack
    virtual void emit_sfx(uint32_t piece, int32_t effect) = 0;
    /// Explodes a piece (EXPLODE).
    ///
    /// @param piece piece index
    /// @param type explosion type flags popped from the stack
    virtual void explode(uint32_t piece, int32_t type) = 0;

    /// Reads a unit value (GET_UNIT_VALUE, GET).
    ///
    /// GET_UNIT_VALUE pops only the selector and passes zero for the rest;
    /// GET pops all five values, the selector deepest.
    ///
    /// @param first selector
    /// @param second first selector argument
    /// @param third second selector argument
    /// @param fourth third selector argument
    /// @param fifth fourth selector argument
    /// @return the value pushed onto the stack
    virtual int32_t
    get_unit_value(int32_t first, int32_t second, int32_t third, int32_t fourth, int32_t fifth) = 0;
    /// Writes a unit value (SET_UNIT_VALUE).
    ///
    /// @param selector unit-value selector
    /// @param value new value
    virtual void set_unit_value(int32_t selector, int32_t value) = 0;
    /// Attaches a unit to a piece of this one (ATTACH_UNIT).
    ///
    /// @param first first popped value (meaning set by the host)
    /// @param second second popped value (meaning set by the host)
    /// @param third third popped value (meaning set by the host)
    virtual void attach_unit(int32_t first, int32_t second, int32_t third) = 0;
    /// Drops an attached unit (DROP_UNIT).
    ///
    /// @param unit id of the unit to drop
    virtual void drop_unit(int32_t unit) = 0;

    /// Handles opcode 0x10009000, a piece instruction the game ignores.
    ///
    /// The unit-script host implements it as a no-op.
    ///
    /// @param piece inline piece operand
    /// @param first first popped value
    /// @param second second popped value
    virtual void ignored_piece_op(uint32_t piece, uint32_t first, uint32_t second) = 0;
    /// Handles opcode 0x1000A000, tentatively DONT_SHADOW.
    ///
    /// The unit-script host implements it as a no-op.
    ///
    /// @param piece inline piece operand
    virtual void dont_shadow(uint32_t piece) = 0;
    /// Tests whether a unit rides on this unit (opcode 0x10044000).
    ///
    /// @param unit_id Unit.id looked for
    /// @return 1 when found, else 0
    virtual uint32_t is_carrying_unit(uint32_t unit_id) = 0;
    /// Returns the id of the unit carrying this one (opcode 0x10045000).
    ///
    /// @return the carrier's Unit.id, or 0
    virtual uint32_t carrier_unit_id() = 0;

    /// Draws a bounded random number from the shared engine RNG (RANDOM).
    ///
    /// The VM does not create an independent random stream.
    ///
    /// @param bound span of the range; RANDOM adds its lower limit
    /// @return a value below bound
    virtual uint32_t random_bounded(uint32_t bound) = 0;

  protected:

    /// The posed model's piece count, which a host that knows its model sets.
    uint32_t model_pieces_ = static_cast<uint32_t>(limit::pieces);
};

/// Hooks a game binds for opcode words and unit values that are not the
/// shared machine's. A null hook makes that call fail with missing_host.
/// The mission-command pointer addresses the context stack and is valid
/// only for the duration of the call; the hook must not keep it.
struct MachineHooks {
    void* context = nullptr;
    /// `on` is 1 to set the piece shadow bit and 0 to clear it.
    void (*set_piece_flag)(void* context, uint32_t piece, int32_t on) = nullptr;
    int32_t (*play_sound)(void* context, uint32_t string_index, int32_t volume) = nullptr;
    /// `args` is the first of `argc` stack words, argument 0 first. Each word
    /// is the two's-complement bits of the value. Null when `argc` is zero.
    int32_t (*mission_command)(
        void* context, uint32_t string_index, const uint32_t* args, std::size_t argc
    ) = nullptr;
    void (*piece_and_string)(void* context, uint32_t piece, uint32_t string_index) = nullptr;
    int32_t (*piece_query)(void* context, uint32_t piece) = nullptr;
    int32_t (*get_unit_value)(
        void* context,
        int32_t selector,
        int32_t second,
        int32_t third,
        int32_t fourth,
        int32_t fifth
    ) = nullptr;
    void (*set_unit_value)(void* context, int32_t selector, int32_t value) = nullptr;
    /// Map scripts have their own meanings for the common selectors too.
    bool query_common_values = false;
    /// A script without a unit host can draw from its match's random stream.
    uint32_t (*random_bounded)(void* context, uint32_t bound) = nullptr;
    /// When a command reports a missing service, stop before consuming its arguments.
    const char* const* mission_error = nullptr;
};

/// What a game's script machine does differently from the eight-thread machine.
///
/// The default runs the shared opcodes, sends every unit-value selector to
/// the host, and scales sleep by one second. A unit-value hook is consulted
/// only for selectors above common_unit_value_last and through
/// last_unit_value. Above that, a get pushes zero and a set changes nothing.
/// With query_common_values the hooks also read and write the common range.
/// With no unit-value hook, every selector still goes to the host.
struct MachineProfile {
    std::size_t thread_count = context_count;
    int32_t time_scale = unit::milliseconds_per_second;
    int32_t last_unit_value = common_unit_value_last;
    std::array<OpcodeBinding, opcode_binding_limit> opcodes{};
    MachineHooks hooks{};
};

/// Returns the signed reading of a script word's bits.
[[nodiscard]] inline int32_t as_signed(uint32_t value) noexcept {
    return std::bit_cast<int32_t>(value);
}

/// Returns the bits of a signed script value as a word.
[[nodiscard]] inline uint32_t as_unsigned(int32_t value) noexcept {
    return std::bit_cast<uint32_t>(value);
}

/// Members one axis record uses for move, spin and turn.
///
/// Every pointer is required. The record may pad and reorder the fields;
/// the step functions touch only these members.
template <class Record>
struct MotionMembers {
    int32_t Record::* move_target{};
    int32_t Record::* move_speed{};
    uint32_t Record::* turn_target{};
    int32_t Record::* turn_speed{};
    int32_t Record::* spin_target_speed{};
    int32_t Record::* spin_acceleration{};
    int32_t Record::* position{};
    uint32_t Record::* angle{};
};

/// Steps one axis's move by `elapsed` ticks.
///
/// A speed of zero leaves the record unchanged and returns false. Otherwise
/// the position advances by speed times elapsed, and a target reached from
/// either side snaps to the target and clears the speed. Returns true while
/// the axis is still moving.
template <class Record>
[[nodiscard]] bool
step_move(Record& record, const MotionMembers<Record>& fields, uint32_t elapsed) noexcept {
    const auto speed = record.*(fields.move_speed);
    if (speed == 0)
        return false;
    const auto current = record.*(fields.position);
    auto next = as_signed(as_unsigned(current) + as_unsigned(speed) * elapsed);
    const auto target = record.*(fields.move_target);
    const bool complete = speed < 0 ? next <= target : next >= target;
    if (complete) {
        next = target;
        record.*(fields.move_speed) = 0;
    }
    record.*(fields.position) = next;
    return !complete;
}

/// Adds one axis's spin acceleration to its turn speed, once.
///
/// Acceleration of zero leaves the record unchanged. The speed is not
/// multiplied by an elapsed time. Reaching the target speed from either
/// side snaps to it and clears the acceleration.
template <class Record>
void step_spin(Record& record, const MotionMembers<Record>& fields) noexcept {
    const auto acceleration = record.*(fields.spin_acceleration);
    if (acceleration == 0)
        return;
    auto next_speed =
        as_signed(as_unsigned(record.*(fields.turn_speed)) + as_unsigned(acceleration));
    const auto target = record.*(fields.spin_target_speed);
    const bool reached = acceleration < 0 ? next_speed <= target : next_speed >= target;
    if (reached) {
        next_speed = target;
        record.*(fields.spin_acceleration) = 0;
    }
    record.*(fields.turn_speed) = next_speed;
}

/// Steps one axis's turn by `elapsed` ticks.
///
/// A speed of zero leaves the record unchanged and returns false. The angle
/// stays in the low 16 bits. The remaining distance is the difference modulo
/// one revolution. Reaching the target snaps to it and clears the speed,
/// except a continuous spin, which never completes. Returns true while the
/// axis is still turning.
template <class Record>
[[nodiscard]] bool
step_turn(Record& record, const MotionMembers<Record>& fields, uint32_t elapsed) noexcept {
    const auto speed = record.*(fields.turn_speed);
    if (speed == 0)
        return false;
    const auto current = record.*(fields.angle);
    const auto delta = as_signed(as_unsigned(speed) * elapsed);
    auto next = (current + as_unsigned(delta)) & unit::angle_mask;
    bool moving = false;
    if (record.*(fields.turn_target) != unit::continuous_spin_target) {
        const auto target = record.*(fields.turn_target);
        const auto dividend = speed < 0
                                  ? as_signed(current - target + unit::angle_units_per_revolution)
                                  : as_signed(target - current + unit::angle_units_per_revolution);
        const auto distance = dividend % static_cast<int32_t>(unit::angle_units_per_revolution);
        const auto threshold = speed < 0 ? as_signed(0U - as_unsigned(delta)) : delta;
        if (distance <= threshold) {
            next = target;
            record.*(fields.turn_speed) = 0;
        } else {
            moving = true;
        }
    } else {
        moving = true;
    }
    record.*(fields.angle) = next;
    return moving;
}

using ReturnCallback = std::function<void(int32_t)>;

enum class ContextState : uint32_t {
    stopped = 0x00000000U,
    active = 0x01000000U,
    waiting_for_turn = 0x02100000U,
    waiting_for_move = 0x02200000U,
    sleeping = 0x02400000U,
    waiting_for_child = 0x02800000U,
};

enum class ErrorCode {
    none,
    invalid_program,
    invalid_script,
    no_free_context,
    program_counter_out_of_range,
    truncated_instruction,
    unsupported_opcode,
    stack_underflow,
    stack_overflow,
    invalid_local,
    invalid_static,
    invalid_jump,
    missing_host,
    invalid_piece,
    invalid_axis,
    invalid_time_scale,
    divide_by_zero,
    signed_divide_overflow,
    instruction_limit,
    invalid_argument_count,
    invalid_state,
    /// A hardened program's thread would reach outside its unit.
    outside_unit,
};

struct Error {
    ErrorCode code = ErrorCode::none;
    std::size_t context = context_count;
    uint32_t pc = 0;
    uint32_t opcode = 0;
    std::string message;
};

/// A fault in a script's own code that the script runs past or ends at, as
/// in 3.1c, rather than an error.
///
/// A piece instruction a script gave a piece or axis outside its tables, or
/// fewer stack values than the instruction takes, runs on (invalid_piece,
/// invalid_axis, stack_underflow). 3.1c checks none of them. It indexes its
/// piece tables with whatever piece and axis it is given, and a pop from an
/// empty stack reads the word below the stack, the context's return
/// callback, which is zero for a script started without one, and lowers the
/// stack pointer past the stack's bottom. The VM runs on as the game does,
/// without the stray reads and writes: an instruction whose piece or axis is
/// outside the script is skipped, taking the values it would have taken that
/// the stack holds, and a value the stack lacks reads 0 and leaves the stack
/// empty. These are the piece transforms (MOVE, TURN, SPIN, STOP_SPIN,
/// MOVE_NOW, TURN_NOW), the waits on them, the piece flags (SHOW, HIDE,
/// CACHE, DONT_CACHE, SHADE, DONT_SHADE) and the piece effects (EMIT_SFX,
/// EXPLODE).
///
/// A word that is no instruction ends its script there (unsupported_opcode),
/// and so does a script that goes past its code (program_counter_out_of_range).
/// 3.1c's interpreter has no case for such a word: it stops the context, as
/// RETURN does but without the return value and without waking a caller
/// waiting on it, and runs the other contexts. Past the code it reads the
/// COB's entry-point table, which follows the code in the file it loaded and
/// holds no instruction. Mods' scripts reach both: in some, a POP's word
/// reads as SLEEP, and its operand is then the next instruction; some jump
/// to the end of their last script, past its code.
///
/// A hardened program (Program::hardened) also ends a thread that would reach
/// outside its unit (outside_unit) and one that never waits (instruction_limit).
struct ScriptFault {
    /// invalid_piece, invalid_axis, stack_underflow, unsupported_opcode,
    /// program_counter_out_of_range, outside_unit or instruction_limit
    ErrorCode code = ErrorCode::none;
    /// The context that ran it.
    std::size_t context = context_count;
    /// The instruction's first word. For program_counter_out_of_range, the
    /// instruction that sent the script past its code, or the word past it
    /// when none did, for a context restored there.
    uint32_t pc = 0;
    /// Its opcode, as the VM dispatches it (opcode::move and the rest). For
    /// unsupported_opcode, the whole word, which is no instruction; for
    /// program_counter_out_of_range, 0 when no instruction sent it there.
    uint32_t opcode = 0;
    /// Its piece operand.
    uint32_t piece = 0;
    /// Its axis operand; 0 for an instruction without one.
    uint32_t axis = 0;
    /// The values it takes from the stack.
    uint32_t takes = 0;
    /// Of those, the values the stack held.
    uint32_t held = 0;
    /// For program_counter_out_of_range, the word past the code the script
    /// went on to; 0 otherwise.
    uint32_t reached = 0;
};

/// Returns whether a script fault ended its script.
///
/// @param fault the fault
/// @return true for a word that is no instruction, a script past its code and
///         a hardened program's thread that was stopped; false for a piece
///         instruction the script ran past
[[nodiscard]] constexpr bool ends_script(const ScriptFault& fault) noexcept {
    return fault.code == ErrorCode::unsupported_opcode ||
           fault.code == ErrorCode::program_counter_out_of_range ||
           fault.code == ErrorCode::outside_unit || fault.code == ErrorCode::instruction_limit;
}

struct StartResult {
    std::size_t context = context_count;
    std::optional<Error> error;

    /// Returns whether no error was reported.
    [[nodiscard]] bool ok() const noexcept { return !error.has_value(); }
};

// The synchronous query returns 1 when a context was entered and 0 when allocation
// failed. `accepted` preserves that distinction; `error` reports an interpreter
// fault after that call returns.
struct QueryResult {
    bool accepted = false;
    std::optional<Error> error;
    std::size_t instructions = 0; ///< instructions the function ran

    /// Returns whether a context was entered and ran without a fault.
    [[nodiscard]] bool ok() const noexcept { return accepted && !error.has_value(); }
};

struct TickResult {
    std::size_t instructions = 0;
    std::optional<Error> error;

    /// Returns whether no error was reported.
    [[nodiscard]] bool ok() const noexcept { return !error.has_value(); }
};

struct StateResult {
    std::optional<sim::script_state::State> state;
    std::optional<Error> error;

    /// Returns whether a state was exported.
    [[nodiscard]] bool ok() const noexcept { return state.has_value(); }
};

struct ContextSnapshot {
    ContextState state = ContextState::stopped;
    uint32_t pc = 0;
    int32_t stack_pointer = -1;
    int32_t sleep_remaining = 0;
    uint32_t signal_mask = 1;
    std::size_t child = context_count;
    uint32_t wait_piece = 0;
    uint32_t wait_axis = 0;
    std::array<int32_t, stack_capacity> slots{};
};

class Vm {
  public:

    /// Creates a VM for a program with no host.
    ///
    /// Starts with every context stopped and none active, then allocates the
    /// statics and zeroed per-piece motion state. A program that is empty,
    /// exceeds the limit namespace or has an entry point outside its code is
    /// not taken: the VM holds an empty program, which starts no script, and
    /// program_error() says why. Host-facing instructions fail with missing_host.
    /// The VM keeps the program alive and does not write its code. The words
    /// stay where the program's spans point, kept alive by its owner. Pass the
    /// shared program from prepare_program when several VMs should run one script.
    ///
    /// @param program code, entry points and static and piece counts
    /// @param time_scale SLEEP multiplier: delay = time_scale * ms / 1000
    explicit Vm(Program program, int32_t time_scale = unit::milliseconds_per_second);
    /// Creates a VM that runs a shared program, with no host.
    ///
    /// Same as the by-value constructor. A null program, or one that
    /// prepare_program has not accepted yet, is prepared for this VM alone.
    ///
    /// @param program shared code, entry points and counts; kept alive by the VM
    /// @param time_scale SLEEP multiplier: delay = time_scale * ms / 1000
    explicit Vm(
        std::shared_ptr<const Program> program, int32_t time_scale = unit::milliseconds_per_second
    );
    /// Creates a VM for a program with a host for piece and unit calls.
    ///
    /// @param program code, entry points and static and piece counts
    /// @param host host the VM calls; must outlive the VM
    /// @param time_scale SLEEP multiplier: delay = time_scale * ms / 1000
    Vm(Program program, Host& host, int32_t time_scale = unit::milliseconds_per_second);
    /// Creates a VM that runs a shared program and calls a host.
    ///
    /// @param program shared code, entry points and counts; kept alive by the VM
    /// @param host host the VM calls; must outlive the VM
    /// @param time_scale SLEEP multiplier: delay = time_scale * ms / 1000
    Vm(std::shared_ptr<const Program> program,
       Host& host,
       int32_t time_scale = unit::milliseconds_per_second);
    /// Creates a VM for a program from a machine profile, with no host.
    ///
    /// A program that is not yet prepared is prepared with the profile's
    /// opcode bindings, so the stack depth counts them. The same bindings
    /// are the ones the VM runs.
    ///
    /// @param program code, entry points and static and piece counts
    /// @param profile thread count, time scale, bindings and hooks
    explicit Vm(Program program, const MachineProfile& profile);
    /// Creates a VM that runs a shared program from a machine profile, with no host.
    ///
    /// @param program shared code, entry points and counts; kept alive by the VM
    /// @param profile thread count, time scale, bindings and hooks
    explicit Vm(std::shared_ptr<const Program> program, const MachineProfile& profile);
    /// Creates a VM for a program and a host from a machine profile.
    ///
    /// @param program code, entry points and static and piece counts
    /// @param host host the VM calls; must outlive the VM
    /// @param profile thread count, time scale, bindings and hooks
    Vm(Program program, Host& host, const MachineProfile& profile);
    /// Creates a VM that runs a shared program and calls a host, from a profile.
    ///
    /// @param program shared code, entry points and counts; kept alive by the VM
    /// @param host host the VM calls; must outlive the VM
    /// @param profile thread count, time scale, bindings and hooks
    Vm(std::shared_ptr<const Program> program, Host& host, const MachineProfile& profile);

    /// Creates a stopped machine before a script is attached.
    ///
    /// @param host piece and unit operations, valid for the machine's lifetime
    /// @param profile thread count, clock, bindings and hooks
    Vm(Host& host, const MachineProfile& profile);

    /// Prepares a script for a stopped machine, resizes statics and clears motion.
    ///
    /// @param program code, entry points and counts for the machine's opcode bindings
    /// @param identity file hash for saved states
    void bind_program(Program program, uint32_t identity);

    /// Releases the current script while retaining storage and the last file identity.
    void detach_program();

    /// Starts a script in the lowest free context with its arguments on the stack.
    ///
    /// Nothing runs until the next tick.
    ///
    /// @param script_index index in the entry-point table
    /// @param arguments initial stack slots; the stack pointer becomes their count - 1
    /// @param return_callback receives the value popped by RETURN, if set
    /// @return the claimed context, or invalid_script, stack_overflow or no_free_context
    [[nodiscard]] StartResult start(
        uint32_t script_index,
        std::span<const int32_t> arguments = {},
        ReturnCallback return_callback = {}
    );
    /// Starts a script the way the engine's argument-form call does.
    ///
    /// Writes all four locals, then sets the stack pointer to argument_count - 1.
    ///
    /// @param script_index index in the entry-point table
    /// @param locals the four local slots
    /// @param argument_count arguments the script sees, 0..4
    /// @param return_callback receives the value popped by RETURN, if set
    /// @return the claimed context, or the reason none was started
    [[nodiscard]] StartResult start_parameterized(
        uint32_t script_index,
        const std::array<int32_t, 4>& locals,
        std::size_t argument_count,
        ReturnCallback return_callback = {}
    );
    /// Runs a script synchronously and reads its first four stack slots back.
    ///
    /// The stack pointer is forced to 3 and only the new context runs, with
    /// elapsed zero. A RETURN operand is not the result.
    ///
    /// @param script_index index in the entry-point table
    /// @param[in,out] arguments values pushed into slots 0..3 and replaced by
    ///        them afterwards; null pointers push zero and are not written back
    /// @param instruction_budget instructions allowed
    /// @return whether a context was entered, any interpreter fault and the instructions run
    /// @quirk Allocation failure leaves the values unchanged.
    [[nodiscard]] QueryResult query(
        uint32_t script_index,
        const std::array<int32_t*, 4>& arguments,
        std::size_t instruction_budget = limit::instructions_per_tick
    );
    /// Steps every context in ascending order, then integrates piece motion.
    ///
    /// A script that reaches a word that is no instruction, or goes past its
    /// code, ends there as in 3.1c (ScriptFault), and the tick goes on. A
    /// PUSH or POP with an operand kind the machine lacks stops its context
    /// there, with that instruction's state unchanged, and the tick goes on.
    ///
    /// @param elapsed scheduler ticks since the previous tick
    /// @param instruction_budget instructions allowed across all contexts; 0 is an error
    /// @return instructions executed, and the first fault: an unsupported
    ///         PUSH or POP's, or any other, which stops the tick
    [[nodiscard]] TickResult
    tick(uint32_t elapsed, std::size_t instruction_budget = limit::instructions_per_tick);

    /// Wakes and interprets one context without advancing others or motion.
    ///
    /// A context waiting on a finished turn or move, or whose sleep has run
    /// out, becomes active first.
    ///
    /// @param index context index, below thread_count()
    /// @param elapsed scheduler ticks charged to a sleeping context
    /// @param instruction_budget instructions allowed
    /// @return instructions executed, and any fault
    [[nodiscard]] TickResult tick_context(
        std::size_t index,
        uint32_t elapsed,
        std::size_t instruction_budget = limit::instructions_per_tick
    );

    /// Stops a context and wakes every caller waiting on it. A fault that ends a tick
    /// leaves its context active, so a caller that goes on ends that script with this.
    ///
    /// @param index context index, below thread_count(); an already stopped context is left alone
    void stop_context(std::size_t index);

    /// Captures contexts, statics, motion, transforms and piece flags for a save.
    ///
    /// The state holds one context per thread this machine was built with.
    /// Piece flags are queried before each piece's transforms.
    ///
    /// @param script_identity_token file hash to save, defaulting to the attached identity
    /// @return the state, or missing_host when pieces exist and no host is set
    [[nodiscard]] StateResult
    export_state(std::optional<uint32_t> script_identity_token = std::nullopt) const;
    /// Restores a saved state.
    ///
    /// A state whose context count is not this machine's thread count is
    /// refused. The rest validates context and program bounds before changing
    /// anything, then clears return callbacks, restores each piece's flags
    /// before its transforms, and marks every piece and the motion scheduler
    /// active. Decoding and identity checks are script-state's.
    ///
    /// @param state decoded payload
    /// @return an error when the counts, context words or host do not fit the loaded program
    [[nodiscard]] std::optional<Error> import_state(const sim::script_state::State& state);
    /// Tells whether import_state would take a state, given a host.
    ///
    /// @param state decoded payload
    /// @return an error when the counts or context words do not fit the loaded program
    [[nodiscard]] std::optional<Error> check_state(const sim::script_state::State& state) const;

    /// Reports an invalid program or machine thread count.
    ///
    /// @return invalid_program takes precedence over invalid_state, or nullopt on success
    [[nodiscard]] const std::optional<Error>& program_error() const noexcept {
        return program_error_;
    }

    /// The program this VM runs.
    ///
    /// VMs built from one shared program run the same code. Each VM keeps its
    /// own statics, stacks and contexts. The reference stays valid until
    /// the script is replaced, detached or the VM is destroyed.
    ///
    /// @return the prepared program, with empty code when detached
    [[nodiscard]] const Program& program() const noexcept { return *program_; }

    /// Returns the number of contexts that are not stopped.
    ///
    /// @return 0..thread_count()
    [[nodiscard]] std::size_t active_count() const noexcept;

    /// Returns the threads this machine was given.
    ///
    /// The default is context_count. Zero, or a count above thread_limit,
    /// is refused: the machine keeps context_count threads and program_error
    /// reports invalid_state.
    ///
    /// @return the thread count
    [[nodiscard]] std::size_t thread_count() const noexcept { return thread_count_; }

    /// Copies one context's state.
    ///
    /// @param index context index, below thread_count()
    /// @return the context's state, registers and stack slots; a stopped, empty
    ///         context for an index past the machine's threads
    [[nodiscard]] ContextSnapshot context(std::size_t index) const;
    /// Reads a static variable.
    ///
    /// @param index static index
    /// @return the value, or nullopt past the static table
    [[nodiscard]] std::optional<int32_t> static_value(std::size_t index) const noexcept;

    /// Returns the stack slots each context has: what the program's deepest
    /// script needs, walked once when the program is set, at least the
    /// record's 32 and at most limit::stack_slots.
    ///
    /// @return slots per context
    [[nodiscard]] std::size_t stack_slots() const noexcept { return stack_slots_; }

    /// Writes a static variable.
    ///
    /// @param index static index
    /// @param value new value
    /// @return false past the static table
    [[nodiscard]] bool set_static(std::size_t index, int32_t value) noexcept;

    /// Returns the turn one axis of a piece is adding each tick.
    ///
    /// The turn is in angle words, 65536 a full turn, and negative the other
    /// way. It is the rate after this tick's change of speed, which is the
    /// turn the axis took in the tick when the scheduler stepped one tick.
    ///
    /// @param piece piece index
    /// @param axis axis 0..2
    /// @return the turn per tick, or 0 when the piece or axis is outside the script
    [[nodiscard]] int32_t turn_speed(uint32_t piece, uint32_t axis) const noexcept;

    /// Returns all three current turn rates of one piece without advancing it.
    ///
    /// Rates use the same signed angle words per tick as turn_speed, in COB
    /// axis order 0, 1, 2. Every rate is zero for a piece outside the script.
    ///
    /// @param piece piece index
    /// @return the current rates in axis order
    [[nodiscard]] std::array<int32_t, piece_axis_count> turn_speeds(uint32_t piece) const noexcept;

    /// Returns the revision of the pieces' turn rates (turn_speed), which
    /// tells a reader whether the rates it read are still the VM's. The
    /// simulation never reads it.
    ///
    /// A VM starts on a revision no other VM is given, and it moves on
    /// whenever an axis's turn rate changes and whenever a state is imported,
    /// so equal revisions read from one VM mean no rate changed between the reads.
    ///
    /// @return the revision, never 0
    [[nodiscard]] uint64_t turn_revision() const noexcept { return turn_revision_; }

    /// Returns the script faults this VM met (ScriptFault) and has not
    /// cleared: the faulty piece instructions its scripts ran past and the
    /// words where its scripts ended.
    ///
    /// Each is noted the first time this VM meets it, at most
    /// limit::script_faults of them; meeting it again notes nothing, so a
    /// script that repeats one costs no more than a sound instruction. The
    /// notes are for the log: no tick, save or digest reads them.
    ///
    /// @return the notes, oldest first
    [[nodiscard]] std::span<const ScriptFault> script_faults() const noexcept {
        return std::span<const ScriptFault>(script_faults_)
            .subspan(script_faults_cleared_, script_faults_noted_ - script_faults_cleared_);
    }

    /// Forgets the noted script faults; they stay noted, so meeting them
    /// again notes nothing.
    void clear_script_faults() noexcept { script_faults_cleared_ = script_faults_noted_; }

  private:

    struct StoredContext {
        ContextState state = ContextState::stopped;
        uint32_t pc = 0;
        int32_t sp = -1;
        int32_t sleep_remaining = 0;
        std::size_t child = 0;
        uint32_t wait_piece = 0;
        uint32_t wait_axis = 0;
        uint32_t signal_mask = 1;
        // This context's stack_slots() slots of stack_block_.
        std::span<uint32_t> slots{};
        ReturnCallback return_callback;
        // The completion word a hardened script wrote over since the thread
        // was claimed, which stands for return_callback's from then on.
        uint32_t written_completion = 0;
        bool completion_written = false;
    };

    /// The stack words one instruction uses when they are not all the thread's
    /// own (Program::hardened): it runs on a copy of them.
    struct BorrowedWords {
        std::array<uint32_t, 8> words{};
        std::span<uint32_t> own{}; ///< the thread's own stack meanwhile
        uint32_t first = 0;        ///< the first word's index in the thread's stack
        bool lent = false;
    };

    /// What check_instruction leaves of an instruction.
    enum class CheckedStep : uint8_t {
        runs,        ///< the interpreter is to run it
        carried_out, ///< it is done, and the thread goes on
        left,        ///< it is done, and the thread waits or has ended
    };

    /// Returns where a thread's stack word lies among its unit's script fields.
    ///
    /// @param index the thread
    /// @param word the word's index in its stack, which may lie outside it
    /// @return the index of the word in the unit's fields, past them for one outside
    [[nodiscard]] static uint32_t unit_word_of(std::size_t index, uint32_t word) noexcept;
    /// Tells whether a hardened thread may read a stack word.
    ///
    /// @param index the thread
    /// @param word the word's index in its stack
    /// @return true for its own words and any other of the unit's script fields
    [[nodiscard]] bool may_read_word(std::size_t index, uint32_t word) const noexcept;
    /// Tells whether a hardened thread may write a stack word.
    ///
    /// @param index the thread
    /// @param word the word's index in its stack
    /// @return true for its own words, the thread records and the active count,
    ///         but not for its own program counter or stack pointer
    [[nodiscard]] bool may_write_word(std::size_t index, uint32_t word) const noexcept;
    /// Reads a stack word may_read_word allows.
    ///
    /// @param index the thread
    /// @param word the word's index in its stack
    /// @return the word; 1 for one that holds an address
    [[nodiscard]] uint32_t read_word(std::size_t index, uint32_t word) const noexcept;
    /// Writes a stack word may_write_word allows.
    ///
    /// @param index the thread
    /// @param word the word's index in its stack
    /// @param value the word's new value
    void write_word(std::size_t index, uint32_t word, uint32_t value) noexcept;
    /// Returns a thread's completion word.
    ///
    /// @param context the thread
    /// @return zero when nothing waits for its RETURN
    [[nodiscard]] static uint32_t completion_of(const StoredContext& context) noexcept;
    /// Ends a thread as RETURN does, whatever its state word holds, waking no caller.
    ///
    /// @param index the thread
    void release_context(std::size_t index) noexcept;
    /// Notes and ends a hardened thread that may not go on.
    ///
    /// @param index the thread
    /// @param code why
    /// @return CheckedStep::left
    CheckedStep stop_reaching_out(std::size_t index, ErrorCode code);
    /// Returns the thread a launch of a script would claim.
    ///
    /// @param script_index index in the entry-point table
    /// @return the thread, or no_child_context for a bad index or a full pool
    [[nodiscard]] std::size_t launch_slot(uint32_t script_index) const noexcept;
    /// Carries out a hardened thread's START_SCRIPT or CALL_SCRIPT.
    ///
    /// @param index the thread, at the instruction
    /// @param waits true for CALL_SCRIPT
    /// @return what is left of the instruction
    [[nodiscard]] CheckedStep launch_checked(std::size_t index, bool waits);
    /// Carries out a hardened thread's RETURN.
    ///
    /// @param index the thread, at the instruction
    /// @return CheckedStep::left
    [[nodiscard]] CheckedStep return_checked(std::size_t index);
    /// Checks a hardened thread's next instruction, and carries out the ones the
    /// interpreter would refuse.
    ///
    /// @param index the thread
    /// @param[out] borrowed the instruction's stack words, when it is to run on a copy
    /// @return what is left of the instruction
    [[nodiscard]] CheckedStep check_instruction(std::size_t index, BorrowedWords& borrowed);
    /// Puts a borrowed instruction's result in its place and gives the thread
    /// its own stack back.
    ///
    /// @param index the thread
    /// @param[in,out] borrowed what check_instruction lent
    void give_back(std::size_t index, BorrowedWords& borrowed);
    /// Reads the motion word a waiting hardened thread waits to see at zero.
    ///
    /// @param context the thread, waiting on a turn or move
    /// @return the word, or nothing past the script's pieces
    [[nodiscard]] std::optional<uint32_t> awaited_word(const StoredContext& context) const noexcept;
    /// Wakes and runs one hardened thread, as tick_context does.
    ///
    /// @param index the thread
    /// @param elapsed scheduler ticks charged to a sleeping thread
    /// @return instructions executed
    [[nodiscard]] TickResult turn_checked(std::size_t index, uint32_t elapsed);

    /// Sizes the machine's storage for the prepared script.
    void size_program_storage();

    std::shared_ptr<const Program> program_;
    uint32_t identity_{};
    std::optional<Error> program_error_;
    Host* host_ = nullptr;
    std::vector<uint32_t> statics_;
    // Every context's stack, stack_slots_ slots each, allocated once with
    // the program.
    std::unique_ptr<uint32_t[]> stack_block_;
    std::size_t stack_slots_ = stack_capacity;
    std::unique_ptr<StoredContext[]> contexts_{};
    int32_t time_scale_ = unit::milliseconds_per_second;
    std::size_t thread_count_ = context_count;
    bool invalid_thread_count_ = false;
    std::array<OpcodeBinding, opcode_binding_limit> opcodes_{};
    MachineHooks hooks_{};
    int32_t last_unit_value_ = common_unit_value_last;
    std::size_t active_count_ = 0;

    struct AxisMotion {
        int32_t move_target = 0;
        int32_t move_speed = 0;
        uint32_t turn_target = 0;
        int32_t turn_speed = 0;
        int32_t spin_target_speed = 0;
        int32_t spin_acceleration = 0;
    };

    std::vector<AxisMotion> motions_;
    std::vector<uint8_t> piece_active_;
    bool motions_active_ = false;
    // The revision of the turn rates in motions_ (turn_revision).
    uint64_t turn_revision_ = 0;

    /// Sets an axis's turn rate, moving turn_revision on when it changes.
    ///
    /// @param[in,out] motion the axis
    /// @param speed the turn per tick, in angle words
    void set_turn_speed(AxisMotion& motion, int32_t speed) noexcept;

    /// Moves turn_revision on by one.
    void count_turn_change() noexcept;
    // The script faults noted: the first script_faults_noted_, those from
    // script_faults_cleared_ on not yet cleared.
    std::array<ScriptFault, limit::script_faults> script_faults_{};
    std::size_t script_faults_noted_ = 0;
    std::size_t script_faults_cleared_ = 0;

    /// Notes a script fault, unless its word is noted already or
    /// limit::script_faults are.
    ///
    /// @param fault what the script got wrong, and where
    void note_script_fault(const ScriptFault& fault);

    /// Ends a context's script where 3.1c's interpreter does at a word that
    /// is no instruction: the context stops and leaves the active count,
    /// keeping its words, and no caller waiting on it is woken. A RETURN in
    /// that context's slot by a later script, or a SIGNAL that stops one
    /// there, wakes such a caller, as in 3.1c.
    ///
    /// @param index context index
    void end_script(std::size_t index);

    /// Claims the lowest free context for a script.
    ///
    /// The context becomes active at the script's entry point with stack
    /// pointer -1, signal mask 1 and no return callback.
    ///
    /// @param script_index index in the entry-point table
    /// @return the context index, or nullopt for a bad index or a full pool
    [[nodiscard]] std::optional<std::size_t> allocate_context(uint32_t script_index);
    /// Makes every context waiting on a child active again.
    ///
    /// @param child index of the child context that stopped
    void wake_callers(std::size_t child);
    /// Integrates move, turn and spin targets for active pieces.
    ///
    /// Does nothing without a host, with no motion active or with elapsed 0.
    /// Angles wrap at 16 bits; a piece stays active while any axis has not
    /// reached its target.
    ///
    /// @param elapsed scheduler ticks since the previous update
    void advance_motions(uint32_t elapsed);
    /// Interprets one active context until it stops, sleeps, waits or faults.
    ///
    /// @param index context index
    /// @param[in,out] instructions instructions executed so far this tick
    /// @param instruction_budget limit on instructions
    /// @return the fault, or nullopt
    [[nodiscard]] std::optional<Error>
    execute_context(std::size_t index, std::size_t& instructions, std::size_t instruction_budget);
    /// Runs one caller-supplied opcode, or reports why it could not.
    ///
    /// @param index context index
    /// @param effect what the binding does
    /// @return the fault, or nullopt when the instruction completed
    [[nodiscard]] std::optional<Error> execute_binding(std::size_t index, OpcodeEffect effect);
    /// Finds the binding for one masked opcode word.
    ///
    /// @param masked_op opcode word with the dispatch mask applied
    /// @return the binding, or null when none replaces that word
    [[nodiscard]] const OpcodeBinding* binding_for(uint32_t masked_op) const noexcept;
};

} // namespace oa::sim::script_vm
