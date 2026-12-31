// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The buildings a player has queued, told to that player's allies on other
// machines for their order overlays (ui.allied-build-queues). It is a private
// chat message of 65 bytes with its own layout:
//
//   +0 0x05  +1 0x00  +2 0x60  +3 0x41  +4 version 2  +5 kind
//   +6 u32 number  +10 u32 base  +14 u16 part  +16 u16 parts  +18 count
//   +19 five sites of 9 bytes  +64 0
//
// A site is u16 type, u16 across, u16 down, u16 height, in map pixels, and a
// byte whose low two bits are the facing and whose top bit takes the site off.
//
// Only a machine whose player looks at the queues is told them. It says so
// with a status message, and its answers name the last list it holds whole;
// what changed since that list then goes as changes, or the whole list where
// that is no longer than the changes. Nothing here reaches the simulation.

#include "oa/core/player.h"
#include "oa/netgame/private_channel.hpp"

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace oa::netgame {

inline constexpr uint8_t private_sub_allied_queue = 0x60;
inline constexpr uint8_t queue_message_version = 2;
inline constexpr std::size_t queue_sites_per_message = 5;
inline constexpr std::size_t queue_sites_max = 1200; ///< the most sites a player's list holds
inline constexpr std::size_t queue_parts_max = queue_sites_max / queue_sites_per_message;

/// One building waiting in a builder's orders. Lists hold them in this order, each once.
struct QueuedSite {
    uint16_t across{}; ///< map pixels from the left
    uint16_t down{};   ///< map pixels from the top
    uint16_t height{};
    uint16_t type_index{}; ///< Unit.type_index of the building
    uint8_t facing{};      ///< quarter turns, 0 to 3

    friend auto operator<=>(const QueuedSite&, const QueuedSite&) = default;
};

/// What a queue message is for.
enum class QueueMessageKind : uint8_t {
    whole = 1,   ///< a part of a whole list
    changes = 2, ///< a part of the changes to the list `base` names
    status = 3,  ///< what the sender wants and holds
};

/// A site as a message carries it.
struct QueueChange {
    QueuedSite site{};
    bool taken_off{};

    friend bool operator==(const QueueChange&, const QueueChange&) = default;
};

/// QueueMessage.base of a status message.
inline constexpr uint32_t queue_status_wants = 1;   ///< the sender wants this machine's sites
inline constexpr uint32_t queue_status_answers = 2; ///< the sender tells this machine its own

/// One queue message.
struct QueueMessage {
    QueueMessageKind kind{QueueMessageKind::status};
    uint32_t number{}; ///< the list's number; in a status the last one held whole, or 0
    uint32_t base{};   ///< the list changes start from; in a status the queue_status bits
    uint16_t part{};
    uint16_t parts{};
    uint8_t count{};
    std::array<QueueChange, queue_sites_per_message> sites{};
};

/// Tells whether a record is a queue message of the version read here.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @return true for a private chat record with this message's sub-id, size and version
[[nodiscard]] bool is_queue_message(const uint8_t* record, std::size_t size) noexcept;

/// Reads a queue message.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @param[out] out the message; left unchanged on failure
/// @return ok; truncated below 65 bytes; bad_argument for a null pointer, another record or a field
///         outside its range
[[nodiscard]] WireError
decode_queue_message(const uint8_t* record, std::size_t size, QueueMessage* out) noexcept;

/// Writes a queue message as a 65-byte chat record.
///
/// @param message the message
/// @param[out] out private_record_bytes of storage for the record
void encode_queue_message(const QueueMessage& message, uint8_t* out) noexcept;

/// Puts a list in its order, each site once, and cuts it at queue_sites_max.
///
/// @param[in,out] sites the list
void order_queued_sites(std::vector<QueuedSite>& sites);

/// One player's list on its way to one ally.
class QueueSender {
  public:

    /// Hears which list the ally holds whole; 0 for none.
    void answered(uint32_t number);
    /// Starts sending a list, unless one is on its way or the ally holds this one.
    ///
    /// @param sites the list, in order
    /// @param number its number, not 0
    /// @return true when it has something to send
    bool start(std::span<const QueuedSite> sites, uint32_t number);

    /// Stops what is on its way.
    void stop() noexcept { sending_ = false; }

    /// Tells whether a list is on its way.
    [[nodiscard]] bool sending() const noexcept { return sending_; }

    /// Counts the parts of what is on its way, at least 1.
    [[nodiscard]] uint16_t parts() const noexcept;

    /// Gives a part of what is on its way.
    [[nodiscard]] QueueMessage part(uint16_t index) const;

  private:

    std::vector<QueuedSite> held_;  ///< the list the ally holds
    std::vector<QueuedSite> newer_; ///< the list on its way
    std::vector<QueueChange> changes_;
    uint32_t held_number_{};
    uint32_t number_{};
    uint32_t base_{};
    QueueMessageKind kind_{QueueMessageKind::whole};
    bool sending_{};
};

/// One ally's list as it arrives.
class QueueReceiver {
  public:

    /// Takes a part.
    ///
    /// @param message a message that is not a status
    /// @return true when the ally should be answered: a list is whole, was held already, or its
    ///         base is not held
    bool take(const QueueMessage& message);

    /// The number to answer with: the list held, or 0 to ask for a whole one.
    [[nodiscard]] uint32_t answer() const noexcept { return lost_ ? 0 : number_; }

    /// Tells whether no list ever came whole.
    [[nodiscard]] bool empty() const noexcept { return number_ == 0; }

    /// The sites of the list held, in order.
    [[nodiscard]] std::span<const QueuedSite> sites() const noexcept { return sites_; }

  private:

    std::vector<QueuedSite> sites_;
    std::vector<QueueChange> pending_;
    std::vector<uint8_t> have_; ///< 1 for each part of the pending list that came
    uint32_t number_{};
    uint32_t pending_number_{};
    uint32_t pending_base_{};
    QueueMessageKind pending_kind_{QueueMessageKind::whole};
    std::size_t pending_size_{};
    bool lost_{}; ///< changes came to a list not held
};

/// The queued sites this machine's player and the allies tell each other.
class AlliedQueues {
  public:

    /// What a step works from.
    struct Step {
        uint32_t now_ms{}; ///< a clock that wraps
        bool wanted{};     ///< the player looks at the allies' sites
        bool paused{};     ///< the game stands still, so a silent ally's list is kept
        /// The transport id of each ally on another machine, by slot; 0 for every other slot.
        std::array<uint32_t, OA_PLAYER_COUNT> allies{};
    };

    /// Lists the local player's queued sites, in any order.
    using Collect = std::function<void(std::vector<QueuedSite>&)>;
    /// Sends one 65-byte record to a transport id; false when it was not queued.
    using Send = std::function<bool(uint32_t, std::span<const uint8_t>)>;

    /// Sends what is due.
    void step(const Step& step, const Collect& collect, const Send& send);

    /// Takes a queue message; one from a slot the last step did not count as an ally is dropped.
    ///
    /// @param slot the sender's player slot
    /// @param record the record, type byte first
    /// @param size its length in bytes
    void receive(uint8_t slot, const uint8_t* record, std::size_t size);

    /// The sites an ally on another machine has queued, as far as this machine knows.
    [[nodiscard]] std::span<const QueuedSite> sites(uint8_t slot) const noexcept;

    /// Forgets every ally, for a new match. Numbers go on from where they were.
    void clear();

  private:

    struct Ally {
        uint32_t id{};
        QueueSender sender;
        QueueReceiver receiver;
        uint32_t asked_ms{};  ///< when it last wanted the sites
        uint32_t heard_ms{};  ///< when it last told its own
        uint32_t status_ms{}; ///< when the last status went to it
        uint32_t round_ms{};  ///< when the last part of the list went to it
        uint16_t next_part{};
        bool wants{};
        bool known{};       ///< it has sent a queue message
        bool status_sent{}; ///< it has had one status at least
        bool answer_due{};
    };

    /// Sends an ally's next message, if one is due.
    ///
    /// @param[in,out] ally the ally
    /// @param send the sender
    /// @param[out] sent true when a message went
    /// @return false when the connection took none
    bool send_next(Ally& ally, const Send& send, bool& sent);

    std::array<Ally, OA_PLAYER_COUNT> allies_{};
    std::vector<QueuedSite> own_;
    uint32_t now_ms_{};
    uint32_t looked_ms_{};
    uint32_t number_{};
    uint32_t credit_{}; ///< thousandths of a message that may go now
    uint8_t next_ally_{};
    bool wanted_{};
    bool looked_{};
    bool started_{};
};

} // namespace oa::netgame
