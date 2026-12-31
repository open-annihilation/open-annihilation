// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shots: claiming a slot, firing, stepping a mind, stone or freeze shot, and
// telling the other players that a shot was launched.
#pragma once

#include "oa/base/layout.h"
#include "oa/data/match_rules.hpp"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>

namespace oa::kingdoms::sim::core::walk {
struct WalkHooks;
}

namespace oa::kingdoms::sim::features {
struct FeatureEvents;
}

namespace oa::kingdoms::sim::combat {

/// Units the match is willing to touch. `end` is included.
using UnitWindow = oa::kingdoms::sim::map::UnitWindow;

/// Weapon definitions addressed by the 32-bit weapon slot. Slot 0 is no weapon.
struct WeaponTable {
    KingdomsWeapon* items = nullptr;
    int32_t count = 0;
};

/// Unit definitions addressed by the unit's def reference. Reference 0 is none.
struct DefTable {
    const KingdomsUnitDef* items = nullptr;
    int32_t count = 0;
};

/// The shots the original game has room for, or a larger row that the match keeps.
struct ShotArray {
    /// The shots the original game has room for.
    static constexpr std::size_t original = 300;

    std::array<KingdomsShot, original> own{};
    /// The row used instead when it holds any; weapons.projectile-pool asks for one.
    std::span<KingdomsShot> larger{};

    /// @return the first record of the row in use
    [[nodiscard]] KingdomsShot* data() noexcept {
        return larger.empty() ? own.data() : larger.data();
    }

    /// @return the first record of the row in use
    [[nodiscard]] const KingdomsShot* data() const noexcept {
        return larger.empty() ? own.data() : larger.data();
    }

    /// @return how many records the row in use holds
    [[nodiscard]] std::size_t size() const noexcept {
        return larger.empty() ? own.size() : larger.size();
    }

    /// @return the first record of the row in use
    [[nodiscard]] KingdomsShot* begin() noexcept { return data(); }

    /// @return past the last record of the row in use
    [[nodiscard]] KingdomsShot* end() noexcept { return data() + size(); }

    /// @return the first record of the row in use
    [[nodiscard]] const KingdomsShot* begin() const noexcept { return data(); }

    /// @return past the last record of the row in use
    [[nodiscard]] const KingdomsShot* end() const noexcept { return data() + size(); }

    /// @param index a record below size()
    /// @return the record
    [[nodiscard]] KingdomsShot& operator[](std::size_t index) noexcept { return data()[index]; }

    /// @param index a record below size()
    /// @return the record
    [[nodiscard]] const KingdomsShot& operator[](std::size_t index) const noexcept {
        return data()[index];
    }
};

/// The shot array and how many slots are in use. Dead shots stay in the array.
///
/// 300 slots. A claim past that returns null. Clearing the pool writes a
/// cleared shot into every slot and sets the count to 0.
struct ShotPool {
    /// The shots the original game has room for.
    static constexpr int32_t capacity = static_cast<int32_t>(ShotArray::original);
    ShotArray shots{};
    int32_t count = 0;

    /// The most shots that may be in flight at once.
    [[nodiscard]] int32_t limit() const noexcept { return static_cast<int32_t>(shots.size()); }
};

/// A 14-byte notice that a shot was launched.
#pragma pack(push, 1)

struct ProjectileNotice {
    uint8_t type{};
    int16_t x{};
    int16_t y{};
    int16_t z{};
    uint8_t aim_a{};
    uint8_t aim_b{};
    uint16_t shooter{};
    uint16_t target{};
    uint8_t weapon_index{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(ProjectileNotice, 14);
OA_ASSERT_OFFSET(ProjectileNotice, type, 0);
OA_ASSERT_OFFSET(ProjectileNotice, x, 1);
OA_ASSERT_OFFSET(ProjectileNotice, y, 3);
OA_ASSERT_OFFSET(ProjectileNotice, z, 5);
OA_ASSERT_OFFSET(ProjectileNotice, aim_a, 7);
OA_ASSERT_OFFSET(ProjectileNotice, aim_b, 8);
OA_ASSERT_OFFSET(ProjectileNotice, shooter, 9);
OA_ASSERT_OFFSET(ProjectileNotice, target, 0xb);
OA_ASSERT_OFFSET(ProjectileNotice, weapon_index, 0xd);

/// Doubles or halves scattered damage. A nonzero byte applies that scale.
struct DamageScale {
    uint8_t before[4]{};
    uint8_t doubled{};
    uint8_t halved{};
};

OA_ASSERT_SIZE(DamageScale, 6);
OA_ASSERT_OFFSET(DamageScale, doubled, 4);
OA_ASSERT_OFFSET(DamageScale, halved, 5);

/// The console's command-line tokens, indexed from zero.
struct EffectLabels {
    static constexpr int32_t capacity = 160;
    const char* entry[capacity]{};
    int32_t count = 0;
};

/// Where a spread burst reads the piece it is built from.
struct SpreadSource {
    uint8_t before_piece[0xc]{};
    oa_ref32 piece{};
};

OA_ASSERT_SIZE(SpreadSource, 0x10);
OA_ASSERT_OFFSET(SpreadSource, piece, 0xc);

/// One spread burst handed to the picture call.
struct SpreadBurst {
    oa_ref32 source{};
    oa_ref32 subject{};
    int32_t zero_a{};
    int32_t zero_b{};
    int32_t zero_c{};
    int32_t along{};
    int32_t across{};
    int32_t vertical{};
    int32_t reach{};
    int32_t primary{};
    /// Only bits 0..6 have a meaning. The other bits are zero.
    uint32_t marks{};
};

OA_ASSERT_SIZE(SpreadBurst, 0x2c);
OA_ASSERT_OFFSET(SpreadBurst, source, 0);
OA_ASSERT_OFFSET(SpreadBurst, subject, 4);
OA_ASSERT_OFFSET(SpreadBurst, along, 0x14);
OA_ASSERT_OFFSET(SpreadBurst, across, 0x18);
OA_ASSERT_OFFSET(SpreadBurst, vertical, 0x1c);
OA_ASSERT_OFFSET(SpreadBurst, reach, 0x20);
OA_ASSERT_OFFSET(SpreadBurst, primary, 0x24);
OA_ASSERT_OFFSET(SpreadBurst, marks, 0x28);

struct ShotEnv;

/// What a mind, stone or freeze shot does to the unit it reached.
using ShotHandler = int32_t (*)(KingdomsShot& shot, KingdomsUnit* unit, float scale, ShotEnv& env);

/// Calls supplied by the match. An unset call ends the program and names it.
///
/// Who binds each one:
/// - `fire_armed`: the orders code that fires a unit's three slots.
/// - `experience_scale`: core supplies `core::walk::unit_strength_scale` and its
///   walk hooks. Its computed level scale is used at full double precision.
/// - `veteran_level`: the health module supplies the integer level.
/// - `run_script`: the script module, with the unit's script reference, the script's name and
///   seven integers.
/// - `after_fire`: `net_send_fire`. The low byte of the second value is the slot.
/// - `weapon_damage`: the match binds `orders::sim_lookup_unit_damage` for one unit.
///   A missing unit returns 0.
/// - `submit_hit`: combat's `net_send_weapon_hit` supplies Kingdoms damage kinds to the shared
///   hit path. It takes an optional owner, victim, damage, kind and heading.
///   Only bits 8..15 of the heading are used.
/// - `emit_smoke` and `emit_at`: the effect module. `emit_at` takes a position,
///   a kind and an extra value.
/// - `on_spawn`: the weapon-behavior code. It receives the behavior reference,
///   the shot, the firing unit and the slot.
/// - `hits_unit`: the weapon-behavior code. The low byte is the result. Nonzero
///   means the shot hits that ground unit without the block test.
/// - `point_inside_unit`: nonzero means the live point lies inside the unit.
/// - `plot_at`: `map_plot_cell_at_world` when the match supplies a lookup in place of cells.
///   A null plot means the cell is off the map.
/// - `release_shot`: the shot pool's release.
/// - `start_art` and `step_art`: the weapon picture. `start_art` is given the
///   picture state, the art reference and 0.
/// - `spread_position`: fills three integers and returns the pointer it wrote.
/// - `emit_burst`: combat's spread burst call.
/// - `take_mind`: `net_send_unit_convert` gives the unit to a seat. The third value is 0.
struct CombatCalls {
    void* context = nullptr;
    void (*fire_armed)(void* context, KingdomsUnit& unit) = nullptr;
    double (*experience_scale)(const KingdomsUnit& unit, const core::walk::WalkHooks& walk) =
        nullptr;
    int32_t (*veteran_level)(void* context, const KingdomsUnit& unit) = nullptr;
    void (*run_script)(
        void* context,
        oa_ref32 script,
        const char* name,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d,
        int32_t e,
        int32_t f,
        int32_t g
    ) = nullptr;
    void (*after_fire)(void* context, KingdomsUnit& unit, int32_t slot_index) = nullptr;
    int32_t (*weapon_damage)(
        void* context, const KingdomsWeapon& weapon, const KingdomsUnit& unit
    ) = nullptr;
    void (*submit_hit)(
        void* context,
        KingdomsUnit* owner,
        KingdomsUnit& victim,
        int32_t damage,
        int32_t kind,
        int32_t heading
    ) = nullptr;
    void (*emit_smoke)(void* context, int32_t* position, int32_t kind) = nullptr;
    void (*emit_at)(void* context, const int32_t* position, int32_t kind, int32_t extra) = nullptr;
    void (*on_spawn)(
        void* context,
        oa_ref32 behavior,
        KingdomsShot& shot,
        KingdomsUnit& unit,
        KingdomsWeaponSlot& slot
    ) = nullptr;
    int32_t (*hits_unit)(void* context, oa_ref32 behavior) = nullptr;
    int32_t (*point_inside_unit)(void* context, const KingdomsUnit& unit, const int32_t* live) =
        nullptr;
    const sim::map::MapPlot* (*plot_at)(void* context, const int32_t* live) = nullptr;
    void (*release_shot)(void* context, KingdomsShot& shot) = nullptr;
    void (*start_art)(void* context, uint8_t* state, oa_ref32 art, int32_t zero) = nullptr;
    void (*step_art)(void* context, uint8_t* state) = nullptr;
    int32_t* (*spread_position)(void* context, int32_t out[3], oa_ref32 piece, oa_ref32 subject) =
        nullptr;
    void (*emit_burst)(void* context, const SpreadBurst& burst) = nullptr;
    void (*take_mind)(void* context, KingdomsUnit& unit, KingdomsPlayer& seat, int32_t zero) =
        nullptr;
    /// The attachment owner destroys the object and releases its slot when the flag is one.
    void (*release_attachment)(void* context, oa_ref32 object, int32_t delete_flag) = nullptr;
    /// The picture owner destroys the effect and returns its slot to the pool.
    void (*destroy_effect)(void* context, oa_ref32 effect) = nullptr;
};

/// The aircraft in flight, listed once a tick for the hacks that reach aircraft
/// the map's cells do not hold.
struct AircraftList {
    /// Room for every unit of the match, which the match keeps.
    std::span<KingdomsUnit*> units{};
    /// Room for as many, for the units one blast has met.
    std::span<const KingdomsUnit*> met{};
    uint32_t count{};
    uint32_t tick{};
    bool listed{};
};

/// Surroundings a shot routine reads. Each routine uses the fields its comment names.
struct ShotEnv {
    UnitWindow units{};
    WeaponTable weapons{};
    DefTable definitions{};
    ShotPool* pool = nullptr;
    KingdomsGame* game = nullptr;
    KingdomsFeature* features = nullptr;
    std::span<const sim::map::MapPlot> plots{};
    /// The match supplies the one C runtime stream shared by the whole game.
    uint32_t* random_state = nullptr;
    /// Bounded draw used when a weapon is armed and when a burst is spread.
    uint32_t* draw_state = nullptr;
    DamageScale* damage_scale = nullptr;
    /// Nonzero lets scattered damage run. Zero returns 0 and changes nothing.
    uint8_t damage_scatter = 0;
    /// Nonzero keeps a shot that has gone under the sea from striking.
    uint32_t mission_water = 0;
    /// Camera focus. When compacting moves that shot, the focus follows it.
    KingdomsShot** focus = nullptr;
    /// Nonzero shows the fifth spread picture.
    uint8_t spread_extra = 0;
    /// Core owns the walk hooks used to scale veteran damage.
    const core::walk::WalkHooks* walk = nullptr;
    /// The map passes this ShotEnv as context. Sound, shake and picture calls
    /// belong to the match. The feature area walk supplies scatter_wide.
    map::ImpactEffects effects{};
    CombatCalls calls{};
    /// Area hits use the feature owner's event hooks while combat keeps its own context.
    features::FeatureEvents* feature_events{};
    /// The match's standard hacks. Null plays without any.
    const oa::data::match_rules::MatchRules* rules = nullptr;
    /// Must be set when `rules` turns on a hack that reaches aircraft off the cells.
    AircraftList* aircraft = nullptr;
};

/// Reads the weapon reference from one of the three definition slots.
/// @param def unit definition
/// @param index zero-based slot
/// @return weapon reference or zero for an empty slot
[[nodiscard]] oa_ref32 slot_reference(const KingdomsUnitDef& def, uint32_t index) noexcept;

/// Bounds of the distance at which an equipped spell can hit.
enum class SpellRange { maximum, minimum };

/// Reads the range of the spell currently equipped in a live slot.
/// @param table match weapon definitions
/// @param unit caster
/// @param slot low byte selects one of the three equipped spells
/// @param bound distance limit to read
/// @return range in map pixels
[[nodiscard]] int32_t sim_spell_range(
    const WeaponTable& table,
    const KingdomsUnit& unit,
    uint32_t slot,
    SpellRange bound = SpellRange::maximum
) noexcept;

/// Resolves a weapon in the match table.
///
/// @param table packed weapons with an empty slot at index zero
/// @param ref weapon reference from the shot or unit slot
/// @return the weapon, or null for a missing or out-of-range reference
[[nodiscard]] const KingdomsWeapon* weapon_from(const WeaponTable& table, oa_ref32 ref) noexcept;

/// 0 is no unit. Any other value is one more than the unit's place in `window`.
[[nodiscard]] KingdomsUnit* unit_from(const UnitWindow& window, oa_ref32 ref) noexcept;

/// The reference stored for `unit`, or 0 when `unit` is absent.
[[nodiscard]] oa_ref32 ref_of(const UnitWindow& window, const KingdomsUnit* unit) noexcept;

/// Arms an armed unit's weapons, then arms a cooldown of a draw from 0..14 plus 7.
///
/// The third value is not read. The result is always 6.
///
/// @param unit the unit
/// @param piece the order piece put to sleep by `sim_sleep_piece`
/// @param unused not read
/// @param env match clock, bounded draw state and armed fire call
/// @return 6
int32_t
sim_order_weapon_wait(KingdomsUnit& unit, orders::OrderPiece& piece, uint32_t unused, ShotEnv& env);

/// Marks the shot's owner from two numbers and the shot's low flag bits.
///
/// When the owner is absent, nothing is marked. When `second` is greater than
/// `third` doubled, with the doubling wrapped at 32 bits, bit 0x1000000 is set.
/// Otherwise bits 2 and 3 of the shot flags select 0x200000, 0x400000 or 0x800000.
///
/// @return the owner, or null when the shot has none
KingdomsUnit* sim_mark_weapon_bits(KingdomsShot& shot, int32_t second, int32_t third, ShotEnv& env);

/// Checks fire, joy, frozen, bluefire and reloadtime in command-line tokens 1..5.
///
/// Only a count of five starts the check. Token five is then out of range,
/// so its empty fallback cannot match reloadtime and the flag stays clear.
///
/// @param labels the command-line tokens. Each token reached within the count must be present.
/// @param[out] flag cleared on every call
void sim_command_bluefire_reload(const EffectLabels& labels, uint8_t& flag);

/// Builds a spread burst, then emits one picture for each set bit of `marks`.
///
/// Bit 0x20 of `marks` skips the burst. Bits 0x100 through 0x10000 each emit a
/// picture. Bit 0x1000 emits only when `spread_extra` is nonzero.
///
/// @param source the piece the burst is built from
/// @param subject passed with the piece into the position call
/// @param marks which pictures to emit
/// @param env `draw_state`, `spread_extra`, `spread_position`, `emit_burst`, `emit_at`
void cob_emit_piece_burst(
    const SpreadSource& source, oa_ref32 subject, uint32_t marks, ShotEnv& env
);

/// Takes the next shot slot when fewer than 300 are in use.
///
/// The slot's target, effect and three objects are cleared, the dead bit is
/// cleared, and the four bytes at the cleared field are set to 0. The count grows
/// by one. At 300 or more the count stays and the result is null.
///
/// @param pool the shot array
/// @return the slot, or null when the array is full
KingdomsShot* sim_claim_shot(ShotPool& pool);

/// Scatters a weapon's damage and submits the hit.
///
/// A clear `damage_scatter` returns 0. Otherwise the weapon's damage is multiplied
/// by `scale`, then by the owner's attack when the owner is alive and bit 0x1000
/// of its flags is clear, then by the reciprocal of the victim's armor when that
/// armor is greater than 0 and by 1 otherwise. The product is kept as a float.
/// A draw around 15 percent of it is added, the damage scale can double it and
/// then halve it, and the low 32 bits of the truncated result is submitted with the weapon's low
/// damage nibble and the heading from the shot to the victim.
///
/// @return the truncated damage, or 0 when scatter is off
int32_t
sim_scatter_weapon_damage(KingdomsShot& shot, KingdomsUnit& unit, float scale, ShotEnv& env);

/// Tests a shot against the linked shot, the cell and the ground.
///
/// 1 means the cell is off the map. 2 means something stopped the shot. 0 means
/// it flies on. A ground bounce replaces the vertical step. `hit_unit` is cleared
/// on the map and set when a unit stops the shot. A nonzero behavior byte or
/// a point inside the ground unit stops the shot. Only a direct feature index
/// is checked against the definition count. A continuation uses its anchor.
///
/// @param shot the shot
/// @param env the map, the unit window, the weapons, the features and the calls
///        `plot_at`, `hits_unit` and `point_inside_unit`
/// @return 0, 1 or 2
int32_t sim_probe_shot_cell(KingdomsShot& shot, ShotEnv& env);

/// Lists the live aircraft in flight, in pool order.
///
/// @param env the unit window, the game's tick and the list to fill
/// @return the list of this tick
std::span<KingdomsUnit* const> aircraft_in_flight(ShotEnv& env);

/// Whether an aircraft is past the map's edge, where no cell holds it, and
/// within reach of air.off-map-targets.
///
/// @param env the match's hacks and map size
/// @param unit an aircraft in flight
/// @return true when shots and blasts may reach it there
[[nodiscard]] bool within_off_map_margin(const ShotEnv& env, const KingdomsUnit& unit) noexcept;

/// Retires a shot and leaves a following camera at the last position for the weapon's hold time.
///
/// @param shot the shot to mark dead, still in its pool until compaction
/// @param env the game, camera focus or shot pool, weapon table and owners of any attachments
void render_release_focus_object(KingdomsShot& shot, ShotEnv& env);

/// Slides dead shots out of the used prefix and repairs links between shots.
///
/// A dead shot is one whose flags have bit 1 set. Each kept shot remembers the
/// place it had. The focus follows a shot that moves. The count becomes the
/// number kept.
///
/// @param env `pool` is required. `focus`, when set, follows a shot that moves.
void sim_compact_shots(ShotEnv& env);

/// Spawns the shot named by a notice when the shooter can fire that weapon.
///
/// A shooter of 0 does nothing. The shooter must lie in the window and be alive,
/// the weapon index must be below 3, and that weapon on the definition must be
/// present. The behavior reference is the weapon's behavior.
///
/// @param unused not read
/// @param notice the 14-byte notice
/// @param env `units`, `weapons`, `game`, `pool` and `on_spawn`
void net_handle_projectile(uint32_t unused, const ProjectileNotice& notice, ShotEnv& env);

/// Replaces the shot array with 300 cleared shots and sets the count to 0.
///
/// @param pool the pool to replace
void sim_alloc_weapon_array(ShotPool& pool);

/// Attaches the definition's three weapons and tells the script the longest reload.
///
/// Each slot's switch time is cleared. Its low two flag bits become the slot
/// index, the attached bit is set, and bits 3..7 are cleared. The script is
/// SetMaxReloadTime. The integer is the longest reload, in thousandths, divided
/// by 30 toward zero.
///
/// @param unit the unit
/// @param env `weapons` and `run_script`
void sim_init_weapon_slots(KingdomsUnit& unit, ShotEnv& env);

/// Name used by the unit placement code when it attaches the three slots.
inline constexpr auto& attach_weapon_slots = sim_init_weapon_slots;

/// Advances a mind-control shot and, when it connects, dispatches `sim_roll_convert_target`.
///
/// An owner that is missing, not alive, or has flag bit 0x1000 drops the shot.
/// Before the ready tick the shot waits. On that tick its pictures start. After
/// it, the shot steps `velocity_divisor` times. On contact the map prepares
/// the shot and applies its score to the hit unit or the wider area.
///
/// @param shot the shot
/// @param env the surroundings the step and the handler read
void sim_step_convert_shot(KingdomsShot& shot, ShotEnv& env);

/// Tries to take the victim's mind. Returns 0 when the victim is refused, 1 when
/// the roll misses, and 2 when the mind is taken.
///
/// The roll is a draw of 0..99 against `(level + 16) * 5`, clamped to 99, times
/// `scale` and truncated toward zero. A miss is a draw greater than or equal to
/// that product.
int32_t sim_roll_convert_target(KingdomsShot& shot, KingdomsUnit* unit, float scale, ShotEnv& env);

/// Advances a stone shot. See `sim_step_convert_shot`. A shot that connects
/// dispatches `sim_roll_kind14_damage`. Before the ready tick, a bad owner drops the shot
/// and the step returns.
void sim_step_kind14_shot(KingdomsShot& shot, ShotEnv& env);

/// Tries to turn the victim to stone. Kind 14 is submitted with damage 1.
/// Returns 0, 1 or 2 as `sim_roll_convert_target` does. A unit that cannot be turned
/// to stone is refused.
int32_t sim_roll_kind14_damage(KingdomsShot& shot, KingdomsUnit* unit, float scale, ShotEnv& env);

/// Advances a freeze shot. A shot that connects dispatches `sim_roll_kind15_damage`.
void sim_step_kind15_shot(KingdomsShot& shot, ShotEnv& env);

/// Tries to freeze the victim. Kind 15 is submitted with damage 1.
/// A unit that cannot be frozen is refused.
int32_t sim_roll_kind15_damage(KingdomsShot& shot, KingdomsUnit* unit, float scale, ShotEnv& env);

/// Selects a different equipped spell and starts its switch delay.
/// @param[in,out] unit caster with a single selected slot
/// @param choice requested slot, from zero through two
/// @param env definitions, spell tables and script calls
/// @quirk The delay comes from the definition even when the live slot has changed.
void sim_switch_weapon(KingdomsUnit& unit, uint32_t choice, const ShotEnv& env);

/// Fires one weapon slot: a reload with a draw around a fifth of the reload time,
/// a dirty bit, the FireWeapon script, then the after-fire call.
///
/// The reload word is the weapon reload plus a draw in `-scaled .. scaled-1`,
/// wrapped to 16 bits. Command fire sets bit 0x40000. A unit that has weapons
/// and whose weapon-select bits are not both set, or a primary slot, sets bit
/// 0x10000. Any other slot sets bit 0x20000.
///
/// @param unit the firing unit
/// @param slot the slot
/// @param env `random_state`, `run_script` and `after_fire`
void sim_start_fire_weapon(KingdomsUnit& unit, KingdomsWeaponSlot& slot, ShotEnv& env);

/// Fills a shot from a notice and lets the behavior place it.
///
/// The caller supplies a weapon index below three. The shot keeps the slot's weapon, the
/// unit, the match tick, the seat byte and the burst. Flag bits 2 and 3 become
/// the slot index. The target is the noticed unit when that unit is in the window
/// and alive. The aim bytes are stored in the high half of the slot's aim words.
/// The three position words are the noticed coordinates shifted left by 16.
///
/// The behavior result is unused by the caller. This interface exposes the
/// claimed slot for inspection and returns null when the pool is full.
KingdomsShot*
sim_spawn_shot(oa_ref32 behavior, KingdomsUnit& unit, const ProjectileNotice& notice, ShotEnv& env);

/// Whether `point` is inside the weapon's range of `unit` on the ground plane.
///
/// A range of 0 is inside. Otherwise the high halves of the two squared
/// horizontal distances, added, fit in the range squared. The range square keeps
/// the low 32 bits and the compare is signed.
///
/// @param point three integers; the middle one is not read
/// @return 1 when inside, 0 when outside
int32_t sim_point_in_weapon_range(
    const KingdomsUnit& unit, const int32_t point[3], const KingdomsWeapon& weapon
) noexcept;

/// Whether `target` is inside the weapon's range of `firer`, after the air flags.
///
/// To-air refuses a target whose low two flag bits are not 2. No-air refuses a
/// target whose low two flag bits are 2. To-air is tested first. The range test
/// is `sim_point_in_weapon_range` against the target's position.
int32_t sim_target_in_weapon_range(
    const KingdomsUnit& firer, const KingdomsUnit& target, const KingdomsWeapon& weapon
) noexcept;

/// Emits a smoke puff at the shot's live position when the puff is due, then
/// adds the weapon's smoke delay. Both ticks are unsigned. A weapon without a smoke trail does nothing.
///
/// @param shot the shot whose position and due tick are read
/// @param env `game` and `emit_smoke`
void sim_pulse_weapon_effect(KingdomsShot& shot, ShotEnv& env);

/// `sim_point_in_weapon_range` for a dropped weapon. The result is that test's result.
int32_t sim_forward_point_range(
    const KingdomsUnit& unit, const int32_t point[3], const KingdomsWeapon& weapon
) noexcept;

/// `sim_target_in_weapon_range` for a dropped weapon. The result is that test's result.
int32_t sim_forward_target_range(
    const KingdomsUnit& firer, const KingdomsUnit& target, const KingdomsWeapon& weapon
) noexcept;

/// Retires a unit's burst spawners on death and all its shots on pool teardown.
/// @param[in,out] env live shot pool and release service
/// @param owner one-based reference into the match unit window
/// @param all nonzero to include rounds already in flight
void sim_retire_owned_shots(ShotEnv& env, oa_ref32 owner, int32_t all);

} // namespace oa::kingdoms::sim::combat
