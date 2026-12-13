// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The player walk, the timed effects on one unit, and the shutdown step.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"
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
#include <string_view>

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

/// One script slot the step calls. The script module owns the real object.
///
/// The step calls the fourth function of the slot object's table, on the
/// object and with no other argument; `tick` stands for that function. An
/// empty slot word is skipped. A slot whose `tick` is missing ends the program.
struct ScriptSlot {
    using Tick = void (*)(ScriptSlot& self);
    Tick tick = nullptr;
};

/// Eight header bytes and the word that says the sequence still runs.
struct ScriptSequence {
    uint8_t header[8]{};
    uint32_t live = 0;
};

OA_ASSERT_SIZE(ScriptSequence, 12);
OA_ASSERT_OFFSET(ScriptSequence, live, 8);

/// The script machine fields this step reads. The script module owns the real
/// machine; this is the part the step needs, with the gaps carried along.
/// The five slots are record ids. Zero skips a slot. `record_at` turns any
/// other id into a `ScriptSlot`. The sequences sit in the machine.
struct ScriptMachine {
    uint8_t before_gate[0x13]{};
    uint8_t gate{};
    uint8_t before_decay[4]{};
    float decay{};
    uint8_t before_slots[0x158]{};
    oa_ref32 opened = 0;
    oa_ref32 closing_a = 0;
    oa_ref32 closing_b = 0;
    oa_ref32 closing_c = 0;
    oa_ref32 closing_d = 0;
    int32_t sequence_count = 0;
    ScriptSequence shift{};
    ScriptSequence steady{};
    ScriptSequence late{};
};

OA_ASSERT_OFFSET(ScriptMachine, gate, 0x13);
OA_ASSERT_OFFSET(ScriptMachine, decay, 0x18);
OA_ASSERT_OFFSET(ScriptMachine, opened, 0x174);
OA_ASSERT_OFFSET(ScriptMachine, closing_a, 0x178);
OA_ASSERT_OFFSET(ScriptMachine, closing_b, 0x17c);
OA_ASSERT_OFFSET(ScriptMachine, closing_c, 0x180);
OA_ASSERT_OFFSET(ScriptMachine, closing_d, 0x184);
OA_ASSERT_OFFSET(ScriptMachine, sequence_count, 0x188);
OA_ASSERT_OFFSET(ScriptMachine, shift, 0x18c);
OA_ASSERT_OFFSET(ScriptMachine, steady, 0x198);
OA_ASSERT_OFFSET(ScriptMachine, late, 0x1a4);
OA_ASSERT_SIZE(ScriptMachine, 0x1b0);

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
/// - `mana` and `activity`: the mana and cloak step of a unit of a commanded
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
    commands::ManaHooks mana{};
    commands::ActivityHooks activity{};
    orders::OrderPieceEnv* orders = nullptr;
    movement::ClassMotionHooks motion{};
    movement::GroundHooks ground{};
    script::calls::ScriptCallHooks scripts{};
    map::PlotAtHooks motion_plots{};
    map::MapWorld map_world{};
    map::FootprintHooks footprint{};
};

/// Calls this step does not own. An unset call ends the program and names it.
///
/// Who binds each one:
/// - `record_at`: the match. A record slot is an address in the match. Zero is
///   no record and is not looked up. Any other slot is handed to this call.
/// - `veteran_level`: the health module. The returned level is used whole.
///   `veteran_step` is the match's veteran step, initially a tenth, and the
///   console may change it.
/// - `visit_area`: the map. The visit may write `AreaQuery::found`.
/// - `phase_mark`: the owner of the phase timer. Called only while phase marks
///   are enabled. The timer is the object and the slot is the argument.
/// - `start_wind_change`: the script module. It starts the unit's WindChange
///   script when the match's wind has changed and the unit's definition asks
///   for it. Called for every live unit that is stepped.
/// - `step_weapons`: combat. It steps the unit's three weapon slots: their
///   timers, their aim and their fire. Only for a seat whose status is 1 or 2.
/// - `send_state`: the network send for one seat.
/// - `step_pool`: the economy step. The pool is the object. No other argument.
/// - `key_held`: input. The argument is the shift key. Zero means it is up.
///   Any other returned value means it is held.
/// - `refresh_ui` and `show_desktop`: the desktop. `refresh_ui` is called with 0.
/// - `step_script` and `step_sequence`: the script module. `step_script` is
///   called with 1. A sequence receives its own header.
/// - `present_unit`: the presentation object. The unit is the argument.
/// - `mission_water`: the mission module.
/// - `water_hit`: the hit path. Five values: zero, the unit, the mission
///   argument, kind 13, and zero.
/// - `apply_damage`: the damage path. The victim and the source are the same
///   unit, then the amount, then kind 0.
/// - `god_willing`: this module's routine that answers once at a marked tick.
///   It is not declared yet. The seat byte is the argument; only the low byte
///   of the result is read, and nonzero goes on.
/// - `side_byte`: the player-info owner. It is the byte before the colour.
/// - `side_unit`: the side-table owner. The low half is a definition index;
///   zero skips the placement. The placement receives the whole returned value.
/// - `god_cell`: the map. Two signed cell words.
/// - `announce_death`: combat. It announces the unit's death. The byte is the
///   kind, the unit's `credit_state` byte. Called for an excluded unit.
/// - `worker_target`: construction. Null means the worker has no target. The
///   target's definition supplies the build rate and the build cost.
///
/// `world` holds what the routines the walk calls directly need.
struct WalkHooks {
    void* (*record_at)(oa_ref32 slot) = nullptr;
    int32_t (*veteran_level)(const KingdomsUnit& unit) = nullptr;
    float veteran_step = 0.1f;
    void (*visit_area)(const int32_t* position, int32_t reach, AreaQuery* query) = nullptr;
    void (*phase_mark)(KingdomsPhaseTimer& timer, int32_t slot) = nullptr;
    void (*start_wind_change)(KingdomsUnit& unit) = nullptr;
    void (*step_weapons)(KingdomsUnit& unit) = nullptr;
    void (*send_state)(KingdomsPlayer& player) = nullptr;
    void (*step_pool)(KingdomsPlayerPool& pool) = nullptr;
    int32_t (*key_held)(int32_t key) = nullptr;
    void (*refresh_ui)(int32_t value) = nullptr;
    void (*show_desktop)() = nullptr;
    void (*step_script)(void* script, int32_t mode) = nullptr;
    void (*step_sequence)(ScriptSequence& sequence) = nullptr;
    void (*present_unit)(KingdomsUnit& unit) = nullptr;
    MissionWater (*mission_water)(const KingdomsGame& game) = nullptr;
    void (*water_hit)(
        int32_t zero, KingdomsUnit& unit, uint32_t argument, int32_t kind, int32_t zero_tail
    ) = nullptr;
    void (*apply_damage)(KingdomsUnit& victim, KingdomsUnit& source, float amount, int32_t kind) =
        nullptr;
    uint32_t (*god_willing)(uint8_t seat) = nullptr;
    uint8_t (*side_byte)(const KingdomsPlayerInfo& info) = nullptr;
    uint32_t (*side_unit)(const KingdomsGame& game, uint8_t side) = nullptr;
    CellPair (*god_cell)(const KingdomsUnitDef& def, int16_t cell_x, int16_t cell_z) = nullptr;
    void (*announce_death)(KingdomsUnit& unit, uint8_t kind) = nullptr;
    KingdomsUnit* (*worker_target)(KingdomsUnit& unit) = nullptr;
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

/// Names the walk routines that have no body yet.
///
/// The player step, the timed effects and the shutdown step have bodies, so
/// this list is empty.
///
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::core::walk
