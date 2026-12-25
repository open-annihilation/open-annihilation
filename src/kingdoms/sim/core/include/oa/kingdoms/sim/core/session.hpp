// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A received unit state, hostile seats, shutting a match down, and one frame.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::remote {
struct BitCursor;
}

namespace oa::kingdoms::sim::core::units {
struct UnitEnv;
}

namespace oa::kingdoms::sim::map {
struct FootprintHooks;
struct LoadedMapHooks;
struct LoadedPictures;
struct MapWorld;
} // namespace oa::kingdoms::sim::map

namespace oa::kingdoms::sim::movement {
struct Motion;
}

namespace oa::kingdoms::sim::core::session {

/// Names the session routines that have no body yet.
///
/// @return an empty list: the eight routines of this group have bodies
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

/// Message kind and activity modes used to apply a complete unit update.
inline constexpr uint8_t spawn_message_kind = 6;
inline constexpr uint32_t activity_or_mode = 1;
inline constexpr uint32_t activity_and_mode = 0;

/// Bit of the link flags set once a host-drop notice has been raised.
inline constexpr uint16_t link_drop_noted = 0x0010u;

#pragma pack(push, 1)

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
OA_ASSERT_OFFSET(CarryLink, lead, 0);
OA_ASSERT_OFFSET(CarryLink, slot, 1);
OA_ASSERT_OFFSET(CarryLink, other, 3);
OA_ASSERT_OFFSET(CarryLink, piece, 5);
OA_ASSERT_OFFSET(CarryLink, occupy, 6);

/// Frames drawn since the clock started, and the clock reading at the start.
///
/// The two fields sit next to each other. The double is four bytes after the
/// count.
struct FrameClock {
    uint32_t frames{};
    double started_at{};
};

OA_ASSERT_SIZE(FrameClock, 12);
OA_ASSERT_OFFSET(FrameClock, frames, 0);
OA_ASSERT_OFFSET(FrameClock, started_at, 4);

#pragma pack(pop)

/// Writes one English clock stamp, newline included.
///
/// The nine words are the broken-down time: seconds, minutes, hours, day of
/// the month, month from January as 0, years since 1900, weekday from Sunday
/// as 0, day of the year, and the daylight flag. The day of the month is two
/// digits. The year day and the daylight flag are accepted and not written.
/// The day and the month are not range-checked.
///
/// @param out buffer that receives the text
/// @param room bytes available at `out`, including the terminating NUL
/// @param sec seconds
/// @param min minutes
/// @param hour hours
/// @param day day of the month
/// @param month month, January as 0
/// @param year years since 1900
/// @param weekday weekday, Sunday as 0
/// @param yday day of the year; not written
/// @param isdst daylight flag; not written
void format_clock_text(
    char* out,
    std::size_t room,
    int sec,
    int min,
    int hour,
    int day,
    int month,
    int year,
    int weekday,
    int yday,
    int isdst
) noexcept;

/// The info block a seat names. The seat's owner binds this.
struct SeatInfoHooks {
    void* context{};

    /// Returns the info block, or null. A null result ends the program.
    ///
    /// The drop seat is checked against the player table before this is called.
    KingdomsPlayerInfo* (*info_at)(void* context, const KingdomsPlayer& player){};
};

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
    uint32_t (*read_bits)(void* context, remote::BitCursor& cursor, int32_t width){};

    /// Reads a signed field of `width` bits. Must be set.
    ///
    /// Same object and stack argument as read_bits. The result is the whole
    /// register, sign-extended from the top bit of the field.
    int32_t (*read_signed_bits)(void* context, remote::BitCursor& cursor, int32_t width){};

    /// Clears the second word of the unit's script machine. Must be set
    /// once a unit has been placed or spawned.
    ///
    /// The script module binds this. The program writes 0 there.
    void (*clear_script_word)(void* context, KingdomsUnit& unit){};

    /// The motion record the unit names. Must be set when the unit has motion.
    ///
    /// The movement module binds this. A null record ends the program. A unit
    /// whose motion field is 0 does not ask.
    movement::Motion* (*motion_record)(void* context, KingdomsUnit& unit){};

    /// Attaches or detaches the unit named by the link. Must be set.
    ///
    /// The link is the first stack argument. The flag is the second and is 1.
    /// The word at byte 1 of the link and the word at byte 3 are the slots.
    /// The return is ignored.
    void (*reparent)(void* context, const CarryLink* link, uint32_t flag){};

    /// The unit a unit reference names. Must be set when a carrier slot is
    /// read and the unit's carrier word is not 0.
    ///
    /// The match owner binds this. The carrier word is compared by the unit it
    /// names: the link is kept when that unit is the live unit at the received
    /// carrier slot and the piece is the same. A null result ends the program.
    KingdomsUnit* (*unit_at)(void* context, oa_ref32 unit){};

    /// Activity changes use the orders module's script, seat and notice calls.
    orders::IssueOrderHooks activity{};
};

/// Calls made while match phase 3 is stored.
struct PhaseHooks {
    void* context{};

    /// Reads the session kind. Must be set.
    ///
    /// The mission pointer is the object. The result is the whole register:
    /// the first 32-bit word of that object.
    uint32_t (*session_kind)(void* context, uint32_t mission){};

    /// Rebuilds the per-seat alliance bytes. Must be set.
    ///
    /// The object is the one word returned by the seat reset. The match
    /// owner rebuilds both alliance rows. No result is used.
    void (*alliance_rebuild)(void* context, uint32_t* object){};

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

    /// Releases the palette and the sounds. Each must be set.
    void (*release_palette)(void* context){};
    void (*release_sound)(void* context){};

    /// Releases one map. Must be set. The map owner binds this.
    void (*release_map)(void* context){};

    /// Clears the console label table. Must be set.
    ///
    /// The shared table lives in src/totala/ui/console and is not called from here.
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

/// State and services shared with the simulation step of this frame.
struct FrameStep {
    tick::MatchClock& clock;
    commands::GameSpeed& speed;
    const tick::InputHold& input;
    const tick::TickRecords& records;
    const tick::TickHooks& calls;
};

/// Calls made while one frame is pumped.
struct PumpHooks {
    void* context{};

    /// Reads input for the rendered view. Must be set. No argument.
    void (*render_view)(void* context){};

    /// Seconds on the frame clock. Must be set.
    ///
    /// The result is the floating value stored for the comparison and the log.
    double (*frame_seconds)(void* context){};

    /// Bytes currently mapped. Must be set when the timing line is written.
    ///
    /// The result is the whole register. The line keeps that value shifted
    /// right by 10.
    uint32_t (*mapped_bytes)(void* context){};

    /// Shows the finished timing line. Must be set when the line is written.
    void (*debug_line)(void* context, const char* text){};

    /// Writes the finished timing line. The application binds this.
    ///
    /// Called after the debug line, with the same text. This module does not
    /// open the file.
    void (*write_timing_file)(void* context, const char* text){};

    /// Session kind. Must be set. Same contract as PhaseHooks::session_kind.
    uint32_t (*session_kind)(void* context, uint32_t mission){};

    /// Leaves the match. Must be set on a drop or a restart. No argument.
    void (*leave_match)(void* context){};

    /// Opens the end-of-match object. The screen module binds this.
    ///
    /// The program asks for 159 bytes and, when that block is not null,
    /// constructs the end-of-match object on it. A null block is returned as
    /// 0. This routine returns at once either way, so the closing sample is
    /// not taken and the match is not restarted.
    uint32_t (*open_end_match)(void* context){};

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
    /// The result is the whole register. Only the low byte is the seat. A low
    /// byte outside the player table ends the program.
    uint32_t (*drop_seat)(void* context){};

    /// Opens the drop object. The screen module binds this.
    ///
    /// The program asks for 171 bytes and, when that block is not null,
    /// constructs the drop object on it. The flag is 0 or 1. A null block is
    /// returned as 0. This routine sets the noted bit either way and returns,
    /// so the closing sample is not taken.
    uint32_t (*open_drop)(void* context, uint32_t flag){};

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
    /// The mission pointer is the object. The result is the name. A name of
    /// 256 bytes or more ends the program.
    const char* (*mission_name)(void* context, uint32_t mission){};

    /// Reloads the mission under the copied name. Must be set for session kind 2.
    ///
    /// The mission pointer is the object. The copied name is the stack argument.
    void (*reload_named)(void* context, uint32_t mission, const char* name){};

    /// Stores the match phase. Must be set on a restart. Same contract as
    /// PhaseHooks::set_phase. This routine passes 1.
    void (*set_phase)(void* context, int32_t phase){};
};

/// Applies one full unit state from a bit stream.
///
/// A type field whose low 16 bits are zero removes a dying unit, or sends
/// death for a live unit that is not dying, and returns. A set skip bit
/// returns before any field is written. Otherwise the positions, the bank,
/// the heading, the pitch and the speed are read. A positive maximum speed
/// scales one byte and shifts the signed product right by 16. A carrier
/// slot of zero, or a carrier that is missing or not alive, returns before
/// the unit is placed. A unit whose type or life does not match is spawned
/// from a message; a null spawn returns. Health, one build-fraction byte,
/// the activity byte and the veteran level follow. The fraction byte times the
/// float 1/255, compared in double precision with the stored fraction, replaces
/// a different one and marks the unit (flag 0x800); a stored fraction that is
/// not a number stays. The script machine's second word is cleared. A unit with no motion
/// returns before the motion words.
///
/// @param env units, definitions, and the calls a spawn or a removal reaches
/// @param cursor bit stream, advanced as fields are read
/// @param unit unit the state names; a spawn may select a different unit
/// @param experience_bits width of the veteran-level field
/// @param world plots the place reads when the cell or the occupy code changes
/// @param footprints calls the place reaches when the cell or the occupy code changes
/// @param hooks calls reached from this routine
void sim_apply_full_unit_state(
    units::UnitEnv& env,
    remote::BitCursor& cursor,
    KingdomsUnit& unit,
    uint32_t experience_bits,
    const map::MapWorld& world,
    const map::FootprintHooks& footprints,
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
/// @param info resolves each seat's info block
/// @return 1 when the warmup has passed and no hostile seat remains
[[nodiscard]] uint32_t
sim_no_active_enemy_after_warmup(const KingdomsGame& game, const SeatInfoHooks& info) noexcept;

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
/// pointer. The loaded pictures are released after the map. The settings
/// object is released only when `settings` is not null. The input block is
/// always freed.
///
/// @param game match whose messages and input block are released
/// @param settings settings object, or 0 when there is none
/// @param pictures picture tables released with the loaded map
/// @param maps surface and picture releases the loaded map reaches
/// @param hooks calls reached from this routine
void sim_shutdown_match(
    KingdomsGame& game,
    uint32_t settings,
    map::LoadedPictures& pictures,
    const map::LoadedMapHooks& maps,
    const ShutdownHooks& hooks
) noexcept;

/// Stores match phase 3, rebuilding alliances outside session kind 1.
///
/// The phase store is the hook's. This routine does not write the match
/// phase itself. Kind 1 skips the alliance work. The initial reset takes
/// flag zero, leaving both rows alone until the rebuild. The one-word
/// object expires as soon as the rebuild returns.
///
/// @param game match whose mission is read
/// @param hooks calls reached from this routine
void sim_set_match_phase_3(KingdomsGame& game, const PhaseHooks& hooks) noexcept;

/// Tells whether a seat's player still takes part in the match.
///
/// @param player the seat
/// @return whether it has an owner, and units or none built yet
[[nodiscard]] bool sim_seat_plays(const KingdomsPlayer& player) noexcept;

/// Ends a match whose local player has a result, or asks that player to watch it.
///
/// Nothing happens without the lost-link bit. A session kind other than 3 leaves
/// at once. In kind 3 the first pass marks the local setup as watching and sends
/// it. While other people play, it opens the notice for a machine with computer
/// players, or the question where the host allows watching. Later passes go on
/// for as long as the local player watches and other people play. Leaving then
/// rejects the machine's own computer players.
///
/// @param[in,out] game match whose link flags are read
/// @param info resolves a seat's info block
/// @param hooks the services from session_kind through notify_drop
/// @return whether the match was left or the notice or question opened
bool sim_end_lost_match(
    KingdomsGame& game, const SeatInfoHooks& info, const PumpHooks& hooks
) noexcept;

/// Pumps one frame, writes the timing line, and leaves or reloads the match.
///
/// The frame count steps by one. The timing line is written when the autostop
/// switch is set and the second autostop reading plus the clock start is
/// below the frame clock, and the lost-link bit is set then. A sum equal to
/// the clock does not write the line. A lost link of session kind other than
/// 3 leaves the match and opens the end-of-match object. Kind 3 raises the
/// drop notice once, then walks the seats. After that walk the kind is read
/// again: kind 3 sends the notice and then leaves, and any other kind leaves
/// without the notice. A null block returns at once. A restart of kind 1 or 2
/// reloads the mission and stores phase 1. Both phase samples use slot 21,
/// and only when phase marks are on. No return on the leave path takes the
/// closing sample.
///
/// @param game match that is pumped
/// @param clock frame count and the clock reading the match started from
/// @param step clock, speed, input and services for the frame and seat setup
/// @param info resolves a seat's info block on the drop path
/// @param hooks calls reached from this routine
/// @quirk A clock reading that is not a number writes the timing line.
void sim_pump_match_frame(
    KingdomsGame& game,
    FrameClock& clock,
    const FrameStep& step,
    const SeatInfoHooks& info,
    const PumpHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::core::session
