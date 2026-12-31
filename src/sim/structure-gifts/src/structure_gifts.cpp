// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/structure_gifts.hpp"

#include <algorithm>
#include <cstring>

namespace oa::sim::structure_gifts {
namespace {

/// Bytes of the encoded state's header: three counts and a zero word.
constexpr size_t encoded_header_bytes = 8;
/// Bytes of one encoded gift run, batch and waiting structure.
constexpr size_t encoded_run_bytes = 8;
constexpr size_t encoded_batch_bytes = 8;
constexpr size_t encoded_gift_bytes = 6;

/// Writes a little-endian value at a position and moves past it.
///
/// @param[in,out] at the position
/// @param value the value
template <typename T>
void put(uint8_t*& at, T value) noexcept {
    std::memcpy(at, &value, sizeof value);
    at += sizeof value;
}

/// Reads a little-endian value at a position and moves past it.
///
/// @param[in,out] at the position
/// @return the value
template <typename T>
T take(const uint8_t*& at) noexcept {
    T value{};
    std::memcpy(&value, at, sizeof value);
    at += sizeof value;
    return value;
}

} // namespace

void prune_structure_gifts(
    StructureGiftState& state, uint32_t tick, int32_t window_ticks
) noexcept {
    uint16_t expired = 0;
    while (expired < state.run_count &&
           static_cast<int32_t>(tick - state.runs[expired].tick) >= window_ticks)
        ++expired;
    if (expired == 0)
        return;
    std::copy(
        state.runs.begin() + expired, state.runs.begin() + state.run_count, state.runs.begin()
    );
    state.run_count = static_cast<uint16_t>(state.run_count - expired);
}

uint32_t recent_structure_gifts(const StructureGiftState& state) noexcept {
    uint32_t count = 0;
    for (uint16_t at = 0; at < state.run_count; ++at)
        count += state.runs[at].count;
    return count;
}

void note_structure_gift(StructureGiftState& state, uint32_t tick, uint32_t count) noexcept {
    if (count == 0)
        return;
    if (state.run_count == state.runs.size()) {
        state.runs[1].count += state.runs[0].count;
        std::copy(state.runs.begin() + 1, state.runs.end(), state.runs.begin());
        --state.run_count;
    }
    state.runs[state.run_count++] = {tick, count};
}

uint16_t defer_structure_gifts(
    StructureGiftState& state, uint32_t due_tick, std::span<const StructureGift> batch
) noexcept {
    if (batch.empty() || state.batch_count == state.batches.size())
        return 0;
    const size_t room = state.waiting.size() - state.waiting_count;
    const auto count = static_cast<uint16_t>(std::min(batch.size(), room));
    if (count == 0)
        return 0;
    std::copy_n(batch.begin(), count, state.waiting.begin() + state.waiting_count);
    state.waiting_count = static_cast<uint16_t>(state.waiting_count + count);
    state.batches[state.batch_count++] = {due_tick, count};
    return count;
}

uint16_t take_due_structure_gifts(
    StructureGiftState& state,
    uint32_t tick,
    std::array<StructureGift, structure_gift_capacity>& batch
) noexcept {
    if (state.batch_count == 0 ||
        static_cast<int32_t>(state.batches[0].due_tick) > static_cast<int32_t>(tick))
        return 0;
    const uint16_t count = state.batches[0].count;
    std::copy_n(state.waiting.begin(), count, batch.begin());
    std::copy(
        state.waiting.begin() + count,
        state.waiting.begin() + state.waiting_count,
        state.waiting.begin()
    );
    state.waiting_count = static_cast<uint16_t>(state.waiting_count - count);
    std::copy(
        state.batches.begin() + 1, state.batches.begin() + state.batch_count, state.batches.begin()
    );
    --state.batch_count;
    return count;
}

std::span<const uint8_t> encode_structure_gifts(StructureGiftState& state) noexcept {
    uint8_t* at = state.encoded.data();
    put<uint16_t>(at, state.run_count);
    put<uint16_t>(at, state.batch_count);
    put<uint16_t>(at, state.waiting_count);
    put<uint16_t>(at, 0);
    for (uint16_t i = 0; i < state.run_count; ++i) {
        put<uint32_t>(at, state.runs[i].tick);
        put<uint32_t>(at, state.runs[i].count);
    }
    for (uint16_t i = 0; i < state.batch_count; ++i) {
        put<uint32_t>(at, state.batches[i].due_tick);
        put<uint16_t>(at, state.batches[i].count);
        put<uint16_t>(at, 0);
    }
    for (uint16_t i = 0; i < state.waiting_count; ++i) {
        const StructureGift& gift = state.waiting[i];
        put<uint16_t>(at, gift.unit);
        put<uint16_t>(at, gift.type);
        put<uint8_t>(at, gift.owner);
        put<uint8_t>(at, gift.recipient);
    }
    return {state.encoded.data(), static_cast<size_t>(at - state.encoded.data())};
}

bool decode_structure_gifts(StructureGiftState& state, std::span<const uint8_t> bytes) noexcept {
    if (bytes.size() < encoded_header_bytes)
        return false;
    const uint8_t* at = bytes.data();
    const auto runs = take<uint16_t>(at);
    const auto batches = take<uint16_t>(at);
    const auto waiting = take<uint16_t>(at);
    if (take<uint16_t>(at) != 0 || runs > state.runs.size() || batches > state.batches.size() ||
        waiting > state.waiting.size())
        return false;
    const size_t size = encoded_header_bytes + runs * encoded_run_bytes +
                        batches * encoded_batch_bytes + waiting * encoded_gift_bytes;
    if (bytes.size() != size)
        return false;
    StructureGiftState read{};
    read.run_count = runs;
    read.batch_count = batches;
    read.waiting_count = waiting;
    for (uint16_t i = 0; i < runs; ++i) {
        read.runs[i].tick = take<uint32_t>(at);
        read.runs[i].count = take<uint32_t>(at);
    }
    uint32_t batched = 0;
    for (uint16_t i = 0; i < batches; ++i) {
        read.batches[i].due_tick = take<uint32_t>(at);
        read.batches[i].count = take<uint16_t>(at);
        if (take<uint16_t>(at) != 0)
            return false;
        batched += read.batches[i].count;
    }
    if (batched != waiting)
        return false;
    for (uint16_t i = 0; i < waiting; ++i) {
        read.waiting[i].unit = take<uint16_t>(at);
        read.waiting[i].type = take<uint16_t>(at);
        read.waiting[i].owner = take<uint8_t>(at);
        read.waiting[i].recipient = take<uint8_t>(at);
    }
    state.runs = read.runs;
    state.run_count = read.run_count;
    state.batches = read.batches;
    state.batch_count = read.batch_count;
    state.waiting = read.waiting;
    state.waiting_count = read.waiting_count;
    state.collected_count = 0;
    return true;
}

} // namespace oa::sim::structure_gifts
