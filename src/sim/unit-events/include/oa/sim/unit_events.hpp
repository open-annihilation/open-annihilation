// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A hit told to another seat, the percentage a killed unit reports, and the
// moment an order loses the unit it was watching. The records and the numbers
// that differ between games are the caller's: this module names none of them.
#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>

namespace oa::sim::unit_events {

/// The whole of a percentage.
inline constexpr int32_t whole_percent = 100;
/// Lowest percentage a killed unit reports when the formula runs.
inline constexpr int32_t minimum_killed_percent = 1;

/// What a caller supplies for a hit told to another seat.
///
/// None of these numbers is chosen here. A zero mask refuses nothing.
struct HitPolicy {
    uint8_t record_type{};     ///< type byte of a hit told to another seat
    uint32_t healing_kind{};   ///< kind that heals; compared whole when scaling
    uint32_t kept_kind{};      ///< kind not told to another seat; compared whole
    uint32_t scaling_flag{};   ///< bit of the target's state flags that enables the scale
    int32_t scaling_limit{};   ///< amounts at or above this are not scaled
    uint8_t mirrored_status{}; ///< owner status whose hit is told to another seat
    uint32_t required_flags{}; ///< gate bits that must all be set, or the hit is refused
    uint32_t refused_flags{};  ///< gate bits that refuse the hit when any is set
};

/// Returns a unit's health after a heal.
///
/// @param health current health, signed
/// @param amount heal amount, read as an unsigned word
/// @param maximum_health the type's maximum
/// @return the sum, capped at the maximum by an unsigned compare
[[nodiscard]] constexpr int16_t
healed_health(int16_t health, int16_t amount, uint32_t maximum_health) noexcept {
    auto sum = static_cast<uint32_t>(static_cast<uint16_t>(amount)) +
               static_cast<uint32_t>(static_cast<int32_t>(health));
    if (maximum_health <= sum)
        sum = maximum_health;
    return static_cast<int16_t>(static_cast<uint16_t>(sum));
}

/// Builds a hit, scaling the amount the way the caller asks.
///
/// For a kind other than the healing kind: a target whose state flags carry
/// the policy's scaling bit, and whose amount is below the policy's limit,
/// scales by its type's 16.16 damage scale (a signed 64-bit product, shifted
/// right 16, the low 32 bits kept). When `veteran_percent` is set, that result
/// is then multiplied by the percentage and divided by 100. A null percentage
/// leaves the amount unmultiplied. The stored kind is the low byte of `kind`;
/// the comparisons above use the whole value.
///
/// The source slot is zero when `source` is null or `source_counts` is false.
/// The route of a later share still follows the source pointer.
///
/// `Unit` provides `identity`, `state_flags` and `type`. `type` provides
/// `damage_scale_16_16` and may be null only when the scale is not applied.
/// `Event` provides `record_type`, `target`, `source`, `amount`, `direction`
/// and `kind`.
///
/// @tparam Unit the caller's unit record
/// @tparam Event the caller's hit record
/// @param source unit responsible, or null
/// @param target unit hit
/// @param amount damage, or health for a heal
/// @param kind hit kind; the whole value is compared, and its low byte is stored
/// @param direction_word hit direction; its high byte is kept
/// @param policy the caller's record type, kinds, scale gate and owner status
/// @param veteran_percent percentage of the scaled amount still taken, or null to skip it
/// @param source_counts whether a present source unit fills the source slot
/// @return the hit, with the amount narrowed to 16 bits
/// @quirk The veteran multiplication wraps at 32 bits.
template <class Unit, class Event>
[[nodiscard]] Event make_hit(
    const Unit* source,
    const Unit& target,
    int32_t amount,
    uint32_t kind,
    uint32_t direction_word,
    const HitPolicy& policy,
    const int32_t* veteran_percent,
    bool source_counts
) noexcept {
    int32_t adjusted = amount;
    if (kind != policy.healing_kind) {
        if ((target.state_flags & policy.scaling_flag) != 0 && amount < policy.scaling_limit) {
            const auto product = static_cast<int64_t>(target.type->damage_scale_16_16) * amount;
            adjusted = static_cast<int32_t>(product >> 16);
        }
        if (veteran_percent != nullptr) {
            const auto wrapped = std::bit_cast<int32_t>(
                static_cast<uint32_t>(adjusted) * static_cast<uint32_t>(*veteran_percent)
            );
            adjusted = wrapped / whole_percent;
        }
    }
    Event event{};
    event.record_type = policy.record_type;
    event.target = target.identity;
    using Source = decltype(event.source);
    event.source =
        source != nullptr && source_counts ? static_cast<Source>(source->identity) : Source{};
    event.amount = static_cast<int16_t>(static_cast<uint16_t>(adjusted));
    event.direction = static_cast<uint8_t>(direction_word >> 8U);
    event.kind = static_cast<uint8_t>(kind);
    return event;
}

/// Builds a hit and hands it to the caller.
///
/// A target with no type takes no hit. Otherwise the gate word refuses the hit
/// when a required bit is missing or a refused bit is set. A live target is
/// healed here when the stored kind equals the low byte of the healing kind,
/// and handed to the host otherwise. The hit is then told to another seat when
/// the owner is present, the owner's status is the policy's mirrored status,
/// and the whole kind is not the kept kind. The route is the source's when a
/// source was passed, and the fallback otherwise.
///
/// `Host` provides `target_is_live`, `apply_health_event`,
/// `target_owner_present`, `target_owner_status`, `source_owner_route`,
/// `fallback_route` and `share_health_event`, as the health host does.
///
/// @tparam Unit the caller's unit record
/// @tparam Event the caller's hit record
/// @tparam Host the caller's application and sharing
/// @param source unit responsible, or null
/// @param[in,out] target unit hit
/// @param amount damage, or health for a heal
/// @param kind hit kind
/// @param host application and sharing
/// @param direction_word hit direction; its high byte is kept
/// @param policy the caller's record type, kinds, scale gate, owner status and flag masks
/// @param veteran_percent percentage of the scaled amount still taken, or null to skip it
/// @param gate_flags the word the policy's flag masks test
/// @param source_counts whether a present source unit fills the source slot
/// @return false when the target has no type or the gate refuses it
template <class Unit, class Event, class Host>
[[nodiscard]] bool submit_hit(
    const Unit* source,
    Unit& target,
    int32_t amount,
    uint32_t kind,
    Host& host,
    uint32_t direction_word,
    const HitPolicy& policy,
    const int32_t* veteran_percent,
    uint32_t gate_flags,
    bool source_counts
) {
    if (target.type == nullptr)
        return false;
    if (policy.required_flags != 0 && (gate_flags & policy.required_flags) != policy.required_flags)
        return false;
    if ((gate_flags & policy.refused_flags) != 0)
        return false;
    const Event event = make_hit<Unit, Event>(
        source, target, amount, kind, direction_word, policy, veteran_percent, source_counts
    );
    if (host.target_is_live(target)) {
        if (event.kind == static_cast<uint8_t>(policy.healing_kind))
            target.health = healed_health(target.health, event.amount, target.type->maximum_health);
        else
            host.apply_health_event(target, source, event);
    }
    if (host.target_owner_present(target) &&
        host.target_owner_status(target) == policy.mirrored_status && kind != policy.kept_kind) {
        const auto route =
            source != nullptr ? host.source_owner_route(*source) : host.fallback_route();
        host.share_health_event(route, event);
    }
    return true;
}

/// Returns the percentage a killed unit reports.
///
/// The quotient is `(-health * 100) / maximum`, or 0 when `guard_zero_maximum`
/// is set and the maximum is 0. The previous percentage is added and the sum
/// is halved, then clamped to 1..100.
///
/// `Reading` provides `health`, `maximum_health` and `previous_percent`.
///
/// @tparam Reading the caller's health, maximum and previous percentage
/// @param reading those three values
/// @param guard_zero_maximum when true, a maximum of 0 takes a quotient of 0
/// @return the percentage, from 1 to 100
template <class Reading>
[[nodiscard]] constexpr int32_t
killed_percent(const Reading& reading, bool guard_zero_maximum) noexcept {
    const auto maximum = reading.maximum_health;
    const int32_t quotient =
        guard_zero_maximum && maximum == 0
            ? 0
            : (static_cast<int32_t>(reading.health) * -100) / static_cast<int32_t>(maximum);
    auto percent =
        static_cast<int32_t>(quotient + static_cast<int32_t>(reading.previous_percent)) / 2;
    if (percent < minimum_killed_percent)
        percent = minimum_killed_percent;
    if (percent > whole_percent)
        percent = whole_percent;
    return percent;
}

/// Runs Killed with the arguments the caller prepared.
///
/// The query may change the arguments. How many there are, and which of them
/// are the percentage, the wreck and anything further, is the caller's.
///
/// @tparam Query a callable taking the argument pointer and the count
/// @param args the arguments, which the query may change
/// @param count how many arguments `args` holds
/// @param query the Killed query
template <class Query>
void run_killed(int32_t* args, std::size_t count, Query&& query) {
    query(args, count);
}

/// Returns the wreck a unit leaves, clearing it when the build is unfinished.
///
/// @param wreck wreck level before this rule
/// @param build_remaining_bits bits of the build fraction; any bit set is unfinished
/// @return zero when any bit of the fraction is set, otherwise `wreck`
[[nodiscard]] constexpr int32_t wreck_left(int32_t wreck, uint32_t build_remaining_bits) noexcept {
    return build_remaining_bits != 0 ? 0 : wreck;
}

/// Tells an order its target is gone, then drops the target when it is still the same.
///
/// The watched member is saved, `notify` runs, and `unlink` runs only when that
/// member still holds the saved value. A notify that replaces the member leaves
/// the order where the notify put it.
///
/// @tparam Order the caller's order record
/// @tparam Watch a member pointer or an accessor returning a packed field by value
/// @tparam Notify a callable taking the order
/// @tparam Unlink a callable taking the order
/// @param[in,out] order order that was watching the target
/// @param watched reads the target saved across the notification
/// @param notify tells the order the target is gone
/// @param unlink drops the target when the watched member was not replaced
template <class Order, class Watch, class Notify, class Unlink>
void notify_and_unlink(Order& order, Watch watched, Notify&& notify, Unlink&& unlink) {
    const auto read = [&] {
        if constexpr (requires { order.*watched; })
            return order.*watched;
        else
            return watched(order);
    };
    const auto saved = read();
    notify(order);
    if (read() == saved)
        unlink(order);
}

} // namespace oa::sim::unit_events
