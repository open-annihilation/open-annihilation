// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a game answers for the brain in one seat. Each game fills one table for
// each seat, and a brain's Lua reaches the game only through it. Every function
// is always set: a game that lacks something answers that it has none.
#pragma once

#include "oa/base/layout/types.h"
#include "oa/sim/brains/game_library.hpp"
#include "oa/sim/brains/logs.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

struct lua_State;

namespace oa::sim::brains {
/// The fields a game publishes without a separate weapon or feature table.
struct PublishedType {
    std::string_view unit_name;
    std::string_view display_name;
    int32_t build_cost_metal{};
    int32_t build_time{};
    int32_t weapon_range{};
    int32_t max_velocity_fixed{};
    int16_t footprint_x{};
    int16_t footprint_z{};
    int16_t min_water_depth{-10000};
    int8_t bm_code{};
    float metal_make{};
    bool builder{};
    bool can_attack{};
    bool can_fly{};
    bool can_move{};
    bool commander{};
};

struct FieldValue;
/// The three collections indexed by a brain.
enum class DefinitionKind : uint8_t { unit = 1, weapon = 2, feature = 3 };

/// A builder's lists use a count followed by that many type numbers for each type.
struct BuildOptions {
    std::span<const uint16_t> list{};
    std::span<const uint16_t> menu{};
    uint32_t types{};
    uint32_t cap{};
    bool builder{};
    bool downloads_allowed{};
};

/// A method installed directly in the sandbox. The seat is in the Lua registry.
using SeatMethod = int (*)(lua_State*);

/// Published map dimensions, in cells and world units.
struct MapSize {
    int32_t cells_x{};
    int32_t cells_z{};
    int32_t world_x{};
    int32_t world_z{};
    bool known{};
};

/// Most players a game has.
inline constexpr uint8_t most_players = 10;
/// Most units one player has in any game.
inline constexpr std::size_t most_own_units = 10'000;

/// What a unit handle names, as one seat sees it.
enum class UnitStanding : uint8_t {
    absent, ///< no such unit
    gone,   ///< a unit that is no more, in a slot that belongs to the seat
    own,    ///< one of the seat's units
    other,  ///< another player's unit
};

/// One value a brain reads of a unit.
enum class UnitField : uint8_t {
    owner,
    type_index,
    type_name,
    x,
    y,
    z,
    position,
    heading,
    health,
    health_percent,
    max_health,
    build_remaining,
    finished,
    building,
    armed,
    selectable,
    live,
    dying,
    active,
    cloaked,
    mobile,
    squad,
    move_order,
    fire_order,
    kills,
    monarch,
};

/// The value of one field. A text lasts until the next call.
struct UnitValue {
    enum class Kind : uint8_t {
        none,   ///< the game does not know it
        whole,  ///< `whole` is a whole number
        truth,  ///< `whole` is 0 or 1
        fixed,  ///< `whole` is a 16.16 fixed value
        number, ///< `number`
        text,   ///< `text`
        place,  ///< `place`
    };
    Kind kind{Kind::none};
    int64_t whole{};
    float number{};
    std::string_view text{};
    oa::FixedVec3 place{};
};

/// What changes when one of a player's units is made or goes.
struct UnitChanges {
    /// The tick of the match.
    uint32_t tick{};
    /// Units the player has made so far.
    uint32_t made{};
    /// Units the player has now.
    uint32_t count{};
    /// How many unit types the match has, the unused type 0 among them.
    uint32_t types{};
};

/// One player as a brain sees them.
struct PlayerRow {
    /// True when the player is in the game.
    bool in_use{};
    bool computer{};
    /// True while the player has a unit.
    bool alive{};
    /// True when the player only watches.
    bool watching{};
    /// Whether this row may carry a start from the game facts.
    bool has_start{};
    std::string_view name{};
    /// -1 when the game does not say.
    int32_t side{-1};
    int32_t team{-1};
    int32_t colour{-1};
    /// Empty when the game does not say.
    std::string_view side_name{};
};

/// One resource a brain reads, in the game's own units.
struct ResourceAmount {
    /// A literal, or storage that outlives the call that wrote it.
    const char* name{};
    /// What the store holds now, and how much it can hold.
    float stored{};
    float storage{};
    /// Income, demand and payment per second at the last settlement.
    float produced{};
    float requested{};
    float spent{};
    /// Produced less requested.
    double surplus{};
    /// False leaves every figure unknown.
    bool known{};
    /// False leaves `spent` unknown even when `known` is true.
    bool spent_known{};
};

/// Most resources one read reports.
inline constexpr int32_t resource_list_cap = 8;

/// What the game's own computer player has noted for a seat.
struct Knowledge {
    /// The tick of its last look.
    uint32_t tick{};
    int32_t builders{};
    oa::FixedVec3 base{};
    /// Finished own units of each type. Null when it counts none.
    const int16_t* owned{};
    uint32_t types{};
};

struct ContactEntry;

/// A seat's published list, valid until the next read.
struct SeenUnits {
    const uint16_t* seen{};
    uint32_t seen_count{};
    uint32_t refreshed_tick{};
    bool known{};
};

/// The size of a seat's sight and exploration grids in cells.
struct SightSize {
    int32_t width{};
    int32_t height{};
};

/// One order for the game.
///
/// The name and detail pointers last for the call. `target` is -1 when the
/// order names no unit.
struct PlayedOrder {
    const char* name{};
    uint16_t slot{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    bool has_point{};
    int32_t target{-1};
    /// A count, a standing value, a weapon slot, or a spell value.
    int32_t number{};
    /// A cloak or activation flag.
    bool flag{};
    /// Extra text, such as a build type's name. Null when there is none.
    const char* detail{};
    /// A resolved type index, or -1 when the order names the type by `detail`.
    int32_t type{-1};
    bool queued{};
    int32_t weapon_slot{};
};

/// One game's answers for one seat.
///
/// Every function is called as `fn(context, ...)`. `unanswered_seat_hooks`
/// gives the table a game starts from, in which every answer is that the game
/// has no such thing.
struct SeatHooks {
    GameLibrary library{};
    uint32_t seed{};
    uint32_t (*random)(void*, uint32_t){};
    void (*section)(void*, const char*){};
    void (*set_tick)(void*, uint32_t){};
    uint8_t (*say)(void*, std::string_view, uint8_t, uint8_t){};
    SeatMethod head_order{};
    SeatMethod background_order{};
    int (*orders)(lua_State*, uint16_t, bool){};
    int (*reaches)(lua_State*, uint16_t, const oa::FixedVec3&, int){};

    /// Optional match reports, logs and shadow comparison.
    void (*release)(struct Seat&){};
    void (*prints)(Seat&){};
    void (*line)(Seat&, std::string_view){};
    void (*instructions)(Seat&){};
    void (*begin_turn)(Seat&, uint32_t, bool){};
    void (*end_turn)(Seat&){};
    void (*call)(Seat&, const char*, const int64_t*, uint32_t){};
    void (*debug)(Seat&, const char*, uint32_t){};
    void (*pause)(Seat&, const char*, uint32_t){};
    void (*integer)(Seat&, int64_t, int64_t, int64_t){};
    void (*floating)(Seat&, uint64_t){};
    /// An order the game is about to be asked, for the seat's log. A game
    /// whose own calls write their lines leaves this alone.
    void (*order)(Seat&, const PlayedOrder&){};
    LogHooks (*log)(const Seat&){};
    bool (*stream_ready)(const Seat&){};
    void (*setup_draw)(Seat&, uint32_t, uint32_t){};

    /// The game's own record of the seat.
    void* context{};
    /// The game's name, for a message.
    const char* game{};
    /// True when one unit of a player is its monarch, which `unit.monarch` tells.
    bool monarchs{};
    /// The game checks target visibility itself when it plays the order.
    bool checks_targets{};
    /// True when `me.refused_assignments` counts.
    bool counts_refused_assignments{};

    /// The game resolves build names and offers the extra order methods.
    bool named_orders{};
    /// The game checks its builder lists before taking an order.
    bool (*can_build)(void*, uint16_t slot, uint16_t type){};
    /// An absolute activation that leaves the unit unchanged costs no order.
    bool (*activation_already)(void*, uint16_t slot, bool active){};
    /// Plays one checked order. A refusal counts against the turn limit.
    bool (*play_order)(void*, const PlayedOrder*){};
    /// Writes the Classic stance, leaving a negative field unchanged.
    bool (*write_stance)(void*, uint16_t slot, int32_t move, int32_t fire){};
    /// Whether Classic may write the stance before this seat is installed.
    bool (*classic_stance)(void*, bool granted){};
    /// A shadow records the two standing orders as one refusal.
    bool (*records_refusals)(void*){};
    void (*record_refusal)(void*, const char*, uint16_t){};

    /// A game with a fixed list publishes it for the lifetime of the seat.
    std::span<const PublishedType> types{};
    std::span<const uint16_t> menu{};
    /// A live table also supports iteration and weapon damage. Count includes
    /// the reserved unit slot and any empty weapon slots.
    bool live_tables{};
    uint32_t (*definition_count)(void*, DefinitionKind){};
    std::string_view (*definition_name)(void*, DefinitionKind, uint32_t){};
    bool (*definition_field)(void*, DefinitionKind, uint16_t, std::string_view, FieldValue&){};
    bool (*weapon_damage)(void*, uint16_t weapon, uint16_t type, int32_t& amount){};
    /// Menu and list storage lasts until the next query.
    BuildOptions (*build_options)(void*, uint16_t builder){};
    bool has_build_list{};
    bool has_menu{};
    bool has_strengths{};
    const uint8_t* (*strengths)(void*, uint16_t){};
    /// A tool can publish dimensions even when there is no terrain to query.
    MapSize map{};
    /// Reads live dimensions when the host supplies a world.
    MapSize (*map_size)(void*, MapSize){};
    /// Game-specific map fields and methods, after shared dimension checks.
    int (*map_field)(lua_State*, std::string_view){};
    SeatMethod (*map_method)(std::string_view){};
    /// Placement and network input methods return nil in a game without them.
    SeatMethod site{};
    SeatMethod place{};
    SeatMethod grid{};
    SeatMethod unit_set{};

    /// What a slot and a generation name for this seat.
    ///
    /// @param context the game's record
    /// @param slot unit slot
    /// @param generation the unit that holds the slot, counted from the match's start
    UnitStanding (*unit_standing)(void* context, uint16_t slot, uint32_t generation){};
    /// The generation of the unit `slot` holds now. 0 in a game that keeps none.
    uint32_t (*unit_generation)(void* context, uint16_t slot){};
    /// Reads one field of a unit the seat may read.
    ///
    /// @param context the game's record
    /// @param slot unit slot
    /// @param field the field
    /// @param[out] out the value, `none` on entry
    void (*unit_field)(void* context, uint16_t slot, UnitField field, UnitValue* out){};
    /// Reads where a unit stands, without asking whether the seat may know.
    ///
    /// @return false when the game has no such unit
    bool (*unit_place)(void* context, uint16_t slot, oa::FixedVec3* out){};
    /// Writes the slots of the seat's units, in slot order.
    ///
    /// @param context the game's record
    /// @param[out] out receives the slots
    /// @param room how many `out` can hold
    /// @return how many were written
    uint32_t (*own_units)(void* context, uint16_t* out, uint32_t room){};
    /// How many units the seat has.
    uint32_t (*unit_count)(void* context){};
    /// What tells whether the seat's units are still the ones counted last.
    ///
    /// @return false when the game does not count a seat's units by type
    bool (*unit_changes)(void* context, UnitChanges* out){};
    /// Adds one to `by_type` for each of the seat's units.
    ///
    /// @param context the game's record
    /// @param by_type one count for each type, 0 on entry
    /// @param types how many counts there are
    /// @return how many slots were walked
    uint32_t (*count_types)(void* context, uint32_t* by_type, uint32_t types){};
    /// One word of a type's category line.
    ///
    /// @param context the game's record
    /// @param type unit type
    /// @param index the word, from 0
    /// @param[out] out the word
    /// @return false past the last word
    bool (*type_category)(void* context, uint16_t type, uint32_t index, std::string_view* out){};
    /// Most units the seat may have.
    ///
    /// @return false when the game does not say
    bool (*unit_limit)(void* context, int32_t* out){};

    /// The match's tick.
    ///
    /// @return false when the game does not say
    bool (*match_tick)(void* context, uint32_t* out){};
    /// Reads one player.
    ///
    /// @param context the game's record
    /// @param player player index
    /// @param[out] out the player, cleared on entry
    /// @return false when the game shows no players
    bool (*player)(void* context, uint8_t player, PlayerRow* out){};
    /// Whether `player` counts `other` as an ally.
    ///
    /// @param context the game's record
    /// @param player player index
    /// @param other player index
    /// @param[out] out true for an ally
    /// @return false when the game does not say
    bool (*allied)(void* context, uint8_t player, uint8_t other, bool* out){};
    /// Writes the seat's resources in the order the game draws them.
    ///
    /// @param context the game's record
    /// @param[out] out receives one entry for each resource
    /// @param room how many `out` can hold
    /// @return how many were written
    int32_t (*resources)(void* context, ResourceAmount* out, int32_t room){};
    /// Reads what the game's own computer player has noted for this seat.
    ///
    /// @return false when there is no such record
    bool (*knowledge)(void* context, Knowledge* out){};
    /// The tick until which a builder that captures holds its build orders.
    ///
    /// @return false when the game has no such rule
    bool (*builds_held_until)(void* context, uint32_t* out){};
    /// How many units stand in a squad, 0 to 9.
    ///
    /// @return false when the game could not say
    bool (*squad_size)(void* context, uint32_t squad, uint32_t* out){};
    /// Writes the units of a squad.
    ///
    /// @param context the game's record
    /// @param squad 0 to 9
    /// @param settled true to leave out of squad 0 a unit that is dying or not yet counted out
    /// @param[out] out receives the slots
    /// @param room how many `out` can hold
    /// @param[out] used how many were written
    /// @return false when the game could not say
    bool (*squad_members)(
        void* context, uint32_t squad, bool settled, uint16_t* out, uint32_t room, uint32_t* used
    ){};
    /// Puts one of the seat's units in a squad.
    ///
    /// @return false when the game keeps no squads
    bool (*set_squad)(void* context, uint16_t slot, uint32_t squad){};

    /// The published enemy slots and their refresh turn.
    SeenUnits (*sightings)(void*){};
    /// A direct sight check, or the check for reading a field. A field
    /// read must not add a scripted visibility query to a turn's log.
    bool (*sees_unit)(void*, uint16_t slot, bool field_read){};
    bool (*sees_point)(void*, const oa::FixedVec3&){};
    bool (*nearest)(
        void*, int32_t x, int32_t z, bool widened, bool skip_submerged, uint16_t* slot
    ){};
    SightSize (*grid_size)(void*){};
    bool (*grid_cell)(void*, std::size_t cell, bool explored){};
    /// Keep the radar picture from now on, and read its slots and turn.
    void (*keep_contacts)(void*){};
    std::span<const uint8_t> (*contacts)(void*){};
    bool (*contacts_tick)(void*, uint32_t* tick){};
    bool (*enemy_contact)(void*, uint16_t slot, uint8_t picture, ContactEntry* out){};
    /// Full awareness may enumerate these slots and filter them by owner.
    uint32_t (*world_slots)(void*){};
    bool (*occupied)(void*, uint16_t slot, int player){};
    /// The unfiltered type and place of a published slot, if available.
    bool (*raw_sighting)(void*, uint16_t slot, uint16_t* type, oa::FixedVec3* place){};
};

/// The table a game starts from: no units, no players and no answers.
///
/// @param context the game's record of the seat
/// @param game the game's name
/// @return the table, with every function set
[[nodiscard]] SeatHooks unanswered_seat_hooks(void* context, const char* game) noexcept;

} // namespace oa::sim::brains
