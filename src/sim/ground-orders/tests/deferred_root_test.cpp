// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/search_heap.hpp"
#include "oa/test/check.hpp"

using oa::sim::ground_orders::SearchHeap;

int main() {
    SearchHeap heap;
    heap.pop();
    OA_CHECK(!heap.deferred_pop() && heap.peek() == SearchHeap::Payload{});
    OA_CHECK(heap.reserve(1) && heap.capacity() == 1);
    OA_CHECK(heap.insert({1, 0, 5, 0}) == 0);
    OA_CHECK(heap.reserve(1) && heap.capacity() == 1);
    heap.pop();
    heap.pop();
    OA_CHECK(heap.empty() && heap.deferred_pop() && heap.free_head() == 0);
    heap.decrease_key(0);
    OA_CHECK(heap.empty() && heap.deferred_pop());
    OA_CHECK(heap.insert({2, 0, 5, 0}) == 0);
    OA_CHECK(!heap.deferred_pop() && heap.free_head() == -1);
    OA_CHECK(heap.allocated_slots() == 1 && heap.peek()[0] == 2);
    OA_CHECK(heap.insert({3, 0, 9, 0}) == 1);
    OA_CHECK(heap.capacity() == 17);
    heap.pop();
    heap.payload(1)[2] = 5;
    heap.decrease_key(1);
    OA_CHECK(heap.deferred_pop() && heap.position(0) == 0 && heap.position(1) == 1);
    heap.payload(1)[2] = 0xffffffffu;
    heap.decrease_key(1);
    OA_CHECK(!heap.deferred_pop() && heap.free_head() == 0 && heap.position(1) == 0);
    OA_CHECK(heap.size() == 1 && heap.peek()[0] == 3);
    heap.pop();
    OA_CHECK(heap.peek() == SearchHeap::Payload{});
    OA_CHECK(!heap.deferred_pop() && heap.free_head() == 1);
    OA_CHECK(heap.insert({4, 0, 3, 0}) == 1);
    OA_CHECK(heap.free_head() == 0 && heap.allocated_slots() == 2);
    OA_CHECK(heap.insert({5, 0, 2, 0}) == 0);
    OA_CHECK(heap.peek()[0] == 5 && heap.free_head() == -1);
    heap.pop();
    heap.reset_open_set();
    OA_CHECK(heap.empty() && !heap.deferred_pop() && heap.free_head() == -1);
    OA_CHECK(heap.allocated_slots() == 0 && heap.capacity() == 17);
    // A reservation keeps payload references stable through the last insert.
    SearchHeap reserved;
    OA_CHECK(reserved.reserve(3));
    OA_CHECK(reserved.insert({7, 0, 2, 0}) == 0);
    const auto* first = &reserved.payload(0);
    OA_CHECK(reserved.insert({8, 0, 1, 0}) == 1);
    OA_CHECK(reserved.insert({9, 0, 3, 0}) == 2);
    OA_CHECK(&reserved.payload(0) == first);
    // The second pop frees the cheaper node and defers the next one.
    reserved.pop();
    reserved.pop();
    OA_CHECK(reserved.deferred_pop() && reserved.size() == 2);
    OA_CHECK(reserved.free_head() == 1 && reserved.position(0) == 0);
    OA_CHECK(reserved.peek()[0] == 9 && reserved.size() == 1);
    OA_CHECK(reserved.free_head() == 0 && reserved.position(2) == 0);
    return oa::test::check_exit_status();
}
