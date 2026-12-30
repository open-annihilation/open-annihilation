// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mana and cloak for one unit, veteran levels for the current selection, the wind command, a
// unit definition's key, and the live game speed.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/cache.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::core::commands {

/// Token count of one console command. The tokens themselves are read through
/// the hooks. Token 0 is the command name.
struct ConsoleCommand {
    int32_t count = 0;
};

/// Reads one token as an integer or as a floating value.
///
/// An index below 0 or at or above the token count returns the fallback. Any
/// other index returns the token's parsed value.
struct ConsoleHooks {
    void* context = nullptr;
    int32_t (*token_int)(
        void* context, const ConsoleCommand& command, int32_t index, int32_t fallback
    ) noexcept = nullptr;
    double (*token_float)(
        void* context, const ConsoleCommand& command, int32_t index, double fallback
    ) noexcept = nullptr;
};

/// Prints one usage line.
///
/// `print_line` stores `text` in the chat ring with the tick. `second` is kept
/// as its low four bits in the line's flag byte. `third` is stored as a 16-bit
/// value. `fourth` is used as its low byte, the seat the line is from; 10 is
/// the value for which no arrival sound is played. The console passes 2, then
/// 0, then 10.
struct UsageHooks {
    void* context = nullptr;
    void (*print_line)(
        void* context, const char* text, int32_t second, int32_t third, int32_t fourth
    ) noexcept = nullptr;
};

/// Adds mana up to the unit's current limit.
///
/// @param[in,out] unit current mana and maximum
/// @param amount mana to add, which may be negative
/// @quirk The sum is compared before rounding to a float. An unordered comparison keeps the sum.
void util_add_clamped_to_cap(KingdomsUnit& unit, float amount) noexcept;

/// Deducts a cost unless it strictly exceeds the balance.
///
/// @param[in,out] unit owner of the balance
/// @param cost amount to spend
/// @return one if spent and zero if the cost exceeded the balance
/// @quirk An unordered comparison still spends the cost.
[[nodiscard]] uint8_t util_spend_if_covered(KingdomsUnit& unit, float cost) noexcept;

/// Sets or clears one bit of the unit's activity.
///
/// Only the low byte of `bit` counts. A `mode` of 0 clears that bit and any
/// other value sets it. A change can start a script and send a record. This
/// caller passes bit 4, with mode 1 to set it or mode 0 to clear it, and does
/// not read the activity afterwards.
struct ActivityHooks {
    void* context = nullptr;
    void (*send)(void* context, KingdomsUnit& unit, uint8_t bit, int32_t mode) noexcept = nullptr;
};

/// One selected unit and the definition its reference names.
struct SelectedUnit {
    KingdomsUnit* unit = nullptr;
    const KingdomsUnitDef* definition = nullptr;
};

/// Yields the next selected unit of the local seat.
///
/// Returns false when the walk is finished. The walk keeps a unit that is
/// alive, not marked with the bit that hides it from this list, and marked
/// selected. The store needs one entry for each unit in that seat's window.
/// Placement stops once the seat reaches `KingdomsGame.units_per_player`, so
/// that many entries is enough. A further unit ends the program and names
/// the list.
struct SelectionHooks {
    void* context = nullptr;
    bool (*next_selected)(void* context, SelectedUnit& out) noexcept = nullptr;
};

#pragma pack(push, 1)

/// Live game speed and the target it is catching.
///
/// The bytes before the target are carried with the record. These routines
/// read and write the target and the live speed only.
struct GameSpeed {
    uint8_t block_before_target[0x14]{};
    int32_t target{};
    int32_t live{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(GameSpeed, 0x1c);
OA_ASSERT_OFFSET(GameSpeed, target, 0x14);
OA_ASSERT_OFFSET(GameSpeed, live, 0x18);

/// Recharges mana, and spends cloak mana while a unit stays cloaked.
///
/// A unit that is not alive is left as it is, and no activity is sent.
/// While `build_remaining` is zero of either sign, or is not a number, the
/// definition's mana recharge is added to the current mana and clamped to
/// the current cap. A denormal or an infinity does not recharge.
///
/// A cloaked unit whose cloak spend is not held, and whose cloak retry tick
/// is at or before the simulation tick, spends cloak mana. Bits 2 and 3 of
/// the unit flags, either one, select the moving cloak cost. Both clear
/// selects the standing cost. The other low flag bits do not. When the cost
/// is not strictly above the current mana, including when the cost is not a
/// number, the cost is spent, activity bit 4 is set, and the routine
/// returns. Otherwise the retry tick becomes the later of its old value and
/// the simulation tick plus 90, wrapping as an unsigned sum, and activity
/// bit 4 is cleared. A retry tick still in the future skips the spend and
/// clears the bit. Any other alive unit clears the bit.
///
/// The retry tick is stored in `unit.callback_cleared`.
///
/// @param[in,out] unit unit whose mana and activity are updated
/// @param definition definition the unit's reference names
/// @param game match whose simulation tick is read
/// @param activity activity bit sent for the cloak spend
/// @quirk Zero of either sign, and a value that is not a number, recharge.
/// @quirk A cloak cost that is not a number is spent.
void sim_tick_mana_and_cloak(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsGame& game,
    const ActivityHooks& activity
) noexcept;

/// Clamps a veteran level and stores it on every selected unit.
///
/// Two or more tokens parse token 1, with fallback 0. Fewer tokens use
/// `experience_cap`. A level below 0 becomes 0, and a level above the cap
/// then becomes the cap, so a negative cap is kept. Each selected unit then
/// takes that level. The definition is the one the unit's reference names.
/// The store is filled from the start and `stored` is how many were written.
///
/// @param command command whose token count is read
/// @param experience_cap highest level, and the level used when no token is given
/// @param store room for the selection; one entry per unit of the seat
/// @param[out] stored how many selected units were written
/// @param console token parser
/// @param selection walk of the local seat's selection
/// @quirk A negative cap is applied after the floor of 0, so the level can be negative.
void sim_set_selected_experience(
    const ConsoleCommand& command,
    int32_t experience_cap,
    std::span<SelectedUnit> store,
    std::size_t& stored,
    const ConsoleHooks& console,
    const SelectionHooks& selection
) noexcept;

/// Stores a wind speed and direction, the scaled components, and the next change.
///
/// Fewer than three tokens prints `usage : wind speed direction` and returns.
/// The three numbers passed with that line are 2, then 0, then 10. Otherwise
/// token 1 is the speed, and token 2 is the direction,
/// stored as its low 16 bits. The scaled sine of that direction becomes
/// `wind_x` and the scaled cosine becomes `wind_y`. The caller's generator
/// advances once: the state becomes state times 214013 plus 2531011, and the
/// draw is the low 15 bits of the high half. When the absolute value of
/// `wind_y` is greater than `wind_x`, the gap is (draw times 6 divided by
/// 32768, plus 3) times 30 ticks. Otherwise, including when the two are
/// equal, the gap uses 10 and 5 in place of 6 and 3. The division truncates
/// toward zero. The gap is added to the simulation tick as a 32-bit sum and
/// stored in `wind_next`. The wind-changed bit is set and the rest of that
/// word is kept.
///
/// @param command command whose token count is read
/// @param[in,out] game match whose wind and tick are read and written
/// @param[in,out] generator caller-owned generator state
/// @param console token parser
/// @param usage usage line printed when the speed or the direction is missing
void sim_command_set_wind(
    const ConsoleCommand& command,
    KingdomsGame& game,
    uint32_t& generator,
    const ConsoleHooks& console,
    const UsageHooks& usage
) noexcept;

/// Copies one unit definition's key into `destination` and ends it with 0.
///
/// The index keeps its low 16 bits. There is no check against the definition
/// count. A key shorter than 32 bytes is filled out with 0. A key with no
/// zero in its 32 bytes keeps its first 31 bytes, and the last byte is 0.
///
/// @param[out] destination 32 bytes that receive the key
/// @param table definition array the match's unit-definition slot names
/// @param index definition index; the high half is ignored
void sim_copy_unit_def_name(
    char (&destination)[32], const KingdomsUnitDef* table, uint32_t index
) noexcept;

/// Snaps the live game speed to the target and clears the leftover clock.
///
/// A mission kind of 3 stores 10 as the target first. Any other kind leaves
/// the target. The live speed then becomes the target, and the match clock's
/// leftover fraction becomes zero.
///
/// The caller passes the mission kind.
///
/// @param[in,out] speed target and live game speed
/// @param[in,out] game match whose leftover clock fraction is cleared
/// @param mission_kind kind of the current mission; 3 stores a target of 10
void sim_snap_game_speed(GameSpeed& speed, KingdomsGame& game, int32_t mission_kind) noexcept;

} // namespace oa::kingdoms::sim::core::commands
