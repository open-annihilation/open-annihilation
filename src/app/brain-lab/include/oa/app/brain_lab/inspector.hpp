// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the Brain Lab unit inspector shows of one unit, as the end of a tick
// left it: its owner, health and place, its state flags and standing
// orders, its order queues, the route its navigator holds, its weapons'
// reloads and targets, its script's running threads and its pieces, and the
// rows the inspector draws from them and from the order lines the unit was
// given. The game reads the unit from its match; nothing here reads the match.
#pragma once

#include "oa/app/brain_lab/streams.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// The weapon slots a unit has.
inline constexpr std::size_t brain_lab_weapon_slots = 3;

/// One order of an inspected unit's queue, as the game's record holds it.
struct BrainLabOrder {
    std::string kind{};  ///< the order's name; empty when the kind is not a known one
    std::string build{}; ///< the unit name of the type it builds; empty for any other order
    int32_t remaining{}; ///< units a factory's build order still has to build
    uint16_t target{};   ///< the target unit, or 0 for none
    int32_t x{};         ///< the order's point, map pixel
    int32_t z{};         ///< map pixel
};

/// An inspected unit's primary and secondary order queues.
struct BrainLabOrders {
    std::vector<BrainLabOrder> primary{};   ///< the primary queue, head first
    std::vector<BrainLabOrder> secondary{}; ///< the secondary queue, head first
    bool primary_truncated{};               ///< the primary queue was longer than the copy
    bool secondary_truncated{};             ///< the secondary queue was longer than the copy
};

/// One of an inspected unit's weapons.
struct BrainLabWeapon {
    /// The weapon's key, or its name; empty for a slot without a weapon.
    std::string name{};
    uint16_t reload{};      ///< ticks before it may fire again
    int32_t reload_time{};  ///< ticks a whole reload takes
    uint16_t target_unit{}; ///< the unit it aims at, or 0
    bool ground{};          ///< it aims at a point on the ground
    int32_t ground_x{};     ///< that point, world x
    int32_t ground_z{};     ///< that point, world z
    bool aimed{};           ///< its Aim script has answered that it is aimed
    uint8_t stockpile{};    ///< shots it holds in stock
};

/// What one of a script's threads is doing.
enum class BrainLabThreadState : uint8_t {
    running,  ///< it runs at the next step
    sleeping, ///< it sleeps
    turning,  ///< it waits for a piece to finish turning
    moving,   ///< it waits for a piece to finish moving
    calling,  ///< it waits for a script it called to return
};

/// One running thread of an inspected unit's script.
struct BrainLabThread {
    /// The script it runs: the one whose code holds the thread's place.
    std::string script{};
    BrainLabThreadState state{}; ///< what it does
    int32_t sleep{};             ///< ticks of sleep left, while it sleeps
    std::string piece{};         ///< the piece it waits for, while it waits on a turn or a move
    uint8_t axis{};              ///< the axis it waits on: 0 x, 1 y, 2 z
};

/// One piece of an inspected unit's script.
struct BrainLabPiece {
    std::string name{};              ///< its name in the script
    std::array<int32_t, 3> offset{}; ///< its move along x, y and z, signed 16.16 model units
    std::array<uint16_t, 3> turn{};  ///< its turn about x, y and z, 65536 to a whole turn
    bool hidden{};                   ///< the script hides it
};

/// One thing a game tells of its own units, such as a caster's mana.
struct BrainLabFact {
    std::string label{}; ///< what it is, in the language shown
    std::string value{}; ///< its value
};

/// An inspected unit, as the end of a tick left it.
struct BrainLabUnit {
    uint16_t id{};         ///< its slot; 0 when no unit is inspected
    uint32_t tick{};       ///< the tick it was read at
    uint16_t type_index{}; ///< its type's index
    std::string type{};    ///< its type's unit name, such as ARMCOM
    std::string name{};    ///< the words the player sees for its type
    uint8_t owner{};       ///< the owning player, 0 to 9
    /// Its slot no longer holds it: what shows is its last reading.
    bool gone{};
    uint32_t gone_tick{};              ///< the tick it was found gone
    int32_t health{};                  ///< hit points it has
    int32_t max_health{};              ///< hit points its type has
    int32_t built{};                   ///< how finished it is, 0 to 100
    std::array<int32_t, 3> position{}; ///< map pixels: x, height and z
    uint16_t heading{};                ///< 65536 to a whole turn
    /// Its state flags, one word each, such as `live` or `cloak-running`.
    std::vector<std::string> flags{};
    uint8_t move_stance{}; ///< its standing move order: 0 hold, 1 manoeuvre, 2 roam
    uint8_t fire_stance{}; ///< its standing fire order: 0 hold, 1 return, 2 at will
    /// What the game tells of it besides, in the order it shows them.
    std::vector<BrainLabFact> facts{};
    BrainLabOrders orders{}; ///< its primary and secondary queues
    bool moves{};            ///< it has a movement object, and so a navigator
    /// The route its navigator holds, in its order, world x and z.
    std::vector<std::array<int32_t, 2>> path{};
    bool searching{}; ///< its navigator waits for a path
    std::array<BrainLabWeapon, brain_lab_weapon_slots> weapons{}; ///< its weapon slots
    bool scripted{};                                              ///< its type runs a script
    std::vector<BrainLabThread> threads{};                        ///< the script's running threads
    std::vector<BrainLabPiece> pieces{};                          ///< the script's pieces
};

/// How the inspector draws a row.
enum class BrainLabRowTone : uint8_t {
    heading, ///< a part's heading
    field,   ///< a label and its value
    quiet,   ///< a value that tells of nothing: none, and the like
    refused, ///< an order the engine refused the unit
    gone,    ///< the unit is gone
};

/// The parts of the inspector, each under its heading but the first; a
/// person can collapse each but the first.
enum class BrainLabSection : uint8_t {
    unit,      ///< the owner, health, place, standing orders and flags
    orders,    ///< the order queue
    secondary, ///< the secondary queue
    path,      ///< the route
    weapons,   ///< the weapons
    given,     ///< the orders the seat gave it
    threads,   ///< the script's threads
    pieces,    ///< the script's pieces
};

/// How many parts the inspector has.
inline constexpr std::size_t brain_lab_sections = 8;

/// A set of the inspector's parts: bit `1 << section` for each it holds.
using BrainLabSections = uint16_t;

/// Returns a section's bit in a set of sections.
///
/// @param section the section
/// @return its bit
[[nodiscard]] constexpr BrainLabSections brain_lab_section_bit(BrainLabSection section) noexcept {
    return static_cast<BrainLabSections>(1U << static_cast<unsigned>(section));
}

/// Returns a section's word, for automation and the preferences.
///
/// @param section the section
/// @return unit, orders, secondary, path, weapons, given, threads or pieces
[[nodiscard]] std::string_view brain_lab_section_word(BrainLabSection section) noexcept;

/// One row of the inspector.
struct BrainLabRow {
    BrainLabRowTone tone{};    ///< how it is drawn
    std::string label{};       ///< the words on its left; a heading's words
    std::string value{};       ///< the words on its right
    BrainLabSection section{}; ///< the part it belongs to; a heading's own part
    std::string count{};       ///< a heading's count, such as `14`; empty for none
};

/// The words the inspector shows, in the language shown.
struct BrainLabInspectorWords {
    std::string inspector{};    ///< the inspector's name, for automation
    std::string close{};        ///< its close button
    std::string owner{};        ///< the owner's label
    std::string health{};       ///< the health's label
    std::string built{};        ///< the label of how finished it is
    std::string position{};     ///< the place's label
    std::string stance{};       ///< the standing orders' label
    std::string flags{};        ///< the state flags' label
    std::string orders{};       ///< the primary queue's heading
    std::string secondary{};    ///< the secondary queue's heading
    std::string path{};         ///< the route's heading
    std::string searching{};    ///< a navigator that waits for a path
    std::string weapons{};      ///< the weapons' heading
    std::string reload{};       ///< a weapon's reload label
    std::string target{};       ///< a weapon's target label
    std::string stockpile{};    ///< a weapon's stock label
    std::string brain_orders{}; ///< the heading of the orders the seat gave it
    std::string threads{};      ///< the script threads' heading
    std::string pieces{};       ///< the pieces' heading
    std::string none{};         ///< a part with nothing in it
    std::string no_script{};    ///< a unit whose type runs no script
    std::string gone{};         ///< a unit that is gone: `{tick}` takes the tick
    std::string running{};      ///< a running thread
    std::string sleeping{};     ///< a sleeping thread: `{tick}` takes the tick it wakes on
    std::string turning{};      ///< a thread waiting on a turn: `{piece}` takes the piece
    std::string moving{};       ///< a thread waiting on a move: `{piece}` takes the piece
    std::string calling{};      ///< a thread waiting on a script it called
    std::string hidden{};       ///< a hidden piece
    std::string more{};         ///< a queue longer than the copy
};

/// Returns a unit's standing orders as the brain API words them.
///
/// @param move the standing move order: 0 hold, 1 manoeuvre, 2 roam
/// @param fire the standing fire order: 0 hold, 1 return, 2 at will
/// @return such as `move manoeuvre · fire at_will`; an order outside them
///     reads its number
[[nodiscard]] std::string brain_lab_stance_text(uint8_t move, uint8_t fire);

/// Returns one order of a queue as the inspector shows it: its mission,
/// what it builds and how many, its target and its point.
///
/// @param order the order
/// @return such as `BuildingBuild ARMSOLAR 1024, 768` or `Attack #251`
[[nodiscard]] std::string brain_lab_order_text(const BrainLabOrder& order);

/// Returns a 16.16 value as the inspector shows it: whole, or with one
/// decimal digit when it has a part.
///
/// @param value the value, signed 16.16
/// @return such as `0`, `3.5` or `-12.3`
[[nodiscard]] std::string brain_lab_fixed_text(int32_t value);

/// Returns an angle in whole degrees, from 0 to 359.
///
/// @param angle the angle, 65536 to a whole turn
/// @return the degrees
[[nodiscard]] int32_t brain_lab_degrees(uint16_t angle) noexcept;

/// Returns the rows the inspector shows for a unit, top to bottom: the
/// owner, health, how finished it is when it is not, its place and
/// heading, its standing orders and flags; then its orders, secondary
/// orders, route, weapons, the order lines its seat gave it newest first
/// (in words a person reads: brain_lab_shown_text), its script's threads
/// and its pieces, each under a heading with its count. Every row names
/// its part.
///
/// @param unit the unit
/// @param owner the owning seat's number and player, such as `1 Built-in · Hard`
/// @param given the order lines the unit was given, oldest first
/// @param words the words
/// @return the rows
[[nodiscard]] std::vector<BrainLabRow> brain_lab_inspector_rows(
    const BrainLabUnit& unit,
    std::string_view owner,
    const std::deque<BrainLabLine>& given,
    const BrainLabInspectorWords& words
);

} // namespace oa::app
