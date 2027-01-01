// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/match_runtime/attack_orders.hpp"
#include "oa/sim/match_runtime/construction_orders.hpp"
#include "oa/sim/match_runtime/event_hooks.hpp"
#include "oa/sim/match_runtime/order_hooks.hpp"
#include "oa/sim/match_runtime/seat_hooks.hpp"
#include "oa/sim/match_runtime/seat_turn_watch.hpp"
#include "oa/sim/match_runtime/fault.hpp"
#include "oa/sim/match_runtime/match_trace.hpp"
#include "oa/sim/match_runtime/spawn_bridge.hpp"
#include "oa/sim/weapon_execution/projectile_pool.hpp"
#include "oa/sim/combat_state.hpp"
#include "oa/sim/spatial_state/cell_classifier.hpp"
#include "oa/core/move_class.h"
#include "oa/sim/ground_orders/movement_map.hpp"
#include "oa/sim/map_runtime.hpp"
#include "oa/sim/spatial_state/spatial.hpp"
#include "oa/sim/unit_movement/terrain.hpp"
#include "oa/sim/visibility_state.hpp"
#include <cstdint>
#include <map>
#include "oa/sim/scenario/state.hpp"
#include "oa/sim/scenario/outcome.hpp"
#include "oa/sim/unit_activation.hpp"
#include "oa/sim/unit_activation/unit_settings.hpp"
#include "oa/sim/unit_health.hpp"
#include "oa/sim/unit_health/paralysis.hpp"
#include <functional>
#include "oa/sim/ground_orders/ground_runtime.hpp"
#include "oa/sim/ground_orders/group_searches.hpp"
#include "oa/sim/ground_orders/navigator.hpp"
#include "oa/sim/transport_groups.hpp"
#include "oa/sim/air/driver.hpp"
#include "oa/sim/ground_orders/search_worker.hpp"
#include "oa/sim/detection.hpp"
#include "oa/sim/world_environment/wind.hpp"
#include "oa/base/rand15.hpp"
#include "oa/base/sha256.hpp"
#include "oa/base/threads/parts.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "oa/data/limits.hpp"
#include "oa/data/match_rules.hpp"
#include "oa/sim/match_runtime/keyframe.hpp"
#include "oa/sim/match_runtime/rule_state.hpp"
#include "oa/sim/factory_controls.hpp"
#include "oa/sim/effect_particles.hpp"
#include "oa/sim/structure_gifts.hpp"
#include "oa/sim/feature_runtime.hpp"
#include "oa/data/persist/save_orders.hpp"
#include "oa/sim/weapon_execution/weapon_launch.hpp"
#include <array>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oa::sim::unit_movement {
struct LocalFlowHead;
}

namespace oa::sim::match_runtime {
struct EnhancedCounters;
class TickHost;
class TargetHost;
class KeyframeAccess;

// How a unit died: the damage path stores it in Unit.damage_kind and the
// kill handler receives it as KillOutcome.kind. Kinds 1/3/6 take the
// kill-statistics paths; kinds 4/7/9 and everything else skip straight to
// the shared tail.
enum class DeathKind : uint8_t {
    weapon = 1,        // kill-statistics path
    self_destruct = 3, // own statistics branch, then kill statistics
    captured = 4,      // no kill statistics
    reclaim = 5,       // credits (1 - build fraction) * metal cost
    cargo = 6,         // carried unit killed with its transport; kill statistics
    dismissed = 7,     // immediate corpse; no kill statistics
    cancelled = 9,     // cancelled nanoframe; no kill statistics
};

/// How a unit's death comes out: the kill handler settles it on the machine
/// that simulates the unit, MultiplayerHooks::unit_killed shares it, and
/// every machine tears the unit down with it (Match::teardown_dead_unit,
/// Match::apply_kill).
struct KillOutcome {
    /// A DeathKind, or the other damage kind the unit's record held (0 for a
    /// unit whose slot another player's new unit takes).
    DeathKind kind{};
    int8_t killed_percent{}; ///< Killed's first argument; above zero a finished unit explodes
    /// Wreck level: the low nibble of the Killed script's second result, 1
    /// for a dismissed unit; 0 leaves no wreck.
    uint8_t wreck_level{};
};

/// Tells whether the unit is its owner's side commander: the side's
/// commander name against the type's UnitName, ignoring case.
///
/// The kill handler asks this rather than the FBI commander flag.
///
/// @param world Canonical world with the side table.
/// @param unit Unit to test.
/// @return False as well when the unit has no owner, setup block, valid
///     side or type.
[[nodiscard]] bool side_commander(const oa::World& world, const oa::Unit& unit) noexcept;

// Engine boundaries the match needs from its application; they are required,
// not successful placeholder methods.
struct OfflineServices : Effects, sim::spatial_state::Host {
    /// Plays a unit's command speech (order acknowledged, failed, complete).
    ///
    /// @param slot Speaking unit.
    /// @param category Speech category (5 order, 7 failed, 8 complete, ...).
    virtual void command_sound(sim::unit_spawn::Slot& slot, uint32_t category) = 0;
    /// Plays a unit's activation or deactivation sound.
    ///
    /// @param slot Unit whose state changed.
    /// @param sound Which sound the change calls for.
    virtual void
    activation_sound(sim::unit_spawn::Slot& slot, sim::unit_activation::Sound sound) = 0;
    /// Tells the attachment UI that a unit's state changed.
    ///
    /// @param slot Unit whose state changed.
    /// @param value Event bits of the change.
    virtual void attachment_notification(sim::unit_spawn::Slot& slot, uint32_t value) = 0;
    /// Redraws the order panel for a selected unit.
    ///
    /// @param slot Unit the panel shows.
    virtual void refresh_selected_unit(sim::unit_spawn::Slot& slot) = 0;
};

/// What a match asks its application for when a unit speaks with its order's
/// own caption, and when a unit that has spoken dies.
struct SpeechHooks {
    void* context{};
    /// Queues a unit's speech of a category, captioned with the order's own
    /// text in place of the category's; null plays the category through
    /// OfflineServices::command_sound, without the order's caption.
    ///
    /// @param context The hooks' context.
    /// @param slot Speaking unit.
    /// @param category Speech category (5 order, 7 failed, 8 complete, ...).
    /// @param caption The caption, in the game's English wording, which the
    ///     application translates.
    void (*speak)(
        void* context, sim::unit_spawn::Slot& slot, uint32_t category, const char* caption
    ){};
    /// Withdraws what a unit that dies has asked to say and has not said yet;
    /// null withdraws nothing.
    ///
    /// The match calls it as the unit dies, before the unit's slot is cleared
    /// and before the end of its owner's forces is announced.
    ///
    /// @param context The hooks' context.
    /// @param unit_index Unit that dies.
    void (*withdraw)(void* context, uint16_t unit_index){};
};

struct RuntimeTypeFields {
    const data::unit_definitions::UnitDefinition* definition{};
    std::span<const uint8_t> yard_mask;
    std::optional<sim::unit_spawn::AssetHandle>
        movement_class; // resolved UnitDef.move_class; explicit zero means missing
    const data::unit_definitions::RuntimeDefinitionMetadata* runtime_metadata{};
    const data::unit_definitions::UnitTargetCategoryMasks* target_masks{};
    int16_t corpse_feature = -1; // UnitDef.corpse: FeatureDef index of corpse=, -1 none
};

/// How a match's units speak and its explosions show, as a mod's profile's
/// display rules set them (ModProfile::ui); the defaults are 3.1c's.
///
/// They change what the player hears and sees, with the order stages and the
/// effect emitters that go with it, and never what another machine is told.
struct DisplayRules {
    /// Feature reclaim says "working" once as it starts and then reclaims in
    /// its next stage; 3.1c says it at every reclaim step and takes one step
    /// more before the feature is collected.
    bool reclaim_voice_once{};
    /// An aircraft reclaiming a unit says "working" when it arrives to
    /// reclaim, in a stage of its own; 3.1c says it as it sets off.
    bool vtol_reclaim_voice_at_start{};
    /// The speech category of a landing that finds no free pad ("Landing
    /// failed", "all pads are occupied", "no pads available"); 3.1c's is
    /// cannot comply (7).
    uint8_t landing_fail_voice{7};
    /// An endsmoke weapon's burst shows the weapon's explosion as well as its
    /// smoke puff; 3.1c shows only the puff.
    bool end_smoke_explosion{};
    /// Every explosion above sea level raises a short smoke column, as in
    /// 3.1c; off, it raises none.
    bool explosion_smoke_column{true};
    /// An aircraft repairing a unit sprays nanolathe only while its player can
    /// pay for the repair; 3.1c sprays regardless.
    bool repair_spray_when_repairing{};
    /// The colours of each team's nanolathe streams; none, as in 3.1c, whose
    /// streams are all green.
    sim::effect_particles::NanoStreamColours nano_colours{};
    /// Compares every field.
    bool operator==(const DisplayRules&) const = default;
};

struct OfflineInputs {
    const formats::tnt::Map& map;
    std::span<const sim::unit_spawn::LoadedType> loaded; // includes reserved index0
    std::span<sim::unit_spawn::Type> types; // includes reserved index0; stable lifetime
    std::span<const RuntimeTypeFields> fields;
    const sim::combat_state::WeaponRegistry& weapons;
    // MapPlot.metal (settings metal + the map's feature overlays), NOT TNT
    // padding. The match copies it while it is constructed.
    std::span<const sim::visibility_state::TerrainCell> terrain_values;
    std::span<const sim::visibility_state::SightMask> sight_masks;
    int32_t sight_width{}, sight_height{};
    uint16_t per_player_limit{}, visibility_flags{};
    uint8_t viewpoint_player{};
    int32_t clock_scale{};
    uint32_t random_seed{};
    sim::scenario::DefinitionHost*
        scenario_definitions{}; // required selected OTA GlobalHeader, used during construction
    std::function<uint32_t()>
        uptime_milliseconds; // platform uptime in milliseconds, for the floating ground fit
    // Each cell's resolved height range, one a cell, required for moving
    // collision. The match copies them into its canonical plots as it is
    // built, before sight, coverage and movement, and keeps no reference to
    // them.
    std::span<const sim::map_runtime::PlotHeights> plot_heights;
    std::optional<sim::visibility_state::AltitudeSightData>
        altitude_sight; // real LOS terrain and ray patterns
    int32_t minimum_wind{};
    int32_t maximum_wind{};
    float tidal_strength{};
    std::span<const oa::FeatureDef> feature_defs{}; // indexed by the plot feature words
    // Named entry of a loaded GAF archive (the effect and weapon explosion
    // entries resolve at load); an empty archive is FX.GAF. The simulation
    // reads only a sequence's frame count, its frames' durations and its
    // repeat flags, never its pixels, so a sequence may come without them.
    std::function<const formats::gaf::Sequence*(std::string_view archive, std::string_view entry)>
        effect_sequence{};
    // One frame of a GAF sequence the FeatureDef table references (the refs
    // its loader's host issued); false past the last frame. Without it no
    // feature sequence plays and burning features never burn out.
    std::function<
        bool(oa_ref32 sequence, uint16_t frame, sim::feature_runtime::FeatureSequenceFrame& out)>
        feature_sequence_frame{};
    // UnitDef records the FBI loader filled, indexed like types.
    // Without them each record is assembled from the runtime type and its
    // typed fields.
    std::span<const oa::UnitDef> unit_defs{};
    // The mission schema's [features] placements (placed after the map's own
    // when no save is loading). Their FeatureDefs must already be in
    // feature_defs.
    std::span<const sim::feature_runtime::FeaturePlacement> mission_features{};
    // A savegame is resuming (Game.saved_game): only the map's blocking
    // markers are placed; its features and the mission schema's are left for
    // the save's Features section to place.
    bool resuming_saved_game{};
    // One 3DO object's primitives as the model loader leaves them: sorted and
    // with their texture flag words, which decide the quads a shattering
    // piece breaks into. Returns the loaded
    // object's selection primitive: 0 when the sort moved a selection
    // primitive to the front, otherwise -1. Without it a shattering piece is
    // dropped whole, drawing nothing.
    std::function<int32_t(
        const formats::objects3d::Model&,
        uint32_t object,
        std::vector<sim::effect_particles::PiecePrimitive>& out
    )>
        loaded_primitives{};
    // The capacities a mod may raise: the effect layers and pool, the path
    // search's node budget and the computer players' build lists. The
    // defaults are 3.1c's.
    data::limits::Limits limits{};
    // The rules a mod's profile sets for the match (ModProfile::rules), which
    // the match copies; the defaults are 3.1c's. Match::rules_view hands them
    // to the code that applies them.
    data::match_rules::MatchRules rules{};
    // Enhanced Mode participants, bits 0 through 9. Set before construction;
    // observers and absent players own no unit slots. Classic ignores this.
    uint16_t unit_player_mask{};
    // Enhanced Mode's shot budget; classic always uses OA_PROJECTILE_CAPACITY.
    uint32_t projectile_capacity{OA_PROJECTILE_CAPACITY};
    // Each unit type's own rules from its data keys, indexed like types
    // (index 0 reserved); empty when no type has any. The match copies them.
    std::span<const data::match_rules::UnitTypeRules> unit_type_rules{};
    // Each weapon's own rules from its data keys, indexed by weapon ID; empty
    // when no weapon has any. The match copies them.
    std::span<const data::match_rules::WeaponTypeRules> weapon_rules{};
    // How the match's units speak and its explosions show; the defaults are
    // 3.1c's.
    DisplayRules display{};
    // The sim hash of the profile the match plays (ModProfile::sim_hash),
    // with which its rule-state digest starts; none without a profile.
    std::optional<base::sha256::Digest> profile_sim_hash{};
    // The mutator digest of the match, folded into the state digest when
    // set. None when the match applied no mutator.
    std::optional<base::sha256::Digest> mutator_digest{};
    // The feature word the map's placement leaves on each cell, one a cell,
    // or none for a map without the loader's features. The match reads them
    // once, as it places the map's features while it is built, and keeps no
    // reference to them.
    std::span<const sim::map_runtime::FeaturePlot> feature_plots{};
    // When set, releases the caller's terrain values, the buffer
    // `terrain_values` views. The match calls it once `plot_metal_` holds its
    // copy, before the sight, coverage and movement grids. Unset keeps the
    // caller's grid. The skirmish start sets it (runtime_skirmish_start.cpp).
    std::function<void()> release_terrain_values{};
    // When set, releases the caller's height ranges, the buffer
    // `plot_heights` views. The match calls it once its canonical plots hold
    // them, before the sight, coverage and movement grids. Unset keeps the
    // caller's grid. The same start sets it.
    std::function<void()> release_plot_heights{};
    // When set, releases the caller's feature plots, the buffer
    // `feature_plots` views. The match calls it once it has placed the map's
    // features, before the movement grids. Unset keeps the caller's grid.
    // The same start sets it.
    std::function<void()> release_feature_plots{};
    // The rest of each feature_defs entry's height, of which FeatureDef.height
    // keeps the low 8 bits (FeatureDefTable::height_high). Only
    // weapons.feature-cover reads them; none is the same as zeros. The match
    // copies those of the entries.
    std::span<const uint8_t> feature_height_high{};
    // Runs the build of the movement classes' maps, a part for each class;
    // empty hooks build them in order on the calling thread. The maps are
    // the same either way. The match uses it only while it is constructed.
    base::threads::PartsHooks parts{};
};

/// Returns a canonical 16.16 point as the raw words the legacy views use.
///
/// @param point Signed 16.16 point.
/// @return The x, y, z words as unsigned bit patterns.
inline std::array<uint32_t, 3> fixed_words(const oa::FixedVec3& point) noexcept {
    return {
        static_cast<uint32_t>(point.x),
        static_cast<uint32_t>(point.y),
        static_cast<uint32_t>(point.z)
    };
}

// A shot shared with the other players, or one fired on another player's
// machine that apply_shot launches here. A meteor fills only the start, its
// fall velocity in `target` and the weapon.
struct ShotEvent {
    FixedVec3 start{};    // muzzle; the unit's position for a fixed line weapon
    FixedVec3 target{};   // aim point
    uint16_t weapon_id{}; ///< the weapon's whole id
    bool interceptor{};
    int16_t aim_heading{}; // the slot's angles once it has fired
    int16_t aim_pitch{};
    uint16_t target_unit{}; // 0 = none
    uint16_t source_unit{}; // 0 = none
    uint8_t slot{};
};

using sim::unit_activation::standing_orders_valid;
using sim::unit_activation::unit_settings_order_mask;
using sim::unit_activation::UnitSettings;

// What a multiplayer match shares with the other players. A match whose
// multiplayer tick reaches a branch without its entry stops there, unless the
// entry says what null does.
struct MultiplayerHooks {
    void* context{};
    /// Runs the per-tick work of one local player.
    ///
    /// @param context The hooks' context.
    /// @param player Local player record.
    void (*local_player_ticked)(void* context, oa::Player& player){};
    /// Shares a unit created on this machine.
    ///
    /// @param context The hooks' context.
    /// @param unit Unit slot.
    void (*unit_created)(void* context, uint16_t unit){};
    /// Shares that the state flags (activation, building, cloak) of a unit
    /// simulated here changed.
    ///
    /// @param context The hooks' context.
    /// @param unit Unit slot.
    /// @param flags The unit's new state flags.
    void (*unit_flags_changed)(void* context, uint16_t unit, uint8_t flags){};
    /// Shares that the local players' setup blocks changed (a defeated
    /// player now watches).
    ///
    /// @param context The hooks' context.
    void (*player_status_changed)(void* context){};
    /// Returns the player a shared health event goes out for.
    ///
    /// @param context The hooks' context.
    /// @param source_unit Unit slot of the event's source, 0 for none.
    /// @return The source unit's owner, or the local default for unit 0.
    sim::unit_health::RouteIdentity (*health_route)(void* context, uint16_t source_unit){};
    /// Shares a health event on a unit simulated elsewhere.
    ///
    /// @param context The hooks' context.
    /// @param route Player the event goes out for.
    /// @param event Amount, kind, direction and units of the event.
    void (*health_shared)(
        void* context,
        sim::unit_health::RouteIdentity route,
        const sim::unit_health::HealthEvent& event
    ){};
    /// Shares a script the unit started that the other players start as
    /// well.
    ///
    /// @param context The hooks' context.
    /// @param unit Unit slot.
    /// @param function The script's COB index, -1 when the unit lacks it.
    /// @param argument_count How many of the four locals are arguments.
    /// @param locals The four locals.
    void (*script_started)(
        void* context,
        uint16_t unit,
        int16_t function,
        uint8_t argument_count,
        const std::array<uint32_t, 4>& locals
    ){};
    /// Shares a shot a local unit fired, or a meteor that fell, for the other
    /// players to launch as well.
    ///
    /// @param context The hooks' context.
    /// @param shot The shot as the other players launch it.
    void (*shot_fired)(void* context, const ShotEvent& shot){};
    /// Shares the death of a unit simulated here once the kill handler has
    /// settled it (the Killed query, and no wreck for an unfinished unit),
    /// before it clears the unit's orders and tears it down, so the unit's
    /// record still holds its owner and last attacker. Every death kind is
    /// shared; a unit simulated elsewhere is not. Null shares nothing.
    ///
    /// @param context The hooks' context.
    /// @param unit Unit slot.
    /// @param outcome The death kind, Killed percentage and wreck level the
    ///     unit dies with.
    void (*unit_killed)(void* context, uint16_t unit, const KillOutcome& outcome){};
    /// Tells whether a weapon hit on a feature is settled on another
    /// player's machine, which then applies it instead of this one.
    ///
    /// @param context The hooks' context.
    /// @param weapon_id The hitting weapon's id.
    /// @param cell_x Hit plot column.
    /// @param cell_z Hit plot row.
    /// @return True when the hit went to that machine and nothing is applied
    ///     here; null applies every hit here.
    bool (*feature_hit_elsewhere)(
        void* context, uint16_t weapon_id, int32_t cell_x, int32_t cell_z
    ){};
    /// Shares a feature change settled here: a fire that started here, a
    /// feature weapon damage destroyed, one a unit finished reclaiming, or a
    /// wreck a unit simulated here raised back into a unit. Null shares
    /// nothing.
    ///
    /// @param context The hooks' context.
    /// @param change What happened to the feature.
    /// @param cell_x Feature plot column; the column of a wreck's origin plot
    ///     for a resurrection.
    /// @param cell_z Feature plot row; the row of a wreck's origin plot for a
    ///     resurrection.
    /// @param reclaimer Unit slot of the unit that finished reclaiming or
    ///     resurrecting it, 0 for a fire or a destruction.
    void (*feature_changed)(
        void* context,
        sim::feature_runtime::FeatureChange change,
        int32_t cell_x,
        int32_t cell_z,
        uint16_t reclaimer
    ){};
    /// Shares a shot an interceptor's blast set off here, once the shot has
    /// been detonated: the other players set off the same shot, then the
    /// interceptor's own. Called in projectile order for each live shot
    /// inside the blast of an interceptor whose player is simulated here;
    /// an interceptor simulated elsewhere sets nothing off here (its blast
    /// damages nothing here), so its own machine's notice does. Null shares
    /// nothing.
    ///
    /// @param context The hooks' context.
    /// @param shot The shot the blast set off, detonated; its target point
    ///     and weapon are as it flew.
    /// @param interceptor The interceptor's shot whose blast set it off.
    void (*shot_intercepted)(
        void* context, const oa::Projectile& shot, const oa::Projectile& interceptor
    ){};
    /// Shares that a unit is carried on another at a piece, or set down,
    /// just before the link applies here. Called for every link
    /// set_carry_link accepts, whichever machine simulates the two units; a
    /// link applied through Match::apply_carry_link is not shared again.
    /// Null shares nothing.
    ///
    /// @param context The hooks' context.
    /// @param unit Carried unit slot.
    /// @param carrier Carrier slot, 0 when the unit is set down.
    /// @param piece COB piece of the carrier, -1 for none.
    /// @param mode Movement layer the carried unit takes.
    void (*carry_link_changed)(
        void* context, uint16_t unit, uint16_t carrier, int8_t piece, uint8_t mode
    ){};
    /// Shares that a unit simulated here is finished, while the run flag
    /// (Game.session_flags bit 0) is set: its builder's work completed it,
    /// or it is a building (bmcode 0) created already finished, which names
    /// itself as its builder and is shared after unit_created. The other
    /// players finish their copy (Match::finish_unit). Null shares nothing.
    ///
    /// @param context The hooks' context.
    /// @param unit Finished unit slot.
    /// @param builder Slot of the unit whose work finished it; `unit` for a
    ///     building created finished.
    void (*unit_finished)(void* context, uint16_t unit, uint16_t builder){};
    /// Hands a unit simulated here to a player another machine simulates,
    /// just before the unit dies here as captured: that machine creates the
    /// unit for its player from the unit's build progress, health,
    /// orientation and weapon stockpiles (Match::transfer_unit with a
    /// TransferredUnit). Null hands nothing over; the unit still dies.
    ///
    /// @param context The hooks' context.
    /// @param unit Unit slot, still live and still owned by its old owner.
    /// @param new_owner Player index 0..9 of the receiving player.
    /// @param settings The settings the unit keeps under sharing.keep-unit-states,
    ///     or null when it keeps none.
    void (*unit_transferred)(
        void* context, uint16_t unit, uint8_t new_owner, const UnitSettings* settings
    ){};
    /// Reports that the local player finished placing its commander
    /// (finish_commander_placement). Null reports nothing.
    ///
    /// @param context The hooks' context.
    void (*commander_placed)(void* context){};
    /// Notes a damage or healing event on a live unit just before it applies,
    /// whichever machine it began on. Null notes nothing.
    ///
    /// @param context The hooks' context.
    /// @param unit Unit slot.
    /// @param amount The event's amount.
    /// @param kind The event's damage kind.
    void (*health_changing)(void* context, uint16_t unit, uint16_t amount, uint8_t kind){};
    /// Returns the health to show for a unit in place of its own, when its
    /// machine has told a newer one. Null shows each unit's own.
    ///
    /// @param context The hooks' context.
    /// @param unit Unit slot.
    /// @return The health, or nothing to show the unit's own.
    std::optional<int16_t> (*shown_health)(void* context, uint16_t unit){};
    /// Returns the build progress to show for an unfinished unit in place of
    /// its own. Null shows each unit's own.
    ///
    /// @param context The hooks' context.
    /// @param unit Unit slot.
    /// @return What remains, less than the unit's own; or nothing to show that.
    std::optional<float> (*shown_build_remaining)(void* context, uint16_t unit){};
    /// Tells whether a unit's damage smoke is left out, because the health
    /// shown is above where units smoke. Null leaves none out.
    ///
    /// @param context The hooks' context.
    /// @param unit Unit slot.
    /// @return True to leave it out.
    bool (*hides_damage_smoke)(void* context, uint16_t unit){};
};

/// Where the local player's placing of its commander stands
/// (setup.commander-warp): while the game is held at its start, the player
/// moves its commander to any point of the map and then says it is done.
enum class CommanderPlacement : uint8_t {
    none,    ///< nothing to place
    placing, ///< each click on the map moves the commander there
    waiting, ///< placed; the game waits for the other players
};

/// The state a unit takes when another player's machine hands it to a
/// player simulated here (MultiplayerHooks::unit_transferred there,
/// Match::transfer_unit here).
struct TransferredUnit {
    float build_remaining{}; ///< Unit.build_remaining the copy takes; 0 for a finished unit
    int16_t health{};        ///< Unit.health the copy takes
    int16_t bank{};          ///< Unit.bank the copy takes
    uint16_t heading{};      ///< Unit.heading the copy takes
    int16_t pitch{};         ///< Unit.pitch the copy takes
    /// UnitWeapon.stockpile per weapon slot; a slot whose weapon is not
    /// enabled on the copy keeps its own.
    std::array<uint8_t, OA_UNIT_WEAPON_COUNT> stockpiles{};
    /// The settings the unit's machine sent with it; without them, or with a
    /// standing order no player can give, the copy starts without orders.
    std::optional<UnitSettings> settings{};
};

/// No player's units are let through a site test (BuildSiteOptions::own_units_player).
inline constexpr uint8_t no_site_units_player = 0xff;
/// The rule-state table that holds the structure gifts of the last while and those that wait.
inline constexpr const char* structure_gifts_table_name = "structure-gifts";

/// How a building-site test treats the building's facing and units on the site.
struct BuildSiteOptions {
    /// Quarter turns from south the building is placed facing
    /// (sim::unit_spawn::facing_*; units.build-rotation). A facing the match
    /// does not let the type take (Match::build_facing) tests it facing south.
    uint8_t facing{};
    /// The player whose own units with a movement object do not refuse the
    /// site, as the build cursor lets the local player place a building over
    /// them (orders.build-site-kickout place-over-own-units);
    /// no_site_units_player for none, as in 3.1c. Buildings and claimed plots
    /// still refuse it.
    uint8_t own_units_player{no_site_units_player};
    /// Set to true, when not null, as the placing player's own units let the
    /// build cursor's site through (orders.build-site-kickout
    /// place-over-own-units), so a building placed there needs them moved
    /// off: also for such a unit in the skipped slot or out of the placer's
    /// sight; left as it is otherwise.
    bool* over_own_units{};
    /// Whose explored ground the footprint centre must lie on.
    /// `no_site_units_player` reads the viewpoint player's mapped ground, which
    /// is what the build cursor asks. A brain passes its own seat, so that
    /// seat judges ground it has explored.
    uint8_t mapped_player{no_site_units_player};
    /// Judges the site by what a brain seated for the placing player reads
    /// (Match::seat_explored, Match::seat_sees_point) instead of the match's
    /// own grids. For a player the match watches (Match::watch_player), as a
    /// replay seat's is in a playback, that is the player's own explored
    /// ground and sight, not the whole map the viewer is shown; for any other
    /// player the two are the same. The brains' site checks set it. The build
    /// cursor and the simulation leave it false.
    bool seat_view{};
    /// The building that is taken down before the new one is built
    /// (ui.extractor-upgrade): its own cells do not refuse the site; 0 for none.
    uint16_t replaced_unit{};
};

/// How the local view sees a replay that leaves the viewer no slot of its own
/// (recorder.ten-player-replay). The viewer then looks through a recorded
/// player's slot, which stays that player's.
enum class SlotlessViewer : uint8_t {
    /// The viewer has a slot of its own: a player's, or a seated watcher's.
    none,
    /// The viewer watches: every unit is a radar contact in its own view, and
    /// a recorded player's view shows that player's radar.
    watcher,
    /// The viewer is every recorded player's ally: every unit is a radar
    /// contact in every view.
    ally_of_every_player,
};

/// What one player's economy paid out in its last second, read back for the
/// player's computer seat. The match keeps it beside the game state: it is
/// not saved, hashed, traced or shared, and the simulation never reads it.
struct SettledSpending {
    /// Energy paid out per second: what the store paid at once for shots,
    /// cloaks and gifts since the settlement before, and what the settlement
    /// paid toward the units' work, upkeep and earlier shortfalls.
    float energy{};
    /// Metal paid out per second, the same way.
    float metal{};
    /// Player.energy as the last settlement left it.
    float energy_left{};
    /// Player.metal as the last settlement left it.
    float metal_left{};
    /// True when energy_left and metal_left are the stores the last
    /// settlement left: false before the player's first settlement, and
    /// again once the load's pass has put the starting stores back.
    bool stores_left_known{};
};

/// Counts spatial-query work for diagnostics; none of it is match state.
struct SpatialQueryCounters {
    uint64_t projection_preparations{}, projected_slots{}, bucket_queries{}, bucket_candidates{};
};

// Owns the real unit pool, model/VM objects, weapon slots, spatial plots/buckets
// and sight grids. Borrowed assets, type tables, masks and services must outlive it.
class Match final : private SpawnSubsystems, private UnitValueHost {
  public:

    /// Says what keeps the inputs from building a match.
    ///
    /// @param input Map, type tables, masks and loaders.
    /// @return Static text for the first refusal: type tables of different
    ///     lengths, a per-player unit limit the pool cannot hold, a viewpoint
    ///     outside the ten players, terrain values or collision plots that do
    ///     not cover the map, a sight grid over 16M cells or a missing scenario
    ///     definition host; null when the inputs build a match.
    [[nodiscard]] static const char* input_error(const OfflineInputs& input) noexcept;

    /// Builds the match: the unit pool, type tables, map plots and features,
    /// sight grids, movement maps, scenario conditions, wind and effect world.
    ///
    /// Inputs input_error refuses, or sight tables the visibility state
    /// refuses, stop the build there with the refusal in fault(); such a
    /// match must not be used further. A malformed scenario condition is
    /// noted in fault() too, and the match goes on without the conditions
    /// from it on.
    ///
    /// @param input Map, type tables, masks and loaders; the borrowed spans
    ///     must outlive the match.
    /// @param services Engine boundaries; must outlive the match.
    Match(const OfflineInputs& input, OfflineServices& services);
    /// Releases the match and its preallocated engine state.
    ~Match();
    Match(const Match&) = delete;
    Match& operator=(const Match&) = delete;

    /// Returns cumulative Enhanced work counters; v1 reports its legacy searches.
    [[nodiscard]] EnhancedCounters enhanced_counters() const noexcept;

    /// Returns the Enhanced Mode features the match plays.
    ///
    /// @return the features; the empty set when Enhanced Mode is off
    [[nodiscard]] data::enhanced_mode::FeatureSet enhanced_features() const noexcept {
        return enhanced_features_;
    }

    /// Returns the effective local traffic route for network publication.
    ///
    /// @param unit unit slot
    /// @return the passing head, or null without traffic storage
    [[nodiscard]] const sim::unit_movement::LocalFlowHead*
    local_flow_head(uint16_t unit) const noexcept;

    /// Returns the first broken invariant or refused input a match operation
    /// met since the last clear_fault.
    ///
    /// The operation that met it noted it and stopped, leaving what it had
    /// done; later operations run as before.
    ///
    /// @return The fault's text, or null while none is noted.
    [[nodiscard]] const char* fault() const noexcept { return fault_.text(); }

    /// Forgets the noted fault, so the next one is noted.
    void clear_fault() noexcept { fault_.clear(); }

    /// Returns the script faults the unit scripts met since the last
    /// clear_script_faults, each kept once per unit type and script.
    ///
    /// A piece instruction with a piece or axis outside its script, or with
    /// values missing from the stack, is no fault of the match: the script
    /// goes on as in 3.1c. Nor is a word that is no instruction, or a jump
    /// past the code: the script ends there as in 3.1c, and the match goes
    /// on (script_vm::ScriptFault). Each is kept for the log (ScriptFaultLog).
    ///
    /// @return the faults, oldest first
    [[nodiscard]] std::span<const ScriptFaultNote> script_faults() const noexcept {
        return bridge_ ? bridge_->script_faults().pending() : std::span<const ScriptFaultNote>{};
    }

    /// Forgets the faults script_faults returned; their scripts stay noted.
    void clear_script_faults() noexcept {
        if (bridge_)
            bridge_->script_faults().clear();
    }

    /// Tells whether an issue call refused its order.
    ///
    /// An order for a slot that holds no unit, or a move for a unit that
    /// cannot take one, is refused: nothing is queued, and the call returns
    /// a spare order outside every queue.
    ///
    /// @param order The order an issue call returned.
    /// @return True for the spare order.
    [[nodiscard]] bool order_refused(const sim::simulation_state::Order& order) const noexcept {
        return &order == &spare_order_.order;
    }

    /// Notes a fault an operation on the match met, unless one is noted
    /// (see fault()).
    ///
    /// @param what What went wrong.
    void note_fault(std::string_view what) const noexcept { fault_.note(what); }

    /// Returns the canonical live state; every unit, player and game-state
    /// field lives here.
    oa::World& state() noexcept { return *state_.world; }

    /// Returns the canonical live state.
    const oa::World& state() const noexcept { return *state_.world; }

    /// Returns the legacy simulation view over state(); see
    /// oa/sim/unit_spawn/legacy_views.hpp.
    sim::simulation_state::World& simulation() noexcept { return simulation_; }

    /// Returns the legacy unit-spawn view over state().
    sim::unit_spawn::World& world() noexcept { return world_; }

    /// Returns the legacy unit-spawn view over state().
    const sim::unit_spawn::World& world() const noexcept { return world_; }

    /// Copies OfflineInputs.types into state().unit_defs again; call it after
    /// editing them.
    void reload_unit_defs() { state_.load_types(input_); }

    /// Takes one type's reloaded FBI record; the category handles stay this
    /// match's.
    ///
    /// @param type Type index; one outside the table is noted and changes nothing.
    /// @param record The new UnitDef record.
    void replace_unit_def(std::size_t type, const oa::UnitDef& record);

    /// Copies loaded sides into the match.
    ///
    /// `table` holds at least five records, and at least `count` records
    /// when more than five sides were loaded. The first five, zeroed slots
    /// included, are copied into Game.sides. Further sides are a table this
    /// match owns, which the World points at. Game.side_count becomes
    /// `count`. It draws no random number and changes nothing else.
    ///
    /// @param table side records, at least five and at least `count`
    /// @param count sides this match plays
    void bind_sides(std::span<const oa::Side> table, uint32_t count);

    /// Returns a unit's legacy order queue.
    ///
    /// @param index Unit slot; one outside the pool throws.
    /// @return The unit's primary and secondary queue heads.
    sim::simulation_state::OrderQueue& orders(uint16_t index) { return state_.orders.at(index); }

    /// Returns a unit's legacy order queue.
    ///
    /// @param index Unit slot; one outside the pool throws.
    /// @return The unit's primary and secondary queue heads.
    const sim::simulation_state::OrderQueue& orders(uint16_t index) const {
        return state_.orders.at(index);
    }

    /// Creates a unit through the unit-spawn sequence (SpawnBridge::create).
    ///
    /// @param request Type, player, position, slot and state of the unit.
    /// @param builder Slot of the unit whose work started this one, reported
    ///     with it. 0 when no unit made it: a commander, a mission's unit, a
    ///     hand-over's copy, or a copy of another machine's unit.
    /// @return The new unit's slot, or null for an ordinary refusal.
    sim::unit_spawn::Slot* create(const sim::unit_spawn::Request& request, uint16_t builder = 0);
    /// Reports a unit placed finished as finished by itself, to
    /// event_hooks.unit_finished, whatever its kind. create reports only a
    /// building so; a stage reports each unit it places in a running match,
    /// so that a seat's brain hears it finish (onUnitFinished) as it hears a
    /// unit built there. A unit already reported finished is not reported
    /// again. It changes nothing the match plays.
    ///
    /// @param unit The unit's slot; a slot that holds no unit reports nothing.
    void report_placed_finished(uint16_t unit);
    /// Sets a player up for its start without placing a commander: its side,
    /// colour and start storage (sim::unit_spawn::set_up_start_player), as
    /// for a player whose map units take the commander's place.
    ///
    /// @param player Player index 0..9; another changes nothing.
    /// @param setup The player's side, colour and starting resources.
    void set_up_player(uint8_t player, const sim::unit_spawn::PlayerSetup& setup);
    /// Places a player's commander at a start position, centring the
    /// viewpoint player's view on it (SpawnBridge::start_player).
    ///
    /// @param player Player index 0..9.
    /// @param setup The player's side and starting resources.
    /// @param markers The map's start markers.
    /// @param start_index Start position to use.
    /// @param viewport_width View width in pixels.
    /// @param viewport_height View height in pixels.
    /// @param host Commander type, missing-start and camera services.
    /// @return Whether the start position was found, and the commander.
    sim::unit_spawn::StartResult start_player(
        uint8_t player,
        const sim::unit_spawn::PlayerSetup& setup,
        std::span<const sim::unit_spawn::StartMarker> markers,
        int32_t start_index,
        int32_t viewport_width,
        int32_t viewport_height,
        sim::unit_spawn::StartHost& host
    );
    /// Returns a unit's model and script instance.
    ///
    /// @param index Unit slot; one outside the pool is taken as reserved slot 0, which holds no unit.
    /// @return The instance, or null for an empty slot.
    UnitInstance* instance(uint16_t index);

    /// Counts what the match holds that a keyframe has to carry (docs/replays.md).
    ///
    /// @return The counts.
    [[nodiscard]] keyframe::Census keyframe_census() const;

    /// Writes the world and every part of the match the next tick reads, as a
    /// keyframe's sections.
    ///
    /// The effects are written, as the next tick draws random numbers for them;
    /// the sounds and the match's own interface state (the order panel's unit,
    /// the hooks) are not. The camera and interface fields of the game state
    /// and each unit's selection flag are written with the world's tables. A
    /// match that holds state the keyframe cannot carry (an order, a computer
    /// player, a radar picture kept for a player, a unit or aircraft steered on
    /// this machine) is refused, never written wrongly. The sentence is for the
    /// log and the check, in English, not for a player.
    ///
    /// @param[out] out The writer the sections go to.
    /// @return Null when the match was written; else a sentence that says what it holds that a
    ///         keyframe cannot carry, and nothing is to be used from `out`.
    [[nodiscard]] const char* write_keyframe(keyframe::Writer* out) const;

    /// Puts the match back to the state a keyframe holds.
    ///
    /// The match must be the one the keyframe was written from, bound the same way: same
    /// map, same unit table and limits, same players. A reader that fails leaves the match
    /// unusable; the caller ends the playback.
    ///
    /// @param in The reader over a keyframe's sections.
    /// @return False, with the reader's error set, when the sections do not fit this match.
    [[nodiscard]] bool read_keyframe(keyframe::Reader* in);

    /// Draws from the match's shared stream.
    ///
    /// @param bound Exclusive upper limit (see SharedRandom::bounded).
    /// @return A value below `bound`, or 0 for a bound below 2.
    uint32_t random_bounded(uint32_t bound) noexcept { return random_.bounded(bound); }

    /// Returns the match seed the shared stream was started from.
    ///
    /// @return `OfflineInputs::random_seed`
    [[nodiscard]] uint32_t random_seed() const noexcept { return input_.random_seed; }

    /// Returns the shared stream's state.
    uint32_t random_state() const noexcept { return random_.state(); }

    /// Returns the LCG stream's seed.
    uint32_t lcg_state() const noexcept { return lcg_seed_; }

    /// Writes the trace stream (oa/sim/match_runtime/match_trace.hpp) from the next tick
    /// on, headed by the match's random seed.
    ///
    /// @param path File of the trace stream.
    /// @param unit_path File of the per-unit text dump; empty writes none.
    /// @return False when a file cannot be created.
    bool
    record_trace(const std::filesystem::path& path, const std::filesystem::path& unit_path = {});

    /// Sets the computer players' difficulty.
    ///
    /// @param difficulty OA_DIFFICULTY_* value.
    void set_difficulty(int32_t difficulty) noexcept { state().game.difficulty = difficulty; }

    /// Keeps a defeated host of a network game watching (network.host-stays-as-watcher).
    ///
    /// With it set, the local player's defeat while it holds the host role
    /// makes it a watcher with WatchNotice::host_watching, whatever the
    /// game's watching option, so the session goes on without it.
    ///
    /// @param stays true to keep the host watching
    void set_host_stays_watching(bool stays) noexcept { host_stays_watching_ = stays; }

    /// Opens the local player's placing of its commander (setup.commander-warp).
    ///
    /// Nothing opens without a live first unit of the local player's block,
    /// the commander. The next tick the game runs closes the placing.
    void begin_commander_placement() noexcept;

    /// Returns where the local player's placing of its commander stands.
    [[nodiscard]] CommanderPlacement commander_placement() const noexcept {
        return commander_placement_;
    }

    /// Moves the local player's commander to a point of the map while its placing is open.
    ///
    /// The whole part of the commander's x and z becomes the point's and the
    /// fractions stay; its height and occupancy layer stay, and its footprint
    /// and sight move with it. Nothing moves once the player said it is done
    /// or when the point is off the map.
    ///
    /// @param x map pixels from the left edge
    /// @param z map pixels from the top edge
    /// @return true when the commander moved
    bool place_commander(int32_t x, int32_t z) noexcept;

    /// Ends the local player's placing: the commander stays where it is and
    /// MultiplayerHooks::commander_placed reports it. Nothing happens unless
    /// the placing is open.
    void finish_commander_placement() noexcept;

    /// Returns the computer players' difficulty (OA_DIFFICULTY_*).
    [[nodiscard]] int32_t difficulty() const noexcept { return state().game.difficulty; }

    /// Sets what the match asks when a unit speaks with its order's own
    /// caption; without it every speech plays its category alone.
    ///
    /// @param hooks The application's speech hooks.
    void set_speech_hooks(const SpeechHooks& hooks) noexcept { speech_hooks_ = hooks; }

    /// Counts the children whose parent link points at this unit.
    ///
    /// @param index Unit slot.
    /// @return The number of units it carries.
    uint32_t loaded_child_count(uint16_t index) const;

    /// Returns a unit's movement object.
    ///
    /// @param index Unit slot; one outside the pool throws.
    /// @return The movement object, or null for a unit without one.
    sim::ground_orders::GroundRuntime* ground_runtime(uint16_t index) {
        return movement_.at(index).get();
    }

    /// Returns a unit's movement object.
    ///
    /// @param index Unit slot; one outside the pool throws.
    /// @return The movement object, or null for a unit without one.
    const sim::ground_orders::GroundRuntime* ground_runtime(uint16_t index) const {
        return movement_.at(index).get();
    }

    // One order of the primary queue for the shift-held order overlay.
    struct QueuedCommandView {
        uint8_t kind{};
        sim::ground_orders::Point destination{};
        int32_t build_type{};
    };

    /// Visits the orders of a unit's primary queue for the shift-held order
    /// overlay, skipping idle orders (the command flags' idle bit, 0x40); an
    /// order aimed at a unit shows the unit's position.
    ///
    /// @param index Unit slot; one outside the pool visits nothing.
    /// @param fn Called once per order, head first.
    void visit_primary_queue(
        uint16_t index, const std::function<void(const QueuedCommandView&)>& fn
    ) const;

    /// Issues an order of any mission kind, built from the kind's descriptor,
    /// then queued.
    ///
    /// Unless `queue` is set the unit's orders are cleared first, when the
    /// descriptor does not keep them. A descriptor whose preserve flags carry
    /// the queue-head bit (0x20), or a secondary-queue order, goes to the
    /// head of its queue; others follow the queue-tail mark.
    ///
    /// @param unit Unit slot; an order for a slot that holds no unit is
    ///     refused (see order_refused).
    /// @param kind Mission kind; one outside the mission table is noted and
    ///     the order refused.
    /// @param queue Whether the command was queued (shift held).
    /// @param target Target unit slot, 0 for none; kept only when the
    ///     descriptor takes one.
    /// @param point Signed 16.16 map point, or null for none.
    /// @param parameter_1 The order's first parameter (type, slot or duration
    ///     by kind).
    /// @param parameter_2 The order's second parameter (count or radius by
    ///     kind).
    /// @param log_name Short name an order log uses, or null to take the name
    ///     from the mission kind. The log only observes.
    /// @param from_seat False when the engine gives the order, which is not
    ///     logged. A seat's order is logged.
    /// @return The new order.
    sim::simulation_state::Order& issue_order(
        uint16_t unit,
        uint8_t kind,
        bool queue,
        uint16_t target,
        const sim::ground_orders::Point* point,
        int32_t parameter_1,
        int32_t parameter_2,
        const char* log_name = nullptr,
        bool from_seat = true
    );

    /// Removes the first order of the unit's primary queue of a kind whose
    /// target and point match.
    ///
    /// @param unit Unit slot.
    /// @param kind Mission kind.
    /// @param target Target unit slot to match, 0 for any.
    /// @param point Signed 16.16 point the order's must lie within 16 pixels
    ///     of on x and on z, or null for any.
    /// @param snapped_point The point is a click a mod's click snap moved
    ///     onto a feature: the order's whole pixels must then lie from 8
    ///     before the point's to 7 after them, on x and on z.
    /// @return True when an order was removed.
    bool cancel_queued_order(
        uint16_t unit,
        uint8_t kind,
        uint16_t target,
        const sim::ground_orders::Point* point,
        bool snapped_point = false
    );

    /// Counts the cargo a transport will hold at the end of its orders
    /// (transport.projected-capacity).
    ///
    /// Starts from the units aboard. A pickup whose unit is not aboard adds
    /// one, up to the capacity. An unload that has not set its unit down, and
    /// a landing on a pad, which takes the cargo over, each take one off.
    ///
    /// @param unit Transport's slot.
    /// @return The count.
    [[nodiscard]] uint32_t queued_cargo_count(uint16_t unit) const;

    /// Describes a transport for a click shared out among several
    /// (orders.group-transport).
    ///
    /// @param unit Transport's slot.
    /// @param queued Whether the click is queued: the transport then stands
    ///     at the end of its queue, and its room is what it will have there.
    /// @return The transport, but for can_take, which the click decides.
    [[nodiscard]] sim::transport_groups::Transport
    describe_transport(uint16_t unit, bool queued) const;
    /// Tells whether a transport has a pickup of a unit in its queue.
    ///
    /// @param transport Transport's slot.
    /// @param cargo Unit's slot.
    /// @return True with one.
    [[nodiscard]] bool pickup_queued(uint16_t transport, uint16_t cargo) const;

    /// Returns what this machine's player has shared out among the selected
    /// transports (orders.group-transport).
    ///
    /// Not simulation state: it decides which ordinary order a click gives,
    /// and is neither saved nor compared between machines.
    ///
    /// @return The clicks and pickups remembered.
    [[nodiscard]] sim::transport_groups::Orders& transport_orders() noexcept {
        return transport_orders_;
    }

    /// Tells whether a load queued now will find room
    /// (transport.projected-capacity), or takes a queued one back.
    ///
    /// @param transport Transport's slot.
    /// @param cargo Slot of the unit to load.
    /// @param click Signed 16.16 point of the click.
    /// @return True when queued_cargo_count is below the capacity, or when
    ///     the click would remove a queued pickup of the unit
    ///     (cancel_queued_order).
    [[nodiscard]] bool queued_load_fits(
        uint16_t transport, uint16_t cargo, const sim::ground_orders::Point& click
    ) const;

    /// Issues an order, except that a queued order removes its match
    /// (cancel_queued_order) instead of being issued.
    ///
    /// @param unit Unit slot.
    /// @param kind Mission kind.
    /// @param queue Whether the command was queued (shift held).
    /// @param target Target unit slot, 0 for none.
    /// @param point Signed 16.16 map point, or null for none.
    /// @param parameter_1 The order's first parameter.
    /// @param parameter_2 The order's second parameter.
    /// @param from_seat False when the engine gives the order, which is not
    ///     logged. A seat's order is logged.
    void issue_or_cancel_order(
        uint16_t unit,
        uint8_t kind,
        bool queue,
        uint16_t target,
        const sim::ground_orders::Point* point,
        int32_t parameter_1,
        int32_t parameter_2,
        bool from_seat = true
    );

    // An order record, field by field.
    struct OrderRecordView {
        uint8_t kind{};
        uint8_t preserve_flags{};
        uint8_t command_flags{};
        uint8_t flags{};
        uint16_t target{}; // unit, 0 for none
        sim::ground_orders::Point point{};
        // Read from the construction family's copies.
        int32_t parameter_1{}, parameter_2{};
        int16_t seen_x{}, seen_z{}; // where the order overlays last saw the target
        uint32_t issue_tick{};
        uint8_t phase{};      // the order's phase
        uint8_t facing{};     // quarter turns from south a building is placed facing
        bool build_started{}; // the order already has the unit it is building
    };

    /// Copies the records of a unit's primary or secondary queue, head first.
    ///
    /// Inspection only: the tests read what issue_order built; the match walks
    /// the queues itself.
    ///
    /// @param unit Unit slot; one outside the pool writes nothing.
    /// @param secondary Reads the secondary queue instead of the primary.
    /// @param[out] out At least `capacity` records.
    /// @param capacity Most records to write.
    /// @return How many records were written.
    std::size_t
    queue_records(uint16_t unit, bool secondary, OrderRecordView* out, std::size_t capacity) const;
    /// Records the order overlays' write-back: an order of the unit's primary
    /// queue saw its target, and takes the target-seen bit (0x20) of its
    /// flags.
    ///
    /// @param unit Unit slot; one outside the pool is ignored.
    /// @param position Index of the order in the primary queue, head 0.
    /// @param x Where the target was seen, map pixels (Order.seen_x).
    /// @param z Where the target was seen, map pixels (Order.seen_z).
    void note_order_target_seen(uint16_t unit, std::size_t position, int16_t x, int16_t z);

    /// Hands the order words and goal a savegame keeps for each order of the
    /// unit's primary queue, then its secondary queue, head first, to a
    /// visitor.
    ///
    /// @param unit Unit slot; one outside the pool visits nothing.
    /// @param visit Called once per order; null visits nothing.
    /// @param walk The visitor's context.
    void visit_saved_orders(uint16_t unit, data::persist::SavedOrderVisit visit, void* walk) const;

    // Where the unit restore links the next saved order of each queue: the
    // queue heads at first, so the saved orders of a queue replace the ones
    // the unit's creation or carrier link put there, which stay allocated but
    // unqueued as in 3.1c.
    struct SavedOrderTails {
        sim::simulation_state::Order** primary{};
        sim::simulation_state::Order** secondary{};
    };

    /// Returns the restore's link points of a unit's queues: their heads.
    ///
    /// @param unit Unit slot; one outside the pool is taken as reserved slot 0, which holds no unit.
    /// @return The primary and secondary queue heads.
    SavedOrderTails saved_order_tails(uint16_t unit);
    /// Rebuilds a saved order and links it at the tail of the primary queue,
    /// or of the secondary queue when bit 2 of the order's flags is set.
    ///
    /// Every order family's copy of a word takes the saved value, the issue
    /// tick takes the current tick and the target is linked whatever the
    /// command flags say. The goal is rebuilt but not installed.
    ///
    /// @param unit Unit slot.
    /// @param saved The saved order words.
    /// @param goal The saved goal; its units must be slots restored before
    ///     it, or 0.
    /// @param[in,out] tails Link points from saved_order_tails; advanced past
    ///     the new order.
    /// @return The restored order.
    sim::simulation_state::Order& restore_saved_order(
        uint16_t unit,
        const data::persist::SavedOrder& saved,
        const data::persist::SavedGoal& goal,
        SavedOrderTails& tails
    );
    /// Hands the goal of the unit's head order, if it has one, to the unit's
    /// movement object: its ground navigator for a ground goal, its air
    /// driver for an air goal.
    ///
    /// @param unit Unit slot; one outside the pool is taken as reserved slot 0, which holds no unit.
    void install_head_goal(uint16_t unit);

    /// Returns a unit's match-side state (model instance and its generation,
    /// SFX occupancy).
    ///
    /// @param index Unit slot; one outside the pool is taken as reserved slot 0, which holds no unit.
    /// @return The slot's state.
    SlotRuntime& runtime_state(uint16_t index) { return bridge_->runtime(slots_.at(index)); }

    /// Returns a unit's spawn slot: its record, its type and its script.
    ///
    /// @param index Unit slot; one outside the pool throws std::out_of_range.
    /// @return The slot.
    sim::unit_spawn::Slot& spawn_slot(std::size_t index) { return slots_.at(index); }

    /// Steps the COB contexts of every unit with a script, and nothing else.
    ///
    /// Full unit ticks need tick() (orders, movement, combat and per-player
    /// work).
    ///
    /// @param elapsed Clock time since the last step.
    void tick_scripts(uint32_t elapsed);
    /// Sets a player's alliance row, in the match and in the player record.
    ///
    /// Configure the local identity and alliance row after player setup and
    /// before the first full tick.
    ///
    /// @param player Player index 0..9; another is noted and changes nothing.
    /// @param allies Nonzero for each player it counts as an ally.
    void configure_player_alliances(uint8_t player, const std::array<uint8_t, 10>& allies);
    /// Takes a player's alliances from its player record's alliance row
    /// (Player.alliance) as they change during the match, through the team
    /// panels or another player's machine: every entry but the player's
    /// own. A player whose row was never configured is left alone.
    ///
    /// @param player Player index 0..9; another does nothing.
    void follow_player_alliances(uint8_t player);
    /// Gives one player every cell another has mapped, as sharing a map
    /// does (visibility_state::share_mapped_cells).
    ///
    /// @param from Player index 0..9 whose map is shared; another does nothing.
    /// @param to Player index 0..9 receiving it; another does nothing.
    void share_mapped_area(uint8_t from, uint8_t to);
    /// Sets up the local player's victory and defeat checks; full ticks
    /// require it. It may be called once; a second call is noted and
    /// changes nothing.
    ///
    /// @param local_player Local player index; one outside the table is
    ///     noted and changes nothing.
    /// @param local_allies The local player's alliance row.
    /// @param defeat_allowed Whether the local player may be defeated.
    /// @param campaign Selects the campaign conditions.
    /// @param multiplayer Selects the multiplayer victory test over the
    ///     skirmish one.
    void configure_outcomes(
        uint8_t local_player,
        const std::array<uint8_t, 10>& local_allies,
        bool defeat_allowed,
        bool campaign = false,
        bool multiplayer = false
    );

    /// Sets how the local view sees a replay that leaves the viewer no slot
    /// of its own (recorder.ten-player-replay); SlotlessViewer::none, the
    /// default, is a viewer with a slot. It changes only what the local view
    /// shows: the contact scan and jamming as a watcher sees them.
    ///
    /// @param viewer how the slotless viewer sees
    void set_slotless_viewer(SlotlessViewer viewer) noexcept { slotless_viewer_ = viewer; }

    /// Returns how the local view sees a replay that leaves the viewer no slot.
    [[nodiscard]] SlotlessViewer slotless_viewer() const noexcept { return slotless_viewer_; }

    /// Notes whether a slotless viewer has switched its view to a recorded
    /// player's (ui.resource-panel), which a watching viewer sees with that
    /// player's radar.
    ///
    /// @param switched true for a recorded player's view, false for the viewer's own
    void set_slotless_view_switched(bool switched) noexcept { slotless_view_switched_ = switched; }

    /// Tells whether the contact scan makes every unit a radar contact for a
    /// slotless viewer: in every view for an ally of every player, in its own
    /// view for a watcher.
    ///
    /// @return true when the viewer's radar shows every unit
    [[nodiscard]] bool slotless_full_radar() const noexcept {
        return slotless_viewer_ == SlotlessViewer::ally_of_every_player ||
               (slotless_viewer_ == SlotlessViewer::watcher && !slotless_view_switched_);
    }

    /// Returns the local player's final outcome, or ongoing.
    sim::scenario::Outcome outcome() const noexcept { return outcome_result_; }

    /// Returns the outcome countdown and flags.
    const sim::scenario::OutcomeState& outcome_state() const noexcept { return outcome_state_; }

    /// Returns the mission's victory and defeat conditions.
    sim::scenario::Controller& scenario_controller() noexcept { return scenario_; }

    /// Runs the unit sweep with an external simulation host, then the
    /// projectiles, explosions and path search.
    ///
    /// configure_outcomes must have run; otherwise this is noted and runs
    /// nothing.
    ///
    /// @param host Order, movement, combat and per-player services of the
    ///     unit sweep.
    void tick(sim::simulation_state::Host& host);
    /// Runs one full simulation tick with the match's own host: the unit
    /// sweep, projectiles and explosions, the players' controllers, sight
    /// and economy, features, wind, the meteor storm and particles.
    ///
    /// A gameplay branch the engine does not support, or a broken invariant,
    /// is noted in fault() and stops the operation that met it.
    void tick();
    /// Ends the match's load: everything is placed, and the players' pass the
    /// game makes once before the first tick waits for run_load_pass.
    ///
    /// The pass belongs to the load's tick, Game.tick now: 0 for a new game,
    /// the saved tick for a saved one. A second call does nothing.
    void finish_load();
    /// Runs the players' pass that ends the match's load, when finish_load
    /// left it waiting; otherwise does nothing.
    ///
    /// At the load's tick, whatever tick the clock has reached, the computer
    /// players are prepared, the path search spends a tick's credit, and
    /// every player slot is updated as a tick updates it
    /// (update_player_slots), so a slot whose deadline is due settles its
    /// economy and runs its outcome checks there, and its next deadline is
    /// 30 ticks on. Build grids drawn when the commanders were placed stay as
    /// they are. A restored opening keyframe of a match that has not drawn
    /// them draws them on this pass. A new game's energy and metal then
    /// return to the stores its start set, as the game sets them again after
    /// the pass; a resumed
    /// saved game (OfflineInputs::resuming_saved_game) keeps what the pass
    /// left, and so differs from the game it saved from as the game's own
    /// reloads do. A tick driver runs it before it advances the clock for the
    /// match's first tick, and tick() runs it first if it is still waiting,
    /// so a loaded match stands as it loaded until it first ticks.
    void run_load_pass();
    /// Flies, bursts and collides every record of the projectile pool once,
    /// then compacts the pool.
    ///
    /// @quirk The pass walks the count it started with by position: shots
    ///     retired earlier in the pass still fly and collide.
    void update_projectiles();
    /// Applies the damage a shot deals a unit: the weapon's DAMAGE entry
    /// for the unit's UNITNAME, scaled for an area blast's edge and the
    /// shooter's veterancy, as kind 1 or kind 2 for a paralyzer.
    ///
    /// @param shot The shot; one without a weapon definition is noted and
    ///     deals nothing.
    /// @param target Unit hit.
    /// @param scale Edge effectiveness, 1.0 for a direct hit.
    /// @return The damage applied, in health points.
    int32_t apply_projectile_damage(
        oa::Projectile& shot, sim::unit_spawn::Slot& target, float scale = 1.0F
    );
    /// Strikes one unit with a shot: its damage, then its shooter's hit
    /// reaction, as enemy damage when the shot's owner is not the unit's and
    /// as friendly damage otherwise.
    ///
    /// @param shot The shot.
    /// @param target Unit hit.
    /// @return The damage applied, in health points.
    int32_t strike_unit(oa::Projectile& shot, sim::unit_spawn::Slot& target);
    /// Records the shooter's hit reaction (the high byte of its events word)
    /// from the enemy and friendly damage one shot dealt.
    ///
    /// @param source The shooter.
    /// @param enemy Damage dealt to other players' units.
    /// @param friendly Damage dealt to the shooter's own player's units.
    /// @quirk A shot with no shooter (Projectile.source clear) records no
    ///     reaction and is skipped before this is called.
    void record_shot_reaction(sim::unit_spawn::Slot& source, int32_t enemy, int32_t friendly);
    /// Retires the shot unless noexplode, draws its explosion and, for a
    /// shot of a player simulated here, damages `direct` alone when the
    /// blast is under 17 wide, else the area around it.
    ///
    /// A nosealeveltrigger sea swallows the shot: it is retired, silent and
    /// harmless.
    ///
    /// @param shot The shot.
    /// @param direct Unit the shot struck, or null for none.
    /// @param struck_feature Whether the feature of the shot's cell takes the damage however
    ///     far its centre is (weapons.feature-cover).
    /// @quirk A noexplode shot (the D-gun's ball) flies on, so the contact
    ///     test detonates it again on every tick it strikes an enemy or runs
    ///     below the ground: one blast, hit sound and area of damage a tick,
    ///     a trail along its path until its range runs out.
    void detonate(oa::Projectile& shot, sim::unit_spawn::Slot* direct, bool struck_feature = false);
    /// Prepares a path search job for a unit: the occupancy of every other
    /// unit with a movement object and the unit's class map.
    ///
    /// The occupancy is gathered only when the class map's projection moves
    /// at begin.current_tick (ground_orders::MovementMap::projection_moves),
    /// the only time the job reads it; otherwise the feed is left empty.
    ///
    /// @param slot Searching unit.
    /// @param[in,out] begin Job inputs: reads the current tick; writes the
    ///     occupancy feed, world size and change tick.
    /// @param[out] map The unit's movement class map.
    /// @return False when the unit has no movement object or known class.
    bool prepare_search_job(
        sim::unit_spawn::Slot& slot,
        sim::ground_orders::SearchBegin& begin,
        sim::ground_orders::MovementMap*& map
    );
    /// Lists every unit with a movement object but one in occupancy_feed_, for
    /// a search that moves its class map's projection.
    ///
    /// @param searching Slot of the unit left out.
    /// @param map The class map the list is for.
    void gather_occupancy(std::size_t searching, const sim::ground_orders::MovementMap& map);
    /// Gives a unit's navigator the route a search found, and reports the
    /// first failure of an order whose goal no way leads to.
    ///
    /// @param slot The searching unit.
    /// @param route The route, empty when none was found.
    void publish_search_route(
        sim::unit_spawn::Slot& slot, std::span<const sim::ground_orders::RoutePoint> route
    );
    /// Advances the path search one slice: starts a job for the next player
    /// with a waiting unit, expands it and publishes a finished route. With
    /// pathing.tadr on, advance_group_searches takes its place.
    void advance_path_search();
    /// Searches for the units that wait, up to a tick's bound
    /// (pathing.tadr, group_searches.cpp). finish_group_searches delivers
    /// the routes.
    void advance_group_searches();
    /// Delivers the routes advance_group_searches found, after the tick's
    /// particles; nothing without pathing.tadr.
    void finish_group_searches();
    /// Tells the group searches that a unit's navigator takes a new goal;
    /// nothing without pathing.tadr.
    ///
    /// @param unit The unit, its old goal still in place.
    /// @param next Its new goal, or null.
    void group_search_goal_changes(
        sim::ground_orders::UnitView& unit, const sim::ground_orders::Goal* next
    );
    /// Returns how the group searches reach this match's units.
    [[nodiscard]] sim::ground_orders::GroupSearchAccess group_search_access() noexcept;

    /// Returns the path search's worker, whose cell map the debug grid's
    /// search view draws.
    const sim::ground_orders::SearchWorker& path_search_worker() const noexcept {
        return search_.worker;
    }

    /// Returns the path search's job state: its per-tick node credit and base
    /// heuristic weight are the ones the "Search" command sets.
    sim::ground_orders::SearchPlayerJobState& path_search_jobs() noexcept { return search_.jobs; }

    /// Returns the persistent map of a movement class.
    ///
    /// @param movement_class The UnitDef.move_class handle units copy to their
    ///     movement object.
    /// @return The map, or null when no loaded type names the class.
    const sim::ground_orders::MovementMap*
    movement_map(sim::unit_spawn::AssetHandle movement_class) const;
    /// Bytes of every movement-class grid built for this match.
    [[nodiscard]] uint64_t movement_grid_bytes() const noexcept;
    /// Bytes of the other players' coverage grids made so far, and of the
    /// zero grid the players without one read.
    [[nodiscard]] uint64_t coverage_grid_bytes() const noexcept;
    /// Returns Game.player_count, or the live player slots while setup
    /// leaves it zero.
    uint16_t participant_count() const noexcept;
    /// Visits the units of the spatial buckets around a point whose squared
    /// horizontal distance is within a radius.
    ///
    /// @param centre Signed 16.16 centre.
    /// @param radius Radius, signed 16.16.
    /// @param visit Called once per unit found, in bucket order.
    /// @param context Passed to `visit`.
    void for_each_unit_in_radius(
        const sim::ground_orders::Point& centre,
        int32_t radius,
        void (*visit)(void* context, sim::unit_spawn::Slot& slot),
        void* context
    );

    /// Returns spatial-query work counters excluded from saves and simulation digests.
    ///
    /// @return the accumulated work counters
    const SpatialQueryCounters& spatial_query_counters() const noexcept {
        return spatial_query_counters_;
    }

    /// Returns pathing.tadr's searches, or null with the rule off.
    [[nodiscard]] const sim::ground_orders::GroupSearches* group_searches() const noexcept {
        return group_searches_.get();
    }

    /// Returns shot allocation counters excluded from saves and simulation digests.
    ///
    /// @return the shot pool's high-water mark and allocation failures
    const sim::weapon_execution::ProjectilePoolUsage& projectile_usage() const noexcept {
        return state_.projectile_usage;
    }

    /// Returns the original Enhanced Mode allocation, including defeated participants.
    ///
    /// @return player-slot mask fixed before the match starts; 0 in classic mode
    uint16_t unit_player_mask() const noexcept {
        return enhanced_features_.has(data::enhanced_mode::Feature::capacity)
                   ? input_.unit_player_mask
                   : 0;
    }

    /// Runs the viewpoint player's contact scan: its own and radar-sharing
    /// units are seen (every unit for a watcher, and for a slotless viewer
    /// while slotless_full_radar holds), its active radar and sonar units stamp contacts, other
    /// players' active jammers clear them, cloakers near an enemy their owner
    /// sees lose the cloak, and units in its line of sight are radar
    /// contacts. Nothing happens with a single participant.
    void scan_contacts();
    /// Starts or stops keeping one player's radar and sonar picture.
    ///
    /// Starting allocates the pictures on first use, one byte per unit slot
    /// per player, sets each live unit's byte to the bits a new unit of that
    /// player starts with, and sets the scan tick to 0. Keeping again resets
    /// that player's bytes and tick without allocating. Stopping zeroes them.
    /// A player outside 0..9 is noted as a fault and changes nothing.
    ///
    /// @param player Player index 0..9.
    /// @param keep True to keep the picture, false to drop it.
    void keep_player_contacts(uint8_t player, bool keep);
    /// Tells whether a player's radar picture is kept.
    ///
    /// @param player Player index 0..9; another is not kept.
    /// @return True while the picture is kept.
    [[nodiscard]] bool player_contacts_kept(uint8_t player) const noexcept;
    /// Returns a player's radar picture, one byte per unit slot.
    ///
    /// @param player Player index 0..9.
    /// @return The picture, or empty when it is not kept or the index is
    ///     outside 0..9.
    [[nodiscard]] std::span<const uint8_t> player_contact_bits(uint8_t player) const noexcept;
    /// Returns the tick of a player's last picture scan.
    ///
    /// @param player Player index 0..9.
    /// @return That tick, or 0 before the first scan and for an index outside
    ///     0..9.
    [[nodiscard]] uint32_t player_contacts_tick(uint8_t player) const noexcept;
    /// Runs one scan of a kept player's radar picture now.
    ///
    /// The player update calls it when that player's deadline comes due.
    /// Nothing happens when the picture is not kept, or with a single
    /// participant, and the scan tick stays where it was.
    ///
    /// @param player Player index 0..9.
    void scan_player_contacts(uint8_t player);
    /// Rebuilds a player's knowledge once a period has passed since the
    /// last: its sightings and repair pads and, for a computer player, its
    /// own-unit counts and base position; then it rolls one in 30 for its
    /// strategic refresh.
    ///
    /// Only a player with a knowledge record (built with its controller)
    /// takes part.
    ///
    /// @param player Player index 0..9.
    void refresh_player_knowledge(uint8_t player);

    /// Counts the repair pads a damaged aircraft may make for: the pads on
    /// its owner's pad list, which the owner's knowledge refresh rebuilds
    /// every 30 ticks, that are still switched-on air bases and builders
    /// within 0xf00 world units of it.
    ///
    /// @param aircraft The aircraft.
    /// @return The number of pads; none when its owner has no pad list.
    uint32_t repair_pads_in_reach(const oa::Unit& aircraft) const;
    /// Returns one of the pads repair_pads_in_reach counts.
    ///
    /// @param aircraft The aircraft.
    /// @param index Which of them, from 0, in pad list order.
    /// @return The pad, or null when there are not that many.
    oa::Unit* repair_pad_in_reach(const oa::Unit& aircraft, uint32_t index);

    /// Returns a player's sightings (seen, radar and pad lists).
    ///
    /// For a watched player with no controller (watch_player) these are the
    /// watch's own lists, which the simulation never reads.
    ///
    /// @param player Player index 0..9; another throws.
    /// @return The player's sightings.
    const sim::detection::Sightings& sightings(uint8_t player) const;

    /// Starts or stops a watch of one player, as a replay brain beside a
    /// recorded player keeps.
    ///
    /// While a player with no controller is watched, its seat hooks' `play`
    /// runs at its controller point each tick and its return is not read,
    /// and its knowledge refresh files the same sightings a controller's
    /// refresh files into lists of the watch's own. The watch also keeps
    /// the player's sight of its own, under the rules set_watch_rules gave:
    /// each tick before the turn, every live unit the player sees through
    /// (its own, and its allies' under allied vision) is stamped, moved or
    /// taken out with the same stamp routines the match's own sight runs,
    /// into counts and mapped words only the watch holds. The seat_ reads
    /// and the player's radar picture read that sight. None of it is saved,
    /// hashed or shared, nothing in the simulation reads it, and the
    /// watch's refresh draws nothing from the shared stream. Starting
    /// allocates the lists and the grids, fills them as the match's own
    /// start fills its grids under those rules, and stamps the units there
    /// are; stopping frees them. Rules whose tables the match does not hold
    /// (altitude sight without its heights) leave the grids as they were
    /// filled. A player outside 0..9 is noted as a fault and changes
    /// nothing.
    ///
    /// @param player Player index 0..9.
    /// @param keep True to start the watch, false to stop it.
    void watch_player(uint8_t player, bool keep);

    /// Sets the visibility rules each watch started afterwards keeps its
    /// player's sight under: the mapping, line-of-sight and altitude-sight
    /// bits of Game.visibility_flags. A playback passes the recording's own
    /// rules, which its viewer's whole-map view has cleared from the game.
    /// Until this is called a watch takes Game.visibility_flags as they
    /// stand when it starts.
    ///
    /// @param visibility_flags Bits of OA_VISIBILITY_MAPPING,
    ///     OA_VISIBILITY_LINE_OF_SIGHT and OA_VISIBILITY_ALTITUDE_SIGHT; the
    ///     others are ignored.
    void set_watch_rules(uint16_t visibility_flags) noexcept;

    /// Returns the counts of the stamps seeing each sight cell that a brain
    /// seated for a player reads: a watched player's own (watch_player),
    /// otherwise player_coverage's.
    ///
    /// @param player Player index 0..9.
    /// @return The counts, one per sight cell.
    [[nodiscard]] std::span<const uint16_t> seat_coverage(uint8_t player) const;

    /// Returns the mapped words a brain seated for a player reads, one bit
    /// per player in each sight cell: a watched player's own, otherwise the
    /// match's (sight().player_bits).
    ///
    /// @param player Player index 0..9.
    /// @return The words, one per sight cell.
    [[nodiscard]] std::span<const uint16_t> seat_mapped(uint8_t player) const;

    /// Tells whether a brain seated for a player sees a unit: unit_visible
    /// for a player that is not watched, and the same test on the watch's
    /// own sight for a watched one.
    ///
    /// @param player Player index; one outside the table is noted and sees
    ///     nothing.
    /// @param unit Unit slot.
    /// @return True when seen.
    [[nodiscard]] bool seat_sees_unit(uint8_t player, uint16_t unit) const;

    /// Tells whether a brain seated for a player sees a point: point_visible
    /// for a player that is not watched, and the same test on the watch's
    /// own sight for a watched one. Outside line of sight a watched player
    /// reads its own mapped bit, as the player viewed does.
    ///
    /// @param player Player index 0..9.
    /// @param position Signed 16.16 point as bit patterns.
    /// @return True when seen.
    [[nodiscard]] bool
    seat_sees_point(uint8_t player, const std::array<uint32_t, 3>& position) const;

    /// Returns what a brain seated for a player reads to find the cells a
    /// sight stamp would cover, without counting it: the sight grid's size,
    /// the masks and altitude tables, the sea-level height, and the rules
    /// the player's sight keeps, a watched player's own (set_watch_rules)
    /// or otherwise the mapping, line-of-sight and altitude-sight bits of
    /// Game.visibility_flags. Nothing is changed.
    ///
    /// @param player Player index 0..9.
    /// @return The tables; their altitude is null when the match has none.
    [[nodiscard]] sim::visibility_state::SightTables seat_sight_tables(uint8_t player) const;

    /// Tells whether a brain seated for a player has explored the terrain
    /// under a point: player_mapped for a player that is not watched, and
    /// the player's bit in the watch's own mapped words for a watched one.
    ///
    /// @param player Player index 0..9. One outside that has explored
    ///     nothing.
    /// @param position Signed 16.16 point as bit patterns; the sight cell is
    ///     taken as player_mapped takes it.
    /// @return True when that player's mapped bit is set there.
    [[nodiscard]] bool seat_explored(uint8_t player, const std::array<uint32_t, 3>& position) const;

    /// Tells whether a player is watched.
    ///
    /// @param player Player index 0..9; another is not watched.
    /// @return True while watch_player keeps a watch of that player.
    [[nodiscard]] bool player_watched(uint8_t player) const noexcept;

    /// Builds an order from its kind's descriptor and puts it at the head of
    /// the unit's primary queue, or of its secondary queue for a descriptor
    /// whose flags carry the secondary-queue bit (0x04); it inherits the old
    /// head's idle bit (0x40 of the command flags).
    ///
    /// @param unit Unit slot; an order for a slot that holds no unit is
    ///     refused (see order_refused).
    /// @param kind Mission kind; one outside the mission table is noted and
    ///     the order refused.
    /// @param destination Signed 16.16 destination, or nothing.
    /// @param tolerance The order's first parameter.
    /// @param target Unit slot it aims at (the order's target), 0 for none;
    ///     linked as an observer only when the descriptor takes a target.
    /// @return The new order.
    sim::simulation_state::Order& insert_ground_order(
        uint16_t unit,
        uint8_t kind,
        std::optional<sim::ground_orders::Point> destination = std::nullopt,
        int32_t tolerance = 0,
        uint16_t target = 0
    );
    /// Issues the move command (2): Move_Ground or VTOL_Move, or QMove for a
    /// unit without a movement object that can still move.
    ///
    /// Without `queue` the unit's orders are cleared first; idle orders at
    /// the queue head are dropped, and the order follows the queue-tail mark.
    ///
    /// @param unit Unit slot; for one without a movement object that cannot
    ///     move, or a slot that holds no unit, the order is refused (see
    ///     order_refused).
    /// @param destination Signed 16.16 destination.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order&
    issue_ground_move(uint16_t unit, const sim::ground_orders::Point& destination, bool queue);
    /// Tells whether issue_ground_move has an order for the unit: it has a
    /// movement object, or its type can move without one (a factory's
    /// QMove).
    ///
    /// @param unit Unit slot.
    /// @return False as well for an inactive unit.
    bool takes_move_order(uint16_t unit) const;
    /// Issues MobileBuild (VTOL_MobileBuild for an aircraft) of a type at a
    /// site.
    ///
    /// @param unit Builder slot.
    /// @param type Type index to build (the order's first parameter).
    /// @param destination Signed 16.16 site.
    /// @param queue Whether the command was queued (shift held).
    /// @param facing Quarter turns from south the building is placed facing
    ///     (units.build-rotation; set_build_facing); one the type may not
    ///     take builds it facing south.
    /// @return The new order.
    sim::simulation_state::Order& issue_mobile_build(
        uint16_t unit,
        uint16_t type,
        const sim::ground_orders::Point& destination,
        bool queue,
        uint8_t facing = 0
    );
    /// Moves one queued MobileBuild or VTOL_MobileBuild onto another site.
    ///
    /// The order keeps its place in the queue and the type and facing it was
    /// given. The site is snapped to that facing's footprint, as the order's
    /// first approach snaps it. An order that has already spawned its building
    /// is left where it is. When the order is the one the builder is walking
    /// or flying to, that approach starts again at the new site.
    ///
    /// @param unit Builder slot.
    /// @param position Index of the order in the primary queue, head 0.
    /// @param destination Signed 16.16 point the site is taken from; x and z
    ///     are snapped, and y becomes the footprint's height.
    /// @return False, and nothing done, when the unit, the index or the order
    ///     is not a queued build that has not started.
    bool relocate_queued_build(
        uint16_t unit, std::size_t position, const sim::ground_orders::Point& destination
    );
    /// Sends one of the local player's own units with a movement object to a
    /// point ahead of its orders, as orders.build-site-kickout sends a unit
    /// off a site (ui.build-tools' drag with the snap override key): a
    /// builder whose frame is not started walks to its site again after the
    /// move; an order without a point gives way to it; a unit already on the
    /// kickout's move is sent on; any other order stops and is given again
    /// from its start behind the move. The unit's later orders are kept, and
    /// the kickout's table (build_site_kickout_spots) keeps the point.
    ///
    /// @param unit Unit slot.
    /// @param point Signed 16.16 point; its whole x, y and z are the move's.
    /// @return False, and nothing done, for a unit that is not the local
    ///     player's or has no movement object.
    bool send_ahead_of_orders(uint16_t unit, const sim::ground_orders::Point& point);
    /// Issues the patrol command (9): RepairPatrol or VTOL_RepairPatrol for a
    /// type with the repair ability, else Patrol or VTOL_Patrol; QPatrol for a
    /// unit without a movement object.
    ///
    /// @param unit Unit slot.
    /// @param destination Signed 16.16 waypoint.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order&
    issue_patrol(uint16_t unit, const sim::ground_orders::Point& destination, bool queue);
    /// Issues RepairPatrol (VTOL_RepairPatrol for an aircraft).
    ///
    /// @param unit Unit slot.
    /// @param destination Signed 16.16 waypoint.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order&
    issue_repair_patrol(uint16_t unit, const sim::ground_orders::Point& destination, bool queue);
    /// Issues Reclaim (VTOL_Reclaim for an aircraft) of the map feature under
    /// a point.
    ///
    /// @param unit Unit slot.
    /// @param destination Signed 16.16 point over the feature.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order&
    issue_feature_reclaim(uint16_t unit, const sim::ground_orders::Point& destination, bool queue);
    /// Puts BuildWeapon at the head of the unit's queue: stockpile rounds for
    /// a weapon slot.
    ///
    /// @param unit Unit slot.
    /// @param weapon_slot Weapon slot 0..2 (the order's first parameter).
    /// @param count Rounds to build (the order's second parameter).
    /// @return The new order.
    sim::simulation_state::Order&
    issue_build_weapon(uint16_t unit, int32_t weapon_slot, int32_t count);
    /// Issues BuildingBuild at the factory's position.
    ///
    /// @param factory Factory slot.
    /// @param type Type index to build (the order's first parameter).
    /// @param count Units to build (the order's second parameter), at least 1.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order&
    issue_building_build(uint16_t factory, uint16_t type, int32_t count, bool queue);
    /// Counts the queued builds of a type in both of the unit's order lists:
    /// the counts (second parameters) of the orders whose command flags mark
    /// them as builds (bit 0x01) and whose first parameter is the type.
    ///
    /// @param unit Unit slot; one outside the pool is taken as reserved slot 0, which holds no unit.
    /// @param type Type index.
    /// @return The total count.
    int32_t queued_build_count(uint16_t unit, int32_t type) const;
    /// Changes a factory's queued count of a type from its build list
    /// (change_queued_count), as a computer player's factory orders do.
    ///
    /// A type whose unit name holds MAKENUKE or MAKEANTI is a round for the
    /// factory's first weapon to stockpile, and changes the BuildWeapon count;
    /// any other type changes the BuildingBuild count of that type.
    ///
    /// @param factory Factory slot.
    /// @param type Type index.
    /// @param delta Units or rounds to add, or to take away when negative.
    /// @quirk A round is told by its name alone, whatever its type holds, as
    ///        3.1c tells the rounds of its build buttons.
    void queue_factory_build(uint16_t factory, uint16_t type, int32_t delta);
    /// Adds to the count (second parameter) of the unit's queued orders of a
    /// kind for a type (first parameter).
    ///
    /// A positive change goes to the last order of the kind's queue when it
    /// matches, otherwise to a new queued order; a negative one comes off the
    /// latest matching order, and each order it empties is removed.
    ///
    /// @param unit Unit slot.
    /// @param kind Mission kind.
    /// @param type Type index.
    /// @param delta Count to add, or to take away when negative.
    void change_queued_count(uint16_t unit, uint8_t kind, uint16_t type, int32_t delta);
    /// Issues HelpBuild (VTOL_HelpBuild for an aircraft builder) on another
    /// unit's frame.
    ///
    /// @param unit Builder slot.
    /// @param target Frame slot.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order& issue_help_build(uint16_t unit, uint16_t target, bool queue);
    /// Issues RepairUnit (VTOL_RepairUnit for an aircraft builder).
    ///
    /// @param unit Builder slot.
    /// @param target Unit slot to repair.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order& issue_repair(uint16_t unit, uint16_t target, bool queue);
    /// Issues ReclaimUnit (VTOL_ReclaimUnit for an aircraft builder).
    ///
    /// @param unit Builder slot.
    /// @param target Unit slot to reclaim.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order& issue_reclaim(uint16_t unit, uint16_t target, bool queue);
    /// Issues Capture.
    ///
    /// @param unit Capturer slot.
    /// @param target Unit slot to capture.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order& issue_capture(uint16_t unit, uint16_t target, bool queue);
    /// Gives a captured unit to the capturer's owner, as transfer_unit does with
    /// the unit's own state but never keeping its orders.
    ///
    /// Nothing happens when either unit is gone or the capturer has no
    /// owner.
    ///
    /// @param original Captured unit.
    /// @param capturer Capturing unit.
    void capture_unit(sim::unit_spawn::Slot& original, sim::unit_spawn::Slot& capturer);
    /// Hands a live unit to another player, as a capture or a gift of units
    /// does.
    ///
    /// The unit's captured event runs first. A unit simulated here given to
    /// a player another machine simulates loses its selection, is kept from
    /// being selected for 150 ticks, goes to that machine through
    /// multiplayer.unit_transferred, then dies here as captured. A unit
    /// given to a player simulated here is created again for that player,
    /// finished, where it stands and in its occupancy, without the standing
    /// move and fire orders it is created with. The copy takes `carried`
    /// when given (its stockpiles only for slots whose weapon is enabled on
    /// the copy), and the old unit is left for its own machine to kill;
    /// otherwise it takes the old unit's build progress, health, orientation
    /// and, for slots whose weapon is enabled on the copy, stockpiles, and
    /// the old unit dies as captured (lethal damage of the captured kind
    /// with no attacker). The copy then takes the old unit's state flags.
    ///
    /// Under sharing.keep-unit-states the copy also takes the old unit's
    /// standing orders and cloak order: its own for a unit simulated here,
    /// and those `carried` holds for one another machine handed over, whose
    /// state flags it takes as well. Without them, or with a standing order
    /// no player can give, it starts without orders as above. A captured
    /// unit (capture_unit) never keeps them.
    ///
    /// A unit simulated elsewhere given to a player simulated elsewhere is
    /// left alone after its captured event. A hand-over that creates the
    /// copy here, or that leaves the copy to the receiver's machine, is
    /// reported to event_hooks.unit_given while the old unit is still live
    /// and before that unit dies. A transfer that changes nothing is not
    /// reported.
    ///
    /// Nothing happens when the new owner already owns the unit, is outside
    /// the ten players or is not present, or the unit is not live or is
    /// already dying.
    ///
    /// @param unit Unit slot; one outside the pool is taken as reserved slot 0, which holds no unit.
    /// @param new_owner Player index 0..9.
    /// @param carried The state another player's machine handed over with
    ///     the unit, or null to take the unit's own.
    void transfer_unit(uint16_t unit, uint8_t new_owner, const TransferredUnit* carried = nullptr);

    /// Starts a share panel's gift of units (share_gift_unit, end_share_gift).
    void begin_share_gift() noexcept;

    /// Gives one unit through the share panel.
    ///
    /// Under sharing.structure-gift-rate-limit a structure (UnitDef.bm_code 0)
    /// joins the gift being collected, which end_share_gift hands over;
    /// every other unit, and every unit without the rule, goes across at once
    /// (transfer_unit).
    ///
    /// @param unit Unit slot.
    /// @param recipient Player index 0..9.
    void share_gift_unit(uint16_t unit, uint8_t recipient);

    /// Ends a share panel's gift: its structures go across at once while the
    /// structures given within the rule's window, with these, number no more
    /// than its immediate-max; otherwise they all wait the rule's defer-ticks.
    ///
    /// Each structure goes only while it is still the same live, not dying
    /// unit of the player that gave it and the recipient's slot is in use;
    /// those given count towards the window.
    ///
    /// @return what became of the structures; nothing without the rule or
    ///     without a structure in the gift
    structure_gifts::ShareGiftOutcome end_share_gift();

    /// Gives the waiting structure gifts that are due (sharing.structure-gift-rate-limit),
    /// each structure checked as end_share_gift checks it. The match's tick runs it last.
    void give_due_structure_gifts();
    /// Issues Ground_Pickup (VTOL_Pickup for an aircraft).
    ///
    /// @param transport Transport slot.
    /// @param cargo Unit slot to load.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order& issue_load(uint16_t transport, uint16_t cargo, bool queue);
    /// Issues Ground_Unload (VTOL_Unload for an aircraft).
    ///
    /// @param transport Transport slot.
    /// @param destination Signed 16.16 drop point.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order&
    issue_unload(uint16_t transport, const sim::ground_orders::Point& destination, bool queue);
    /// Issues Follow_Ground (VTOL_Follow for an aircraft): guard a unit.
    ///
    /// @param unit Guard slot.
    /// @param target Unit slot to guard.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order.
    sim::simulation_state::Order& issue_guard(uint16_t unit, uint16_t target, bool queue);
    /// Clears every order of both of the unit's queues.
    ///
    /// @param unit Unit slot.
    void stop_orders(uint16_t unit);
    /// Issues the STOP command: a Stop order replaces the unit's orders as an
    /// order given without queueing does.
    ///
    /// @param unit Unit slot.
    /// @return The new order.
    sim::simulation_state::Order& issue_stop(uint16_t unit);

    struct StrategicEnvironment {
        int32_t maximum_wind{};
        float tidal_strength{}, normalized_wind{};
    };

    /// Sets the wind and tidal inputs of the strategic refresh.
    ///
    /// @param value Maximum wind, tidal strength and normalised wind.
    void configure_strategic_environment(StrategicEnvironment value) {
        strategic_environment_ = value;
    }

    /// Returns a player's strategic type table.
    ///
    /// @param player Player index 0..9; another throws.
    /// @return The player's strategic refresh state.
    const sim::combat_state::StrategicRefreshState& strategic_state(uint8_t player) const {
        return strategic_states_.at(player);
    }

    /// Sends a unit after another on its own account: the attack its missions
    /// (standby, patrol, guard) and a hit's reaction start, not a command.
    ///
    /// The attack order the command resolver picks goes to the head of the
    /// orders, ahead of the orders the unit already has; unforced, a unit on
    /// standing move order 1 also queues a move back to where it stands, and
    /// gives up the chase once it strays its manoeuvre leash from there. A
    /// player's or computer player's attack command is issue_attack_command.
    ///
    /// @param source Attacker slot.
    /// @param target Target slot.
    /// @param forced Whether the unit must attack whatever its standing orders;
    ///     unforced it is refused while the standing move or fire order is zero.
    /// @return False when the attack was refused or no attack resolves.
    bool issue_attack(uint16_t source, uint16_t target, bool forced);
    /// Gives a unit the attack command on another unit, as a player's order
    /// or a computer player's squad order gives it.
    ///
    /// The attack command resolves against the target to the unit's attack
    /// mission (Attack_Chase for a ground unit, Suppress for an allied
    /// target), issued as issue_order issues it: unqueued, the order replaces
    /// the unit's orders, so an order under way no longer steers the unit;
    /// queued, it follows the queue-tail mark. The order keeps the target
    /// only when its mission takes one. It carries no leash and no move back,
    /// and a unit holding its fire or its position takes it.
    ///
    /// @param source Attacker slot.
    /// @param target Target slot.
    /// @param queue Whether the command was queued (shift held).
    /// @param point Signed 16.16 map point the command was given at (the
    ///     ground under the pointer), or null for none, as a computer
    ///     player's squad order gives it.
    /// @return False when the source is the target or no attack resolves
    ///     against it.
    bool issue_attack_command(
        uint16_t source, uint16_t target, bool queue, const sim::ground_orders::Point* point
    );

    /// Returns the target of one compatible, Match-owned ground chase.
    ///
    /// Reads the source's sole primary head and its canonical continuation;
    /// ownership describes the Match and source, not the command's issuer
    /// or whether the command was originally queued.
    ///
    /// @param player Expected source owner, 0..9.
    /// @param source Source unit slot.
    /// @return Canonical hostile target slot, or zero for an unsupported head.
    [[nodiscard]] uint16_t owned_attack_target(uint8_t player, uint16_t source) const noexcept;

    /// Flips state flags as the HUD On/Off button does: sets them when none of
    /// the mask is set, else clears them.
    ///
    /// @param unit Unit slot.
    /// @param mask State flag bits.
    void toggle_activation(uint16_t unit, uint8_t mask);
    /// Puts the HUD cloak toggle's Cloak_On or Cloak_Off order at the head of
    /// the primary queue; upkeep then switches the cloak.
    ///
    /// @param unit Unit slot.
    /// @param on True for Cloak_On.
    /// @return The new order.
    sim::simulation_state::Order& issue_cloak(uint16_t unit, bool on);
    /// Puts one of the order panel's state orders (Activate, Deactivate,
    /// Cloak_On, Cloak_Off, Standing_MoveOrder, Standing_FireOrder) at the
    /// head of the primary queue, dropping idle orders there first.
    ///
    /// @param unit Unit slot; an order for a slot that holds no unit is
    ///     refused (see order_refused).
    /// @param kind Mission kind; one outside the mission table is noted and
    ///     the order refused.
    /// @param value The order's first parameter, the new standing order.
    /// @return The new order.
    sim::simulation_state::Order& issue_state_order(uint16_t unit, uint8_t kind, int32_t value);
    /// Handles Ctrl+D and the SELFD button: cancels the SelfDestruct orders of
    /// the units that have one or, when none has, gives each unit one.
    ///
    /// @param units Selected unit slots.
    void toggle_self_destruct(std::span<const uint16_t> units);
    /// Returns the count a unit's SelfDestruct order last spoke.
    ///
    /// @param unit Unit slot.
    /// @return The count, the type's full countdown before counting starts,
    ///     or 0 when the unit has no SelfDestruct order or it is detonating.
    uint16_t self_destruct_remaining(uint16_t unit) const;
    // No player behind a site test: the simulation's own placement checks.
    static constexpr uint8_t no_placing_player = 0xff;
    /// Tests a building's yard map (type bm_code 0) against the plots under
    /// a site.
    ///
    /// Yard cells with bit 3 bound the slope (highest less lowest plot
    /// extreme) and the water depths and set the height to their lowest
    /// plot; without any the building floats at sea level less its
    /// waterline, wrapped to a byte. Submerged cells must not rise above that
    /// height. A placing player (the build ghost) must have the footprint
    /// centre, at the corner cell's terrain height, mapped, and units and
    /// claimed plots only refuse the site where that player has line of
    /// sight. Metal under the yard plays no part: a metal extractor is
    /// accepted on bare ground as on a deposit. Under the rule
    /// orders.build-site-kickout place-over-own-units, the placing player's
    /// own units that have a movement object do not refuse it either.
    ///
    /// @param type Type index; 0 or one past the table is refused.
    /// @param cell_x Site's top-left cell x.
    /// @param cell_z Site's top-left cell z.
    /// @param skip_unit Unit slot whose own occupancy does not refuse the
    ///     site, 0 for none.
    /// @param placing_player Player placing the building, or
    ///     no_placing_player for the simulation's own checks.
    /// @param options The building's facing, whose yard and footprint
    ///     (width and depth swapped facing east or west) are tested, the
    ///     player whose own mobile units do not refuse the site, whose
    ///     explored ground counts, and whether a brain's view of it does
    ///     (seat_view).
    /// @return The height the building would stand at, or nothing when the
    ///     site is refused.
    std::optional<uint8_t> building_site(
        uint16_t type,
        int32_t cell_x,
        int32_t cell_z,
        uint16_t skip_unit,
        uint8_t placing_player = no_placing_player,
        const BuildSiteOptions& options = BuildSiteOptions{}
    ) const;

    /// Tests a building site (building_site) without the placing player.
    ///
    /// @param type Type index.
    /// @param cell_x Site's top-left cell x.
    /// @param cell_z Site's top-left cell z.
    /// @param skip_unit Unit slot whose own occupancy does not refuse the
    ///     site, 0 for none.
    /// @param options The building's facing and the player whose own mobile
    ///     units do not refuse the site.
    /// @return True when the site is accepted.
    bool building_site_clear(
        uint16_t type,
        int32_t cell_x,
        int32_t cell_z,
        uint16_t skip_unit,
        const BuildSiteOptions& options = BuildSiteOptions{}
    ) const {
        return building_site(type, cell_x, cell_z, skip_unit, no_placing_player, options)
            .has_value();
    }

    /// Returns the height a building's yard would stand at on a site, tested
    /// or not.
    ///
    /// @param type Type index; 0 or one past the table gives 0.
    /// @param cell_x Site's top-left cell x.
    /// @param cell_z Site's top-left cell z.
    /// @param facing Quarter turns from south the building faces; one the
    ///     type may not take is south.
    /// @return Height in whole units.
    uint8_t
    footprint_height(uint16_t type, int32_t cell_x, int32_t cell_z, uint8_t facing = 0) const;

    /// Places a building created finished where 3.1c places one, as a
    /// mission's units and the unit-name cheat place theirs: the point snaps
    /// to the footprint's grid (snap_build_position) and stands at the height
    /// its yard takes there (footprint_height), so a shipyard on water stands
    /// its waterline below the sea. Any other type keeps the point; its
    /// creation fits its height.
    ///
    /// @param type Type index; 0 or one past the table keeps the point.
    /// @param[in,out] position Signed 16.16 point.
    void snap_to_build_grid(uint16_t type, FixedVec3& position) const;

    /// Returns the facing a building of a type may be placed in
    /// (units.build-rotation).
    ///
    /// A type may face a direction its build facings (UnitTypeRules
    /// build_facings) list when the rule is on and it is a building
    /// (bmcode 0) with a yard as large as its footprint, at most 32 cells
    /// wide and deep.
    ///
    /// @param type Type index.
    /// @param facing Quarter turns from south asked for; only its low two
    ///     bits count.
    /// @return The facing, or south (0) for one the type may not take.
    [[nodiscard]] uint8_t build_facing(uint16_t type, uint8_t facing) const noexcept;

    /// Returns every facing a building of a type may be placed in
    /// (build_facing), as the build cursor offers them.
    ///
    /// @param type Type index.
    /// @return data::match_rules::build_facing bits; south always, and
    ///     south alone without units.build-rotation.
    [[nodiscard]] uint8_t build_facings(uint16_t type) const noexcept;

    /// Returns the facing a building's heading gives it: the quarter of a
    /// turn holding the heading plus 0xA000, which the type may take
    /// (build_facing).
    ///
    /// @param type Type index.
    /// @param heading Heading in 65536ths of a turn (Unit.heading, or a
    ///     wreck's or a saved unit's).
    /// @return The facing, or south (0).
    [[nodiscard]] uint8_t build_facing_of_heading(uint16_t type, uint16_t heading) const noexcept;

    /// Returns the facing a unit stands in: the one its heading gives it
    /// (build_facing_of_heading), when its own footprint is the facing's;
    /// otherwise south.
    ///
    /// @param unit The unit.
    /// @return The facing, 0 to 3.
    [[nodiscard]] uint8_t unit_build_facing(const oa::Unit& unit) const noexcept;

    /// Returns the yard of a type turned to a facing.
    ///
    /// @param type Type index.
    /// @param facing Quarter turns from south; one the type may not take is
    ///     south.
    /// @return The yard cells, row by row, the rows as long as the turned
    ///     footprint is wide; empty for a type without a yard.
    [[nodiscard]] std::span<const uint8_t> build_yard(uint16_t type, uint8_t facing) const noexcept;

    /// Sets the facing the building a construction order builds is placed in
    /// (units.build-rotation); the order's site test, height and the new
    /// frame use it. A facing the type may not take builds it facing south.
    ///
    /// @param order An order the match owns; another is noted and ignored.
    /// @param facing Quarter turns from south.
    void set_build_facing(sim::simulation_state::Order& order, uint8_t facing);
    /// Tests whether a type fits a site: a building goes through
    /// building_site; a mobile unit on occupancy layer 1 walks its footprint
    /// for blocking features, ground units, water depths and slopes.
    ///
    /// @param type Type index.
    /// @param cell_x Footprint's top-left cell x.
    /// @param cell_z Footprint's top-left cell z.
    /// @param skip_unit Unit slot whose own occupancy does not block, 0 for
    ///     none.
    /// @param occupancy_kind Occupancy layer of a mobile unit: 1 walks the
    ///     footprint, any other passes.
    /// @param facing Quarter turns from south a building faces (building_site).
    /// @return True when the site is clear; for type 0, a type past the table
    ///     or a footprint past the map edge, true only for occupancy kind 2.
    bool site_clear_for(
        uint16_t type,
        int32_t cell_x,
        int32_t cell_z,
        uint16_t skip_unit,
        uint8_t occupancy_kind,
        uint8_t facing = 0
    ) const;
    /// Tells whether a unit's weapon slot can reach another unit: sea and
    /// air gates, ballistic feasibility, then the squared horizontal range.
    ///
    /// @param source Attacker slot.
    /// @param target Target slot.
    /// @param weapon Weapon slot 0..2; one without a definition is noted and
    ///     never reaches.
    /// @return True when in reach; false when either unit has no type or
    ///     owner.
    bool weapon_can_reach(uint16_t source, uint16_t target, uint8_t weapon);
    /// Returns the weapon record a new unit of a type carries in one of its
    /// slots: the type's weapon name bound in the match's weapon registry,
    /// as a spawn binds it, read from the world's weapon table. A name the
    /// registry does not hold binds record zero, as it does for a unit.
    ///
    /// @param type Unit type index.
    /// @param weapon Weapon slot 0..2.
    /// @return The record, or null when the type names no weapon in that
    ///     slot, has no definition, or the type or slot is out of range.
    [[nodiscard]] const oa::WeaponDef* type_weapon_record(uint16_t type, uint8_t weapon) const;
    /// Tests the reach of a unit type at a point without placing a unit.
    ///
    /// @param def Unit type.
    /// @param weapon Record from type_weapon_record.
    /// @param from Unit position in 16.16.
    /// @param to Target point in 16.16.
    /// @return Whether the point is in reach under the match rules.
    [[nodiscard]] bool type_reaches(
        const oa::UnitDef& def,
        const oa::WeaponDef& weapon,
        const std::array<uint32_t, 3>& from,
        const std::array<uint32_t, 3>& to
    ) const;
    /// Finds a unit type's farthest reach between two heights.
    ///
    /// @param def Unit type.
    /// @param weapon Record from type_weapon_record.
    /// @param from_height Unit height in whole world units.
    /// @param to_height Target height in whole world units.
    /// @param[out] tests Number of reach tests to charge to the caller.
    /// @return The farthest distance in world units, or a negative value if none.
    [[nodiscard]] int32_t type_reach(
        const oa::UnitDef& def,
        const oa::WeaponDef& weapon,
        int32_t from_height,
        int32_t to_height,
        uint32_t& tests
    ) const;
    /// Returns a unit's own pick for its orders: the implicit slot-0 search,
    /// and only while it fires at will.
    ///
    /// @param unit Unit searching.
    /// @return The target, or null when none or not firing at will.
    sim::simulation_state::Unit* find_automatic_target(sim::simulation_state::Unit& unit);
    /// Gives a unit the attack command (3) on a ground point, as a player's
    /// attack order on open ground or a forced attack gives it.
    ///
    /// The command resolver picks the mission with no target unit: Suppress
    /// for an armed unit that does not fly, AirStrike for an aircraft whose
    /// first weapon is dropped, AirToGround for any other armed aircraft
    /// (gunships among them), Attack_Kamikaze for an unarmed kamikaze type,
    /// and none for a unit whose first weapon only reaches aircraft or that
    /// cannot attack. The order is issued as issue_order issues it, with the
    /// point and no target.
    ///
    /// @param unit Unit slot.
    /// @param destination Signed 16.16 point.
    /// @param queue Whether the command was queued (shift held).
    /// @return The new order, or null when no mission resolves.
    sim::simulation_state::Order*
    issue_attack_ground(uint16_t unit, const sim::ground_orders::Point& destination, bool queue);
    /// Issues the special attack command (4): AttackSpecial with the third
    /// weapon slot, which turns into Attack_Chase or Suppress when it runs.
    ///
    /// @param unit Unit slot.
    /// @param destination Signed 16.16 point.
    /// @param queue Whether the command was queued (shift held).
    /// @param target Target slot, 0 for none.
    /// @return The new order.
    sim::simulation_state::Order& issue_attack_special(
        uint16_t unit, const sim::ground_orders::Point& destination, bool queue, uint16_t target = 0
    );
    /// Reclassifies a rectangle in every class's movement map.
    ///
    /// Plot edits made outside the match's own feature and occupancy calls
    /// must pass it on.
    ///
    /// @param cell Top-left cell (x, z).
    /// @param footprint Size in cells (x, z).
    void refresh_movement_maps(std::array<int16_t, 2> cell, std::array<int16_t, 2> footprint);
    /// Applies one health event to a live unit that is not dying: healing,
    /// or the damage countdown, the unit's reaction, the last-attacker
    /// record, then paralysis or the health loss with the HitByWeapon and
    /// TakeDamage scripts.
    ///
    /// A unit simulated here that drops below 1 health is marked dying; one
    /// simulated elsewhere stops at 0.
    ///
    /// @param target Unit hit.
    /// @param source Attacker, or null for none.
    /// @param amount Damage in health points (or healing for kind 10).
    /// @param kind 1 weapon, 2 paralyze, 10 healing, 11 not shared, or a
    ///     DeathKind.
    /// @param direction Hit direction in 256ths of a turn.
    void apply_damage_event(
        sim::unit_spawn::Slot& target,
        sim::unit_spawn::Slot* source,
        int16_t amount,
        uint8_t kind,
        uint8_t direction
    );
    /// Records one death: kill and loss counters, commander tallies, the
    /// killer's veteran level, the kills board and the reclaim metal credit.
    ///
    /// @param slot Dying unit.
    /// @param death How it died.
    /// @param killer Unit that killed it, or null.
    void record_death_statistics(
        sim::unit_spawn::Slot& slot, DeathKind death, sim::unit_spawn::Slot* killer
    );
    /// Tears a dead unit down under the death kind its record holds, with no
    /// explosion and no wreck.
    ///
    /// @param slot Dying unit.
    void teardown_dead_unit(sim::unit_spawn::Slot& slot);
    /// Runs the commander rule's sweep for one player
    /// (TickHost::destroy_player_units).
    ///
    /// @param owner Player index 0..9.
    void destroy_player_units(uint8_t owner);

    // Combat observer for the music mood: a non-healing hit with an attacker
    // and a kill-statistics death, by owner and killer player index.
    struct CombatActivityHook {
        void* context{};
        /// Reports a non-healing hit with an attacker.
        ///
        /// @param context The hook's context.
        /// @param attacker_player Attacker's owner.
        /// @param target_player Target's owner.
        void (*hit)(void* context, uint8_t attacker_player, uint8_t target_player){};
        /// Reports a death that counts in the kill statistics.
        ///
        /// @param context The hook's context.
        /// @param killer_player The killer's owner (10 for none).
        void (*kill)(void* context, uint8_t killer_player){};
    };

    CombatActivityHook combat_activity{};

    // Kills board notices from the kill handler: the killer took the top row
    // (announced in chat with its board score), and the highlight of the
    // killer's kills and the victim's losses while the board is pinned
    // open.
    struct KillBoardHook {
        void* context{};
        /// Announces that a player took the top row of the kills board.
        ///
        /// @param context The hook's context.
        /// @param player The killer's owner.
        /// @param score Its board score.
        void (*took_lead)(void* context, uint8_t player, int16_t score){};
        /// Highlights the killer's kills and the victim's losses on the
        /// pinned board.
        ///
        /// @param context The hook's context.
        /// @param killer The killer's owner.
        /// @param victim The victim's owner.
        void (*flash)(void* context, uint8_t killer, uint8_t victim){};
    };

    KillBoardHook kill_board{};

    // A player's unit count reached zero in the kill handler: the host posts
    // a multiplayer game's departure notice or a skirmish's elimination
    // notice for the player.
    struct LastUnitHook {
        void* context{};
        /// Reports that a player's unit count reached zero.
        ///
        /// @param context The hook's context.
        /// @param player Player index 0..9.
        void (*lost)(void* context, uint8_t player){};
    };

    LastUnitHook last_unit{};

    // Viewpoint effects of the deathmatch commander respawn once the new
    // commander holds its resources and the sight grids are rebuilt: the
    // viewer's remembered terrain may be gone, and the view centres on and
    // selects the side's commander.
    struct RespawnHook {
        void* context{};
        /// Reports that the sight grids were rebuilt.
        ///
        /// @param context The hook's context.
        void (*sight_rebuilt)(void* context){};
        /// Centres the view on and selects the side's commander.
        ///
        /// @param context The hook's context.
        void (*select_commander)(void* context){};
    };

    RespawnHook respawn{};

    // What the view says once the local player's defeat made it a watcher:
    // asks whether to go on watching, or, while computer players this
    // machine hosts still play and a human is left, tells it why it must
    // watch.
    // host_watching: the host's defeat keeps it watching so the game goes on
    // (network.host-stays-as-watcher).
    enum class WatchNotice : uint8_t { continue_prompt, hosting_computers, none, host_watching };

    struct WatchHook {
        void* context{};
        /// Reports that the local player now watches.
        ///
        /// @param context The hook's context.
        /// @param notice What the view should say.
        void (*became_watcher)(void* context, WatchNotice notice){};
    };

    WatchHook watch{};
    /// Applies the player's answer to the continue-watching prompt: the
    /// pending win is dropped, and either the other players are told the
    /// setup blocks again or the game ends in defeat.
    ///
    /// @param keep True to go on watching.
    void choose_continue_watching(bool keep);

    // The observer pulse (every 90 ticks while BigBrother runs): shift held
    // pauses it, and the order panel rebuilds when it drops the selection.
    // Without shift_down the key counts as held.
    struct ObserverHook {
        void* context{};
        /// Tells whether shift is held.
        ///
        /// @param context The hook's context.
        /// @return True while shift is held.
        bool (*shift_down)(void* context){};
        /// Rebuilds the order panel after the pulse dropped the selection.
        ///
        /// @param context The hook's context.
        void (*selection_cleared)(void* context){};
    };

    ObserverHook observer{};

    /// The primary event table, which one owner may replace or clear at any
    /// time. Read-only reports of units created, finished, damaged and dying
    /// and of shots placed and detonating, for units simulated here and those
    /// a recording or another machine settles alike; each null entry reports
    /// nothing, and setting the table changes nothing the match computes.
    /// Listeners are kept apart (add_event_listener) and are not affected.
    EventHooks event_hooks{};

    /// Read-only notice of each order a seat gives a unit. A null order_given
    /// reports nothing, and setting the hook changes nothing the match
    /// computes. The listener must not give orders.
    OrderHooks order_hooks{};

    /// Called around each computer seat's turn when `bound` is set. A null
    /// `bound` changes nothing the match computes. The listener must not
    /// give orders.
    SeatTurnWatch seat_turn_watch{};

    /// Appends a listener, heard after the primary table and after every
    /// listener added before it.
    ///
    /// The table is copied. The caller keeps its own.
    ///
    /// @param hooks the listener's table
    /// @return the new id, or 0 when the match already holds max_event_listeners
    [[nodiscard]] EventListenerId add_event_listener(const EventHooks& hooks) noexcept;

    /// Removes the listener with this id and closes the gap, keeping the
    /// others in the order they were added.
    ///
    /// @param id the listener's id
    /// @return false for 0 or an id that is not in the list
    bool remove_event_listener(EventListenerId id) noexcept;

    /// Returns how many listeners the match holds.
    ///
    /// @return the count, at most max_event_listeners
    [[nodiscard]] std::size_t event_listener_count() const noexcept;

  private:

    /// Fills a notice for an order a seat gave. A missing record fills nothing.
    ///
    /// @param order The order.
    /// @param queued Whether the command was queued (shift held).
    /// @param known_name Short log name, or null to take it from the kind.
    /// @param[out] notice The notice, replaced when the order can be described.
    /// @return False when the match does not own the order.
    [[nodiscard]] bool fill_issued_order(
        const sim::simulation_state::Order& order,
        bool queued,
        const char* known_name,
        IssuedOrder& notice
    ) const noexcept;

    /// Reports an order a seat gave, when order_hooks.order_given is set.
    ///
    /// A null hook returns without reading the order. A refused order is not
    /// reported. The hook is read-only: this call does not change the match,
    /// and a hook that throws is ignored.
    ///
    /// @param order The order just placed on the unit's queue.
    /// @param queued Whether the command was queued (shift held).
    /// @param known_name Short log name, or null to take it from the kind.
    void report_given_order(
        sim::simulation_state::Order& order, bool queued, const char* known_name
    ) noexcept;

    /// Reports on or off after a seat flips a unit's activation. The flip
    /// queues no order. A null hook returns without reading the unit.
    ///
    /// @param unit Unit slot.
    /// @param turned_on True when the flip turned the masked state on.
    void report_activation(uint16_t unit, bool turned_on) noexcept;

    /// One listener and the id it was given. Entries at and after
    /// event_listener_count_ are empty.
    struct EventListener {
        EventListenerId id{}; ///< 0 in an empty entry
        EventHooks hooks{};
    };

    std::array<EventListener, max_event_listeners> event_listeners_{};
    std::size_t event_listener_count_{};        ///< listeners held, in added order
    EventListenerId next_event_listener_id_{1}; ///< next id to hand out; 0 is never an id

    /// Tells whether the primary table or any listener reports this event.
    ///
    /// @tparam Member the EventHooks function pointer to look at
    /// @return true when that member is set
    template <auto Member>
    [[nodiscard]] bool event_wanted() const noexcept {
        if (event_hooks.*Member != nullptr)
            return true;
        for (std::size_t listener_index = 0; listener_index < event_listener_count_;
             ++listener_index)
            if (event_listeners_[listener_index].hooks.*Member != nullptr)
                return true;
        return false;
    }

    /// Reports one event to the primary table, then to each listener in the
    /// order it was added, skipping a null member. Each table is called with
    /// its own context first.
    ///
    /// @tparam Member the EventHooks function pointer to call
    /// @tparam Args argument types, after the context
    /// @param args the event's arguments, after the context
    template <auto Member, class... Args>
    void emit_event(const Args&... args) const {
        if (event_hooks.*Member != nullptr)
            (event_hooks.*Member)(event_hooks.context, args...);
        for (std::size_t listener_index = 0; listener_index < event_listener_count_;
             ++listener_index) {
            const EventHooks& listener_hooks = event_listeners_[listener_index].hooks;
            if (listener_hooks.*Member != nullptr)
                (listener_hooks.*Member)(listener_hooks.context, args...);
        }
    }

  public:

    // The order panel closed back to its root page, even while a modal state
    // holds it, as a commander's death under the commander rule does before
    // its player's units self-destruct.
    struct OrderPanelHook {
        void* context{};
        /// Closes the order panel back to its root page.
        ///
        /// @param context The hook's context.
        void (*close)(void* context){};
    };

    OrderPanelHook order_panel{};

    // How a clip play_sound_at lets through is heard. With 3D sound on it is
    // placed relative to the middle of the view, x to the right and z up the
    // screen in pixels, within a distance range; otherwise it is unplaced, at
    // the near volume inside the view and the far volume outside it.
    struct PointSound {
        FixedVec3 at{};
        int32_t volume{}; // hundredths of a decibel
        bool placed{};
        int32_t x{};
        int32_t y{};
        int32_t z{};
        float min_distance{};
        float max_distance{};
    };

    static constexpr int32_t point_sound_volume_near = -585;
    static constexpr int32_t point_sound_volume_far = -1585;

    // Playback of a named clip that play_sound_at let through; the volume,
    // sound-option and device gates are the hook's. spatial reads the sound
    // system's 3D switch.
    struct PointSoundHook {
        void* context{};
        /// Tells whether 3D sound is on.
        ///
        /// @param context The hook's context.
        /// @return True when clips are placed.
        bool (*spatial)(void* context){};
        /// Plays a clip.
        ///
        /// @param context The hook's context.
        /// @param name Clip name.
        /// @param sound Volume and placement.
        void (*play)(void* context, const char* name, const PointSound& sound){};
    };

    PointSoundHook point_sound{};

    /// Plays a named clip at a point on the map the viewpoint player sees:
    /// a weapon's soundstart at its muzzle, burst shot or meteor start, a
    /// detonation's soundhit or soundwater, or the file of a sound-table
    /// entry play_named_sound_at looked up.
    ///
    /// Nothing plays for an empty name, without a point_sound.play hook, off
    /// the map or out of the viewpoint player's sight.
    ///
    /// @param name Clip name.
    /// @param at Signed 16.16 map point.
    void play_sound_at(const char* name, const FixedVec3& at);

    /// Plays the sound-table entry registered under a name at a point
    /// through play_sound_at; a name the table lacks plays nothing.
    ///
    /// A feature catching fire plays "treeburn".
    ///
    /// @param name Sound-table entry name.
    /// @param at Signed 16.16 map point.
    void play_named_sound_at(const char* name, const FixedVec3& at);

    // The session's meteor storm, stepped every tick after the wind is
    // rescheduled; the storm state lives with the session.
    struct MeteorHook {
        void* context{};
        /// Steps the meteor storm one tick.
        ///
        /// @param context The hook's context.
        void (*step)(void* context){};
    };

    MeteorHook meteor{};

    // Frame-time profile marks where the game loop samples the clock: the
    // time since the last mark goes to the OA_PROFILE_* category that just
    // ended.
    struct ProfileHook {
        void* context{};
        /// Charges the time since the last mark to a category.
        ///
        /// @param context The hook's context.
        /// @param category OA_PROFILE_* category that just ended.
        void (*mark)(void* context, int32_t category){};
    };

    ProfileHook profile{};

    /// Marks the end of a profile category through the profile hook.
    ///
    /// @param category OA_PROFILE_* category that just ended.
    void mark_profile(int32_t category) const {
        if (profile.mark != nullptr)
            profile.mark(profile.context, category);
    }

    /// Launches a meteor falling from a point at a velocity; the weapon's
    /// soundstart plays there.
    ///
    /// @param weapon Weapon reference of the meteor.
    /// @param position Signed 16.16 start.
    /// @param velocity Signed 16.16 velocity per tick.
    /// @param share Whether to share it through multiplayer.shot_fired.
    /// @return False when the projectile pool is full.
    bool launch_meteor(
        oa_ref32 weapon, const FixedVec3& position, const FixedVec3& velocity, bool share
    );

    // Named sounds of the sound table played unplaced: "Victory Condition"
    // when a campaign victory condition is first met. file gives the
    // configured file of the entry registered under a name, or null when
    // none is.
    struct NamedSoundHook {
        void* context{};
        /// Plays a sound-table entry unplaced.
        ///
        /// @param context The hook's context.
        /// @param name Entry name.
        void (*play)(void* context, const char* name){};
        /// Returns the configured file of a sound-table entry.
        ///
        /// @param context The hook's context.
        /// @param name Entry name.
        /// @return The file name, or null when no entry has the name.
        const char* (*file)(void* context, const char* name){};
    };

    NamedSoundHook named_sound{};

    /// Leaves the game without victory or defeat (sim::scenario::disable), as the
    /// console Kill command and an empty mission schema do.
    void disable_scenario() noexcept;

    /// Returns the feature runtime's host over this match's canonical plots:
    /// the shared and LCG streams, the frames of the feature sequences, the
    /// map listeners (once the match plots carry the changed footprint), the
    /// smoke of vents and fires, play_sound_at, the burn weapon's blast and
    /// the reclaim credit; weapon hits on features and feature changes go to
    /// the multiplayer hooks' feature entries.
    [[nodiscard]] sim::feature_runtime::FeatureHost feature_host() noexcept;
    /// Finishes a unit's reclaim of the feature under a point: the unit is
    /// credited and the feature plays its reclamate sequence.
    ///
    /// @param unit Reclaiming unit.
    /// @param point Signed 16.16 map point.
    /// @return False when there is nothing to reclaim there.
    bool reclaim_feature(oa::Unit& unit, const FixedVec3& point);
    /// Places a feature the savegame's Features section restores, for no
    /// player, across its footprint (sim::feature_runtime::place_feature).
    ///
    /// An object feature takes its saved position and orientation; without
    /// them it stands at its footprint centre, unturned. A type the table does
    /// not hold, or a footprint that does not fit, places nothing.
    ///
    /// @param plot the origin plot within state().plots, as a
    ///     data::persist::SaveContext over those plots hands it
    /// @param def_index FeatureDef index
    /// @param position signed 16.16 X, Y and Z, each 32-bit little-endian;
    ///     null for none
    /// @param orientation three 16-bit little-endian angles; null for none
    /// @quirk A match resuming a save hides the plots under the map's edges
    ///     before the save's features are placed, so a saved feature whose
    ///     footprint reaches one of them is not restored.
    void place_saved_feature(
        uint8_t* plot, uint16_t def_index, const uint8_t* position, const uint8_t* orientation
    );
    /// Sets a restored feature burning as a fire started here, which spreads
    /// (sim::feature_runtime::ignite_feature).
    ///
    /// @param cell_x feature origin column
    /// @param cell_z feature origin row
    void ignite_saved_feature(int32_t cell_x, int32_t cell_z);
    /// Starts a restored feature's die or reclamate sequence
    /// (sim::feature_runtime::start_feature_sequence).
    ///
    /// @param cell_x feature cell column
    /// @param cell_z feature cell row
    /// @param kind 0 for the die sequence, 1 for the reclamate sequence
    void restart_saved_feature_sequence(int32_t cell_x, int32_t cell_z, int32_t kind);
    /// Replaces the match's FeatureDef table with a copy of `defs`.
    ///
    /// The savegame's Features section loads the types it names that the table
    /// lacks, and the link pass their remnants; each lands after the entries
    /// already there, so every placed feature keeps its index.
    ///
    /// @param defs the extended table, starting with the current entries
    /// @param height_high OfflineInputs::feature_height_high of the entries; empty for none
    void adopt_feature_defs(
        std::span<const oa::FeatureDef> defs, std::span<const uint8_t> height_high = {}
    );
    /// Copies the entries' OfflineInputs::feature_height_high for the match to keep.
    ///
    /// @param count entries of the feature table
    /// @param height_high the caller's; entries past its end get 0
    void keep_feature_heights(std::size_t count, std::span<const uint8_t> height_high);

    /// Rebuilds the sight grids from the visibility rules and the live units.
    ///
    /// Each active player's coverage is cleared under line of sight and seen
    /// once everywhere without it; then every live unit stamps its sight
    /// again, the fog edge mask goes stale and the mapped radar is marked
    /// for rebuilding. The mapped image and the blips are redrawn when the
    /// radar is next drawn.
    ///
    /// @param refill_mapped Also refills every mapped word: cleared under
    ///     the mapping rule, every player's bit without it.
    void reset_sight_buffers(bool refill_mapped);

    /// Returns the feature word covering a point, following a continuation
    /// cell to its origin.
    ///
    /// @param point Signed 16.16 map point.
    /// @param[out] origin_x The found feature's origin cell x, when given.
    /// @param[out] origin_z The found feature's origin cell z, when given.
    /// @return The FeatureDef index, or sim::spatial_state::no_feature.
    [[nodiscard]] uint16_t feature_word_under(
        const sim::ground_orders::Point& point,
        int16_t* origin_x = nullptr,
        int16_t* origin_z = nullptr
    ) const;

    /// Tells whether a unit can stay selected
    /// (sim::simulation_state::unit_selectable).
    ///
    /// @param unit Unit slot.
    /// @return True when it may stay selected.
    bool selectable(uint16_t unit) const;
    /// Drops a selected unit from the selection when it may no longer stay
    /// selected, clearing the order panel's unit and flagging it for a
    /// redraw.
    ///
    /// @param unit Unit slot.
    void finalize_attachment(uint16_t unit);
    /// Carries a unit on another at a piece, or detaches it.
    ///
    /// Nothing happens unless the child is live, not a building and carries
    /// nothing itself, and a parent is live and not carried itself. When the
    /// link passes these checks, multiplayer.carry_link_changed shares it
    /// before it applies. A detached unit rejoins its bucket chain; a
    /// carried one leaves it. A child simulated here that is not on an air
    /// base gets BeCarried.
    ///
    /// @param child Unit slot to carry.
    /// @param parent Carrier slot, 0 to detach.
    /// @param piece COB piece of the carrier, -1 for none.
    /// @param mode Movement layer the child's movement object takes.
    void set_carry_link(uint16_t child, uint16_t parent, int8_t piece, uint8_t mode);
    /// Carries a unit on another at a piece, or detaches it, as a link
    /// another player's machine shared: set_carry_link's checks and effects
    /// without multiplayer.carry_link_changed.
    ///
    /// @param child Unit slot to carry.
    /// @param parent Carrier slot, 0 to detach.
    /// @param piece COB piece of the carrier, -1 for none.
    /// @param mode Movement layer the child's movement object takes.
    void apply_carry_link(uint16_t child, uint16_t parent, int8_t piece, uint8_t mode);
    /// Runs COB ATTACH-UNIT for a carrier: carries a live unit that is free
    /// or already its own at a piece in a movement layer.
    ///
    /// @param carrier Carrier slot running the script.
    /// @param target Unit id to carry; 0 or an empty slot is ignored.
    /// @param piece COB piece of the carrier.
    /// @param mode Movement layer the carried unit takes.
    void script_attach_unit(uint16_t carrier, int32_t target, int32_t piece, int32_t mode);
    /// Runs COB DROP-UNIT for a carrier: sets a live unit it carries down
    /// where it hangs when its footprint fits there.
    ///
    /// @param carrier Carrier slot running the script.
    /// @param target Unit id to drop; 0 or an empty slot is ignored.
    void script_drop_unit(uint16_t carrier, int32_t target);

    struct SelectionState {
        uint16_t panel_unit_id{};
        uint8_t frame_flags{};
    };

    /// Returns the order panel's unit and its redraw flags.
    SelectionState& selection() noexcept { return selection_; }

    struct WindState {
        bool changed{};
        uint16_t direction{};
        uint32_t speed{};
    };

    /// Returns the current wind as wind generators read it.
    WindState& wind() noexcept { return wind_; }

    /// Returns the wind's whole state: its strength now and the map's least
    /// and most strengths, which the game record does not keep.
    [[nodiscard]] const sim::world_environment::WindState& environment_wind() const noexcept {
        return environment_wind_;
    }

    /// Returns the map header's Gravity, as the scenario stored it.
    ///
    /// Zero means the map set none. Shells then use the engine's usual gravity.
    ///
    /// @return the header integer, in the map's own units
    [[nodiscard]] int32_t scenario_gravity() const noexcept { return scenario_gravity_; }

    /// Returns the map header's lavaworld flag, as the scenario stored it.
    ///
    /// @return the header integer, zero when the map is not a lava map
    [[nodiscard]] int32_t lava_world() const noexcept { return lava_world_; }

    /// Returns the spatial state: plots, buckets and unit projections.
    sim::spatial_state::World& spatial() noexcept { return spatial_; }

    /// Returns the spatial state: plots, buckets and unit projections.
    const sim::spatial_state::World& spatial() const noexcept { return spatial_; }

    /// Takes the metal of every canonical plot, as a saved game's Metal
    /// section restored it, into the metal a new extractor's rate reads.
    void adopt_plot_metal();

    /// Returns the integer terrain height at a map position.
    ///
    /// @param x Signed 16.16 map x as a bit pattern.
    /// @param z Signed 16.16 map z as a bit pattern.
    /// @return Terrain height in whole units.
    int32_t map_height(uint32_t x, uint32_t z) { return sample_terrain_height(x, z); }

    /// Refreshes and returns a unit's spatial projection.
    ///
    /// @param slot Unit to project.
    /// @return The unit's projection.
    sim::spatial_state::Unit& project_spatial_slot(sim::unit_spawn::Slot& slot) {
        return project_spatial(slot);
    }

    /// Runs a player's controller tick: a computer seat with hooks calls them
    /// and runs the built-in order tick only when they did not play; the
    /// weapon sweep then runs with the computer flag.
    ///
    /// @param player Player index 0..9.
    void run_player_controller(uint8_t player);

    /// Returns the computer players' state (src/totala/sim/ai owns the state and the
    /// decisions).
    std::shared_ptr<void>& computer_player_state() noexcept { return computer_player_state_; }

    /// Replaces one seat's hooks. A player outside 0..9 does nothing.
    ///
    /// The hooks are not saved, hashed or shared with other machines. A hook
    /// installed after the build grids were drawn and before the first tick
    /// receives the record of those draws, once per seat, here; an exception
    /// its set_up throws leaves this call. One installed from the first tick
    /// on receives none: its seat came to its player after the start. The
    /// grids are not drawn again.
    ///
    /// @param player player index, 0 to 9
    /// @param hooks the seat's turn; a default value clears it
    void set_seat_hooks(uint8_t player, SeatHooks hooks) {
        if (player >= OA_PLAYER_COUNT)
            return;
        seat_hooks_[player] = hooks;
        hand_kept_setup(player);
    }

    /// Keeps the set-up draws of one seat and hands them to a hook already
    /// installed. A hook installed later receives the same record.
    ///
    /// An exception the hook's set_up throws leaves this call.
    ///
    /// @param player player index, 0 to 9
    /// @param record the draws made when that seat's grids were seeded
    void keep_setup_record(uint8_t player, const SetUpRecord& record);

    /// Returns one seat's hooks.
    ///
    /// @param player player index, 0 to 9
    /// @return that seat's hooks, or a default value outside 0..9
    [[nodiscard]] SeatHooks seat_hooks(uint8_t player) const noexcept {
        if (player >= OA_PLAYER_COUNT)
            return {};
        return seat_hooks_[player];
    }

    /// Returns what one player's economy paid out at its last settlement.
    ///
    /// Zero until the player's first settlement. It is not saved, hashed or
    /// shared, and nothing in the simulation reads it.
    ///
    /// @param player player index, 0 to 9
    /// @return that player's spending, or a default value outside 0..9
    [[nodiscard]] SettledSpending settled_spending(uint8_t player) const noexcept {
        if (player >= OA_PLAYER_COUNT)
            return {};
        return settled_spending_[player];
    }

    /// Returns the brains' state. Whoever seats a brain owns what it points at.
    ///
    /// The state ends with the match. It is not saved, hashed or shared.
    ///
    /// @return the state, empty until a brain is seated
    std::shared_ptr<void>& seat_state() noexcept { return seat_state_; }

    /// Returns the brains' state. Whoever seats a brain owns what it points at.
    ///
    /// The state ends with the match. It is not saved, hashed or shared.
    ///
    /// @return the state, empty until a brain is seated
    [[nodiscard]] const std::shared_ptr<void>& seat_state() const noexcept { return seat_state_; }

    /// Returns a type's typed fields, taken from its loaded UnitDef.
    ///
    /// @param type Type index.
    /// @return The definition, or null past the table or without one.
    const data::unit_definitions::UnitDefinition* unit_definition(uint16_t type) const noexcept;
    /// Returns a weapon's combat definition, including its damage table.
    ///
    /// The pointer addresses the registry the match was given. An unused slot
    /// still has a definition; its damage is the slot's default.
    ///
    /// @param id Weapon id, the registry index.
    /// @return The definition. Never null.
    const sim::combat_state::WeaponDefinition* weapon_definition(uint8_t id) const noexcept;
    /// Returns the unit slots of a player's squad.
    ///
    /// @param player Player index 0..9.
    /// @param squad Squad number.
    /// @return The members, empty for an unknown player or squad.
    std::span<const uint16_t> squad_members(uint8_t player, uint32_t squad) const;
    /// Moves a unit into a squad of its owner (assign_squad).
    ///
    /// @param unit Unit slot; slot 0 or one outside the pool moves nothing.
    /// @param squad Squad number; 0xffffffff joins none.
    void set_unit_squad(uint16_t unit, uint32_t squad);
    /// Settles a restored unit's footprint for its yard state, waking the
    /// units overlapping it (sim::spatial_state::refresh_footprint_occupancy).
    ///
    /// @param unit Unit slot; a refresh the spatial state rejects is noted.
    void refresh_restored_footprint(uint16_t unit);
    /// Restores a unit's saved movement block (its `u%04xmob` record).
    ///
    /// The block's occupancy tick, the tick the unit last changed cells, is
    /// the one tick the unit's map occupancy is judged by: it replaces the
    /// tick the restored unit's placement stamped, so the movement maps treat
    /// a unit that stood still before the save as standing still since then.
    ///
    /// @param unit Unit slot; one outside the pool throws.
    /// @param saved The saved block (ground_orders::GroundRuntime::save_mobility).
    /// @return false, restoring nothing, for a unit without a movement object.
    bool restore_mobility(
        uint16_t unit, const std::array<uint8_t, sim::ground_orders::mobility_record_size>& saved
    );
    /// Tells whether two players count as allies: each one's alliance row
    /// names the other (declares_ally both ways).
    ///
    /// A player who allies another without being allied back stays that
    /// other player's enemy.
    ///
    /// @param player Player index 0..9.
    /// @param other Player index 0..9.
    /// @return True when each has declared the other an ally; a player always
    ///     counts as allied with itself when its row says so.
    bool allied(uint8_t player, uint8_t other) const noexcept;
    /// Tells whether a player's own alliance row names another, whether or
    /// not the other has allied back.
    ///
    /// @param player Player whose alliance row is read.
    /// @param other Player index 0..9.
    /// @return The row's entry; without a configured row, whether the two
    ///     are the same player.
    bool declares_ally(uint8_t player, uint8_t other) const noexcept;
    /// Returns the command flags of the head of a unit's primary queue.
    ///
    /// @param unit Unit slot.
    /// @return The flags, or 0 when the queue is empty.
    uint8_t primary_order_command_flags(uint16_t unit) const;
    /// Recomputes a player's strategic type table outside the periodic
    /// refresh.
    ///
    /// @param player Player index 0..9.
    void refresh_strategic_state(uint8_t player);
    /// Re-aims the weapon slots of the next few units of a player that fire
    /// at will and whose unit target is gone, allied, a bad target or
    /// already stunned by this paralyzer; a dead target stays for the weapon
    /// tick to drop.
    ///
    /// The sweep visits units_per_player / 30 + 1 units from where it last
    /// stopped. Dropped weapons are skipped.
    ///
    /// @param player Player index 0..9.
    /// @param computer Whether command-fire weapons take part (computer
    ///     players only).
    void sweep_weapon_targets(uint8_t player, bool computer);
    /// Reschedules the wind and stores it in the game record and wind().
    ///
    /// tick() runs it after the players' tick, so the economy reads the
    /// Game.wind_factor of the tick before. Under a mod's deterministic-wind
    /// rule every change draws from the shared generator instead.
    void refresh_wind();
    /// Runs one player's economy tick: collects every live unit's production
    /// and requests, settles the stores against storage and the waste
    /// totals, and scales each economy block for the next tick.
    ///
    /// Cloak upkeep is paid whole from the energy store; an unpaid tick drops
    /// the cloak. Mirrored players skip the upkeep.
    ///
    /// @param player Player index 0..9.
    void update_player_economy(std::size_t player);
    /// Issues a command order with an explicit descriptor: without `queue`
    /// the unit's orders are cleared first; idle orders at the queue head
    /// are dropped, and the order follows the queue-tail mark.
    ///
    /// @param unit Unit slot; an order for a slot that holds no unit is
    ///     refused (see order_refused).
    /// @param kind Mission kind.
    /// @param destination Signed 16.16 destination.
    /// @param queue Whether the command was queued (shift held).
    /// @param flags Descriptor word: the preserve, command and order flag
    ///     bytes, low byte first.
    /// @return The new order.
    sim::simulation_state::Order& issue_queued_command(
        uint16_t unit,
        uint8_t kind,
        const sim::ground_orders::Point& destination,
        bool queue,
        uint32_t flags
    );
    /// Refreshes every unit's spatial projection (flags, links, owner state)
    /// before spatial mutations.
    void prepare_spatial_state();
    /// Writes the spatial projections' flags and bucket links back to the
    /// units after spatial mutations.
    void synchronize_spatial_state();
    /// Starts a spatial mutation around one unit.
    ///
    /// Projects the unit, then lets the collision code fill each other unit's
    /// projection (flags, links, owner state, as prepare_spatial_state does)
    /// when it first reaches that unit, so the mutation reads and writes the
    /// same values as after prepare_spatial_state. End it with
    /// end_spatial_change.
    ///
    /// @param slot Unit the mutation is about.
    /// @return The unit's projection.
    sim::spatial_state::Unit& begin_spatial_change(sim::unit_spawn::Slot& slot);
    /// Ends a spatial mutation begun with begin_spatial_change.
    ///
    /// @param write_back True writes the flags and bucket links of every unit
    ///     the mutation reached back to the units, as synchronize_spatial_state
    ///     does; false leaves the units as they are.
    void end_spatial_change(bool write_back);

    /// Returns the viewpoint player's sight grid.
    const sim::visibility_state::PlayerSightGrid& sight() const noexcept { return sight_; }

    /// Returns the sight grid for the savegame restore, which writes the
    /// mapped-terrain words back.
    sim::visibility_state::PlayerSightGrid& sight_mutable() noexcept { return sight_; }

    /// Draws from the LCG stream, the linear congruential sequence
    /// x = x * 214013 + 2531011 drawing bits 16..30, that the wind and the
    /// effect scatter draw from too.
    ///
    /// @return A value in 0..0x7fff.
    int32_t lcg_rand() noexcept { return base::rand15::draw15(lcg_seed_); }

    /// Returns a player's sight coverage grid.
    ///
    /// A player no stamp has been counted for, and whose grid no refill has
    /// filled, reads a grid of zero counts.
    ///
    /// @param owner Player index 0..9; another is noted and has no grid.
    /// @return One count per sight cell of the stamps seeing it, read
    ///     through sim::visibility_state::count_in_sight.
    std::span<const uint16_t> player_coverage(uint8_t owner) const;
    /// Tells whether a player sees a unit, as the simulation reads sight:
    /// its own always, a cloaked one never, one whose top is under the sea
    /// only when flagged shown under water; otherwise when one of four
    /// corners of its bounds is in sight.
    ///
    /// @param player Player index; one outside the table is noted and sees
    ///     nothing.
    /// @param unit Unit slot; a type without bounds is noted and not seen.
    /// @return True when seen.
    /// @quirk A corner's cell counted 256 times is out of sight, as in 3.1c.
    bool unit_visible(uint8_t player, uint16_t unit) const;
    /// Tells whether the player's view shows a unit, as unit_visible tells
    /// but reading each cell's whole count. Only what the player is shown
    /// reads it.
    ///
    /// @param player Player index; one outside the table is noted and sees
    ///     nothing.
    /// @param unit Unit slot; a type without bounds is noted and not seen.
    /// @return True when shown.
    bool unit_shown(uint8_t player, uint16_t unit) const;
    /// Tells whether a player has line of sight to a point, as the
    /// simulation reads sight, or under the mapping rules alone whether the
    /// viewer mapped it.
    ///
    /// @param player Player index 0..9.
    /// @param position Signed 16.16 point as bit patterns; the sight cell is
    ///     taken at z raised by half the height.
    /// @return True when seen.
    /// @quirk Under the mapping rules alone the viewpoint player's mapped bit
    ///     is read, whatever player asks.
    /// @quirk A cell counted 256 times is out of sight, as in 3.1c.
    bool point_visible(uint8_t player, const std::array<uint32_t, 3>& position) const;
    /// Tells whether the player's view shows a point in sight, as
    /// point_visible tells but reading the cell's whole count. Only what the
    /// player is shown reads it.
    ///
    /// @param player Player index 0..9.
    /// @param position Signed 16.16 point as bit patterns; the sight cell is
    ///     taken at z raised by half the height.
    /// @return True when shown.
    bool point_shown(uint8_t player, const std::array<uint32_t, 3>& position) const;
    /// Tells whether the player's view shows a map cell at a plot height in
    /// sight, or the cell a footprint further on; the cells are whole
    /// 16-unit steps.
    ///
    /// @param player Player index 0..9.
    /// @param cell_x Cell x.
    /// @param cell_z Cell z.
    /// @param footprint_x Footprint width in cells.
    /// @param footprint_z Footprint depth in cells.
    /// @param height Plot height in whole units.
    /// @return True when either corner is shown.
    bool cell_or_footprint_corner_shown(
        uint8_t player,
        int16_t cell_x,
        int16_t cell_z,
        int16_t footprint_x,
        int16_t footprint_z,
        int16_t height
    ) const;
    /// Tells whether the viewpoint player has mapped the terrain under a
    /// point.
    ///
    /// @param position Signed 16.16 point as bit patterns.
    /// @return True when the viewpoint player's mapped bit is set there.
    bool point_mapped(const std::array<uint32_t, 3>& position) const;
    /// Tells whether a player has mapped the terrain under a point.
    ///
    /// The build cursor keeps reading the viewpoint (`point_mapped`). A brain
    /// judging a site reads the seat this names.
    ///
    /// @param player Player index 0..9. One outside that has mapped nothing.
    /// @param position Signed 16.16 point as bit patterns; the sight cell is
    ///     taken at z raised by half the height, as `point_mapped` takes it.
    /// @return True when that player's mapped bit is set there.
    bool player_mapped(uint8_t player, const std::array<uint32_t, 3>& position) const;

    /// Returns the live records of the canonical projectile pool.
    std::span<const oa::Projectile> projectiles() const noexcept {
        const auto count = state().game.projectile_count;
        return {state().projectiles, count > 0 ? static_cast<std::size_t>(count) : 0u};
    }

    /// Returns the registry entry (art, sounds, [DAMAGE] table) of a
    /// projectile's weapon.
    ///
    /// @param shot Projectile record.
    /// @return The entry, or null for a weapon reference outside the table.
    const sim::combat_state::WeaponDefinition*
    projectile_weapon(const oa::Projectile& shot) const noexcept {
        if (shot.def == 0 || static_cast<std::size_t>(shot.def) > input_.weapons.capacity())
            return nullptr;
        return &input_.weapons.definition(static_cast<uint16_t>(shot.def - 1u));
    }

    struct NanoLaser {
        std::array<uint32_t, 3> from{};
        // The target box as origin + extent after the 4/11..7/11 shrink; the
        // renderer samples 5 particles, each at an LCG draw * extent / 0x8000.
        std::array<int32_t, 3> to_origin{};
        std::array<int32_t, 3> to_extent{};
    };

    /// Lists the nano beams to draw: from each builder, repairer or helper
    /// nozzle to the shrunk box of its target.
    ///
    /// @return One beam per order with a construction target, and one per
    ///     unit in its build stance for every unfinished unit of its owner.
    std::vector<NanoLaser> nano_lasers() const;

    // Which box a nano spray uses and which way it flows. Build sites spray
    // into the target's full bounds; repair, reclaim and capture sites floor
    // the box at the target's position, and reclaim and capture draw from it.
    enum class NanoSpray : uint8_t { build, repair, reclaim };

    /// Sprays nano particles on layer 6 between the worker's nano piece and
    /// the target's bounds, as the build, repair, reclaim and capture order
    /// ticks spawn them.
    ///
    /// @param worker Unit spraying; without a script its position is the
    ///     nozzle.
    /// @param target Unit sprayed.
    /// @param kind Which box and which way the particles flow.
    void
    spray_nano(sim::unit_spawn::Slot& worker, sim::simulation_state::Unit& target, NanoSpray kind);

    /// Sprays nano particles over a feature: the box over its footprint from
    /// the ground at its origin cell up by its height.
    ///
    /// @param worker Unit spraying; an empty slot sprays nothing.
    /// @param cell_x Feature's origin cell x.
    /// @param cell_z Feature's origin cell z.
    /// @param feature The feature's definition.
    /// @param inward True draws from the box (reclaiming), false sprays into
    ///     it (resurrecting).
    void spray_nano_feature(
        sim::unit_spawn::Slot& worker,
        int16_t cell_x,
        int16_t cell_z,
        const FeatureDef& feature,
        bool inward
    );

    /// Returns the effect world: emitters, explosion records, debris and
    /// fragments. Mutators draw from the match's LCG and synced streams
    /// through effect_host(); the renderer walks the const view.
    [[nodiscard]] const sim::effect_particles::EffectWorld& effects() const noexcept {
        return *effects_;
    }

    /// Returns the effect world for mutation.
    [[nodiscard]] sim::effect_particles::EffectWorld& effects() noexcept { return *effects_; }

    /// Returns how the match's units speak and its explosions show
    /// (OfflineInputs::display).
    [[nodiscard]] const DisplayRules& display_rules() const noexcept { return input_.display; }

    /// Replaces how the match's units speak and its explosions show, as the
    /// player's display rules change while it runs (Developer Mode); the
    /// next tick reads them.
    ///
    /// @param display the rules
    void set_display_rules(const DisplayRules& display) noexcept { input_.display = display; }

    /// Returns the capacities the match was built with (OfflineInputs::limits).
    [[nodiscard]] const data::limits::Limits& limits() const noexcept { return input_.limits; }

    /// Returns the match-wide rules the match plays by (OfflineInputs::rules).
    [[nodiscard]] const data::match_rules::MatchRules& rules() const noexcept {
        return input_.rules;
    }

    /// Returns the rules the match plays by as simulation code reads them:
    /// the match-wide rules and the unit types' and weapons' own, which the
    /// match keeps for as long as it lives.
    ///
    /// @return the view
    [[nodiscard]] data::match_rules::MatchRulesView rules_view() const noexcept;

    /// Tells whether the match plays a mod's profile (OfflineInputs::profile_sim_hash).
    ///
    /// @return true with a profile, even one whose rules are all 3.1c's
    [[nodiscard]] bool profile_active() const noexcept {
        return input_.profile_sim_hash.has_value();
    }

    /// Tells whether the match holds a mutator digest (OfflineInputs::mutator_digest).
    ///
    /// @return true when a mutator digest was given
    [[nodiscard]] bool mutator_digest_held() const noexcept {
        return input_.mutator_digest.has_value();
    }

    /// Returns the rule-state tables, to which a rule adds its own while
    /// the match is built (rule_state.hpp).
    [[nodiscard]] RuleState& rule_state() noexcept { return rule_state_; }

    /// Returns the rule-state tables.
    [[nodiscard]] const RuleState& rule_state() const noexcept { return rule_state_; }

    /// Returns each unit slot's heal remainders, indexed by unit index, which
    /// the match keeps under repair.rate exact-remainder.
    ///
    /// @return the table; empty under any other repair rate
    [[nodiscard]] std::span<sim::unit_health::RepairRemainders> repair_remainders() noexcept {
        return {repair_remainders_.get(), repair_remainder_count_};
    }

    /// Returns what each unit slot carries of a hit point it regenerates under
    /// repair.heal-per-second, in unit_health::self_heal_parts, indexed by unit
    /// index.
    ///
    /// @return the table; empty while the rule is off
    [[nodiscard]] std::span<uint32_t> self_heal_remainders() noexcept {
        return {self_heal_remainders_.get(), self_heal_remainder_count_};
    }

    /// Returns the share of storage below which a player's patrolling builders
    /// reclaim a resource: 20% in 3.1c, or the player's own under
    /// orders.patrol-reclaim-thresholds.
    ///
    /// @param player player slot
    /// @param metal true for metal, false for energy
    /// @return the share in percent
    [[nodiscard]] int32_t patrol_reclaim_percent(uint8_t player, bool metal) const noexcept;

    /// Sets the share patrol_reclaim_percent returns.
    ///
    /// @param player player slot
    /// @param metal true for metal, false for energy
    /// @param percent the share, 0 to 100
    /// @return false, changing nothing, while the rule is off or for a slot or
    ///     share out of range
    bool set_patrol_reclaim_percent(uint8_t player, bool metal, int32_t percent) noexcept;

    /// Returns the percentage of storage a player's sharing threshold follows
    /// under sharing.percent-thresholds.
    ///
    /// @param player player slot
    /// @param metal true for metal, false for energy
    /// @return 0 to 100, or nothing while the threshold is a plain amount
    [[nodiscard]] std::optional<int32_t>
    share_threshold_percent(uint8_t player, bool metal) const noexcept;

    /// Makes a player's sharing threshold follow a percentage of storage, or
    /// a plain amount again.
    ///
    /// The threshold takes the percentage of the player's storage at once and
    /// again after each tick. A plain amount leaves the threshold as it is.
    ///
    /// @param player player slot
    /// @param metal true for metal, false for energy
    /// @param percent 0 to 100, or nothing for a plain amount
    /// @return false, changing nothing, while the rule is off or for a slot or
    ///     percentage out of range
    bool set_share_threshold_percent(
        uint8_t player, bool metal, std::optional<int32_t> percent
    ) noexcept;

    /// Tells whether a factory puts each unit it finishes back on its queue.
    ///
    /// @param unit unit slot
    /// @return true while orders.factory-repeat is on and the factory repeats
    [[nodiscard]] bool factory_repeating(uint16_t unit) const noexcept;

    /// Tells whether a factory is holding its production.
    ///
    /// @param unit unit slot
    /// @return true while orders.factory-repeat is on and the factory is paused
    [[nodiscard]] bool factory_paused(uint16_t unit) const noexcept;

    /// Tells whether a paused factory with an empty queue stayed activated.
    ///
    /// @param unit unit slot
    /// @return true while that mark is set
    [[nodiscard]] bool factory_kept_open(uint16_t unit) const noexcept;

    /// Turns repeat on or off for a live unit the local player owns.
    ///
    /// @param unit unit slot
    /// @param enabled true repeats, false lets the queue run out
    /// @return false, changing nothing, while orders.factory-repeat is off,
    ///     the unit is missing or dead, or its owner is not the local player
    bool set_factory_repeating(uint16_t unit, bool enabled) noexcept;

    /// Turns pause on or off for a live unit the local player owns.
    ///
    /// Turning pause on wakes the build so a long wait notices. Turning it
    /// off resumes the unit under construction at once, or deactivates a
    /// factory that stayed open with an empty queue.
    ///
    /// @param unit unit slot
    /// @param enabled true holds production, false resumes it
    /// @return false, changing nothing, while orders.factory-repeat is off,
    ///     the unit is missing or dead, or its owner is not the local player
    bool set_factory_paused(uint16_t unit, bool enabled);

    /// Clears repeat, pause and the kept-open mark.
    ///
    /// A new unit and a unit that dies start clear. A computer player's
    /// factory is never given either flag.
    ///
    /// @param unit unit slot; one outside the pool is ignored
    void clear_factory_controls(uint16_t unit) noexcept;

    /// Puts one more of a repeated factory's finished unit on its build queue.
    ///
    /// Called before the completion takes one off the count, and only for a
    /// build that finished. One build entry keeps its count. When later build
    /// entries exist, the last one of the same unit gains one, and any other
    /// unit is inserted once, immediately after the last build entry and
    /// ahead of rally orders, which stay where they are. No new entry is made
    /// behind 512 others.
    ///
    /// @param unit the factory
    void repeat_finished_build(uint16_t unit);

    /// Wakes a factory's build and marks its unfinished unit so the next
    /// decay step does not run.
    ///
    /// @param unit the factory
    void wake_factory_production(uint16_t unit);

    /// Marks a paused factory that finished its queue and stayed activated.
    ///
    /// @param unit the factory
    void note_factory_kept_open(uint16_t unit) noexcept;

    /// Tells whether a metal maker its player switched on is resting until the
    /// player's metal store has room.
    ///
    /// @param unit unit slot
    /// @return true while it rests; always false while neither
    ///     economy.metal-maker-auto-stop nor Enhanced Mode's feature is on
    [[nodiscard]] bool metal_maker_resting(uint16_t unit) const noexcept;

    /// Tells whether a unit's owner has it switched on, as the On/Off button
    /// shows: it is on, or it is a resting metal maker.
    ///
    /// @param unit unit slot
    /// @return false for a slot outside the pool
    [[nodiscard]] bool switched_on(uint16_t unit) const noexcept;

    /// Forgets that a slot's metal maker rests, as when a unit starts or dies.
    ///
    /// @param unit unit slot; one outside the pool is ignored
    void clear_metal_maker(uint16_t unit) noexcept;

    /// Switches a unit on or off for its owner. A metal maker switched on
    /// while its player's makers rest rests with them.
    ///
    /// @param slot the unit
    /// @param on true switches it on
    void switch_unit(sim::unit_spawn::Slot& slot, bool on);

    /// Returns what orders.build-site-kickout keeps per unit slot: whether it
    /// sent the unit off a build site, then the whole x, z and y of the spot;
    /// empty unless the rule moves units.
    [[nodiscard]] std::span<std::array<uint16_t, 4>> build_site_kickout_spots() noexcept {
        return {build_site_kickout_spots_.get(), build_site_kickout_spot_count_};
    }

    /// Folds the rule state into a 64-bit FNV-1a digest: nothing without a
    /// table and without a mutator digest, otherwise the profile's sim hash
    /// and every table when a table was added, then the mutator digest when
    /// the match holds one (digest_rule_state).
    ///
    /// @param digest the digest so far
    /// @return the new digest; `digest` itself when no table was added and
    ///         no mutator digest is held
    [[nodiscard]] uint64_t fold_rule_state(uint64_t digest) const noexcept;

    /// Returns the effect host: the LCG and synced streams and the grid and
    /// ground height samplers.
    [[nodiscard]] sim::effect_particles::EffectHost effect_host() noexcept;
    /// Returns the live particles of every particle list.
    [[nodiscard]] std::size_t particle_count() const noexcept;
    /// Loads the primitives of a 3DO object and its selection index
    /// (OfflineInputs::loaded_primitives).
    ///
    /// @param model Loaded model.
    /// @param object Object index in the model.
    /// @param[out] out The object's primitives as the model loader leaves them.
    /// @param[out] selection_primitive 0 when the sort moved a selection
    ///     primitive to the front, otherwise -1.
    /// @return False when the match was given no loader.
    bool loaded_primitives(
        const formats::objects3d::Model& model,
        uint32_t object,
        std::vector<sim::effect_particles::PiecePrimitive>& out,
        int32_t& selection_primitive
    ) const;

    /// Detonates a unit's explodeas weapon, or its selfdestructas weapon,
    /// where it stands through a stand-in shot with no source and no struck
    /// unit, so a blast of a player simulated here damages the units around
    /// it.
    ///
    /// @param unit Exploding unit; a type without the weapon does nothing.
    /// @param self_destruct Uses selfdestructas instead of explodeas.
    /// @param carried The unit died while carried: its type's
    ///     units.transported-explode-as or units.transported-self-destruct-as
    ///     weapon is used instead, when it names one.
    void explode_unit(sim::unit_spawn::Slot& unit, bool self_destruct, bool carried);

    /// Tears a dead unit down: the viewer remembers where its own unit died;
    /// cargo dies with it and is set down; statistics, squad and scenario
    /// events; its footprint, bucket and sight stamp go; its target observers
    /// lose it; then a finished unit explodes as the record asks and leaves
    /// its wreck; finally its instance, movement object and air goals are
    /// released and its owner's unit count drops.
    ///
    /// A unit already not live is left alone.
    ///
    /// @param slot Dying unit.
    /// @param outcome The death kind, Killed percentage and wreck level.
    void teardown_dead_unit(sim::unit_spawn::Slot& slot, const KillOutcome& outcome);

    // A placed corpse: the FeatureDef it stepped to along featuredead
    // (Killed's wreck level less one steps from UNITINFO corpse=).
    struct Wreck {
        uint16_t feature = sim::feature_runtime::no_feature;
        std::array<uint32_t, 3> position{};
        int16_t bank{};
        uint16_t yaw{};
        int16_t pitch{};
        int32_t cell_x{}, cell_z{};
    };

    /// Leaves the unit's corpse, stepped wreck_level - 1 times along
    /// featuredead, where it stood with its orientation and owner.
    ///
    /// A 3DO corpse at or under sea level sinks (unless the unit is a
    /// feature itself) and does not smoke.
    ///
    /// @param unit Dead unit.
    /// @param wreck_level Killed's wreck level, 1 for the plain corpse.
    /// @param smoke Raises a 900-tick smoke column over the corpse.
    void spawn_corpse(sim::unit_spawn::Slot& unit, uint8_t wreck_level, bool smoke);

    /// Returns the corpses placed so far.
    std::span<const Wreck> wrecks() const noexcept { return wrecks_; }

    /// Plays the effects of a weapon going off: its screen shake, then its
    /// soundhit with the land art and small flash or an endsmoke puff, or its
    /// soundwater with the water or lava art.
    ///
    /// The damage tail is detonate's.
    ///
    /// @param weapon The weapon's record.
    /// @param position Signed 16.16 burst point as bit patterns.
    /// @param struck_unit Whether the shot struck a unit.
    /// @return False when a nosealeveltrigger map swallows the shot whole.
    bool spawn_weapon_explosion(
        const oa::WeaponDef& weapon, const std::array<uint32_t, 3>& position, bool struck_unit
    );

    MultiplayerHooks multiplayer{};

    /// Shares that the unit started a script with no arguments
    /// (StopBuilding), by its COB index.
    ///
    /// @param unit Unit slot.
    /// @param function COB index, -1 when the unit lacks the script.
    void share_script_start(uint16_t unit, int16_t function);
    /// Shares that the unit started the named script with the first `count`
    /// of the four locals as arguments.
    ///
    /// @param unit Unit slot.
    /// @param name Script name; one the unit lacks is shared as index -1.
    /// @param count How many of the locals are arguments.
    /// @param locals The four locals.
    void share_named_script_start(
        uint16_t unit, std::string_view name, uint8_t count, const std::array<uint32_t, 4>& locals
    );

    /// Rebinds the legacy per-player unit views after Player.first_unit and
    /// last_unit were reassigned (a multiplayer game orders ranges by player
    /// id).
    void rebind_player_ranges() { state_.views->bind_player_ranges(); }

    /// Moves a unit on an occupancy layer to a position another player's
    /// simulation shared (place_unit).
    ///
    /// @param unit Unit slot; slot 0 or one outside the pool is noted and
    ///     moves nothing.
    /// @param x Signed 16.16 x.
    /// @param y Signed 16.16 y.
    /// @param z Signed 16.16 z.
    /// @param layer Occupancy layer (1 ground, 2 air).
    void place_unit_at(uint16_t unit, int32_t x, int32_t y, int32_t z, uint8_t layer) {
        if (unit == 0 || unit >= slots_.size()) {
            fault_.note("placed unit outside the pool");
            return;
        }
        place_unit(slots_[unit], x, y, z, layer);
    }

    /// Launches a shot fired in another player's simulation.
    ///
    /// A meteor weapon's shot falls from the start at the carried velocity.
    /// Otherwise the firing unit, when live, has the slot take the carried
    /// angles, and the constructor the carried weapon's flags pick
    /// (ballistic, vertical launch, line or self-propelled, dropped, in that
    /// order) launches the slot's weapon from the start at the target as the
    /// owner's did, Fire script and all. An interceptor homes on the other
    /// players' shot at the same point fired by the carried target unit.
    /// With units.id-reuse-delay's round-robin the slot's own weapon picks the
    /// constructor.
    ///
    /// @param shot The shared shot.
    void apply_shot(const ShotEvent& shot);

    /// Kills a unit as the kill handler does when the unit's own tick finds
    /// it dying.
    ///
    /// The kind and the unit's health settle the Killed percentage and the
    /// wreck level. A dismissed unit dies at percentage 0 and leaves its
    /// corpse (wreck level 1). A captured, reclaimed or cancelled unit, or
    /// one still above 0 health, dies at percentage 0 with no wreck, and its
    /// Killed script is not run. Any other unit's percentage is
    /// (-health * 100 / maximum health + previous 30-tick health percentage)
    /// / 2, each division truncated, clamped to 1..100; its Killed script
    /// runs with it and returns the percentage and the wreck level it dies
    /// with. A type with no maximum health (MaxDamage 0), for which 3.1c has
    /// no percentage, takes a quotient of 0, so such a unit dies at half its
    /// previous percentage, at least 1. An unfinished unit leaves no wreck
    /// whatever the script picks. A last attacker whose player's slot is free
    /// credits nobody.
    ///
    /// Then MultiplayerHooks::unit_killed shares the death of a unit
    /// simulated here, its orders are cleared, teardown_dead_unit tears it
    /// down, and, when the match plays the commander rule and the unit is
    /// its player's commander simulated here, the rule's sweep runs.
    ///
    /// A unit already not live is left alone.
    ///
    /// @param unit Unit slot; one outside the pool is taken as reserved slot 0, which holds no unit.
    /// @param kind How it died: a DeathKind, or 0 for a unit whose slot
    ///     another player's new unit takes.
    void kill_unit(uint16_t unit, uint8_t kind);

    /// Applies the death of a unit another player's machine simulates, as
    /// that machine settled and shared it: the unit takes the shared last
    /// attacker and its owner, its orders are cleared, and it is torn down
    /// with the shared outcome as teardown_dead_unit tears a unit down. When
    /// the Killed percentage is above zero the unit's Killed script is
    /// started with it once its cargo has left it, for its flying pieces
    /// only; the wreck level that script picks is not read.
    ///
    /// A unit already not live is left alone.
    ///
    /// @param unit Unit slot; one outside the pool is taken as reserved slot 0, which holds no unit.
    /// @param outcome The death kind, Killed percentage and wreck level that
    ///     machine settled.
    /// @param attacker Unit slot of the unit that last damaged it there, 0
    ///     for none.
    /// @param attacker_owner Player index 0..9 of that unit's owner, 10 for
    ///     none.
    void apply_kill(
        uint16_t unit, const KillOutcome& outcome, uint16_t attacker, uint8_t attacker_owner
    );

    /// Finishes a unit as the machine that simulates it shared
    /// (MultiplayerHooks::unit_finished there): the builder link marks it
    /// built and flags it for the construction redraw, activates a type
    /// that activates when built and wakes the unit's construction event. A
    /// unit simulated elsewhere stays where it hangs, since its own machine
    /// shares the carry link that sets it down, and nothing is shared for
    /// it; a unit simulated here is also set down off the pad it was built
    /// on and shared as set_carry_link and the builder link do.
    ///
    /// Nothing happens unless both units are live.
    ///
    /// @param unit Finished unit slot; one outside the pool is taken as reserved slot 0, which holds no unit.
    /// @param builder Slot of the unit whose work finished it; `unit` for a
    ///     building created finished. One outside the pool does nothing.
    void finish_unit(uint16_t unit, uint16_t builder);

    /// Ends the local player's game at once as a defeat, as another player's
    /// machine reporting this one gone does: the outcome flags gain finished
    /// and lose won, and outcome() reports defeat from now on. A game already
    /// decided ends the same way, so a victory becomes a defeat.
    void end_local_game() noexcept;

    /// Runs one movement tick of a unit simulated elsewhere, once per update
    /// its owner shares.
    ///
    /// @param unit Unit slot; one without a movement object is skipped.
    void step_mirrored_movement(uint16_t unit);
    /// Runs the height and sight refresh that follows a mirrored movement
    /// tick.
    ///
    /// @param unit Unit slot; one without a movement object is skipped.
    void refresh_mirrored_height(uint16_t unit);

    /// Sets or clears state flags, running their scripts and sounds.
    ///
    /// @param unit Unit slot.
    /// @param mask State flag bits.
    /// @param on True sets them, false clears them.
    void set_unit_state_flags(uint16_t unit, uint8_t mask, bool on) {
        set_activation(slots_.at(unit), mask, on);
    }

    /// Returns the air driver of a flying unit's movement object.
    ///
    /// @param unit Unit slot; one outside the pool throws.
    /// @return The driver, or null for a unit that does not fly.
    sim::air::AirDriver* air_driver(uint16_t unit) {
        auto& driver = air_drivers_.at(unit);
        return driver.unit != nullptr ? &driver : nullptr;
    }

    /// Replaces a mirrored air driver's goal with a copy the match keeps for
    /// it. The replaced goal's order is not told.
    ///
    /// @param unit Unit slot; a local or missing driver is left alone.
    /// @param goal Goal to copy, or null to leave the driver none.
    void set_mirrored_air_goal(uint16_t unit, const sim::air::AirGoal* goal);
    /// Switches the movement layer of a unit outside its movement tick; the
    /// movement object is refreshed from the unit first.
    ///
    /// @param unit Unit slot; one without a movement object is skipped.
    /// @param layer New occupancy layer (see the private overload).
    void set_movement_layer(uint16_t unit, uint8_t layer);

  private:

    /// Returns the weapon record of a registry entry, including one past the
    /// first 256.
    ///
    /// @param definition Registry entry of the weapon.
    /// @return The record `world_weapon_def` holds for that entry's index.
    const oa::WeaponDef&
    weapon_record(const sim::combat_state::WeaponDefinition& definition) const {
        return *oa::world_weapon_def(&state(), oa::oa_ref_from_index(definition.registry_index));
    }

    /// Bytes of allied vision's rule state: whether it has followed the
    /// players yet, the viewpoint player it followed, and the alliance rows
    /// of players 0..9 it followed, one byte per pair.
    static constexpr size_t allied_sight_state_bytes = 2 + OA_PLAYER_COUNT * OA_PLAYER_COUNT;

    /// Adds allied vision's rule state (intel.allied-los-sharing) to the
    /// match's tables; nothing without the hack.
    void add_allied_sight_state();
    /// Rebuilds every sight stamp, keeping the mapped cells, once allied
    /// vision (intel.allied-los-sharing) finds an alliance row or the
    /// viewpoint player changed since it last looked; it first notes them
    /// without a rebuild.
    void follow_alliances_in_sight();
    /// Tells whether a unit's owner allies a player (the owner's alliance row).
    ///
    /// @param unit the unit
    /// @param player Player index 0..9
    /// @return true when the owner's row names the player
    [[nodiscard]] bool owner_allies(const oa::Unit& unit, uint8_t player) const noexcept;
    /// Tells whether a player sees a point as the contact scan's line-of-sight
    /// pass reads it for that player: its coverage under the line-of-sight
    /// rule, else its own mapped bit.
    ///
    /// @param player Player index 0..9
    /// @param position Signed 16.16 point as bit patterns.
    /// @return True when seen.
    [[nodiscard]] bool point_seen_by(uint8_t player, const std::array<uint32_t, 3>& position) const;
    /// Runs the contact scan's passes after the per-unit one for one
    /// viewing player: its radar and sonar units stamp contacts unless it has
    /// no unit range, other players' jammers clear them, cloakers near an
    /// enemy lose the cloak, and units in its line of sight become radar
    /// contacts.
    ///
    /// @param viewer the viewing player
    /// @param scan_own_units whether its own radar and sonar units stamp
    void scan_contacts_for(const oa::Player& viewer, bool scan_own_units);
    /// Runs one viewing player's pass over a kept picture: its radar and
    /// sonar units stamp, other players' jammers clear bits, and units in
    /// its line of sight become radar contacts. A picture has no cloaker step.
    ///
    /// @param picture Player index whose picture is written.
    /// @param viewer The viewing player of this pass.
    /// @param scan_own_units Whether its own radar and sonar units stamp.
    void scan_picture_pass(uint8_t picture, const oa::Player& viewer, bool scan_own_units);
    /// Visits the units around a point as for_each_unit_in_radius does,
    /// following the bucket links of the spatial projections as they stand
    /// instead of refreshing every projection first.
    ///
    /// @param centre Signed 16.16 centre.
    /// @param radius Radius, signed 16.16.
    /// @param visit Called once per unit found, in bucket order.
    /// @param context Passed to `visit`.
    void walk_units_in_radius(
        const sim::ground_orders::Point& centre,
        int32_t radius,
        void (*visit)(void* context, sim::unit_spawn::Slot& slot),
        void* context
    );
    /// Tells whether the contact scan lets a jammer jam the viewing player's
    /// radar picture: always in 3.1c; under intel.allied-jammers-ignored not
    /// when the viewer allies the jammer's owner, nor for a local watcher or
    /// a slotless viewer unless the view-switch branch applies.
    ///
    /// @param viewer the viewing player
    /// @param jammer the jamming unit, of another player
    /// @return true when it jams
    [[nodiscard]] bool jammer_jams(const oa::Player& viewer, const oa::Unit& jammer) noexcept;

    /// Fills a projectile record a constructor allocated: it starts at
    /// `start`, aimed at `target` when given, fired by the slot's unit (query
    /// piece and owner), with the launch the constructor worked out and the
    /// constructor's target links; the weapon's soundstart plays at the
    /// start.
    ///
    /// @param[out] shot Allocated projectile record.
    /// @param source Firing unit.
    /// @param slot Weapon slot 0..2.
    /// @param launch Heading, pitch, speed, velocity, lifetime and burst of
    ///     the launch.
    /// @param start Signed 16.16 start point.
    /// @param target Signed 16.16 aim point, or null for none.
    /// @param target_unit Target unit slot, 0 for none.
    /// @param intercept_target Projectile an interceptor homes on, 0 for none.
    /// @param query_piece COB piece the shot left from.
    void place_shot(
        oa::Projectile& shot,
        sim::unit_spawn::Slot& source,
        uint8_t slot,
        const sim::weapon_execution::ProjectileLaunch& launch,
        const FixedVec3& start,
        const FixedVec3* target,
        uint16_t target_unit,
        oa_ref32 intercept_target,
        uint16_t query_piece
    );
    /// Runs what the constructors other than the dropped one do once the
    /// shot is out: the slot's Fire script, RockUnit toward the slot's heading
    /// and, for a startsmoke weapon, a puff at the start.
    ///
    /// @param source Firing unit.
    /// @param slot Weapon slot 0..2.
    /// @param heading Slot's aim heading in 65536ths of a turn.
    /// @param start Signed 16.16 start point.
    void run_fire_scripts(
        sim::unit_spawn::Slot& source, uint8_t slot, int16_t heading, const FixedVec3& start
    );
    /// Shares a shot a local unit fired through multiplayer.shot_fired.
    ///
    /// @param shot The shot as the other players launch it.
    void share_shot(const ShotEvent& shot);
    /// Tears a dead unit down as the two-argument teardown_dead_unit does; a
    /// death another player's machine settled also starts the unit's Killed
    /// script with the outcome's percentage once its cargo has left it, for
    /// its flying pieces only.
    ///
    /// @param slot Dying unit.
    /// @param outcome The death kind, Killed percentage and wreck level.
    /// @param settled_elsewhere True for a death another player's machine
    ///     settled.
    void teardown_dead_unit(
        sim::unit_spawn::Slot& slot, const KillOutcome& outcome, bool settled_elsewhere
    );

    /// Drops a unit's air driver with its movement object; a mirrored copy's
    /// driver owns the goal it was given and frees it.
    ///
    /// @param unit Unit slot.
    void release_air_driver(uint16_t unit);
    /// Clears a carried unit's orders and puts BeCarried at their head.
    ///
    /// @param child Carried unit slot; one not carried is left alone.
    void install_be_carried(uint16_t child);

    // The first broken invariant or refused input an operation met (fault()).
    // A query that meets one notes it too, which changes no match state.
    mutable MatchFault fault_;
    sim::transport_groups::Orders transport_orders_; // transport_orders
    SpatialQueryCounters spatial_query_counters_{};
    struct EnhancedState;
    std::unique_ptr<EnhancedState> enhanced_{};
    /// Invalidates the once-per-tick list before spawning or carrying a unit.
    void invalidate_target_query_extras() noexcept;
    friend class TickHost;
    friend class WeaponTickHost;
    friend class TargetHost;
    friend class MatchTickAccess;
    friend class KeyframeAccess;

    /// Places the map's features on the canonical plots, from the loader's
    /// feature plots in row-major order (markers first, then FeatureDefs),
    /// then the mission schema's placements, and paints the metal of the
    /// features standing; hides the map edges. The loader's feature plots
    /// are released once read (OfflineInputs::release_feature_plots). While
    /// a savegame resumes only the markers are placed, but each plot's metal
    /// still starts from the loader's, which holds the metal of the map's
    /// indestructible features. The save's Metal section then replaces it; a
    /// save whose Metal section is missing or not one byte per cell keeps
    /// that metal, where the game keeps the map's metal without it.
    ///
    /// A placed-feature pool smaller than the game's is noted and places
    /// nothing.
    void place_map_features();
    /// Paints, in plot order, the metal of each indestructible feature
    /// standing on the canonical plots over its footprint: the low byte of
    /// the metal truncated to a whole number goes to the canonical plots and
    /// the metal a new extractor's rate reads. A feature whose metal is zero
    /// or not a number paints nothing, and cells off the map are skipped.
    void paint_feature_metal();
    /// Copies the ground and air occupant words of the match plots to the
    /// canonical plots, so that every canonical plot holds its match plot's.
    ///
    /// The first call copies every plot; a later one copies the plots the
    /// spatial state lists as written since (written_occupants), or every
    /// plot when they come to an eighth of the map's plots or more or the
    /// list lost some, and empties the list.
    void project_plot_occupants();
    /// Sets off a burn weapon at a point: the area damage of a stand-in shot
    /// of no player.
    ///
    /// @param weapon Weapon reference; an unknown one does nothing.
    /// @param at Signed 16.16 point.
    void burn_weapon_blast(oa_ref32 weapon, const FixedVec3& at);

    /// Damages every unit and feature within half the blast width of the
    /// shot, detonates the other live shots within the width of an
    /// interceptor's blast, then records the summed damage on the source's
    /// reaction bits.
    ///
    /// @param shot The exploding shot; its source is spared.
    /// @param definition The weapon's registry entry (area of effect,
    ///     flags).
    /// @param weapon The weapon's record (edge effectiveness).
    /// @param struck_feature Whether the feature of the shot's cell is hit however far its
    ///     centre is.
    void detonate_area(
        oa::Projectile& shot,
        const sim::combat_state::WeaponDefinition& definition,
        const oa::WeaponDef& weapon,
        bool struck_feature
    );
    /// Returns the row-major index of the plot under a world point.
    ///
    /// @param x Signed 16.16 x.
    /// @param z Signed 16.16 z.
    /// @return The index, or nullopt off the map.
    std::optional<std::size_t> plot_index_under(int32_t x, int32_t z) const;
    /// Runs the contact test on the plot under a moved shot and acts on its
    /// outcome: retire it off the map, or detonate it on a unit, feature,
    /// ground or water.
    ///
    /// @param shot The moved shot.
    void resolve_projectile_contact(oa::Projectile& shot);
    /// Explodes a shot on the first feature its step passed through before the
    /// cell it ended in (weapons.feature-cover).
    ///
    /// @param shot The moved shot, left where it met the feature.
    /// @param from Its position before the step.
    /// @return Whether it met one.
    bool strike_feature_in_step(oa::Projectile& shot, const oa::FixedVec3& from);
    /// Finds the height of a plot's feature as a shot meets it: FeatureDef.height,
    /// or under weapons.feature-cover the height its file gives.
    ///
    /// @param index The plot.
    /// @param[out] height Whole units over the plot's low height, set only on success.
    /// @return Whether the plot holds a feature.
    bool shot_feature_height(std::size_t index, int32_t& height) const;
    /// Tells whether a unit is in the off-map bucket, as of its last cell change.
    ///
    /// @param unit The unit.
    /// @return True when it is.
    [[nodiscard]] bool off_the_map(const oa::Unit& unit) const noexcept;
    /// Tells whether a unit's footprint is within air.off-map-targets'
    /// margin of the map.
    ///
    /// @param unit The unit.
    /// @return True within the margin, or on the map.
    [[nodiscard]] bool within_off_map_margin(const oa::Unit& unit) const noexcept;
    /// Returns the point whose sight an aircraft past the map's edge takes:
    /// the nearest sight cell on the map to the one its picture stands in.
    ///
    /// @param unit The unit.
    /// @return A point in that cell at height 0; none for a unit on the map,
    ///     on the ground or dead.
    [[nodiscard]] std::optional<std::array<uint32_t, 3>>
    off_map_sight_point(const oa::Unit& unit) const noexcept;
    /// Visits the live aircraft past the map's edge and within
    /// air.off-map-targets' margin of it, the latest to leave first
    /// (blast_targets.hpp).
    ///
    /// @tparam Visit Callable with a unit's slot; returns false to stop.
    /// @param visit The callable.
    template <class Visit>
    void visit_off_map_aircraft(Visit&& visit);
    /// Tests a moved shot against the aircraft past the map's edge under
    /// air.off-map-targets, and detonates it on the first it is inside.
    ///
    /// A shot past the edge itself is tested only within the margin of it,
    /// for a while after it was fired and while few shots are in flight.
    ///
    /// @param shot The moved shot.
    /// @param over_map The shot is over the map.
    /// @return True when the shot struck, or is past the edge and flies on
    ///     because another player's aircraft is there; false leaves it to
    ///     the contact test on the map.
    bool strike_off_map_aircraft(oa::Projectile& shot, bool over_map);
    /// Allocates the marks and the aircraft list of
    /// weapons.stacked-aircraft-damage; nothing while the rule is off.
    void keep_blast_visits();
    /// Lists the aircraft over the map for this tick's blasts, by unit index,
    /// carried ones left out; a second call in one tick keeps the list.
    void list_stacked_aircraft();
    /// Starts a blast's own round of unit marks.
    ///
    /// @return The blast's number, above every earlier one.
    uint32_t begin_blast_visits() noexcept;
    /// Marks a unit as reached by a blast.
    ///
    /// @param blast The blast's number.
    /// @param unit Unit index.
    /// @return False when the blast, or one it set off, already reached it.
    bool note_blast_visit(uint32_t blast, uint16_t unit) noexcept;
    /// Hands a blast the listed aircraft whose footprint covers a cell, up to
    /// the rule's count (blast_targets.hpp).
    ///
    /// @tparam Strike Callable with a unit index.
    /// @param cell_x Map cell x.
    /// @param cell_z Map cell z.
    /// @param strike The callable.
    template <class Strike>
    void strike_stacked_aircraft(int32_t cell_x, int32_t cell_z, Strike&& strike);
    /// Tells whether a unit gives its owner sight: always in 3.1c; under
    /// intel.nanoframes-give-no-sight only once it is finished, unless its
    /// type has the intel.nanoframe-sight key.
    ///
    /// @param unit The unit.
    /// @return True when its sight is stamped.
    [[nodiscard]] bool unit_gives_sight(const oa::Unit& unit) const noexcept;
    /// Allocates the marks of units killed with their carrier, when a type has
    /// a units.transported-* key, and adds them to the rule state as
    /// "carried-deaths".
    void keep_carried_deaths();
    /// Allocates orders.patrol-reclaim-thresholds' shares, each player's at
    /// the rule's own, and adds them to the rule state as
    /// "patrol-reclaim-shares", saved but not shared.
    void keep_patrol_reclaim_shares();
    /// Adds sharing.percent-thresholds' percentages to the rule state as
    /// "share-percents", saved but not shared.
    void keep_share_threshold_percents();
    /// Sets every threshold that follows a percentage from its player's storage.
    void follow_share_threshold_percents() noexcept;
    /// Allocates orders.factory-repeat's mark for every unit slot and adds
    /// the bytes to the rule state as "factory-repeat", saved but not shared.
    /// Nothing is allocated while the hack is off.
    void keep_factory_repeat();
    /// Allocates a mark for every player while economy.metal-maker-auto-stop
    /// or Enhanced Mode's feature is on, and adds them to the rule state as
    /// "metal-makers", saved but not shared.
    void keep_metal_makers();
    /// @return true for a building that turns energy into metal and can be
    ///     switched on and off
    [[nodiscard]] bool metal_maker(const oa::Unit& unit) const noexcept;
    /// Starts or ends the rest of a player's metal makers, by the store a
    /// settlement left.
    ///
    /// @param player player slot
    void rest_metal_makers(uint8_t player);
    /// True when orders.factory-repeat is on and the unit is live and owned
    /// by the local player.
    ///
    /// @param unit unit slot
    /// @return false otherwise, including a computer or mirrored owner
    [[nodiscard]] bool factory_controls_writable(uint16_t unit) const noexcept;

    /// Returns the slot of the unit that fired a projectile.
    ///
    /// @param shot Projectile record.
    /// @return The shooter, or null for a neutral shot.
    sim::unit_spawn::Slot* projectile_source(const oa::Projectile& shot);

    /// Credits metal into a unit's metal accumulator
    /// (Unit.economy.metal.produced), scaled for easy and medium computer
    /// owners, or by a mod's income multipliers; the economy tick moves it into
    /// the player store.
    ///
    /// @param target Unit credited.
    /// @param amount Metal before scaling.
    /// @param scales A mod's multipliers for a computer owner by difficulty;
    ///        null scales as 3.1c does.
    void credit_metal(
        oa::Unit& target,
        float amount,
        const sim::unit_health::ComputerIncomeScales* scales = nullptr
    );
    /// Credits energy into a unit's energy accumulator
    /// (Unit.economy.energy.produced), scaled like credit_metal.
    ///
    /// @param target Unit credited.
    /// @param amount Energy before scaling.
    /// @param scales A mod's multipliers for a computer owner by difficulty;
    ///        null scales as 3.1c does.
    void credit_energy(
        oa::Unit& target,
        float amount,
        const sim::unit_health::ComputerIncomeScales* scales = nullptr
    );

    struct RuntimeOrder {
        sim::simulation_state::Order order{};
        sim::ground_orders::OrderState extra;
        sim::air::AirGoal air_goal{}; // goal of an aircraft order
        AttackOrderState attack;
        ConstructionOrderState construction;
        sim::simulation_state::Unit* unit{};
        RuntimeOrder* observer_next{};
        /// Set once the order's unreachable goal was reported; not saved or hashed.
        bool path_failure_reported{};
        RuntimeOrder* bucket_next{}; // next record of the same order_buckets_ entry
    };

    // What TickHost::owned gives for an order the match does not own, and
    // TickHost::ground for a unit without a movement object, once the fault
    // is noted. Each is cleared at every such call, and what is written to
    // it goes nowhere.
    RuntimeOrder spare_order_{};
    std::unique_ptr<sim::ground_orders::GroundRuntime> spare_ground_;
    /// Returns the match-side fields of an order.
    ///
    /// @param order An order.
    /// @return Its fields, or null for an order the match does not own.
    sim::ground_orders::OrderState* owned_extra(sim::simulation_state::Order* order) noexcept;
    /// Gives the spare order in place of a refused one.
    ///
    /// @return The spare order, cleared, outside every queue.
    sim::simulation_state::Order& refused_order() noexcept;

    // The head of each pool unit's list of observing orders (through
    // RuntimeOrder::observer_next), at the unit's place in units_; null while
    // no order watches the unit. One entry per pool unit, allocated when the
    // match starts.
    std::unique_ptr<RuntimeOrder*[]> target_observers_;
    /// Returns the head of a unit's list of observing orders.
    ///
    /// @param unit Unit of the pool.
    /// @return Its entry of target_observers_, or null for a unit outside the
    ///     pool.
    RuntimeOrder** observer_head(const sim::simulation_state::Unit& unit) noexcept;
    /// Makes every order that targets the dead unit lose it, emptying the
    /// unit's list of observing orders.
    ///
    /// @param target Dead unit.
    void release_target_observers(sim::simulation_state::Unit& target);
    /// Makes every unit that remembers a dead unit as its last attacker, the
    /// dead unit itself among them, forget it (orders.guard-stale-attacker).
    /// The attacker's owner stays remembered.
    ///
    /// @param dead Slot of the dead unit.
    void forget_attacker(uint16_t dead);
    /// Makes one observing order lose its target: it is woken with the
    /// target-lost event, then no longer points at the target.
    ///
    /// @param[in,out] entry Observing order.
    /// @param target Unit it loses.
    void lose_target(RuntimeOrder& entry, const sim::simulation_state::Unit& target);
    /// Links an order into its target's list of observing orders, as the
    /// head, after taking it off the list it is already on. The order is on
    /// a unit's list exactly when that unit is its target. The order is its
    /// own listener.
    ///
    /// @param[in,out] entry Order to link.
    /// @param target Target unit; a missing or typeless one (Unit.type_index
    ///     zero) leaves the order on no list.
    void link_target_observer(RuntimeOrder& entry, sim::simulation_state::Unit* target);
    /// Takes an order out of its target's list of observing orders, leaving
    /// it without a target.
    ///
    /// @param[in,out] entry Order to unlink.
    void unlink_target_observer(RuntimeOrder& entry);
    /// Checks, in a build that keeps assertions, that an order is on a unit's
    /// observer list exactly when that unit is the order's target.
    ///
    /// @param entry Order to check.
    void check_target_observer(const RuntimeOrder& entry) const noexcept;
    std::vector<std::unique_ptr<RuntimeOrder>> orders_;
    // Bits of an order's address that pick its order_buckets_ entry.
    static constexpr unsigned order_bucket_bits = 10;
    // The records of orders_, each on the list (through
    // RuntimeOrder::bucket_next) of the entry its order's address picks, so
    // that finding an order's record walks only that list. Which entry a
    // record is on changes how long a search takes, never what it finds;
    // nothing walks the entries in turn.
    std::array<RuntimeOrder*, std::size_t{1} << order_bucket_bits> order_buckets_{};
    /// Picks the order_buckets_ entry of an order.
    ///
    /// @param order Order.
    /// @return Index into order_buckets_.
    static std::size_t order_bucket(const sim::simulation_state::Order* order) noexcept;
    /// Adds a record to the match's orders, after every other one.
    ///
    /// @param entry Record to add.
    /// @return The added record.
    RuntimeOrder& adopt_order(std::unique_ptr<RuntimeOrder> entry);
    /// Removes a record from the match's orders, keeping the others in their
    /// order. A record the match does not own is left alone.
    ///
    /// @param record Record to remove.
    void drop_order(const RuntimeOrder& record);
    SelectionState selection_;
    WindState wind_;
    sim::world_environment::WindState environment_wind_{};
    sim::ground_orders::SearchScheduler search_;
    /// pathing.tadr's searches; null with the rule off.
    std::unique_ptr<sim::ground_orders::GroupSearches> group_searches_;

    // A movement class of the 32-entry class table: the limits
    // the cell classifier reads and the class's persistent map, whose
    // projection tick is the classifier's occupancy_before_tick. Entries fill
    // in the order loaded types first name their class.
    struct MovementClassMap final : sim::ground_orders::MovementMapSampler {
        Match* match{};
        sim::unit_spawn::AssetHandle handle{};       // UnitDef.move_class
        sim::spatial_state::CellClassifier record{}; // footprint, water depths and slopes
        std::optional<sim::ground_orders::MovementMap> map;
        /// Returns the class record with the map's projection tick as its
        /// occupancy tick.
        sim::spatial_state::CellClassifier classifier() const;
        /// Classifies one movement cell for the class.
        ///
        /// @param x Cell x.
        /// @param z Cell z.
        /// @return The cell's movement class value.
        uint8_t classify_cell(int32_t x, int32_t z) override;
        /// Classifies each plot of a row for the class.
        ///
        /// @param z Plot z.
        /// @param[out] row Each plot's movement class value, from x 0.
        void classify_plot_row(int32_t z, std::span<uint8_t> row) override;
    };

    std::array<MovementClassMap, OA_MOVE_CLASS_COUNT> movement_classes_{};
    // The live unit list a search job feeds its class's map.
    std::vector<sim::ground_orders::OccupancyChange> occupancy_feed_;
    /// Allocates and builds the map of every movement class a loaded type
    /// names, before any unit stands on the map.
    ///
    /// More classes than the class table holds are noted, and those past it
    /// get no map.
    void build_movement_maps();
    /// Finds the entry of a movement class.
    ///
    /// @param movement_class The UnitDef.move_class handle.
    /// @return The entry, or null when no loaded type names the class.
    MovementClassMap* movement_class_map(sim::unit_spawn::AssetHandle movement_class);

    // Spatial registration callbacks: the map-region listeners refresh the
    // movement maps before the services see the change.
    struct MapListeners final : sim::spatial_state::Host {
        Match& match;

        /// Binds the listeners to the match whose movement maps they refresh.
        ///
        /// @param owner The match.
        explicit MapListeners(Match& owner) : match(owner) {}

        /// Passes a plot height range refresh on to the services.
        ///
        /// @param origin_minus_one Top-left cell less one (x, z).
        /// @param footprint_plus_two Size in cells plus two (x, z).
        void refresh_plot_height_range(
            std::array<int16_t, 2> origin_minus_one, std::array<int16_t, 2> footprint_plus_two
        ) override;
        /// Reclassifies a changed footprint in every movement map, then tells
        /// the services.
        ///
        /// @param cell Top-left cell (x, z).
        /// @param footprint Size in cells (x, z).
        void notify_footprint_changed(
            std::array<int16_t, 2> cell, std::array<int16_t, 2> footprint
        ) override;
        /// Reclassifies the old rectangle in the maps whose projection held the
        /// object as a wall, then tells the services.
        ///
        /// @param unit Projection of the unit that left.
        /// @param old_tick The occupancy tick the object was registered at.
        void
        notify_object_footprint_removed(sim::spatial_state::Unit& unit, uint32_t old_tick) override;
    } map_listeners_{*this};

    std::array<std::optional<std::array<uint8_t, 10>>, 10> player_alliances_;
    // Each player's sightings, over storage of one entry per unit slot for
    // the seen, radar and pad lists of every player.
    std::array<sim::detection::Sightings, OA_PLAYER_COUNT> sightings_{};
    std::vector<uint16_t> sighting_slots_;
    // Each player's seen list at its previous knowledge refresh, with room
    // for the most units that player has seen at once. Kept up whether or
    // not anyone is listening, and empty after a load, so the first refresh
    // reports every seen enemy as gained.
    std::array<std::unique_ptr<sim::detection::SightedUnit[]>, OA_PLAYER_COUNT> seen_before_;
    // How many entries each player's previous seen list holds.
    std::array<uint32_t, OA_PLAYER_COUNT> seen_before_count_{};
    // How many entries each player's previous seen list has room for.
    std::array<uint32_t, OA_PLAYER_COUNT> seen_before_room_{};
    // Scratch for one refresh that reports seen_changed, in three parts of
    // `seen_work_room_` entries: the list now, the units gained and the units
    // lost. Empty until a refresh is reported; one nobody hears writes its
    // list straight into `seen_before_`.
    std::unique_ptr<sim::detection::SightedUnit[]> seen_work_;
    // How many entries each part of the scratch has room for.
    uint32_t seen_work_room_{};
    std::vector<sim::combat_state::TargetUnit> sighting_query_;
    std::array<sim::combat_state::StrategicRefreshState, 10> strategic_states_;
    // What the strategic refresh reads of each unit type, by type index,
    // listed at the first refresh and kept for the match; null until then.
    std::unique_ptr<sim::combat_state::StrategicType[]> strategic_types_;
    std::optional<StrategicEnvironment> strategic_environment_;
    std::vector<sim::combat_state::TargetUnit> target_projection_;
    // Per player: the unit slot the weapon sweep visited last.
    std::array<uint16_t, 10> weapon_sweep_cursor_{};
    /// Re-aims one weapon slot: an interceptor at the first projectile it may
    /// intercept; a slot of a unit that fires at will at a random enemy
    /// within its range. Finding none clears the slot's target.
    ///
    /// @param unit Unit owning the slot.
    /// @param slot Weapon slot 0..2.
    void retarget_weapon_slot(sim::unit_spawn::Slot& unit, uint8_t slot);
    /// Searches a target for one weapon slot through the unit's sightings.
    ///
    /// Categories the unit's type masks resolve are required; missing ones,
    /// a unit outside the pool or an uninitialised weapon are noted, and no
    /// target is found.
    ///
    /// @param unit Unit searching.
    /// @param request Weapon slot and whether its range (else the sight
    ///     radius) bounds the search.
    /// @return The target, or null for none.
    sim::simulation_state::Unit* search_automatic_target(
        sim::simulation_state::Unit& unit, const sim::combat_state::TargetSearchRequest& request
    );
    /// Orders an unforced attack of one unit on another (issue_attack).
    ///
    /// @param source Attacker.
    /// @param target Target.
    /// @return False when the attack was refused.
    bool issue_automatic_attack(
        sim::simulation_state::Unit& source, sim::simulation_state::Unit& target
    );
    /// Finds the match's record of an order.
    ///
    /// @param order Order, or null.
    /// @return The record, or null when the match does not own the order.
    RuntimeOrder* runtime_order(const sim::simulation_state::Order* order);
    /// Finds the match's record of an order.
    ///
    /// @param order Order, or null.
    /// @return The record, or null when the match does not own the order.
    const RuntimeOrder* runtime_order(const sim::simulation_state::Order* order) const;

    /// What a transport's queue will do to its cargo.
    struct TransportQueue {
        uint32_t at_end{};    ///< units aboard once it is done
        bool loading{};       ///< has a pickup of a unit not aboard
        bool unloading{};     ///< has an unload that has not set its unit down
        uint32_t load_tick{}; ///< tick the first such pickup was given
    };

    /// Reads a transport's queue (queued_cargo_count).
    ///
    /// @param unit Transport's slot.
    /// @return What it will do.
    [[nodiscard]] TransportQueue transport_queue(uint16_t unit) const;
    /// Finds the first order of a unit's primary queue a queued click takes
    /// back. The parameters are cancel_queued_order's.
    ///
    /// @param unit Unit slot.
    /// @param kind Mission kind.
    /// @param target Target unit slot to match, 0 for any.
    /// @param point Point the order's must lie near, or null for any.
    /// @param snapped_point Whether a click snap moved the point.
    /// @return The order, or null.
    [[nodiscard]] sim::simulation_state::Order* find_queued_order(
        uint16_t unit,
        uint8_t kind,
        uint16_t target,
        const sim::ground_orders::Point* point,
        bool snapped_point
    ) const;
    /// Raises an event on every order that observes a unit.
    ///
    /// @param unit Observed unit.
    /// @param event Event bits to raise.
    void wake_target_observers(sim::simulation_state::Unit& unit, uint32_t event);
    /// Runs the damaged unit's reaction (sim::weapon_execution::retaliate) over
    /// the match's orders, AI records and categories: its observers wake
    /// with event 0x10, then it may strike back, and an attack notice is
    /// spoken.
    ///
    /// @param target Damaged unit.
    /// @param source Attacker, or null.
    void react_to_damage(sim::unit_spawn::Slot& target, sim::unit_spawn::Slot* source);
    /// Applies kind-2 damage (sim::unit_health::paralyze_action): extends the
    /// Paralyze order at the head of the primary queue, or inserts one.
    ///
    /// @param target Paralysed unit.
    /// @param amount Paralysis in ticks.
    void paralyze(sim::unit_spawn::Slot& target, int16_t amount);
    /// Builds the attack orders the attack resolution asks for and puts each
    /// at the head of its queue.
    ///
    /// @param source Attacker.
    /// @param requests Orders to build; a kind outside the attack family is
    ///     noted and ends the commit there.
    /// @return True, or false for a kind outside the attack family.
    bool commit_attack_orders(
        const sim::combat_state::AttackSource& source,
        std::span<const sim::combat_state::AttackOrderRequest> requests
    );
    /// Copies the unit types' and weapons' own rules from the inputs, points
    /// the kept inputs at the copies and hands the rules to the unit-value
    /// handlers.
    ///
    /// @param input the match's inputs
    void keep_rules(const OfflineInputs& input);
    /// Allocates the heal remainders under repair.rate exact-remainder, one
    /// entry per unit slot, and adds them to the rule state as
    /// "repair-remainders"; under any other rate it allocates and adds nothing.
    void keep_repair_remainders();
    /// Allocates what each unit slot carries of a regenerated hit point under
    /// repair.heal-per-second and adds it to the rule state as
    /// "self-heal-remainders"; with the rule off it allocates and adds nothing.
    void keep_self_heal_remainders();
    /// Sizes and adds orders.build-site-kickout's table when the rule moves
    /// units (tick_missions_kickout.cpp).
    void keep_build_site_kickout();
    /// Sets up the state the unit rules keep (units.id-reuse-delay,
    /// units.water-state-rules, units.build-rotation) once the pool and its
    /// tables exist, adding a rule-state table only for a delay above 0.
    void keep_unit_rules();
    /// Allocates pathing.tadr's searches and adds what they keep between
    /// ticks to the rule state as "group-search-turns" and
    /// "group-search-routes"; with the rule off it allocates and adds nothing.
    void keep_group_searches();
    /// Returns the yard a unit stands on: its type's, turned to its facing
    /// (unit_build_facing).
    ///
    /// @param slot The unit.
    /// @return The yard cells.
    [[nodiscard]] std::span<const uint8_t> unit_yard(sim::unit_spawn::Slot& slot) const;
    /// Returns a type's yard turned to a facing it may take.
    ///
    /// @param type Type index whose facing build_facing allowed.
    /// @param facing 1 to 3.
    /// @return The turned cells.
    [[nodiscard]] std::span<const uint8_t>
    turned_yard(uint16_t type, uint8_t facing) const noexcept;
    /// Tells whether a unit has a movement object and belongs to a player
    /// (BuildSiteOptions::own_units_player).
    ///
    /// @param unit Unit slot.
    /// @param player Player index, or no_site_units_player for none.
    /// @return True for such a unit of that player.
    [[nodiscard]] bool own_mobile_unit(uint16_t unit, uint8_t player) const noexcept;
    /// Keeps the structure gift state, and adds it to the rule-state tables,
    /// while sharing.structure-gift-rate-limit is on.
    void keep_structure_gifts();
    /// Hands over a batch of structures, each checked as end_share_gift says,
    /// and remembers how many went across this tick.
    ///
    /// @param batch the structures
    /// @return the structures handed over
    uint16_t give_structure_batch(std::span<const structure_gifts::StructureGift> batch);
    /// Hands a live unit to another player: transfer_unit and capture_unit.
    ///
    /// @param unit Unit slot.
    /// @param new_owner Player index 0..9.
    /// @param carried The state another player's machine handed over, or null.
    /// @param keep_settings Whether the copy keeps the orders the unit was given.
    void
    hand_over(uint16_t unit, uint8_t new_owner, const TransferredUnit* carried, bool keep_settings);

    OfflineInputs input_;
    // The Enhanced Mode features the match plays, so that each check is one
    // bit test. A battle benchmark may name them apart from the rules.
    data::enhanced_mode::FeatureSet enhanced_features_;
    OfflineServices& services_;
    // OfflineInputs::feature_height_high, by FeatureDef index; input_ holds its span.
    std::unique_ptr<uint8_t[]> feature_height_high_;
    // The unit types' and weapons' own rules (OfflineInputs::unit_type_rules,
    // weapon_rules), copied so the match keeps them.
    std::unique_ptr<data::match_rules::UnitTypeRules[]> unit_type_rules_;
    size_t unit_type_rule_count_{};
    std::unique_ptr<data::match_rules::WeaponTypeRules[]> weapon_rules_;
    size_t weapon_rule_count_{};
    // The heal remainders of repair.rate exact-remainder (repair_remainders).
    std::unique_ptr<sim::unit_health::RepairRemainders[]> repair_remainders_;
    size_t repair_remainder_count_{};
    // The parts of a hit point of repair.heal-per-second (self_heal_remainders).
    std::unique_ptr<uint32_t[]> self_heal_remainders_;
    size_t self_heal_remainder_count_{};
    // weapons.stacked-aircraft-damage: the last blast that reached each unit
    // slot, the blasts so far, and the aircraft over the map this tick.
    std::unique_ptr<uint32_t[]> blast_marks_;
    uint32_t blast_count_{};
    std::unique_ptr<uint16_t[]> stacked_aircraft_;
    size_t stacked_aircraft_count_{};
    uint32_t stacked_aircraft_tick_{};
    bool stacked_aircraft_listed_{};
    // Whether each unit slot's unit was killed with the unit that carried it
    // (units.transported-explode-as); null while no type has a key.
    std::unique_ptr<uint8_t[]> carried_deaths_;
    // orders.factory-repeat: one byte per unit slot. Bit 1 repeats, bit 2
    // pauses, bit 4 is a paused factory that stayed activated with an empty
    // queue. Null while the hack is off, so a save and a digest add nothing.
    factory_controls::FactoryControls factory_controls_{};
    // economy.metal-maker-auto-stop: 1 for each player whose makers rest. Null
    // while off.
    std::unique_ptr<uint8_t[]> metal_makers_;
    // orders.patrol-reclaim-thresholds: each player's metal and energy share
    // of storage, in percent.
    std::array<std::array<uint8_t, 2>, OA_PLAYER_COUNT> patrol_reclaim_shares_{};
    // sharing.percent-thresholds: one more than the percentage of storage each
    // player's metal and energy thresholds follow; 0 for a plain amount.
    std::array<std::array<uint8_t, 2>, OA_PLAYER_COUNT> share_threshold_percents_{};
    RuleState rule_state_{};
    // orders.build-site-kickout's table (build_site_kickout_spots).
    std::unique_ptr<std::array<uint16_t, 4>[]> build_site_kickout_spots_;
    size_t build_site_kickout_spot_count_{};
    // The shared wind generator of a mod's deterministic-wind rule, which
    // its rule-state table "wind-generator" keeps; null under 3.1c's wind.
    std::unique_ptr<sim::world_environment::WindGenerator> wind_generator_;
    // What units.id-reuse-delay keeps of each place of each player's unit
    // range: the tick from which it may be taken again, or with round-robin
    // the queue it waits in (sim::unit_spawn::SpawnRules reuse_ticks and
    // place_queue); none without the rule.
    std::unique_ptr<int32_t[]> slot_reuse_words_;
    size_t slot_reuse_word_count_{};
    // Radar, sonar and jammed bits per unit slot per player. Empty until the
    // first keep_player_contacts; nothing is allocated for a player no one
    // keeps after that, and the bytes are not saved or mixed into a digest.
    std::unique_ptr<uint8_t[]> player_contacts_;
    // 1 while that player's picture is kept.
    std::array<uint8_t, OA_PLAYER_COUNT> player_contacts_kept_{};
    // The tick of each picture's last scan; 0 before the first.
    std::array<uint32_t, OA_PLAYER_COUNT> player_contacts_tick_{};
    // Where each unit type's yards turned to east, north and west start in
    // turned_yard_cells_, plus one, by type index; 0 for a type that faces
    // only south. None without units.build-rotation.
    std::unique_ptr<uint32_t[]> turned_yard_starts_;
    size_t turned_yard_type_count_{};
    // The turned yards, each type's three one after another, each as long as
    // the type's own yard.
    std::unique_ptr<uint8_t[]> turned_yard_cells_;
    // Allied vision's rule state (add_allied_sight_state).
    std::array<uint8_t, allied_sight_state_bytes> allied_sight_state_{};
    // How the local view sees a replay that leaves the viewer no slot
    // (set_slotless_viewer), and whether it shows a recorded player's view.
    SlotlessViewer slotless_viewer_{SlotlessViewer::none};
    bool slotless_view_switched_{};
    // The structure gift state (sharing.structure-gift-rate-limit); null
    // while the rule is off.
    std::unique_ptr<structure_gifts::StructureGiftState> structure_gifts_;
    SpeechHooks speech_hooks_{};
    // The shot apply_shot is placing, whose aim and target unit place_shot
    // reports to event_hooks.shot_placed in place of its own; place_shot
    // clears it. Null otherwise.
    const ShotEvent* applied_shot_{};

    // Canonical World, its tables, the native side tables indexed by unit slot or
    // player, and the legacy views bound over them. Addresses are stable.
    struct State {
        /// Allocates the world, pool, type, plot, feature and projectile
        /// tables for the inputs and binds the legacy views over them.
        ///
        /// @param input Match inputs; inputs Match::input_error refuses
        ///     build the side tables without loading the types.
        /// @param features The Enhanced Mode features the inputs' rules play;
        ///     capacity sizes the unit and shot pools.
        explicit State(const OfflineInputs& input, data::enhanced_mode::FeatureSet features);
        /// Fills the UnitDef table from the FBI loader's records, or
        /// assembles each from the runtime type, and binds the category
        /// masks to this match's table.
        ///
        /// @param input Match inputs.
        void load_types(const OfflineInputs& input);
        std::unique_ptr<oa::World> world;
        std::vector<oa::Unit> units;
        std::vector<oa::UnitDef> unit_defs;
        std::vector<oa::FeatureDef> feature_defs;
        std::unique_ptr<oa::MapPlot[]> plots;
        // Weapon slots from 256 on. Null when the registry holds 256.
        std::unique_ptr<oa::WeaponDef[]> extra_weapon_defs;
        // Sides past the game state's five. Null when five or fewer are bound.
        // The World points at them and does not free them.
        std::unique_ptr<oa::Side[]> extra_sides;
        std::unique_ptr<sim::feature_runtime::PlacedFeature[]> placed_features;
        std::vector<oa::Projectile> projectiles;
        std::unique_ptr<int16_t[]> projectile_compaction_storage;
        std::span<int16_t> projectile_compaction;
        sim::weapon_execution::ProjectilePoolUsage projectile_usage{};
        std::vector<sim::unit_spawn::SlotAssets> assets;
        std::array<sim::unit_spawn::PlayerSetupState, 10> setups{};
        std::vector<sim::simulation_state::OrderQueue> orders;
        // Category objects the UnitDef category refs index (ref - 1).
        std::vector<const data::unit_definitions::UnitCategoryMask*> category_masks;
        sim::unit_spawn::Tables tables;
        std::unique_ptr<sim::unit_spawn::LegacyViews> views;
    };

    State state_;
    sim::simulation_state::World& simulation_;
    sim::unit_spawn::World& world_;
    sim::unit_spawn::legacy::Span<sim::unit_spawn::Slot> slots_;
    sim::unit_spawn::legacy::Span<sim::simulation_state::Unit> units_;
    std::vector<sim::spatial_state::Unit> spatial_units_;
    std::vector<sim::combat_state::UnitWeapons> weapons_;
    std::vector<std::optional<formats::objects3d::UnitTypeBounds>> type_bounds_;
    std::vector<std::unique_ptr<sim::ground_orders::GroundRuntime>> movement_;
    std::vector<sim::air::AirDriver> air_drivers_; // driver of each flying unit's movement object
    // Goal each mirrored air driver owns; drivers point into it, so it is
    // never resized.
    std::vector<sim::air::AirGoal> mirrored_air_goals_;
    sim::spatial_state::World spatial_;
    // Each plot's metal (MapPlot.metal) as a new extractor's rate reads it,
    // one per plot of the map; none while the inputs are refused.
    std::unique_ptr<sim::visibility_state::TerrainCell[]> plot_metal_;
    // Whether the inputs held the map's height ranges, which moving
    // collision requires.
    bool collision_terrain_{};
    // Whether project_plot_occupants has copied every plot once.
    bool occupants_projected_{};
    sim::visibility_state::PlayerSightGrid sight_;
    // Each other player's coverage counts, one per sight cell, made the
    // first time a stamp is counted for the player or a refill fills its
    // grid; empty until then. Most matches have far fewer players than ten.
    std::array<std::vector<uint16_t>, 10> other_player_coverage_;
    // Zero counts, one per sight cell: what player_coverage reads for a
    // player whose grid is not made yet.
    std::vector<uint16_t> uncounted_coverage_;
    sim::scenario::Controller scenario_;
    int32_t scenario_gravity_{}; // OTA GlobalHeader gravity, as the scenario holds it
    int32_t lava_world_{};       // OTA GlobalHeader lavaworld, as the scenario holds it
    sim::scenario::OutcomeState outcome_state_;
    sim::scenario::Outcome outcome_result_{sim::scenario::Outcome::ongoing};
    std::optional<sim::scenario::OutcomeView> outcome_view_;
    bool defeat_allowed_{};
    bool host_stays_watching_{}; ///< set_host_stays_watching
    CommanderPlacement commander_placement_{CommanderPlacement::none};
    bool load_finished_{};     ///< finish_load ran
    bool load_pass_waiting_{}; ///< run_load_pass has the load's pass to run
    uint32_t load_tick_{};     ///< Game.tick when finish_load ran
    /// finish_load found the build grids already drawn. Not stored in a keyframe.
    bool grids_drawn_before_load_pass_{};
    bool campaign_outcomes_{};
    bool multiplayer_outcomes_{};
    // Set once end_local_game ended the local player's game: its outcome
    // checks no longer run, so the defeat stands.
    bool local_game_ended_{};
    std::vector<sim::scenario::UnitStatus> outcome_unit_status_{};
    /// Runs each active slot's controller, or its watch when it has no
    /// controller, knowledge refresh and sight
    /// stamps and, when its 30-tick deadline (Player.next_economy_tick)
    /// comes due, the local slot's outcome checks, the slot's economy and the
    /// viewpoint's contact scan; then the multiplayer game's abandonment test.
    ///
    /// @quirk The deadline advances by the period, not from the current
    ///     tick.
    void update_player_slots();
    /// Runs a watched player's turn at its controller point: its seat hooks'
    /// `play`, whose return is not read. A player that is not watched, or
    /// whose hooks have no `play`, runs nothing.
    ///
    /// @param player Player index 0..9.
    void run_player_watch(uint8_t player);
    /// Runs the local slot's victory and defeat checks when its deadline
    /// comes due, then respawns the commander, makes the player a watcher or
    /// records the outcome as they ask. Nothing runs once end_local_game
    /// ended the game.
    ///
    /// @quirk A campaign's defeat is tested only while its victory is not
    ///     met, and a watcher is never tested for defeat.
    void advance_local_outcome();
    /// Tells whether a deathmatch commander can be placed: the local player
    /// has a setup block whose side names a commander.
    ///
    /// @return True when the respawn is possible.
    bool respawn_bound() const noexcept;
    /// Places a new commander of the local player's side on a random clear
    /// site once its deathmatch defeat countdown runs out, with the host's
    /// start storage and the host's start resources credited to it; then
    /// rebuilds the sight grids and lets the view reselect.
    ///
    /// With no host seated (a skirmish) the eleventh player record's setup
    /// block stands in for the host's. A commander missing from the unit
    /// catalog, or one that cannot be created, is noted and no commander
    /// comes back.
    void respawn_local_commander();
    /// Makes the defeated multiplayer player a watcher: its setup block is
    /// marked watching, mapping and line of sight go off and the sight grids
    /// are rebuilt, the other players are told its setup block, and the view
    /// asks whether to go on watching unless computer players this machine
    /// hosts still play; then, with a human left, a pending win is dropped
    /// and the view says why it must watch.
    ///
    /// @param[in,out] local_info The local player's setup block.
    void become_watcher(PlayerSetupInfo& local_info);
    /// Draws random points inside the map less a tenth of each side until
    /// one is clear for a type.
    ///
    /// @param type Commander type index.
    /// @return Signed 16.16 site as bit patterns (y zero); after 9999 draws
    ///     the last point stands, clear or not.
    std::array<uint32_t, 3> respawn_site(uint16_t type);
    /// Tells whether a respawn site is clear: the type fits at all nine
    /// points of a 3x3 grid around it spaced by the map's cell counts taken
    /// as world units, no feature covers it and, on a lava world, the ground
    /// under it is above the sea.
    ///
    /// @param type Commander type index.
    /// @param site Signed 16.16 site as bit patterns.
    /// @return True when clear.
    /// @quirk Grid points past the near map edge wrap to far cells.
    bool respawn_site_clear(uint16_t type, const std::array<uint32_t, 3>& site) const;
    /// Returns the campaign conditions' view of this match: the "Victory
    /// Condition" voice cue, the ground runtimes' movement objects and the
    /// MoveUnitToRadius query.
    ///
    /// @return The host, bound to this match.
    sim::scenario::ConditionHost scenario_condition_host();
    /// Evaluates MoveUnitToRadius: the stored map point is placed on the
    /// terrain once (a height of sim::scenario::unplaced_point_height says it is
    /// not yet), then every unit within the radius of it is tested.
    ///
    /// @param[in,out] condition The condition; its point and satisfied flag
    ///     are written.
    /// @return Whether the condition is met.
    bool move_unit_to_radius_met(sim::scenario::Condition& condition);
    // The disc-check loss; the engine has no disc check, so it stays
    // inactive.
    sim::scenario::DiagnosticLoss disc_check_loss_{};
    /// Tells every campaign condition that a unit was destroyed, running the
    /// handlers of the kinds that react to it.
    ///
    /// @param destroyed The destroyed unit.
    void scenario_unit_destroyed(sim::unit_spawn::Slot& destroyed);
    /// Tells every campaign condition that a unit was captured, running the
    /// handlers of the kinds that react to it.
    ///
    /// @param captured The captured unit, still with its former owner.
    void scenario_unit_captured(sim::unit_spawn::Slot& captured);
    // The viewer's remembered stamps of its dead units. The match keeps them
    // here and leaves Game.remembered_sight zero.
    sim::visibility_state::EyeballMemory remembered_sight_{};
    /// Returns the rules, tables and grids of this match's sight stamps.
    ///
    /// The coverage of another player than the viewpoint is made the first
    /// time a stamp is counted for that player (counted_coverage).
    sim::visibility_state::SightContext sight_context();
    /// Returns another player's coverage counts, making them, zeroed, the
    /// first time they are asked for.
    ///
    /// @param match The match (SightContext::coverage_owner).
    /// @param player Player index 0..9.
    /// @return The player's grid; none for the viewpoint, whose counts are
    ///     sight_.coverage, or for an index past the players.
    static std::span<uint16_t> counted_coverage(void* match, uint8_t player);
    sim::unit_movement::Terrain terrain_;
    std::array<std::map<uint32_t, std::vector<uint16_t>>, 10> groups_;
    SharedRandom random_;
    std::shared_ptr<void> computer_player_state_;
    // One seat's turn, when something other than the built-in computer player
    // plays it. Not saved, hashed or shared. Declared before the brains'
    // state so that state is destroyed first.
    std::array<SeatHooks, OA_PLAYER_COUNT> seat_hooks_{};
    // The draws each seat made when its build grids were seeded, kept so a
    // hook installed after that, before the first tick, still receives them.
    // Not saved or shared.
    std::array<SetUpRecord, OA_PLAYER_COUNT> setup_records_{};
    std::array<bool, OA_PLAYER_COUNT> setup_held_{};
    std::array<bool, OA_PLAYER_COUNT> setup_given_{};
    /// Hands one kept record to that seat's hook, once.
    void hand_kept_setup(uint8_t player);

    // One unit slot's sight stamp as a watch placed it: the stamp cell, band
    // and sight distance, whether it is in the watch's counts, whether the
    // unit is the player's own rather than an ally's, and which unit held
    // the slot.
    struct WatchStamp {
        int16_t center_x{};
        int16_t center_z{};
        uint8_t band{};
        int16_t sight_distance{};
        bool counted{};
        bool own{};
        uint32_t generation{};
    };

    // One player's watch (watch_player): the sightings its knowledge refresh
    // files, over storage of one entry per unit slot for the seen, radar and
    // pad lists, and its seen list at the previous refresh; and its sight
    // under `rules`, the counts of the stamps seeing each sight cell and the
    // mapped words in a grid that marks no game, with each unit slot's stamp
    // (`stamp_count` of them). Not saved, hashed or shared, and never read by
    // the simulation.
    struct PlayerWatch {
        bool on{};
        sim::detection::Sightings sightings{};
        std::unique_ptr<uint16_t[]> slots{};
        std::unique_ptr<sim::detection::SightedUnit[]> seen_before{};
        uint32_t seen_before_count{};
        uint32_t seen_before_room{};
        uint16_t rules{};
        sim::visibility_state::PlayerSightGrid sight{};
        std::unique_ptr<WatchStamp[]> stamps{};
        uint32_t stamp_count{};
    };

    std::array<PlayerWatch, OA_PLAYER_COUNT> watches_{};
    // The rules a watch started afterwards keeps its sight under
    // (set_watch_rules); none takes Game.visibility_flags at the start.
    std::optional<uint16_t> watch_rules_{};
    // What each player's last settlement paid out (settled_spending). Written
    // by update_player_economy and never read by the simulation; not saved,
    // hashed or shared.
    std::array<SettledSpending, OA_PLAYER_COUNT> settled_spending_{};
    std::shared_ptr<void> seat_state_;
    uint32_t lcg_seed_{};
    std::unique_ptr<sim::effect_particles::EffectWorld> effects_;
    formats::gaf::Sequence flash_tiers_[sim::effect_particles::flash_tier_count];
    bool effect_sequences_resolved_{};
    /// Resolves the FX.GAF effect sequences through the effect loader once
    /// any of them resolves.
    void resolve_effect_sequences();
    /// Resolves a weapon's explosion sequence.
    ///
    /// @param archive GAF archive name.
    /// @param entry Sequence name.
    /// @return The sequence, or null when either key is empty or no loader
    ///     was given.
    const formats::gaf::Sequence*
    weapon_effect_sequence(std::string_view archive, std::string_view entry) const;
    /// Resolves a weapon's water explosion sequence
    /// (WeaponDef.water_explosion_art), which holds the lava art on lava
    /// worlds.
    ///
    /// @param weapon The weapon's registry entry.
    /// @return The sequence, or null.
    const formats::gaf::Sequence*
    water_effect_sequence(const sim::combat_state::WeaponDefinition& weapon) const;
    /// Allocates the frame storage of the explosion flash tiers; each pixel
    /// is literal.
    void allocate_flash_tiers();
    /// Returns the worker's nano piece in world space, or its position
    /// without a script.
    ///
    /// @param worker Spraying unit.
    /// @param fallback Unit whose position stands in for an empty slot.
    /// @return Signed 16.16 point.
    FixedVec3
    nano_nozzle(sim::unit_spawn::Slot& worker, const sim::simulation_state::Unit& fallback);
    /// Returns the team colour a player's nanolathe streams take.
    ///
    /// @param player Player slot.
    /// @return PlayerSetupInfo.color, or -1 for a player without one.
    int32_t nano_team(uint8_t player) const noexcept;
    /// Spawns a white smoke puff.
    ///
    /// @param position Signed 16.16 point.
    void spawn_light_puff(const FixedVec3& position);
    /// Runs the per-shot tail of the projectile tick: a smoke-trail shot
    /// still in flight puffs whenever its created tick has passed and moves
    /// it on by smokedelay, then a shot dropping from above to at or below
    /// sea level over water splashes with its water art.
    ///
    /// @param[in,out] shot The flying shot.
    /// @param previous_height Its whole-unit height before this tick's move.
    void projectile_trail_effects(oa::Projectile& shot, int16_t previous_height);
    /// Draws from the match's LCG stream for the effect world.
    ///
    /// @param match The Match.
    /// @return A value in 0..0x7fff.
    static int32_t effect_lcg_rand(void* match);
    /// Draws from the match's shared stream for the effect world.
    ///
    /// @param match The Match.
    /// @param bound Exclusive upper limit.
    /// @return A value below `bound`, or 0 for a bound below 2.
    static uint32_t effect_synced_rand(void* match, uint32_t bound);
    /// Samples the terrain height grid for the effect world.
    ///
    /// @param match The Match.
    /// @param position Signed 16.16 point.
    /// @return Height in whole units.
    static int32_t effect_grid_height(void* match, const FixedVec3& position);
    /// Samples the mean plot height for the effect world.
    ///
    /// @param match The Match.
    /// @param position Signed 16.16 point.
    /// @return Height in whole units.
    static int32_t effect_ground_height(void* match, const FixedVec3& position);
    std::vector<Wreck> wrecks_;
    std::unique_ptr<SpawnBridge> bridge_;
    std::unique_ptr<TraceRecorder> trace_;
    /// Returns the runtime type fields of a unit's type.
    ///
    /// @param slot Unit; a type outside the table or without an FBI
    ///     definition is noted, and gets unresolved_fields().
    /// @return The type's fields.
    const RuntimeTypeFields& fields(sim::unit_spawn::Slot& slot) const;
    /// Returns the fields a unit whose type has none reads: a default FBI
    /// definition, runtime metadata and target masks, no movement class.
    static const RuntimeTypeFields& unresolved_fields() noexcept;
    /// Keeps the shared wind generator of a mod's deterministic-wind rule and
    /// its rule-state table; under 3.1c's wind it keeps neither.
    ///
    /// @param rule The rule.
    void keep_wind_generator(const data::match_rules::EconomyDeterministicWind& rule);
    /// Returns the shared wind generator's seed: the host's network id, or
    /// the match's random seed without a host record; 0 once it is seeded.
    ///
    /// @return The seed.
    [[nodiscard]] uint32_t shared_wind_seed() const;
    /// Notes a wind refresh that stopped on an error.
    ///
    /// @param result How the wind scheduler's run ended.
    void note_wind(sim::world_environment::WindRefresh result) noexcept;
    /// Notes the fault that stopped a unit update or an order walk.
    ///
    /// @param fault The fault, or none.
    void note_step(sim::simulation_state::StepFault fault) noexcept;
    /// Refreshes and returns a unit's spatial projection.
    ///
    /// @param slot Unit to project.
    /// @return The unit's projection.
    sim::spatial_state::Unit& project_spatial(sim::unit_spawn::Slot& slot);
    /// Fills one unit's spatial projection from its unit (flags, links,
    /// owner state), as prepare_spatial_state does for every unit.
    ///
    /// @param match The Match.
    /// @param[in,out] projected The unit's projection.
    static void fill_spatial_unit(void* match, sim::spatial_state::Unit& projected);
    /// Returns the entry of a runtime type table that holds a unit's type.
    ///
    /// The entry the unit's type reference (Unit.def) indexes is tried first;
    /// otherwise the table is searched.
    ///
    /// @param types Runtime types.
    /// @param unit Unit whose type is looked up.
    /// @return The entry's index, or nullopt when no entry holds the type.
    static std::optional<std::size_t> type_entry(
        std::span<const sim::unit_spawn::Type> types, const sim::simulation_state::Unit& unit
    );
    /// Starts TargetCleared(slot) on the unit's script, as clearing a weapon
    /// target does.
    ///
    /// @param unit Unit whose weapon lost its target.
    /// @param slot Weapon slot 0..2.
    void target_cleared(oa::Unit& unit, uint8_t slot);
    /// Returns the paralysis hooks whose target_cleared runs the unit's
    /// TargetCleared script.
    sim::unit_health::ParalysisHooks weapon_target_hooks();
    /// Clears a weapon slot's unit or ground target, then runs
    /// TargetCleared.
    ///
    /// @param slot Unit owning the weapon.
    /// @param index Weapon slot 0..2; another is noted and changes nothing.
    void stop_weapon(sim::unit_spawn::Slot& slot, uint32_t index) override;
    /// Brings stood-down weapon slots back: an enabled slot carrying the
    /// stand-down bit loses it and its target.
    ///
    /// @param slot Unit owning the weapons.
    /// @param index Weapon slot 0..2, or 3 for all three.
    void release_tracked_weapons(sim::unit_spawn::Slot& slot, uint8_t index);
    /// Moves the unit from its squad's member list (swapping the last member
    /// into its place) to the end of another squad's.
    ///
    /// @param slot Unit to move; one without an owner, or an owner outside the
    ///     ten players, is noted and moves nothing.
    /// @param group Squad number; 0xffffffff (-1) joins none.
    void assign_squad(sim::unit_spawn::Slot& slot, uint32_t group) override;
    /// Sets up a new unit's weapon slots from its type's three weapons, with
    /// their muzzle offsets from the Query and AimFrom scripts.
    ///
    /// @param slot New unit.
    /// @param runtime Its match-side state; without an instance this is noted
    ///     and arms nothing, and a host callback that clears a weapon
    ///     definition is noted and leaves the slots unarmed.
    void initialize_weapons(sim::unit_spawn::Slot& slot, SlotRuntime& runtime) override;
    /// Sets a new unit's metal extraction rate from the plots under its
    /// footprint, calling SetSpeed on its script.
    ///
    /// @param slot New unit.
    /// @param runtime Its match-side state.
    void initialize_extraction_rate(sim::unit_spawn::Slot& slot, SlotRuntime& runtime) override;
    /// Builds a new unit's movement object, with an air driver for a can-fly
    /// type: local, or a mirrored copy for a unit another player's
    /// simulation runs.
    ///
    /// @param slot New mobile unit; an unresolved movement class, or a slot
    ///     without a typed unit, is noted.
    /// @return Handle of the movement object, or 0 when noted.
    sim::unit_spawn::AssetHandle create_movement(sim::unit_spawn::Slot& slot) override;
    /// Settles a new unit's height when it stands in the ground layer: on
    /// the terrain, or the higher of the terrain and the waterline for a
    /// hovering one, for an upright type; at the waterline for a floater;
    /// else through the movement object's ground fit, which also sets the
    /// pitch and bank from the slope under the model's ground plate. Aircraft
    /// take the ground fit like any other type.
    ///
    /// A ground fit without a movement object or a model, or a hovering one
    /// without the platform clock, is noted and fits nothing.
    ///
    /// @param slot New unit.
    /// @quirk A hovercraft's fit takes the higher of the terrain and the sea
    ///        at each corner plus its bob, and nothing lifts the result back
    ///        to the surface: one created in the first 60 ticks, while its
    ///        bob has not yet faded, can start just under the sea.
    void fit_spawn_height(sim::unit_spawn::Slot& slot) override;
    /// Registers a unit's footprint and bucket on the map; collision can
    /// change flags on units inserted before.
    ///
    /// @param slot Unit to register; a registration the spatial state rejects
    ///     is noted.
    void register_occupancy(sim::unit_spawn::Slot& slot) override;
    /// Moves a unit on an occupancy layer. A new cell or layer moves its
    /// footprint, bucket and sight; otherwise only the position changes.
    ///
    /// @param slot Unit to move.
    /// @param x Signed 16.16 x.
    /// @param y Signed 16.16 y.
    /// @param z Signed 16.16 z.
    /// @param layer Occupancy layer (1 ground, 2 air).
    void
    place_unit(sim::unit_spawn::Slot& slot, int32_t x, int32_t y, int32_t z, uint8_t layer = 1);
    /// Returns the model bounds of a unit's type.
    ///
    /// @param unit Unit.
    /// @return The bounds, or null for a type without a model.
    const formats::objects3d::UnitTypeBounds*
    bounds_for(const sim::simulation_state::Unit& unit) const;
    /// Shares a new unit through multiplayer.unit_created while the run flag
    /// is set; without a handler then, this is noted.
    ///
    /// @param slot New unit.
    void notify_created(sim::unit_spawn::Slot& slot) override;
    /// Shares a building (bmcode 0) created finished, after its creation,
    /// as a unit its own work finished (the two-argument notify_finished
    /// with the unit as its builder).
    ///
    /// @param slot New unit.
    void notify_finished(sim::unit_spawn::Slot& slot) override;
    /// Shares a finished unit through multiplayer.unit_finished while the
    /// run flag (Game.session_flags bit 0) is set and the unit is simulated
    /// here; otherwise, or with the entry null, nothing is shared.
    ///
    /// @param unit Finished unit.
    /// @param builder Unit whose work finished it, or the unit itself.
    void notify_finished(sim::unit_spawn::Slot& unit, sim::unit_spawn::Slot& builder);
    /// Runs the builder link on a unit whose build is complete: its build
    /// progress becomes finished (Unit.build_remaining 0) and it is flagged
    /// for the construction redraw, a type that activates when built is
    /// activated, and the unit's construction event wakes its orders. A
    /// unit simulated here is then set down off the pad that carries it,
    /// unless it is a building, and its completion is shared
    /// (notify_finished).
    ///
    /// @param unit Finished unit; must be live.
    /// @param builder Unit whose work finished it, or the unit itself.
    void link_built_unit(sim::unit_spawn::Slot& unit, sim::unit_spawn::Slot& builder);
    /// Reports a unit the spawn placed to event_hooks.unit_created, then to
    /// unit_created_by with `builder`, then, for a building (bmcode 0) created
    /// finished, to unit_finished as finished by itself, as the spawn shares
    /// it.
    ///
    /// @param slot The new unit's slot; null reports nothing.
    /// @param finished Whether the request created the unit finished.
    /// @param builder Slot of the unit whose work started it, or 0 when no
    ///     unit made it.
    void report_created(const sim::unit_spawn::Slot* slot, bool finished, uint16_t builder);
    /// Reports a unit finished to event_hooks.unit_finished, once from its
    /// creation on, whichever path finishes it first.
    ///
    /// @param unit Finished unit slot.
    /// @param builder Slot of the unit whose work finished it; `unit` for a
    ///     building created finished.
    void report_finished(uint16_t unit, uint16_t builder);
    /// Reports an order its handler ended, just before the scheduler removes
    /// it, to event_hooks.order_ended.
    ///
    /// @param match the match, as OrderEnds::context
    /// @param unit unit carrying the order
    /// @param order order about to be removed
    /// @param done true when the handler finished the order, false when it failed
    static void report_order_end(
        void* match, const oa::Unit& unit, const sim::simulation_state::Order& order, bool done
    );
    /// Supplies the match's unit links, spatial buckets and carry events.
    struct CarryAccess;
    /// Supplies the match's units, plots and features to the blast walk.
    struct BlastAccess;
    /// Sets or clears state flags with their scripts, sounds, observer wake
    /// and sharing.
    ///
    /// @param slot Unit whose flags change.
    /// @param mask State flag bits.
    /// @param enabled True sets them, false clears them.
    void set_activation(sim::unit_spawn::Slot& slot, uint8_t mask, bool enabled) override;
    /// Switches the movement layer. A layer of exactly 1 stops the unit,
    /// levels its attitude with no velocity change and deactivates it; any
    /// other activates it.
    ///
    /// @param s Unit.
    /// @param g Its movement object.
    /// @param layer New occupancy layer.
    /// @quirk The layer is compared unmasked and only its low bits are
    ///     stored, after the activation change.
    void set_movement_layer(
        sim::unit_spawn::Slot& s, sim::ground_orders::GroundRuntime& g, uint8_t layer
    );
    /// Tells whether a player sees a unit under a reading of the counts,
    /// for unit_visible and unit_shown.
    ///
    /// @param player Player index; one outside the table is noted and sees
    ///     nothing.
    /// @param unit Unit slot; a type without bounds is noted and not seen.
    /// @param reading The simulation's reading of the counts or the player's.
    /// @return True when seen.
    bool
    unit_in_sight(uint8_t player, uint16_t unit, sim::visibility_state::SightReading reading) const;

    /// What a point is tested against: the counts of the stamps seeing each
    /// sight cell, the mapped words and the player whose bit a point outside
    /// line of sight reads, and whether the rules keep line of sight.
    struct SightReadings {
        std::span<const uint16_t> coverage{};
        std::span<const uint16_t> mapped{};
        uint8_t mapped_player{};
        bool line_of_sight{};
    };

    /// Tells whether a player sees a unit, as unit_in_sight does, testing
    /// each corner of the unit against `readings`, or against the match's
    /// own sight through point_in_sight when `readings` is null.
    ///
    /// @param player Player index; one outside the table is noted and sees
    ///     nothing.
    /// @param unit Unit slot; a type without bounds is noted and not seen.
    /// @param readings The sight to test against, or null for the match's.
    /// @param reading The simulation's reading of the counts or the player's.
    /// @return True when seen.
    bool unit_seen(
        uint8_t player,
        uint16_t unit,
        const SightReadings* readings,
        sim::visibility_state::SightReading reading
    ) const;
    /// Tells whether a point is seen under one sight: with line of sight,
    /// the count of its cell; without, the mapped bit of `mapped_player`.
    ///
    /// @param readings The sight.
    /// @param position Signed 16.16 point as bit patterns.
    /// @param reading The simulation's reading of the counts or the player's.
    /// @return True when seen; false past the grid.
    bool point_in_readings(
        const SightReadings& readings,
        const std::array<uint32_t, 3>& position,
        sim::visibility_state::SightReading reading
    ) const;
    /// Returns the watch of a player that has one and no controller.
    ///
    /// @param player Player index 0..9.
    /// @return The watch, or null.
    [[nodiscard]] const PlayerWatch* active_watch(uint8_t player) const;
    /// Returns the sight a watch keeps of its player, as SightReadings.
    ///
    /// @param followed The watch.
    /// @param player Its player.
    /// @return The watch's counts, its mapped words with its player's bit,
    ///     and its line-of-sight rule.
    [[nodiscard]] SightReadings
    watch_readings(const PlayerWatch& followed, uint8_t player) const noexcept;
    /// Fills a watch's sight grids as the match's start fills its own, under
    /// the watch's rules, and makes room for one stamp per unit slot.
    ///
    /// @param[in,out] followed The watch, its rules already set.
    /// @param player Its player.
    void start_watch_sight(PlayerWatch& followed, uint8_t player);
    /// Stamps, moves and takes out a watched player's sight in the watch's
    /// own grids, for every unit slot, as the match's own sight does for the
    /// player's units under the watch's rules.
    ///
    /// @param player Player index 0..9; a player with no watch changes
    ///     nothing.
    void update_watch_sight(uint8_t player);
    /// Tells whether a point counts as seen for a picture's line-of-sight
    /// pass: point_seen_by the pass's player, or for a watched picture player
    /// its watch's sight in every pass, its allies' included. Under allied
    /// vision the watch counts the allies' units too.
    ///
    /// @param picture The player whose picture is scanned.
    /// @param viewer The player whose sight the pass reads.
    /// @param position Signed 16.16 point as bit patterns.
    /// @return True when seen.
    bool picture_point_seen(
        uint8_t picture, uint8_t viewer, const std::array<uint32_t, 3>& position
    ) const;
    /// Tells whether a player sees a point under a reading of the counts,
    /// for point_visible and point_shown.
    ///
    /// @param player Player index 0..9.
    /// @param position Signed 16.16 point as bit patterns.
    /// @param reading The simulation's reading of the counts or the player's.
    /// @return True when seen.
    bool point_in_sight(
        uint8_t player,
        const std::array<uint32_t, 3>& position,
        sim::visibility_state::SightReading reading
    ) const;
    /// Stamps a unit's sight on its owner's grids.
    ///
    /// @param slot Unit; one without a type or owner is noted and stamps
    ///     nothing.
    void update_sight(sim::unit_spawn::Slot& slot) override;
    /// Moves a unit's sight stamp to where it now stands.
    ///
    /// @param slot Unit; one without a type or owner is noted and stamps
    ///     nothing.
    void update_moving_sight(sim::unit_spawn::Slot& slot);
    /// Moves the sight stamp of every live unit in the player's range, as the
    /// player loop does each tick.
    ///
    /// @param player Player record.
    void update_player_sight(const oa::Player& player);
    /// Reports a unit's creation to the mission's conditions.
    ///
    /// @param slot New unit.
    void notify_scenario_created(sim::unit_spawn::Slot& slot) override;
    /// Returns the world position of a unit's script piece.
    ///
    /// @param slot Unit; one without an instance is noted and gives the
    ///     unit's position.
    /// @param piece COB piece index.
    /// @return Signed 16.16 x, y, z bit patterns.
    std::array<uint32_t, 3>
    piece_world_position(sim::unit_spawn::Slot& slot, uint32_t piece) override;
    /// Returns the 16-bit heading of a horizontal vector.
    ///
    /// @param x Signed x component as a bit pattern.
    /// @param z Signed z component as a bit pattern.
    /// @return Heading in 65536ths of a turn.
    uint16_t direction_to(uint32_t x, uint32_t z) override;
    /// Returns the horizontal length of a vector.
    ///
    /// @param x Signed x component as a bit pattern.
    /// @param z Signed z component as a bit pattern.
    /// @return Length of (x, z).
    uint32_t distance(uint32_t x, uint32_t z) override;
    /// Returns the integer terrain height at a map position.
    ///
    /// @param x Signed 16.16 map x as a bit pattern.
    /// @param z Signed 16.16 map z as a bit pattern.
    /// @return Terrain height in whole units.
    int32_t sample_terrain_height(uint32_t x, uint32_t z) override;
    /// Opens or closes a factory yard, updating the footprint occupancy and
    /// the unit's yard bit (build_flags bit 2).
    ///
    /// @param slot Factory.
    /// @param value Nonzero opens the yard, zero closes it.
    void set_yard_open(sim::unit_spawn::Slot& slot, int32_t value) override;
};
} // namespace oa::sim::match_runtime
