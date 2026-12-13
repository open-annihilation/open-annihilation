// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A received unit state, hostile seats, shutting a match down, and one frame.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::session {

/// Routines of this group that have no body yet.
inline constexpr std::array<std::string_view, 0> session_not_implemented = {};

/// Names the session routines that have no body yet.
///
/// @return an empty list; every routine of this group has a body
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return session_not_implemented;
}

/// Set on the unit when a received build fraction replaces the stored one.
inline constexpr uint32_t full_state_build_bit = 0x800u;

/// Bit of the link flags set once a host-drop notice has been raised.
inline constexpr uint16_t link_drop_noted = 0x0010u;

#pragma pack(push, 1)

/// Words a full unit state reads, one bit at a time.
///
/// `words` is the stream. `index` selects the current word. `bit` is the next
/// bit in that word, from 0 through 31. A bit past 31 steps to the next word.
struct BitCursor {
    const uint32_t* words{};
    uint32_t index{};
    uint32_t bit{};
};

/// One spawned unit, packed the way the spawn message carries it.
///
/// The kind byte is 6. The type and the slot follow, then three positions in
/// 16.16, the bank and heading packed as one word, the pitch, the speed, and
/// the low two bits of the occupy code.
struct SpawnState {
    uint8_t kind{};
    uint16_t type_id{};
    uint16_t slot{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    uint32_t orientation{};
    uint16_t pitch{};
    int32_t speed{};
    uint32_t occupy{};
};

OA_ASSERT_SIZE(SpawnState, 31);
OA_ASSERT_OFFSET(SpawnState, kind, 0);
OA_ASSERT_OFFSET(SpawnState, type_id, 1);
OA_ASSERT_OFFSET(SpawnState, slot, 3);
OA_ASSERT_OFFSET(SpawnState, pos_x, 5);
OA_ASSERT_OFFSET(SpawnState, pos_y, 9);
OA_ASSERT_OFFSET(SpawnState, pos_z, 13);
OA_ASSERT_OFFSET(SpawnState, orientation, 17);
OA_ASSERT_OFFSET(SpawnState, pitch, 21);
OA_ASSERT_OFFSET(SpawnState, speed, 23);
OA_ASSERT_OFFSET(SpawnState, occupy, 27);

/// A carry link. The first byte is not read. The slot at byte 1 is this unit.
/// The slot at byte 3 is the carrier, or 0 when the unit is being detached.
/// The piece and the occupy byte follow.
struct CarryLink {
    uint8_t lead{};
    uint16_t slot{};
    uint16_t other{};
    int8_t piece{};
    uint8_t occupy{};
};

OA_ASSERT_SIZE(CarryLink, 7);
OA_ASSERT_OFFSET(CarryLink, slot, 1);
OA_ASSERT_OFFSET(CarryLink, other, 3);
OA_ASSERT_OFFSET(CarryLink, piece, 5);
OA_ASSERT_OFFSET(CarryLink, occupy, 6);

/// Motion words a full state writes.
///
/// The first received word is stored at byte 0x20, then the words at bytes 8,
/// 12 and 16. Two following bits set bit 11 and bit 12 of the word at byte
/// 0x36. Every other bit of that word is kept.
struct ReceivedMotion {
    uint8_t before_low[8]{};
    uint32_t low{};
    uint32_t mid{};
    uint32_t high{};
    uint8_t before_extra[12]{};
    uint32_t extra{};
    uint8_t before_flags[18]{};
    uint16_t flags{};
};

OA_ASSERT_SIZE(ReceivedMotion, 0x38);
OA_ASSERT_OFFSET(ReceivedMotion, low, 0x8);
OA_ASSERT_OFFSET(ReceivedMotion, mid, 0xc);
OA_ASSERT_OFFSET(ReceivedMotion, high, 0x10);
OA_ASSERT_OFFSET(ReceivedMotion, extra, 0x20);
OA_ASSERT_OFFSET(ReceivedMotion, flags, 0x36);

/// The word a received state clears on the unit's script machine.
///
/// KingdomsUnit::script_machine points at this record. Only the second word
/// is written.
struct ScriptMachineHold {
    uint32_t kept{};
    uint32_t cleared{};
};

OA_ASSERT_SIZE(ScriptMachineHold, 8);
OA_ASSERT_OFFSET(ScriptMachineHold, cleared, 4);

/// Frames drawn since the clock started, and the clock reading at the start.
///
/// The two fields sit next to each other. The double is four bytes after the
/// count.
struct FrameClock {
    uint32_t frames{};
    double started_at{};
};

OA_ASSERT_SIZE(FrameClock, 12);
OA_ASSERT_OFFSET(FrameClock, started_at, 4);

#pragma pack(pop)

/// Calls made while a full unit state is applied.
///
/// Every function must be set. A call through an unset one ends the program
/// and names the hook. The program has no path that skips a call it reaches.
struct ApplyHooks {
    void* context{};

    /// Reads `width` bits from the cursor and advances it. Must be set.
    ///
    /// The cursor is the object. The width is the stack argument. The result
    /// is the whole register: the low `width` bits, except a width of at least
    /// 32 taken when the bit index is 0, which returns the current word and
    /// steps to the next word. A read that crosses a word takes the rest of
    /// the current word and the low bits of the next.
    uint32_t (*read_bits)(void* context, BitCursor* cursor, uint32_t width){};

    /// Reads a signed field of `width` bits. Must be set.
    ///
    /// Same object and stack argument as read_bits. The result is the whole
    /// register, sign-extended from the top bit of the field.
    int32_t (*read_signed_bits)(void* context, BitCursor* cursor, uint32_t width){};

    /// Scales one speed byte. Must be set.
    ///
    /// The byte is the stack argument. The result is the whole register: the
    /// byte plus 900, shifted left 16 as a signed value, multiplied by one
    /// thousandth, and truncated toward zero.
    int32_t (*scale_speed)(void* context, uint32_t byte){};

    /// Places the unit at the three positions with the occupy code. Must be set.
    ///
    /// Five stack arguments: the unit, then x, y, z, and the two-bit code.
    /// The return is ignored.
    void (*place)(
        void* context, KingdomsUnit& unit, int32_t x, int32_t y, int32_t z, uint32_t occupy
    ){};

    /// Spawns a unit from a message for a seat. Must be set.
    ///
    /// The seat is the first stack argument and only its low byte is read: a
    /// seat of 10 or more is rejected, and so is a seat that is empty, not in
    /// status 1, 2 or 3, or whose index is 10. The message is the second
    /// argument. The result is the whole register, a unit pointer or null.
    KingdomsUnit* (*spawn)(void* context, uint32_t seat, const SpawnState* message){};

    /// Sends the death of a live unit. Must be set.
    ///
    /// The unit and a zero code are the stack arguments. The return is ignored.
    void (*send_death)(void* context, KingdomsUnit& unit, uint32_t code){};

    /// Steps one dying unit. Must be set.
    ///
    /// The unit is the stack argument. The return is ignored.
    void (*step_unit)(void* context, KingdomsUnit& unit){};

    /// Attaches or detaches the unit named by the link. Must be set.
    ///
    /// The link is the first stack argument. The flag is the second and is 1.
    /// The word at byte 1 of the link and the word at byte 3 are the slots.
    /// The return is ignored.
    void (*reparent)(void* context, const CarryLink* link, uint32_t flag){};

    /// Stores one activity byte. Must be set.
    ///
    /// The unit is the object. The value and the mode are the stack arguments.
    /// A nonzero mode stores the old byte ORed with the value's low byte. A
    /// zero mode stores the old byte ANDed with the complement of the value's
    /// low byte. When the byte changes, the hook runs the script and network
    /// work for that change. The return is ignored.
    void (*set_activity)(void* context, KingdomsUnit& unit, uint32_t value, uint32_t mode){};
};

/// Calls made while match phase 3 is stored.
struct PhaseHooks {
    void* context{};

    /// Reads the session kind. Must be set.
    ///
    /// The mission pointer is the object. The result is the whole register:
    /// the first 32-bit word of that object.
    uint32_t (*session_kind)(void* context, uint32_t mission){};

    /// Opens the alliance rebuild. Must be set.
    ///
    /// The one-word object is the object register. The byte is the stack
    /// argument. A zero byte does not walk the seats. The return is ignored.
    void (*alliance_begin)(void* context, uint32_t* object, uint32_t byte){};

    /// Rebuilds the per-seat alliance bytes. Must be set.
    ///
    /// The same one-word object is the object register. No stack argument.
    void (*alliance_rebuild)(void* context, uint32_t* object){};

    /// Finishes the alliance rebuild. Must be set.
    ///
    /// The same object. The hook returns at once. No stack argument.
    void (*alliance_finish)(void* context, uint32_t* object){};

    /// Stores the match phase. Must be set.
    ///
    /// The phase is the stack argument. An argument other than 1 is stored as
    /// the match phase. An argument of 1 may play a movie and then stores 1.
    /// The return is ignored.
    void (*set_phase)(void* context, int32_t phase){};
};

/// Calls made while a match is shut down.
struct ShutdownHooks {
    void* context{};

    /// The desktop object, or null. Must be set. The result is the whole register.
    uint32_t (*desktop)(void* context){};

    /// Closes the desktop. Must be set.
    ///
    /// The desktop pointer is the object. The result is the whole register, a
    /// child pointer or null.
    uint32_t (*close_desktop)(void* context, uint32_t desktop){};

    /// Releases the presentation state. Must be set. No argument.
    void (*release_present)(void* context){};

    /// Dismisses the desktop child. Must be set when the child pointer is not null.
    ///
    /// The child is the object. The stack argument is 1. The hook removes
    /// that argument. The object's first word is a table and this is its first
    /// entry. The return is ignored.
    void (*dismiss)(void* context, uint32_t child, uint32_t code){};

    /// Releases the palette, the sounds, the map, and the packet ring. Each must be set.
    void (*release_palette)(void* context){};
    void (*release_sound)(void* context){};
    void (*release_map)(void* context){};
    void (*release_packets)(void* context){};

    /// Clears the console label table. Must be set.
    ///
    /// The shared table lives in src/ui/console and is not called from here.
    void (*clear_labels)(void* context){};

    /// Releases the cursor and the fog. Each must be set.
    void (*release_cursor)(void* context){};
    void (*release_fog)(void* context){};

    /// Releases the message ring. Must be set.
    ///
    /// The first message is the stack argument. The return is ignored.
    void (*release_messages)(void* context, KingdomsMessage* first){};

    /// Releases the mission files, the unit files, and the file table. Each must be set.
    void (*release_mission_files)(void* context){};
    void (*release_units)(void* context){};
    void (*release_files)(void* context){};

    /// Releases the settings object. Must be set when that pointer is not null.
    ///
    /// The settings pointer is the object. No stack argument.
    void (*release_settings)(void* context, uint32_t settings){};

    /// Frees one object. Must be set.
    ///
    /// The pointer is the stack argument. The caller removes it. Called for
    /// the settings object when that pointer is not null, and always for the
    /// input block.
    void (*free_object)(void* context, uint32_t object){};
};

/// Calls made while one frame is pumped.
struct PumpHooks {
    void* context{};

    /// Reads input for the rendered view. Must be set. No argument.
    void (*render_view)(void* context){};

    /// Takes one phase sample. Must be set when phase marks are on.
    ///
    /// The phase timer is the object. The slot is the stack argument. The hook
    /// returns at once when the timer's sampling word is 0. The return
    /// is ignored.
    void (*mark_phase)(void* context, KingdomsPhaseTimer& timer, uint32_t slot){};

    /// Prepares and runs the ticks of this frame. Must be set. No argument.
    void (*pump_frame)(void* context){};

    /// Seconds on the frame clock. Must be set.
    ///
    /// The result is the floating value stored for the comparison and the log.
    double (*frame_seconds)(void* context){};

    /// Reads the autostop switch. Must be set.
    ///
    /// The result is the whole register, as a signed count of seconds. Zero
    /// skips the timing line. A second call, made only when the first was not
    /// zero, is the deadline added to the clock's start.
    int32_t (*read_autostop)(void* context){};

    /// Bytes currently mapped. Must be set when the timing line is written.
    ///
    /// The result is the whole register. The line keeps that value shifted
    /// right by 10.
    uint32_t (*mapped_bytes)(void* context){};

    /// Shows the finished timing line. Must be set when the line is written.
    void (*debug_line)(void* context, const char* text){};

    /// Session kind. Must be set. Same contract as PhaseHooks::session_kind.
    uint32_t (*session_kind)(void* context, uint32_t mission){};

    /// Leaves the match. Must be set on a drop or a restart. No argument.
    void (*leave_match)(void* context){};

    /// Finds a window by its id. Must be set on a drop.
    ///
    /// The id is the stack argument. The result is the whole register, a
    /// window pointer or null. The caller removes the argument.
    uint32_t (*find_window)(void* context, uint32_t id){};

    /// Shows a window. Must be set when find_window did not return null.
    ///
    /// The window is the object. No stack argument.
    void (*show_window)(void* context, uint32_t window){};

    /// Whether the host-drop path continues. Must be set for session kind 3.
    ///
    /// The result is the whole register. Zero leaves the drop path.
    uint32_t (*host_still_connected)(void* context){};

    /// Prepares the drop notice. Must be set on the first drop pass. No argument.
    void (*prepare_drop)(void* context){};

    /// How many drops are pending. Must be set on a drop pass.
    ///
    /// The result is the whole register, read as a signed count.
    int32_t (*drop_count)(void* context){};

    /// A further pending-drop count. Must be set when the first count is positive
    /// and the local seat is not blocked from sending.
    int32_t (*pending_drop)(void* context){};

    /// The seat a drop names. Must be set when pending_drop is not positive.
    ///
    /// The result is the whole register. Only the low byte is the seat.
    uint32_t (*drop_seat)(void* context){};

    /// Sets a flag on a drop window. Must be set when the window was found.
    ///
    /// The window is the object. The flag is the stack argument, 0 or 1. The hook
    /// removes the argument.
    void (*set_window_flag)(void* context, uint32_t window, uint32_t flag){};

    /// Looks up a seat's network id. Must be set while walking seats on a later drop.
    ///
    /// The seat index is the stack argument and only its low byte is read. A
    /// low byte of 10, or a seat whose status is 0, returns all-ones. Any
    /// other seat returns the pointer of that seat's network id. The result
    /// is the whole register.
    uint32_t (*seat_id)(void* context, uint32_t seat){};

    /// Rejects the seat whose network id was just looked up. Must be set.
    ///
    /// The id is the first stack argument and the reason is the second. The hook
    /// removes both. The return is ignored.
    void (*reject_seat)(void* context, uint32_t id, uint32_t reason){};

    /// Sends the drop notice. Must be set when a drop leaves the match.
    ///
    /// Two stack arguments, 7 then 3. The hook removes both. The return is ignored.
    void (*notify_drop)(void* context, uint32_t first, uint32_t second){};

    /// A value saved across a kind-1 reload. Must be set for session kind 1.
    ///
    /// The mission pointer is the object. The result is the whole register.
    uint32_t (*mission_saved)(void* context, uint32_t mission){};

    /// A word applied on a kind-1 reload. Must be set for session kind 1.
    ///
    /// The mission pointer is the object. The result is the whole register.
    uint32_t (*mission_word)(void* context, uint32_t mission){};

    /// Applies the word from mission_word. Must be set for session kind 1.
    ///
    /// The mission pointer is the object. The word is the stack argument.
    void (*mission_apply)(void* context, uint32_t mission, uint32_t word){};

    /// Restores the value from mission_saved. Must be set for session kind 1.
    ///
    /// The mission pointer is the object. The saved value is the stack argument.
    void (*mission_restore)(void* context, uint32_t mission, uint32_t saved){};

    /// The mission name. Must be set for session kind 2.
    ///
    /// The mission pointer is the object. The result is the whole register, a
    /// pointer to the name.
    uint32_t (*mission_name)(void* context, uint32_t mission){};

    /// Reloads the mission under the copied name. Must be set for session kind 2.
    ///
    /// The mission pointer is the object. The copied name is the stack argument.
    void (*reload_named)(void* context, uint32_t mission, const char* name){};

    /// Runs after a kind-2 reload and before the phase store. Must be set. No argument.
    void (*after_reload)(void* context){};

    /// Stores the match phase. Must be set on a restart. Same contract as
    /// PhaseHooks::set_phase. This routine passes 1.
    void (*set_phase)(void* context, int32_t phase){};
};

/// Applies one full unit state from a bit stream.
///
/// A type field of zero steps a dying unit, or sends death for a live unit
/// that is not dying, and returns. A set skip bit returns before any field is
/// written. Otherwise the positions, the bank, the heading, the pitch and the
/// speed are read. A positive maximum speed scales one byte and keeps the
/// high half of that signed product. A carrier slot of zero, or a carrier
/// that is missing or not alive, returns before the unit is placed. A unit
/// whose type or life does not match is spawned from a message; a null spawn
/// returns. Health, the build fraction, the activity byte and the veteran
/// level follow. The build fraction is stored only when the 53-bit product
/// differs from the stored value as a number. The script machine's second
/// word is cleared. A unit with no motion returns before the motion words.
///
/// @param game match that holds the definitions, the unit array and the type width
/// @param cursor bit stream, advanced as fields are read
/// @param unit unit the state names; a spawn may select a different unit
/// @param experience_bits width of the veteran-level field
/// @param hooks calls reached from this routine
/// @quirk A stored build fraction that is not a number is left as it is, and
/// the build bit is not set.
void sim_apply_full_unit_state(
    KingdomsGame& game,
    BitCursor& cursor,
    KingdomsUnit& unit,
    uint32_t experience_bits,
    const ApplyHooks& hooks
) noexcept;

/// Returns 1 when the local seat is placed and no other seat is a hostile
/// one with a unit limit.
///
/// A local seat whose placement word is 0 returns 0. The local seat itself
/// is skipped. A seat the local seat is allied with is skipped. A seat whose
/// unit limit is 0 is skipped. Any other seat returns 0. After the ten seats,
/// the result is 1.
///
/// @param game match whose local seat and player rows are read
/// @return 1 when no hostile seat remains, otherwise 0
[[nodiscard]] uint32_t sim_local_has_no_enemy(const KingdomsGame& game) noexcept;

/// Returns 1 when the local seat is placed and its unit limit is 0.
///
/// A local seat whose placement word is 0 returns 0. The result is the whole
/// register, 0 or 1.
///
/// @param game match whose local seat is read
/// @return 1 when the placed local seat has a zero unit limit
[[nodiscard]] uint32_t sim_local_unit_limit_zero(const KingdomsGame& game) noexcept;

/// Returns 1 after the warmup when no occupied active seat is a hostile one.
///
/// Before tick 900 the result is 0. A seat is hostile when it is not the
/// local seat, it is occupied, its status is 1, 2 or 3, its index is not 10,
/// the open bit of its info flags is clear, and either its placement word is
/// 0 or it has a unit limit and the local seat is not allied with it.
///
/// @param game match whose tick, seats and info blocks are read
/// @return 1 when the warmup has passed and no hostile seat remains
[[nodiscard]] uint32_t sim_no_active_enemy_after_warmup(const KingdomsGame& game) noexcept;

/// Returns 0 before tick 900, and otherwise whether the local seat is wiped.
///
/// The tick test is unsigned. A tick of 900 or more uses the same rule as
/// sim_local_unit_limit_zero.
///
/// @param game match whose tick and local seat are read
/// @return 0 before the warmup, otherwise 1 when the local unit limit is 0
[[nodiscard]] uint32_t sim_local_unit_limit_zero_after_warmup(const KingdomsGame& game) noexcept;

/// Releases the desktop, the presentation, the map and the match files.
///
/// The desktop child is dismissed only when the close call returned a
/// pointer. The settings object is released only when `settings` is not null.
/// The input block is always freed.
///
/// @param game match whose messages and input block are released
/// @param settings settings object, or 0 when there is none
/// @param hooks calls reached from this routine
void sim_shutdown_match(KingdomsGame& game, uint32_t settings, const ShutdownHooks& hooks) noexcept;

/// Stores match phase 3, rebuilding alliances outside session kind 1.
///
/// The phase store is the hook's. This routine does not write the match
/// phase itself. Kind 1 skips the three alliance calls. The alliance object
/// is one word this routine does not read.
///
/// @param game match whose mission is read
/// @param hooks calls reached from this routine
void sim_set_match_phase_3(KingdomsGame& game, const PhaseHooks& hooks) noexcept;

/// Pumps one frame, writes the timing line, and leaves or reloads the match.
///
/// The frame count steps by one. The timing line is written when the autostop
/// switch is set and the second autostop reading plus the clock start is
/// below the frame clock, and the lost-link bit is set then. A lost link of
/// session kind other than 3 leaves the match. Kind 3 raises the drop notice
/// once, then walks the seats. A restart of kind 1 or 2 reloads the mission
/// and stores phase 1. Both phase samples use slot 21, and only when phase
/// marks are on. A return that shows a window does not take the closing sample.
///
/// @param game match that is pumped
/// @param clock frame count and the clock reading the match started from
/// @param hooks calls reached from this routine
/// @quirk A clock reading that is not a number writes the timing line.
void sim_pump_match_frame(KingdomsGame& game, FrameClock& clock, const PumpHooks& hooks) noexcept;

} // namespace oa::kingdoms::sim::core::session
