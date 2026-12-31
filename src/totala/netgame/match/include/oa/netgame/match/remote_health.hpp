// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Keeps the health and build progress shown of other players' units current
// between their full records (ui.remote-health-sync).
//
// A unit's own machine tells the machines whose player sees it how its health
// changed by repair and regeneration, which no 3.1c record carries, and how
// far its building is. The receiver only shows it: Unit.health and
// Unit.build_remaining stay as the game's own records leave them.

#include "oa/core/world.h"
#include "oa/netgame/private_channel.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace oa::netgame::match {

/// The health a finished unit shows when its building ends while its last record had it unfinished.
///
/// @param health Unit.health as this machine has it; below 0 counts as 0.
/// @param build_remaining Unit.build_remaining just before the end.
/// @param lost Damage a copy already at 0 could not take.
/// @param maximum The most health the unit shows.
/// @return The health, at most `maximum`; it may be below 0.
[[nodiscard]] int32_t
finished_health(int32_t health, float build_remaining, int32_t lost, int32_t maximum) noexcept;

/// The health and build progress one machine tells and shows.
class RemoteHealth {
  public:

    /// What the exchange needs of the match.
    struct Host {
        void* context{};
        /// Tells whether a player sees a unit.
        bool (*in_sight)(void* context, uint8_t player, uint16_t unit){};
    };

    /// A message ready to go to one player.
    struct Outgoing {
        uint8_t recipient{}; ///< Player slot.
        RemoteHealthMessage message{};
    };

    /// Forgets everything and takes the match's unit table.
    ///
    /// @param world Match world.
    /// @param host The match's answers.
    void start(const World& world, const Host& host);

    /// Drops what is kept of a unit slot whose unit was created or died.
    ///
    /// @param unit Unit slot.
    void forget(uint16_t unit) noexcept;

    /// Notes a damage or healing event just before it applies.
    ///
    /// @param world Match world, the unit's health still as it was.
    /// @param unit Unit slot hit.
    /// @param amount The event's amount.
    /// @param kind The event's damage kind.
    /// @param heard Another machine sent it, so every machine applies it.
    /// @param now_ms The clock, milliseconds.
    void health_changing(
        const World& world,
        uint16_t unit,
        uint16_t amount,
        uint8_t kind,
        bool heard,
        uint32_t now_ms
    ) noexcept;

    /// Notes that the building of another machine's unit ends, just before its
    /// build progress is cleared here.
    ///
    /// @param world Match world.
    /// @param unit Unit slot.
    void finishing(const World& world, uint16_t unit) noexcept;

    /// Notes that a full record of a unit simulated here went to every player.
    ///
    /// @param world Match world.
    /// @param unit Unit slot.
    void full_record_sent(const World& world, uint16_t unit) noexcept;

    /// Notes that a full record of another machine's unit applies here.
    ///
    /// @param world Match world.
    /// @param unit Unit slot.
    /// @param owner_tick The game tick its machine sent it at.
    void full_record_read(const World& world, uint16_t unit, uint32_t owner_tick) noexcept;

    /// Returns the next message due, at most one each 50 ms.
    ///
    /// @param world Match world.
    /// @param self The local player whose units are told of.
    /// @param recipients Bit n set for each player slot n that is told.
    /// @param now_ms The clock, milliseconds.
    /// @return The message, or nothing when none is due. It counts as sent only once sent() is called.
    [[nodiscard]] std::optional<Outgoing>
    next(const World& world, uint8_t self, uint16_t recipients, uint32_t now_ms);

    /// Notes that a message of next() went out.
    ///
    /// @param out The message.
    /// @param now_ms The clock, milliseconds.
    void sent(const Outgoing& out, uint32_t now_ms) noexcept;

    /// Takes a message of another player's machine.
    ///
    /// @param world Match world.
    /// @param sender Player slot of the sender.
    /// @param viewer Player slot whose sight decides what is shown.
    /// @param message The message.
    /// @param now_ms The clock, milliseconds; ignored in a replay, which counts ticks.
    /// @param replay A replay plays.
    /// @return Records taken.
    uint32_t apply(
        const World& world,
        uint8_t sender,
        uint8_t viewer,
        const RemoteHealthMessage& message,
        uint32_t now_ms,
        bool replay
    ) noexcept;

    /// Returns the health to show for a unit.
    ///
    /// @param world Match world.
    /// @param unit Unit slot.
    /// @param viewer Player slot whose sight decides.
    /// @return The health, 0 to the unit's most; nothing to show Unit.health.
    [[nodiscard]] std::optional<int16_t>
    shown_health(const World& world, uint16_t unit, uint8_t viewer) const noexcept;

    /// Returns the build progress to show for an unfinished unit.
    ///
    /// @param world Match world.
    /// @param unit Unit slot.
    /// @param viewer Player slot whose sight decides.
    /// @return What remains, less than Unit.build_remaining; nothing to show that.
    [[nodiscard]] std::optional<float>
    shown_build_remaining(const World& world, uint16_t unit, uint8_t viewer) const noexcept;

    /// Tells whether a unit's damage smoke is out of date: the health shown is 66 % or more.
    ///
    /// @param world Match world.
    /// @param unit Unit slot.
    /// @param viewer Player slot whose sight decides.
    /// @return True to leave the smoke out.
    [[nodiscard]] bool
    hides_damage_smoke(const World& world, uint16_t unit, uint8_t viewer) const noexcept;

  private:

    /// Waits for a while to pass on a clock that wraps.
    struct Pace {
        uint32_t last{};
        bool started{};

        /// Tells whether the while has passed, or was never begun.
        ///
        /// @param now The clock.
        /// @param interval The while, on that clock.
        /// @return True when it has.
        [[nodiscard]] bool due(uint32_t now, uint32_t interval) const noexcept {
            return !started || now - last >= interval;
        }

        /// Begins the while again.
        ///
        /// @param now The clock.
        void mark(uint32_t now) noexcept {
            last = now;
            started = true;
        }
    };

    /// A unit simulated here, as the other machines know it.
    struct Told {
        bool known{};
        bool finished{};
        uint16_t type{};
        int32_t health{};          ///< Unit.health at the last look
        int32_t building_change{}; ///< repair and damage only this machine saw while it was built
        uint32_t changed_at{};     ///< the clock at the last change only this machine saw
        std::array<int16_t, OA_PLAYER_COUNT> change{};  ///< change each player waits for
        std::array<uint8_t, OA_PLAYER_COUNT> percent{}; ///< build percentage each player was told
        uint16_t due{}; ///< bit n set while player n waits for a record
    };

    /// Another machine's unit, as it is shown.
    struct Shown {
        bool known{};
        uint16_t type{};
        uint8_t owner{};
        std::optional<int32_t> health{}; ///< unclamped, so that late changes still add up
        std::optional<float> build_remaining{};
        int32_t lost{}; ///< damage Unit.health, already 0, could not take
        bool finished{};
        std::optional<uint32_t> full_record_tick{};
        bool hit{};
        uint32_t hit_at_ms{};
        uint32_t hit_at_tick{};
    };

    /// Takes a unit as the other machines know it now, with nothing to tell.
    ///
    /// @param[out] told What is kept of the unit.
    /// @param unit The unit.
    /// @param as_created The others know it as its creation left it, not as a full record has it.
    void meet(Told& told, const Unit& unit, bool as_created) noexcept;
    /// Drops what was kept of a unit when another unit stands in its slot.
    ///
    /// @param[in,out] shown What is kept of the slot.
    /// @param unit The unit in it.
    void meet(Shown& shown, const Unit& unit) noexcept;
    /// Notes that a unit simulated here is built.
    ///
    /// @param[in,out] told What is kept of the unit.
    /// @param unit The unit.
    /// @param now_ms The clock, milliseconds.
    void finish(Told& told, const Unit& unit, uint32_t now_ms) noexcept;
    /// Looks the units over and lists those with something to tell.
    ///
    /// @param world Match world.
    /// @param self The local player whose units are told of.
    /// @param recipients Bit n set for each player slot n that is told.
    /// @param now_ms The clock, milliseconds.
    void look(const World& world, uint8_t self, uint16_t recipients, uint32_t now_ms);
    /// Returns what is shown of a unit in place of its own state.
    ///
    /// @param world Match world.
    /// @param unit Unit slot.
    /// @param viewer Player slot whose sight decides.
    /// @return The correction, or null for none.
    [[nodiscard]] const Shown*
    correction(const World& world, uint16_t unit, uint8_t viewer) const noexcept;
    /// Tells whether a player sees a unit.
    ///
    /// @param player Player slot.
    /// @param unit Unit slot.
    /// @return The host's answer; false without a host.
    [[nodiscard]] bool in_sight(uint8_t player, uint16_t unit) const;

    Host host_{};
    std::vector<Told> told_;
    std::vector<Shown> shown_;
    std::vector<uint16_t> waiting_; ///< units with a record due, by slot
    std::array<uint32_t, OA_PLAYER_COUNT> next_unit_{};
    std::array<Pace, OA_PLAYER_COUNT> recipient_pace_{};
    uint16_t recipients_{};
    Pace look_pace_{};
    Pace message_pace_{};
    uint8_t next_recipient_{};
};

} // namespace oa::netgame::match
