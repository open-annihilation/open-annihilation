// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How many bytes the renderers have copied to the graphics card and read back
// from it, for a bench to print. Each place that copies adds its bytes.
#pragma once

#include <atomic>
#include <cstddef>

namespace oa::base::card_copies {

/// Bytes copied to the card since the counts were cleared.
inline std::atomic<std::size_t> sent_bytes{};
/// Bytes read back from the card since the counts were cleared.
inline std::atomic<std::size_t> taken_bytes{};

/// Counts bytes copied to the card.
/// @param bytes how many
inline void sent(std::size_t bytes) noexcept {
    sent_bytes.fetch_add(bytes, std::memory_order_relaxed);
}

/// Counts bytes read back from the card.
/// @param bytes how many
inline void taken(std::size_t bytes) noexcept {
    taken_bytes.fetch_add(bytes, std::memory_order_relaxed);
}

/// Clears both counts.
inline void clear() noexcept {
    sent_bytes.store(0, std::memory_order_relaxed);
    taken_bytes.store(0, std::memory_order_relaxed);
}

} // namespace oa::base::card_copies
