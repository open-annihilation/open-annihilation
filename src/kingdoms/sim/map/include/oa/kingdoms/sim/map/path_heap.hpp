// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/map/search_records.hpp"
#include "oa/sim/ai_shared/open_list.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::map {

/// Storage for a seat's open list. Each cell addresses a node with an
/// unsigned 16-bit index. The owner supplies both arrays for the lifetime
/// of the search. Growth raises the usable capacity in place, so the free
/// chain and all active indexes still name the same physical nodes.
struct PathNodes {
    using Payload = SearchNode;
    static constexpr std::size_t limit = 65536;
    static constexpr uint32_t no_handle = UINT32_MAX;
    // The last removal leaves the old root readable by the expansion step.
    static constexpr bool retain_empty_root = true;

    PathSearch& search;
    std::span<SearchNode> nodes;
    std::span<int32_t> heap;

    /// Returns the active count, including the pending root.
    std::size_t size() const { return static_cast<std::size_t>(search.heap_count); }

    /// Returns the usable extent of the two arrays.
    std::size_t capacity() const { return static_cast<std::size_t>(search.node_capacity); }

    /// Returns the number of live and free nodes together.
    std::size_t high_water() const { return static_cast<std::size_t>(search.node_high_water); }

    /// Returns the first free node or -1.
    int32_t free_head() const { return search.free_head; }

    /// Changes the head of the free chain.
    /// @param head first free node or -1
    void set_free_head(int32_t head) { search.free_head = head; }

    /// Returns whether the next push may replace the root.
    bool pending() const { return search.root_pending != 0; }

    /// Sets or clears the deferred pop.
    /// @param pending true to defer
    void set_pending(bool pending) { search.root_pending = pending; }

    /// Reads the node at a heap position.
    /// @param position index in heap order
    /// @return physical node index
    uint32_t at(std::size_t position) const { return static_cast<uint32_t>(entry(position)); }

    /// Stores an index in heap order.
    /// @param position destination in the heap
    /// @param slot physical node index
    void set(std::size_t position, uint32_t slot) { entry(position) = static_cast<int32_t>(slot); }

    /// Appends a live node.
    /// @param slot physical node index
    void push(uint32_t slot) {
        set(size(), slot);
        ++search.heap_count;
    }

    /// Drops the last active entry without clearing the slot.
    void pop_back() { --search.heap_count; }

    /// Reads a node link.
    /// @param slot physical node index
    /// @return heap position or next free node
    int32_t link(uint32_t slot) const { return node(slot).heap_slot; }

    /// Updates a node link.
    /// @param slot physical node index
    /// @param link heap position or next free node
    void set_link(uint32_t slot, int32_t link) { node(slot).heap_slot = link; }

    /// Reads the signed search score.
    /// @param slot physical node index
    /// @return score including distance
    int32_t score(uint32_t slot) const { return node(slot).key; }

    /// Replaces a node before setting its heap position.
    /// @param slot physical node index
    /// @param value new node
    void write(uint32_t slot, const SearchNode& value) { node(slot) = value; }

    /// Empties both arrays while retaining their capacity.
    void clear() {
        search.heap_count = 0;
        search.node_high_water = 0;
    }

    /// Makes more of the owner storage available.
    /// @param next requested capacity, bounded by both spans and the cell index
    void reserve(std::size_t next);
    /// Takes a fresh node, ending the program if the store is full.
    /// @return the previous high-water mark
    uint32_t append_node();
    /// Looks up a node within the bounded store.
    /// @param slot physical node index
    /// @return the node in the owner array
    SearchNode& node(uint32_t slot) const;

  private:

    /// Accesses the heap order.
    /// @param position index in heap order
    /// @return the stored node index
    int32_t& entry(std::size_t position) const;
};

/// The same heap serves the initial seed and the movement search.
using PathHeap = ::oa::sim::ai_shared::OpenList<PathNodes>;

} // namespace oa::kingdoms::sim::map
