// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player walk, the timed effects on one unit, and the shutdown step.
#pragma once

#include "oa/base/layout.h"
#include "oa/data/match_rules.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/flyers.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::core::walk {

/// Set on a unit the player has selected.
inline constexpr uint32_t selected_mark = 0x00000010u;
/// Set on a unit the selection may land on.
inline constexpr uint32_t selectable_mark = 0x00000020u;
/// Cleared together with the selection.
inline constexpr uint32_t grouped_mark = 0x00000040u;
/// Cleared together with the selection.
inline constexpr uint32_t extra_mark = 0x00000080u;
/// The three marks a sweep takes off a live unit.
inline constexpr uint32_t selection_marks = selected_mark | grouped_mark | extra_mark;
/// The unit is left out of the strength, income and effect steps.
inline constexpr uint32_t excluded_mark = 0x00001000u;
/// The shutdown step has finished decaying this unit.
inline constexpr uint32_t shutdown_mark = 0x20000000u;
/// Set on a unit that is spending worker time.
inline constexpr uint8_t worker_activity = 0x08u;

/// The unit walk advances the model's emitters and picture sequences.
using ScriptSequence = KingdomsFeatureCursor;
using ScriptMachine = KingdomsModelObject;

/// Which adjustment a visit is walking.
enum class AreaKind { armor, attack, joy };

/// The object handed to an area visit.
///
/// Armor and attack leave `mode` and `found` at zero. Joy starts at zero and,
/// when the visit writes a nonzero `found`, is visited again with `mode` 1 and
/// that count.
struct AreaQuery {
    AreaKind kind{};
    KingdomsUnit* unit = nullptr;
    KingdomsAdjust* adjust = nullptr;
    int32_t mode = 0;
    int32_t found = 0;
};

/// The two words a mission contributes to the water hit. The mission module
/// reads them; this step does not walk the mission object.
struct MissionWater {
    uint32_t gate = 0;
    uint32_t argument = 0;
};

/// Two signed cell words returned for a god's placement.
struct CellPair {
    int16_t x = 0;
    int16_t z = 0;
};

/// What the routines the walk calls need besides the unit and the match.
///
/// The walk resolves each unit's own records (its definition, seat, carrier
/// and motion) through `WalkHooks::record_at`; the rest comes from here.
/// - `units`: the removal of a unit whose shutdown has finished, and the
///   placement of a god. A missing environment ends the program on that path.
/// - `flyers`: the two footprint steps of a live flyer. A missing world ends
///   the program on that path.
/// - `plots`: the cells of the map, for the sacred-site scan and the settle
///   after a motion step.
/// - `settle`: the piece settle the placed-height routine may call.
/// - `activity`: the cloak activity sent for a unit of a commanded
///   seat. The cloak retry tick is the unit's word at `callback_cleared`.
/// - `orders`: the order step and the queued pieces. A missing environment ends
///   the program on that path.
/// - `motion`, `motion_plots`, `map_world` and `footprint`: the motion step of a unit that
///   has a motion. The navigator is the record the motion's navigator word names.
struct WalkWorld {
    units::UnitEnv* units = nullptr;
    movement::FlyerWorld* flyers = nullptr;
    std::span<const map::MapPlot> plots{};
    map::SettleHooks settle{};
    commands::ActivityHooks activity{};
    orders::OrderPieceEnv* orders = nullptr;
    movement::ClassMotionHooks motion{};
    movement::GroundHooks ground{};
    script::calls::ScriptCallHooks scripts{};
    map::PlotAtHooks motion_plots{};
    map::MapWorld map_world{};
    map::FootprintHooks footprint{};
    /// The match's rules. Left unset, units live as in 4.0BB.
    oa::data::match_rules::MatchRulesView rules{};
};

/// Record stores in the match. A number may occur in several stores.
/// Unit array positions are byte references. Seat ranges use indices.
enum class RecordKind {
    unit_position,
    seat_index,
    carrier,
    definition,
    definitions,
    features,
    player,
    player_info,
    pool,
    script,
    model,
    motion,
    navigator
};

/// Calls this step does not own. An unset call ends the program and names it.
///
/// Who binds each one:
/// - `context`: the match, passed to each bound operation.
/// - `record_at`: resolves the given slot within the requested store.
///   Zero means no record and is never looked up.
/// - `veteran_level`: the health module.
///   `veteran_step` is the match's veteran step, initially a tenth, and the
///   console may change it.
/// - `visit_area`: the map. The visit may write `AreaQuery::found`.
/// - `phase_mark`: the owner of the phase timer. Called only while phase marks
///   are enabled. Takes the timer and the slot.
/// - `start_wind_change`: the script module. It starts the unit's WindChange
///   script when the match's wind has changed and the unit's definition asks
///   for it. Called for every live unit that is stepped.
/// - `step_weapons`: combat. It steps the unit's three weapon slots: their
///   timers, their aim and their fire. Only for a seat whose status is 1 or 2.
/// - `send_state`: the network send for one seat.
/// - `step_pool`: the economy step.
/// - `key_held`: input. The argument is the shift key. Zero means it is up.
///   Any other returned value means it is held.
/// - `refresh_ui` and `show_desktop`: the desktop. `refresh_ui` is called with 0.
/// - `step_script` and `step_sequence`: the script module. `step_script` is
///   called with 1. A sequence passes its own cursor.
/// - `step_emitter`: the model owner. It steps the smoke, spray or fire each
///   nonzero emitter link names.
/// - `show_range`: the unit loader resolves a field inside this definition.
/// - `present_unit`: the presentation object. Takes the unit.
/// - `mission_water`: the mission module.
/// - `water_hit`: the hit path. Five values: zero, the unit, the mission
///   argument, kind 13, and zero.
/// - `apply_damage`: the damage path. The victim and the source are the same
///   unit, then the amount, then kind 0.
/// - `god_willing`: this module's routine that answers once at a marked tick. It
///   takes the seat byte. Only the low byte of the result is read, and nonzero
///   goes on.
/// - `side_byte`: the seat's side.
/// - `side_unit`: the definition index of the side's god. The low 16 bits
///   count, and zero skips the placement.
/// - `god_cell`: the map. Two signed cell words.
/// - `announce_death`: combat. It announces the unit's death. The byte is the
///   kind, the unit's `credit_state` byte. Called for an excluded unit.
/// - `worker_target`: construction. Null means the worker has no target. The
///   target's definition supplies the build rate and the build cost.
/// - `restore_health`: the healing hit of a unit that regenerates by hit points,
///   in 1/65536 of a hit point. Called only while repair.heal-per-second is on.
/// - `rules`: the match's standard hacks. Null plays by the game's own rules.
///
/// `world` holds what the routines the walk calls directly need.
struct WalkHooks {
    void* context = nullptr;
    void* (*record_at)(void* context, RecordKind kind, oa_ref32 slot) = nullptr;
    int32_t (*veteran_level)(void* context, const KingdomsUnit& unit) = nullptr;
    float veteran_step = 0.1f;
    void (*visit_area)(void* context, const int32_t* position, int32_t reach, AreaQuery* query) =
        nullptr;
    void (*phase_mark)(void* context, KingdomsPhaseTimer& timer, int32_t slot) = nullptr;
    void (*start_wind_change)(void* context, KingdomsUnit& unit) = nullptr;
    void (*step_weapons)(void* context, KingdomsUnit& unit) = nullptr;
    void (*send_state)(void* context, KingdomsPlayer& player) = nullptr;
    void (*step_pool)(void* context, KingdomsPlayerPool& pool) = nullptr;
    int32_t (*key_held)(void* context, int32_t key) = nullptr;
    void (*refresh_ui)(void* context, int32_t value) = nullptr;
    void (*show_desktop)(void* context) = nullptr;
    void (*step_script)(void* context, void* script, int32_t mode) = nullptr;
    void (*step_sequence)(void* context, ScriptSequence& sequence) = nullptr;
    void (*step_emitter)(void* context, oa_ref32 emitter) = nullptr;
    const KingdomsAdjust* (*show_range)(void* context, const KingdomsUnitDef& def) = nullptr;
    void (*present_unit)(void* context, KingdomsUnit& unit) = nullptr;
    MissionWater (*mission_water)(void* context, const KingdomsGame& game) = nullptr;
    void (*water_hit)(
        void* context,
        int32_t zero,
        KingdomsUnit& unit,
        uint32_t argument,
        int32_t kind,
        int32_t zero_tail
    ) = nullptr;
    void (*apply_damage)(
        void* context, KingdomsUnit& victim, KingdomsUnit& source, float amount, int32_t kind
    ) = nullptr;
    uint32_t (*god_willing)(void* context, uint8_t seat) = nullptr;
    uint8_t (*side_byte)(void* context, const KingdomsPlayerInfo& info) = nullptr;
    uint32_t (*side_unit)(void* context, const KingdomsGame& game, uint8_t side) = nullptr;
    CellPair (*god_cell)(
        void* context, const KingdomsUnitDef& def, int16_t cell_x, int16_t cell_z
    ) = nullptr;
    void (*announce_death)(void* context, KingdomsUnit& unit, uint8_t kind) = nullptr;
    KingdomsUnit* (*worker_target)(void* context, KingdomsUnit& unit) = nullptr;
    void (*restore_health)(void* context, KingdomsUnit& unit, int32_t points) = nullptr;
    const oa::data::match_rules::MatchRules* rules = nullptr;
    WalkWorld world{};
};

/// Strength applied to a finished unit's working attack and armor.
///
/// A unit whose definition has the no-veteran bit returns 1. An override that
/// is neither below nor above zero (zero of either sign, or not a number) is
/// absent: `veteran_level` is asked and the result is one plus that level
/// times the veteran step. Any other override is the result. The result stays
/// at full width so both working values share it.
///
/// @param unit the unit being scaled
/// @param hooks veteran level and the veteran step
/// @return the scale, unrounded
[[nodiscard]] double unit_strength_scale(const KingdomsUnit& unit, const WalkHooks& hooks);

/// Strength applied to a finished unit's working armor.
///
/// It is `unit_strength_scale` unless veterancy.model gives armor a step and a
/// level limit of its own.
///
/// @param unit the unit being scaled
/// @param hooks veteran level, the veteran step and the match's rules
/// @return the scale, unrounded
[[nodiscard]] double unit_armor_scale(const KingdomsUnit& unit, const WalkHooks& hooks);

/// Counts live selected units, then clears the selection marks on every live unit.
///
/// The walk is the match's unit array, including the unit at the end. A dead
/// unit is left unchanged and is not counted. The end is read again after
/// each live unit.
///
/// @param game match whose unit array is walked
/// @param hooks turns record slots into records
/// @return how many live units were selected
[[nodiscard]] int32_t clear_selected_units(KingdomsGame& game, const WalkHooks& hooks);

/// Moves the selection to the next selectable unit of the periodic seat.
///
/// The desktop is shown once on every path, including a seat with no selectable
/// unit. A unit that already carries the selection is cleared across the whole
/// unit array, and the search continues at the next unit. When nothing later
/// qualifies, the first selectable unit is selected again.
///
/// @param game match, read for the periodic seat and the unit array
/// @param hooks record slots, the selection clear, and the desktop
void advance_selection(KingdomsGame& game, const WalkHooks& hooks);

/// Walks every seat, steps its live units, and sends state for a commanded seat.
///
/// Ten seats are visited. A seat in play is occupied, has status 1, 2 or 3,
/// and its index is not the missing-player index. Working attack and armor are
/// copied from the scales first. Finished units (a build time neither below
/// nor above zero) are then scaled, visited, and added into the seat's pool.
/// Live units are counted, removed when their shutdown has finished, shut
/// down, or stepped. Live flyers then have their footprint cleared and stamped
/// again, and the flyers of a commanded seat adjust their saved count. Each
/// seat's pool is stepped, and the refresh timer runs last.
///
/// @param game match being stepped
/// @param hooks every call the walk does not own, and the world of those it
///        makes directly
/// @quirk A seat that fails the check does not touch its pool. A seat in play
///        with no units still updates the pool from a zero income.
/// @quirk The pool ratio uses the product of worker time, build rate and build
///        cost, not the sum of worker time.
/// @quirk A feature reached through a continuation is accepted without the
///        definition-count check. A direct index is not.
void sim_step_units_and_send_state(KingdomsGame& game, const WalkHooks& hooks);

/// Steps a unit with its live navigator and movement class.
/// @param[in,out] game active match
/// @param[in,out] unit mobile unit
/// @param def current unit type
/// @param hooks live movement and map services
void step_motion(
    KingdomsGame& game, KingdomsUnit& unit, const KingdomsUnitDef& def, const WalkHooks& hooks
);

/// Settles a live unit against the current terrain after movement.
/// @param[in,out] game active match
/// @param[in,out] unit unit whose height is being checked
/// @param def current unit type
/// @param hooks live map and model services
void settle_unit(
    KingdomsGame& game, KingdomsUnit& unit, const KingdomsUnitDef& def, const WalkHooks& hooks
);

/// Resolves the links used by both motion stepping and the state stream.
/// @param unit live unit in the seat's window
/// @param def definition of that unit
/// @param motion active movement, or null for a stationary structure
/// @param hooks the walk's reference resolver
/// @return the seat, carrier, definition and motion records
[[nodiscard]] movement::UnitLinks motion_links(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const movement::Motion* motion,
    const WalkHooks& hooks
);

/// Applies one unit's script, selection, health sample, heal, motion and gods.
///
/// A build time or a heal time counts as zero when it is neither below nor
/// above zero, so a value that is not a number counts as zero: such a unit
/// keeps its selection and is healed, and such a heal time does not heal.
///
/// A god's placement is at x `(footprint_x + 2 * cell x) << 19` and z
/// `(footprint_z + 2 * cell z) << 19`, from the god's definition and the cell
/// the map gives. Its height is not computed here and is passed as 0.
///
/// @param game match clock, phase timer, sea level and definition table
/// @param unit the unit being stepped
/// @param hooks the calls this step does not own, and the world of those it
///        makes directly
void sim_apply_unit_effects(KingdomsGame& game, KingdomsUnit& unit, const WalkHooks& hooks);

/// Steps a unit that is shutting down, then clears its selection.
///
/// When the machine gate is clear and a script is running, the script is
/// stepped. The four closing slots are called. When the gate is set, the decay
/// falls by three hundredths, and a result that is not strictly above zero
/// becomes zero and sets the shutdown mark.
///
/// @param game match, read for the phase timer
/// @param unit the unit being shut down
/// @param hooks the script, the slots and the phase timer
/// @quirk A NaN decay is not above zero, so it becomes zero and shuts the unit.
void sim_step_flagged_unit(KingdomsGame& game, KingdomsUnit& unit, const WalkHooks& hooks);

} // namespace oa::kingdoms::sim::core::walk
