// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sharing Load and Unload clicks out among several selected transports: which
// transport a click goes to, and when the command is over.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::sim::transport_groups {

/// One selected transport as a click finds it.
struct Transport {
    uint16_t unit{}; ///< unit slot, never 0
    /// Where it will be when it takes the order up, in 1/256 world units: its
    /// own place, or with a queued click the end of its queue.
    int64_t x{};
    int64_t z{};
    uint32_t aboard{};       ///< units aboard now
    uint32_t at_queue_end{}; ///< units aboard once its queue is done
    bool room{};             ///< has room for the click's unit
    bool can_take{};         ///< the click's order on the unit is a pickup for it
    bool loading{};          ///< has a pickup queued
    bool unloading{};        ///< has an unload queued
    uint64_t first_pickup{}; ///< PickupLog number of its longest-held cargo, 0 for none known
    uint64_t load_given{};   ///< PickupLog number of the load it was given, 0 for none known
    uint32_t load_tick{};    ///< tick its first queued pickup was given, without a load_given
};

/// The transport a click goes to.
struct Choice {
    uint16_t unit{};  ///< its slot, 0 for none
    bool new_round{}; ///< every transport had its click: another round begins

    bool operator==(const Choice&) const = default;
};

/// The command whose clicks are being shared out.
enum class Command : uint8_t {
    none,
    load,    ///< an armed Load
    unload,  ///< an armed Unload
    pick_up, ///< a default or Move click on a unit, resolved to a pickup
};

/// A set of unit slots. It has a place for every slot there can be, so it holds
/// whatever a match's unit limit is.
class SlotSet {
  public:

    /// Empties the set.
    void clear() { words_.fill(0); }

    /// Adds a slot.
    ///
    /// @param slot unit slot
    void insert(uint16_t slot) { words_[slot / word_bits] |= uint64_t{1} << (slot % word_bits); }

    /// Tells whether a slot is in the set.
    ///
    /// @param slot unit slot
    /// @return true when it is
    [[nodiscard]] bool contains(uint16_t slot) const {
        return (words_[slot / word_bits] >> (slot % word_bits) & 1) != 0;
    }

    /// Takes out the slots another set does not have.
    ///
    /// @param other the other set
    void keep_only(const SlotSet& other);

  private:

    static constexpr std::size_t word_bits = 64;
    static constexpr std::size_t slot_count = std::size_t{UINT16_MAX} + 1;
    std::array<uint64_t, slot_count / word_bits> words_{};
};

/// Remembers which transports and units had a click while one command lasts.
class Shares {
  public:

    /// Forgets everything.
    void reset();
    /// Follows the command and the selection before a click is shared out.
    ///
    /// A new command, an empty selection or a transport added to it starts
    /// over. A transport that leaves the selection, as one that died does,
    /// keeps the clicks of the others.
    ///
    /// @param command command of the click
    /// @param selected slots of the selected transports, ascending
    void follow(Command command, std::span<const uint16_t> selected);

    /// Returns the command being shared out.
    ///
    /// @return the command, none before the first
    [[nodiscard]] Command command() const { return command_; }

    /// Tells whether a transport had a click this round.
    ///
    /// @param transport unit slot
    /// @return true after note_given named it
    [[nodiscard]] bool used(uint16_t transport) const;
    /// Tells whether a unit was given to a transport under this command.
    ///
    /// @param cargo unit slot
    /// @return true after note_given named it
    [[nodiscard]] bool given(uint16_t cargo) const;
    /// Records an order given to a choice.
    ///
    /// @param choice the transport, and whether a round began with it
    /// @param cargo slot of the unit to load, 0 for an unload
    void note_given(Choice choice, uint16_t cargo);
    /// Ends the round or the command once a load was given.
    ///
    /// @param transports the transports as they stand after the order
    /// @param queued whether the click was queued with Shift
    /// @return true when the command is over; its shares are forgotten,
    ///     except those of a pick_up, which has no command to end
    bool finish_load(std::span<const Transport> transports, bool queued);
    /// Ends the round or the command once an unload was given.
    ///
    /// @param transports the transports as they stand after the order
    /// @param queued whether the click was queued with Shift
    /// @return true when the command is over; its shares are forgotten
    bool finish_unload(std::span<const Transport> transports, bool queued);

  private:

    Command command_{};
    SlotSet selected_{};
    SlotSet used_{};  // transports that had a click this round
    SlotSet given_{}; // units given to a transport
};

/// Chooses the transport a Load click goes to: the nearest one with room.
///
/// A transport without a click this round comes first, and for a click that is
/// not queued one without a queued pickup comes before that. Of two as near,
/// the lower slot is chosen.
///
/// @param transports the selected transports
/// @param cargo slot of the unit to load; it never loads itself
/// @param x unit's x in 1/256 world units
/// @param z unit's z in 1/256 world units
/// @param queued whether the click was queued with Shift
/// @param shares what the command gave out before
/// @return the transport; none when the unit was given out already or no
///     transport can take it
[[nodiscard]] Choice choose_loader(
    std::span<const Transport> transports,
    uint16_t cargo,
    int64_t x,
    int64_t z,
    bool queued,
    const Shares& shares
);

/// Chooses the transport an Unload click goes to: the one that loaded first.
///
/// A transport without a click this round comes first, and for a click that is
/// not queued one without a queued unload comes before that. Transports with
/// cargo aboard go in the order they picked it up, those with no known pickup
/// after them. A queued click may then choose one still on its way to its
/// cargo, in the order the loads were given.
///
/// @param transports the selected transports
/// @param queued whether the click was queued with Shift
/// @param shares what the command gave out before
/// @return the transport; none when none has cargo for the click
[[nodiscard]] Choice
choose_unloader(std::span<const Transport> transports, bool queued, const Shares& shares);

/// Tells whether a transport has cargo an Unload click can set down.
///
/// @param transport the transport
/// @param queued whether the click was queued with Shift: the cargo at the
///     end of the queue counts, not the cargo aboard
/// @return true with cargo
[[nodiscard]] bool has_cargo(const Transport& transport, bool queued);

/// What the log knows of one unit. The match keeps one for each unit slot.
struct UnitLog {
    /// One number the log gave.
    struct Entry {
        uint64_t number{}; ///< 0 for none
        uint16_t with{};   ///< the transport of a pickup, the unit type of a load
    };

    Entry pickup{}; ///< its own pickup by a transport
    Entry load{};   ///< the load it was given, as a transport
};

/// Numbers pickups and the loads given, so that transports unload in the order
/// they loaded.
class PickupLog {
  public:

    /// Records a unit taken aboard.
    ///
    /// @param[in,out] cargo the unit's entry
    /// @param transport slot of the transport that has it
    /// @param keep_first keeps the number when the same transport moves the
    ///     unit to another piece, as a crane does onto the deck
    void note_attached(UnitLog& cargo, uint16_t transport, bool keep_first);

    /// Forgets a unit set down.
    ///
    /// @param[in,out] cargo the unit's entry
    static void note_detached(UnitLog& cargo) { cargo.pickup = {}; }

    /// Returns the number of a unit's pickup.
    ///
    /// @param cargo the unit's entry
    /// @param transport slot of the transport it is aboard
    /// @return the number, 0 when the log has no such pickup
    [[nodiscard]] static uint64_t pickup(const UnitLog& cargo, uint16_t transport);
    /// Records a load given to a transport.
    ///
    /// @param[in,out] transport the transport's entry
    /// @param type its unit type, which tells a reused slot apart
    /// @param keep_first keeps the number of a load given before that is
    ///     still queued
    void note_load_given(UnitLog& transport, uint16_t type, bool keep_first);

    /// Forgets the loads given to a transport, once none is queued.
    ///
    /// @param[in,out] transport the transport's entry
    static void forget_load_given(UnitLog& transport) { transport.load = {}; }

    /// Returns the number of the load given to a transport.
    ///
    /// @param transport the transport's entry
    /// @param type its unit type
    /// @return the number, 0 when the log has none
    [[nodiscard]] static uint64_t load_given(const UnitLog& transport, uint16_t type);

  private:

    uint64_t last_pickup_{};
    uint64_t last_load_{};
};

/// What one machine's player has shared out in a match.
struct Orders {
    Shares shares{};
    PickupLog log{};
};

} // namespace oa::sim::transport_groups
