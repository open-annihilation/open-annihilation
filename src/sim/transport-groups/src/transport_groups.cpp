// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/transport_groups.hpp"

#include <algorithm>
#include <cstddef>
#include <tuple>

namespace oa::sim::transport_groups {
namespace {

// How a click prefers transports. The last one is taken only when every
// transport had a click, and begins another round.
enum Preference : uint8_t { idle, unused, another_round };

Preference preference(const Transport& transport, bool busy, bool queued, const Shares& shares) {
    if (shares.used(transport.unit))
        return another_round;
    // A queued click goes at the end of the queue, whatever is in it.
    return busy && !queued ? unused : idle;
}

uint64_t squared_distance(const Transport& transport, int64_t x, int64_t z) {
    const auto square = [](int64_t span) {
        const auto length = static_cast<uint64_t>(span < 0 ? -span : span);
        return length * length;
    };
    return square(transport.x - x) + square(transport.z - z);
}

// The order transports unload in, lowest first.
auto unload_rank(const Transport& transport) {
    if (transport.aboard > 0)
        return std::tuple(0, transport.first_pickup == 0, transport.first_pickup, transport.unit);
    const bool unknown = transport.load_given == 0;
    return std::tuple(
        1, unknown, unknown ? uint64_t{transport.load_tick} : transport.load_given, transport.unit
    );
}

} // namespace

void SlotSet::keep_only(const SlotSet& other) {
    for (std::size_t word = 0; word < words_.size(); ++word)
        words_[word] &= other.words_[word];
}

void Shares::reset() {
    command_ = Command::none;
    selected_.clear();
    used_.clear();
    given_.clear();
}

void Shares::follow(Command command, std::span<const uint16_t> selected) {
    if (command == Command::none || selected.empty()) {
        reset();
        return;
    }
    const bool same =
        command == command_ && std::all_of(selected.begin(), selected.end(), [this](uint16_t unit) {
            return selected_.contains(unit);
        });
    if (!same) {
        reset();
        command_ = command;
    }
    selected_.clear();
    for (const uint16_t unit : selected)
        selected_.insert(unit);
    used_.keep_only(selected_);
}

bool Shares::used(uint16_t transport) const {
    return used_.contains(transport);
}

bool Shares::given(uint16_t cargo) const {
    return given_.contains(cargo);
}

void Shares::note_given(Choice choice, uint16_t cargo) {
    if (choice.new_round)
        used_.clear();
    used_.insert(choice.unit);
    if (cargo != 0)
        given_.insert(cargo);
}

bool Shares::finish_load(std::span<const Transport> transports, bool queued) {
    bool room = false;
    for (const auto& transport : transports) {
        if (transport.room && !used(transport.unit))
            return false;
        room = room || transport.room;
    }
    if (queued && room) {
        used_.clear();
        return false;
    }
    if (command_ != Command::load)
        return false;
    reset();
    return true;
}

bool Shares::finish_unload(std::span<const Transport> transports, bool queued) {
    bool cargo = false;
    for (const auto& transport : transports) {
        if (!has_cargo(transport, queued))
            continue;
        if (!used(transport.unit) && (queued || !transport.unloading))
            return false;
        cargo = true;
    }
    if (queued && cargo) {
        used_.clear();
        return false;
    }
    reset();
    return true;
}

Choice choose_loader(
    std::span<const Transport> transports,
    uint16_t cargo,
    int64_t x,
    int64_t z,
    bool queued,
    const Shares& shares
) {
    if (cargo == 0 || shares.given(cargo))
        return {};
    const Transport* best = nullptr;
    std::tuple<Preference, uint64_t, uint16_t> best_rank;
    for (const auto& transport : transports) {
        if (transport.unit == cargo || !transport.can_take || !transport.room)
            continue;
        const std::tuple rank(
            preference(transport, transport.loading, queued, shares),
            squared_distance(transport, x, z),
            transport.unit
        );
        if (best == nullptr || rank < best_rank) {
            best = &transport;
            best_rank = rank;
        }
    }
    if (best == nullptr)
        return {};
    return {best->unit, std::get<Preference>(best_rank) == another_round};
}

bool has_cargo(const Transport& transport, bool queued) {
    return (queued ? transport.at_queue_end : transport.aboard) > 0;
}

Choice choose_unloader(std::span<const Transport> transports, bool queued, const Shares& shares) {
    const Transport* best = nullptr;
    Preference best_preference{};
    for (const auto& transport : transports) {
        if (!has_cargo(transport, queued))
            continue;
        const auto wanted = preference(transport, transport.unloading, queued, shares);
        if (best == nullptr || wanted < best_preference ||
            (wanted == best_preference && unload_rank(transport) < unload_rank(*best))) {
            best = &transport;
            best_preference = wanted;
        }
    }
    if (best == nullptr)
        return {};
    return {best->unit, best_preference == another_round};
}

void PickupLog::note_attached(UnitLog& cargo, uint16_t transport, bool keep_first) {
    auto& entry = cargo.pickup;
    if (keep_first && entry.number != 0 && entry.with == transport)
        return;
    entry = {++last_pickup_, transport};
}

uint64_t PickupLog::pickup(const UnitLog& cargo, uint16_t transport) {
    return cargo.pickup.with == transport ? cargo.pickup.number : 0;
}

void PickupLog::note_load_given(UnitLog& transport, uint16_t type, bool keep_first) {
    auto& entry = transport.load;
    if (keep_first && entry.number != 0 && entry.with == type)
        return;
    entry = {++last_load_, type};
}

uint64_t PickupLog::load_given(const UnitLog& transport, uint16_t type) {
    return transport.load.with == type ? transport.load.number : 0;
}

} // namespace oa::sim::transport_groups
