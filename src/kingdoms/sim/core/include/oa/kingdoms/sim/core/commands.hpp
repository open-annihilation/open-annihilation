// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mana and cloak for one unit, a heading's horizontal vector, the object-cache
// scale, veteran levels for the current selection, the wind command, a unit
// definition's key, and the live game speed.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/cache.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::core::commands {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> commands_not_implemented = {};

/// Names the routines of this unit that have no body yet.
///
/// @return an empty list; each routine of this unit has a body
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return commands_not_implemented;
}

/// Token count of one console command. The tokens themselves are read through
/// the hooks. Token 0 is the command name.
struct ConsoleCommand {
    int32_t count = 0;
};

/// Reads one token as a whole integer or as a floating value.
///
/// The object is the command. An index below 0 or at or above the token count
/// returns the fallback; the fallback is the whole value, not a low byte.
/// Any other index returns the token's parsed value, again the whole value.
struct ConsoleHooks {
    void* context = nullptr;
    int32_t (*token_int)(
        void* context, const ConsoleCommand& command, int32_t index, int32_t fallback
    ) noexcept = nullptr;
    double (*token_float)(
        void* context, const ConsoleCommand& command, int32_t index, double fallback
    ) noexcept = nullptr;
};

/// Prints one usage line. The text is the first argument. The line is stored
/// in the chat ring with the tick. `second` is kept as its low four bits in
/// the line's flag byte. `third` is stored as a 16-bit word. `fourth` is used
/// as its low byte, the seat the line is from; 10 is the value for which no
/// arrival sound is played. This caller passes 2, then 0, then 10.
struct UsageHooks {
    void* context = nullptr;
    void (*print_line)(
        void* context, const char* text, int32_t second, int32_t third, int32_t fourth
    ) noexcept = nullptr;
};

/// Reports the object-cache size.
///
/// `report_cache_size` takes no arguments. It asks the cache to rebuild and
/// then reports the size. An unset hook ends the program and names the call.
struct CacheHooks {
    void* context = nullptr;
    void (*report_cache_size)(void* context) noexcept = nullptr;
};

/// Adds recharge to the current mana, or spends a cloak cost from it.
///
/// `add_clamped` is called on the current mana. The cap is the next float.
/// The added value is the whole float argument. The sum is stored, and when
/// the extended sum is strictly above the cap the cap is stored instead. An
/// unordered sum keeps the stored sum.
///
/// `spend_if_covered` is called on the current mana. The cost is the float
/// argument. The cost is subtracted when it is not strictly above the current
/// mana, including when the comparison is unordered. The low byte of its
/// result is 1 when the cost was subtracted and 0 when the mana was left as
/// it was. The caller ignores that result.
struct ManaHooks {
    void* context = nullptr;
    void (*add_clamped)(void* context, float& current, float cap, float addend) noexcept = nullptr;
    void (*spend_if_covered)(void* context, float& current, float cost) noexcept = nullptr;
};

/// Sets or clears one bit of the unit's activity.
///
/// The object is the unit. `bit` is used as its low byte. `mode` is the whole
/// integer: 0 clears that bit and any other value sets it. A change can start
/// a script and send a record. This caller passes bit 4, with mode 1 to set
/// it or mode 0 to clear it, and does not read the activity afterwards.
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

/// Horizontal vector for a heading. The middle component is 0.
struct HeadingVector {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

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
/// `cloak_wait` is the retry tick. It is not a named field of the unit yet;
/// the caller passes the value that field holds.
///
/// @param[in,out] unit unit whose mana and activity are updated
/// @param definition definition the unit's reference names
/// @param game match whose simulation tick is read
/// @param[in,out] cloak_wait tick before which cloak mana is not spent
/// @param mana recharge and spend calls
/// @param activity activity bit sent for the cloak spend
/// @quirk Zero of either sign, and a value that is not a number, recharge.
/// @quirk A cloak cost that is not a number is spent.
void sim_tick_mana_and_cloak(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const KingdomsGame& game,
    uint32_t& cloak_wait,
    const ManaHooks& mana,
    const ActivityHooks& activity
) noexcept;

/// Horizontal vector whose outer components are the negated scaled sine and
/// cosine of `heading`. The middle component is 0. The heading is the low 16
/// bits. Negation wraps as a 32-bit value.
///
/// @param heading heading, low 16 bits
/// @param magnitude scale applied to the sine and the cosine
/// @return the three components, and the same vector the caller writes
[[nodiscard]] HeadingVector
sim_heading_vector_negated(uint16_t heading, int32_t magnitude) noexcept;

/// Stores the object-cache scale, then reports the cache size and rebuilds it.
///
/// Two tokens parse token 1, with fallback 0. The parsed value is stored as
/// a float. When that parsed value is below one half, or is not a number,
/// the stored scale becomes one half. Any other token count stores 1 and
/// does not parse. The size report then runs, and after it
/// `cache::sim_rebuild_object_cache` on `object_cache`. The caller resolves
/// `KingdomsGame.object_cache` to that cache.
///
/// @param command command whose token count is read
/// @param[out] scale object-cache scale
/// @param[in,out] object_cache cache the match's object-cache slot names
/// @param console token parser
/// @param cache size report
/// @quirk A parsed value that is not a number stores one half.
void sim_set_object_cache_scale(
    const ConsoleCommand& command,
    float& scale,
    cache::ObjectCache& object_cache,
    const ConsoleHooks& console,
    const CacheHooks& cache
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
/// token 1 is the speed, the whole integer, and token 2 is the direction,
/// stored as its low 16 bits. The scaled sine of that direction becomes
/// `wind_x` and the scaled cosine becomes `wind_y`. The caller's generator
/// advances once: the state becomes state times 214093 plus 2531011, and the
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
/// The caller passes the mission kind. The mission record does not name that
/// word yet.
///
/// @param[in,out] speed target and live game speed
/// @param[in,out] game match whose leftover clock fraction is cleared
/// @param mission_kind kind of the current mission; 3 stores a target of 10
void sim_snap_game_speed(GameSpeed& speed, KingdomsGame& game, int32_t mission_kind) noexcept;

/// Raises the live game speed by one when it is still below the target.
///
/// The comparison is signed. A live speed equal to the target, or above it,
/// is left as it is.
///
/// @param[in,out] speed target and live game speed
void sim_raise_game_speed(GameSpeed& speed) noexcept;

/// Lowers the live game speed by one when it is still above zero.
///
/// The comparison is signed. Zero and a negative live speed are left as they are.
///
/// @param[in,out] speed live game speed
void sim_lower_game_speed(GameSpeed& speed) noexcept;

} // namespace oa::kingdoms::sim::core::commands
