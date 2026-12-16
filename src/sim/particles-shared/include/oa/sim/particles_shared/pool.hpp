// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/particle_steps.hpp"

#include <cstdint>

namespace oa::sim::particles_shared {

inline constexpr uint16_t no_record = 0xffffU;

// An emitter's particles, oldest first, as a chain through its class's pool.
struct ParticleList {
    uint16_t first{no_record};
    uint16_t last{no_record};
    uint16_t count{};
};

// Fixed pool of one particle class, shared by every emitter of that class;
// 3.1c keeps each emitter's particles without a limit, so the capacity is the
// engine's own. A spawn that finds its pool full still draws its random
// numbers, so the stream stays in step, and is then dropped.
template <class Record, uint16_t Capacity>
struct ParticlePool {
    Record records[Capacity]{};
    uint16_t next[Capacity]{};
    uint16_t free_head{no_record};
    uint16_t high_water{};
    uint16_t live{};
};

/// Takes a released slot first, then a fresh one.
/// @param[in,out] pool particle storage
/// @return the slot or no_record when full
template <class Record, uint16_t Capacity>
uint16_t pool_allocate(ParticlePool<Record, Capacity>& pool) noexcept {
    uint16_t index = no_record;
    if (pool.free_head != no_record) {
        index = pool.free_head;
        pool.free_head = pool.next[index];
    } else if (pool.high_water < Capacity) {
        index = pool.high_water++;
    } else {
        return no_record;
    }
    pool.next[index] = no_record;
    ++pool.live;
    return index;
}

/// Returns a slot to the front of the free list.
/// @param[in,out] pool particle storage
/// @param index live slot to release
template <class Record, uint16_t Capacity>
void pool_release(ParticlePool<Record, Capacity>& pool, uint16_t index) noexcept {
    pool.next[index] = pool.free_head;
    pool.free_head = index;
    --pool.live;
}

/// Appends one particle if its pool has room.
/// @param[in,out] pool particle storage
/// @param[in,out] list chain to extend
/// @param record newly spawned particle
template <class Record, uint16_t Capacity>
void push_particle(
    ParticlePool<Record, Capacity>& pool, ParticleList& list, const Record& record
) noexcept {
    const auto index = pool_allocate(pool);
    if (index == no_record)
        return;
    pool.records[index] = record;
    if (list.last == no_record)
        list.first = index;
    else
        pool.next[list.last] = index;
    list.last = index;
    ++list.count;
}

/// Returns an emitter’s entire chain to the pool.
/// @param[in,out] pool particle storage
/// @param[in,out] list chain to clear
template <class Record, uint16_t Capacity>
void clear_particles(ParticlePool<Record, Capacity>& pool, ParticleList& list) noexcept {
    auto index = list.first;
    while (index != no_record) {
        const auto next = pool.next[index];
        pool_release(pool, index);
        index = next;
    }
    list = {};
}

/// Steps a chain in order. Save the successor before a released node's link
/// becomes the free-list link. Only surviving nodes can be predecessors.
///
/// @param[in,out] owner link and storage operations for this chain
/// @param expired steps the record and returns true to release it
/// @return whether any particles remain
template <class Owner, class Step>
bool walk_particles(Owner&& owner, Step&& expired) {
    const auto end = owner.end();
    effect_particles::steps::walk(
        owner.first(),
        end,
        [&](auto index) { return owner.successor(index); },
        [&](auto index) { return expired(owner.record(index)); },
        [&](auto previous, auto index, auto next) { owner.erase(previous, index, next); }
    );
    return owner.first() != end;
}

namespace detail {
template <class Pool>
struct ForwardParticles {
    Pool& pool;
    ParticleList& list;

    /// Returns the oldest particle or no_record for an empty list.
    uint16_t first() const { return list.first; }

    /// Returns the marker following the last live slot.
    uint16_t end() const { return no_record; }

    /// Follows a live slot’s forward link.
    uint16_t successor(uint16_t index) const { return pool.next[index]; }

    /// Returns the particle stored in the live slot.
    auto& record(uint16_t index) { return pool.records[index]; }

    /// Bypasses the spent slot, repairs either endpoint and recycles the slot.
    void erase(uint16_t previous, uint16_t index, uint16_t next) {
        if (previous == no_record)
            list.first = next;
        else
            pool.next[previous] = next;
        if (list.last == index)
            list.last = previous;
        pool_release(pool, index);
        --list.count;
    }
};

template <class Store, class Chain>
struct RingParticles {
    Store& store;
    Chain& chain;

    /// Resolves a one-based live slot or the sentinel.
    auto& node(uint32_t slot) const { return store.nodes[slot - 1]; }

    /// Returns the first particle or the sentinel when the ring is empty.
    uint32_t first() const { return successor(end()); }

    /// Returns the sentinel shared by both ends of the ring.
    uint32_t end() const { return chain.sentinel; }

    /// Follows the node’s forward link, including the link back to the sentinel.
    uint32_t successor(uint32_t slot) const { return node(slot).next; }

    /// Returns the live particle without copying its node.
    auto& record(uint32_t slot) { return node(slot).particle; }

    /// Reconnects both neighbours and pushes the spent node onto the free chain.
    void erase(uint32_t previous, uint32_t slot, uint32_t next) {
        node(previous).next = next;
        node(next).previous = previous;
        node(slot).next = store.free_head;
        store.free_head = slot;
        --chain.count;
    }
};
} // namespace detail

/// Steps a forward list. A true result expires a particle.
/// @param[in,out] pool particle storage
/// @param[in,out] list the emitter's particles
/// @param step advances a record and tests expiry
template <class Record, uint16_t Capacity, class Step>
void step_particles(ParticlePool<Record, Capacity>& pool, ParticleList& list, Step step) {
    walk_particles(detail::ForwardParticles{pool, list}, step);
}

/// Steps a two-way ring with one-based slots and a live sentinel.
/// @param[in,out] store nodes and the head of the free chain
/// @param[in,out] chain sentinel and live count
/// @param step advances a record and returns a nonzero low byte to keep it
/// @return whether any particles remain
template <class Store, class Chain, class Step>
bool step_particles(Store& store, Chain& chain, Step step)
    requires requires {
        store.nodes;
        chain.sentinel;
    }
{
    return walk_particles(detail::RingParticles{store, chain}, [&](auto& particle) {
        return static_cast<uint8_t>(step(particle)) == 0;
    });
}

/// Visits every live particle of one emitter in order.
/// @param pool particle storage
/// @param list chain to visit
/// @param visit receives each particle
template <class Record, uint16_t Capacity, class Visit>
void each_particle(
    const ParticlePool<Record, Capacity>& pool, const ParticleList& list, Visit visit
) {
    for (auto index = list.first; index != no_record; index = pool.next[index])
        visit(pool.records[index]);
}

} // namespace oa::sim::particles_shared
