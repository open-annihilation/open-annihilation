// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/ai_shared/slots.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace oa::sim::ai_shared {

/// A binary min-heap of stable node indexes. Store is a view of the owner's
/// nodes and heap order. A node's link doubles as its position while live.
/// The store handles growth, exhaustion and access to an empty root.
template <class Store>
class OpenList {
  public:

    /// Opens a view without resetting the search.
    /// @param view access to the search and its storage
    explicit OpenList(Store view) : store(view) {}

    /// Drops all live and free nodes, keeping the reserved space.
    void reset() {
        store.clear();
        store.set_free_head(-1);
        store.set_pending(false);
    }

    /// A request below capacity grows by half plus sixteen slots.
    ///
    /// @param requested desired capacity, or a negative value for growth
    /// @return whether the storage can retain all allocated nodes
    bool path_grow_node_heap(int32_t requested) {
        constexpr std::size_t extra = 16;
        const auto capacity = store.capacity();
        auto next = static_cast<std::size_t>(requested);
        if (requested < 0 || next < capacity) {
            if (capacity > (std::numeric_limits<std::size_t>::max() - extra) / 3 * 2)
                return false;
            next = capacity + capacity / 2 + extra;
        }
        if (next < store.high_water())
            return false;
        store.reserve(next);
        return true;
    }

    /// Moves a cheaper node up. Equal keys leave even the links untouched.
    ///
    /// @param position heap position to repair
    void path_sift_heap_up(std::size_t position) {
        if (!position)
            return;
        const auto moving = store.at(position);
        const auto start = position;
        while (position) {
            const auto parent = (position - 1) / 2;
            const auto above = store.at(parent);
            if (store.score(moving) >= store.score(above))
                break;
            place(position, above);
            position = parent;
        }
        if (position != start)
            place(position, moving);
    }

    /// Takes the left child on ties and always writes the final position.
    ///
    /// @param position heap position to repair
    void path_sift_heap_down(std::size_t position) {
        const auto moving = store.at(position);
        for (;;) {
            const auto left = position * 2 + 1;
            if (left >= store.size())
                break;
            const auto right = left + 1;
            const auto child =
                right < store.size() && store.score(store.at(right)) < store.score(store.at(left))
                    ? right
                    : left;
            const auto below = store.at(child);
            if (store.score(moving) <= store.score(below))
                break;
            place(position, below);
            position = child;
        }
        place(position, moving);
    }

    /// Reuses the pending root, the most recently freed slot or a fresh node.
    ///
    /// @param value payload of the new node
    /// @return its physical slot, or the store's failure value
    [[nodiscard]] uint32_t insert(const typename Store::Payload& value) {
        if (store.pending()) {
            store.set_pending(false);
            if (has_root()) {
                const auto root = store.at(0);
                store.write(root, value);
                path_sift_heap_down(0);
                return root;
            }
        }
        if (store.size() == store.capacity())
            (void)path_grow_node_heap(-1);
        const auto slot = allocate_slot(
            store,
            [](Store& view, uint32_t index) { view.set_free_head(view.link(index)); },
            [](Store& view) { return view.append_node(); }
        );
        if (slot == Store::no_handle)
            return slot;
        const auto position = store.size();
        store.write(slot, value);
        store.set_link(slot, static_cast<int32_t>(position));
        store.push(slot);
        path_sift_heap_up(position);
        return slot;
    }

    /// Removes a deferred root only when the cheaper node displaced it.
    ///
    /// @param position position of the node whose score decreased
    void decrease_key(std::size_t position) {
        if (!store.pending()) {
            path_sift_heap_up(position);
            return;
        }
        const auto root = store.at(0);
        path_sift_heap_up(position);
        const auto displaced = store.link(root);
        if (displaced != 0) {
            store.set_pending(false);
            remove_at(static_cast<std::size_t>(displaced));
        }
    }

    /// Completes a pending removal before reading the next node.
    ///
    /// @return root slot or the store's empty value
    [[nodiscard]] uint32_t peek() {
        if (store.pending()) {
            store.set_pending(false);
            if (store.size())
                remove_at(0);
        }
        return has_root() ? store.at(0) : Store::no_handle;
    }

    /// Defers the first pop. A second one leaves the new root pending.
    void pop() {
        if (!has_root())
            return;
        if (store.pending())
            remove_at(0);
        else
            store.set_pending(true);
    }

  private:

    Store store;

    /// Returns whether a root can still be read after a pop.
    bool has_root() const { return Store::retain_empty_root || store.size() != 0; }

    /// Moves a node and records its position.
    /// @param position destination in the heap
    /// @param slot physical node index
    void place(std::size_t position, uint32_t slot) {
        store.set(position, slot);
        store.set_link(slot, static_cast<int32_t>(position));
    }

    /// Frees the node at a position and sifts the tail down into the gap.
    /// @param position index in heap order
    void remove_at(std::size_t position) {
        const auto slot = store.at(position);
        store.set_link(slot, store.free_head());
        store.set_free_head(static_cast<int32_t>(slot));
        const auto last = store.at(store.size() - 1);
        store.pop_back();
        if (position < store.size()) {
            store.set(position, last);
            path_sift_heap_down(position);
        }
    }
};

} // namespace oa::sim::ai_shared
