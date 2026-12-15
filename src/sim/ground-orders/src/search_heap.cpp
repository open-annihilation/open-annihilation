// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/search_heap.hpp"
#include "oa/sim/ai_shared/open_list.hpp"

#include <bit>

namespace oa::sim::ground_orders {

SearchHeap::Node& SearchHeap::node(Handle handle) noexcept {
    if (handle < nodes_.size())
        return nodes_[handle];
    spare_ = {};
    return spare_;
}

const SearchHeap::Node& SearchHeap::node(Handle handle) const noexcept {
    static const Node no_node{};
    return handle < nodes_.size() ? nodes_[handle] : no_node;
}

SearchHeap::Payload& SearchHeap::payload(Handle handle) noexcept {
    return node(handle).value;
}

const SearchHeap::Payload& SearchHeap::payload(Handle handle) const noexcept {
    return node(handle).value;
}

std::size_t SearchHeap::position(Handle handle) const noexcept {
    const auto value = node(handle).heap_position_or_next_free;
    if (value < 0 || static_cast<std::size_t>(value) >= heap_.size() ||
        heap_[static_cast<std::size_t>(value)] != handle)
        return no_position;
    return static_cast<std::size_t>(value);
}

struct SearchHeap::Storage {
    using Payload = SearchHeap::Payload;
    static constexpr Handle no_handle = SearchHeap::no_handle;
    static constexpr bool retain_empty_root = false;
    SearchHeap& owner;

    std::size_t size() const { return owner.size(); }

    std::size_t capacity() const { return owner.capacity(); }

    std::size_t high_water() const { return owner.allocated_slots(); }

    int32_t free_head() const { return owner.free_head(); }

    void set_free_head(int32_t head) { owner.free_head_ = head; }

    bool pending() const { return owner.deferred_pop(); }

    void set_pending(bool pending) { owner.deferred_pop_ = pending; }

    Handle at(std::size_t position) const { return owner.heap_[position]; }

    void set(std::size_t position, Handle slot) { owner.heap_[position] = slot; }

    void push(Handle slot) { owner.heap_.push_back(slot); }

    void pop_back() { owner.heap_.pop_back(); }

    int32_t link(Handle slot) const { return owner.node(slot).heap_position_or_next_free; }

    void set_link(Handle slot, int32_t link) { owner.node(slot).heap_position_or_next_free = link; }

    int32_t score(Handle slot) const { return std::bit_cast<int32_t>(owner.node(slot).value[2]); }

    void write(Handle slot, const Payload& value) { owner.node(slot).value = value; }

    void clear() {
        owner.nodes_.clear();
        owner.heap_.clear();
    }

    void reserve(std::size_t next) {
        owner.nodes_.reserve(next);
        owner.heap_.reserve(next);
        owner.capacity_ = next;
    }

    Handle append_node() {
        if (high_water() >= no_handle)
            return no_handle;
        const auto slot = static_cast<Handle>(high_water());
        owner.nodes_.emplace_back();
        return slot;
    }
};

void SearchHeap::reset_open_set() {
    ai_shared::OpenList(Storage{*this}).reset();
}

bool SearchHeap::reserve(int32_t requested_capacity) {
    return ai_shared::OpenList(Storage{*this}).path_grow_node_heap(requested_capacity);
}

SearchHeap::Handle SearchHeap::insert(const Payload& value) {
    return ai_shared::OpenList(Storage{*this}).insert(value);
}

void SearchHeap::decrease_key(Handle handle) {
    const auto index = position(handle);
    if (index != no_position)
        ai_shared::OpenList(Storage{*this}).decrease_key(index);
}

const SearchHeap::Payload& SearchHeap::peek() {
    const auto root = ai_shared::OpenList(Storage{*this}).peek();
    static const Payload no_payload{};
    return root == no_handle ? no_payload : node(root).value;
}

void SearchHeap::pop() {
    ai_shared::OpenList(Storage{*this}).pop();
}

} // namespace oa::sim::ground_orders
