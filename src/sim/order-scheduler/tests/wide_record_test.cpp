// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The passes on an order whose size and field positions are not those of the
// unit update's order, with another set of marks, draw numbers and results.
// A list head and an order's link are 16-bit slots in the caller's pool, not
// addresses, and the empty link is 0xffff, so slot 0 is an order like any other.
#include "oa/sim/order_scheduler.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>

namespace {

namespace sched = oa::sim::order_scheduler;

/// The link that names no order.
constexpr uint16_t none = 0xffff;

// A lead-in, then the words the passes use, then a tail, then the link.
// Nothing here is the unit update's order.
struct WideOrder {
    uint8_t lead[16]{};
    uint8_t kind{};
    uint8_t phase{};
    uint8_t keep_byte{};
    uint8_t list_byte{};
    uint32_t wait{};
    uint32_t wake{};
    uint32_t raised{};
    uint32_t marks{};
    uint8_t tail[8]{};
    uint16_t next = none;
};

static_assert(offsetof(WideOrder, kind) == 16);
static_assert(offsetof(WideOrder, phase) == 17);
static_assert(offsetof(WideOrder, keep_byte) == 18);
static_assert(offsetof(WideOrder, list_byte) == 19);
static_assert(offsetof(WideOrder, wait) == 20);
static_assert(offsetof(WideOrder, wake) == 24);
static_assert(offsetof(WideOrder, raised) == 28);
static_assert(offsetof(WideOrder, marks) == 32);
static_assert(offsetof(WideOrder, kind) != 0);
static_assert(offsetof(WideOrder, phase) != 1);
static_assert(offsetof(WideOrder, wait) != 4);
static_assert(offsetof(WideOrder, wake) != 8);
static_assert(offsetof(WideOrder, next) == 44);
static_assert(sizeof(WideOrder::next) == 2);
static_assert(sizeof(WideOrder) == 48);

// The second list's head is not the first word, and the first list's head
// follows it.
struct WideQueue {
    uint8_t before[24]{};
    uint16_t second = none;
    uint8_t mid[16]{};
    uint16_t first = none;
};

static_assert(offsetof(WideQueue, second) == 24);
static_assert(offsetof(WideQueue, first) == 42);
static_assert(sizeof(WideQueue::first) == 2);

/// Orders a test links together. A link is a slot of `orders`.
struct WidePool {
    WideOrder orders[12]{};

    /// The link that names `order`, which must be one of `orders`.
    uint16_t ref(const WideOrder& order) const {
        return static_cast<uint16_t>(&order - static_cast<const WideOrder*>(orders));
    }
};

sched::Parameters made_up() {
    sched::Parameters settings;
    settings.timer_bit = 0x10;
    settings.weapon_mask = 0x400;
    settings.weapon_slots = 1;
    settings.wake_sent = 0x11111111;
    settings.sleep_bias = 15;
    settings.wait_bound = 30;
    settings.retry_bound = 8;
    settings.keep_mask = 0x20;
    settings.secondary_mask = 0x20000;
    settings.detached_mask = 0x8000;
    settings.retry_mask = 0x400000;
    settings.result_restart = 10;
    settings.result_advance = 11;
    settings.result_keep = 12;
    settings.result_keep_too = 14;
    settings.result_wait = 13;
    settings.result_done = 15;
    settings.result_drop = 18;
    settings.result_rotate = 16;
    settings.result_retry = 19;
    settings.result_stop = 21;
    settings.result_stop_too = 22;
    settings.skip_zero_kind = true;
    return settings;
}

struct WideBinder {
    using Order = WideOrder;
    using Link = uint16_t;

    WideQueue& queue;
    WidePool& pool;
    sched::Parameters settings;
    uint32_t clock = 50;
    uint32_t unit_word = 0;
    uint32_t draw_value = 4;
    uint32_t fallback = 13;
    uint32_t answers[4]{};
    int answer_count = 0;
    int answer_at = 0;
    int dispatches = 0;
    int destroys = 0;
    int reports = 0;
    int weapon_clears = 0;
    uint32_t weapon_hits[4]{};
    uint32_t last_draw_bound = 0;
    uint32_t last_events = 0;
    bool last_done = false;
    bool idle_called = false;
    sched::Guard guard_answer = sched::Guard::proceed;
    std::size_t steps = 0;

    WideBinder(WideQueue& lists, WidePool& slots)
        : queue(lists), pool(slots), settings(made_up()) {}

    const sched::Parameters& parameters() const { return settings; }

    std::size_t& step_budget() { return steps; }

    Link& primary() { return queue.first; }

    Link& secondary() { return queue.second; }

    Link& link(Order& order) { return order.next; }

    Link next_of(const Order& order) const { return order.next; }

    Order* at(Link link) const { return link == none ? nullptr : &pool.orders[link]; }

    Link of(Order& order) const { return pool.ref(order); }

    Link empty() const { return none; }

    uint8_t kind(const Order& order) const { return order.kind; }

    uint8_t& phase(Order& order) { return order.phase; }

    uint32_t& wait(Order& order) { return order.wait; }

    uint32_t& wake(Order& order) { return order.wake; }

    uint32_t& raised(Order& order) { return order.raised; }

    bool kept(const Order& order) const {
        return (static_cast<uint32_t>(order.keep_byte) & settings.keep_mask) != 0;
    }

    bool on_secondary(const Order& order) const {
        return (order.marks & settings.secondary_mask) != 0;
    }

    void mark_detached(Order& order) { order.marks |= settings.detached_mask; }

    void mark_retry(Order& order) { order.marks |= settings.retry_mask; }

    Link list_for_kind(uint8_t sought) const {
        if ((sought & 1) != 0)
            return queue.second;
        return queue.first;
    }

    uint32_t tick() const { return clock; }

    uint32_t unit_events() const { return unit_word; }

    void clear_unit_events(uint32_t mask) { unit_word &= ~mask; }

    uint32_t draw(uint32_t bound) {
        last_draw_bound = bound;
        return draw_value;
    }

    uint32_t dispatch(Order&, uint32_t events) {
        ++dispatches;
        last_events = events;
        if (answer_at < answer_count)
            return answers[answer_at++];
        return fallback;
    }

    void destroy(Order&) { ++destroys; }

    void clear_weapon(uint32_t slot) {
        ++weapon_clears;
        if (slot < 4)
            ++weapon_hits[slot];
    }

    void report(const Order&, bool done) {
        ++reports;
        last_done = done;
    }

    sched::Fault on_idle() {
        idle_called = true;
        return sched::Fault::no_type;
    }

    sched::Guard guard() { return guard_answer; }

    void wipe() {
        dispatches = 0;
        destroys = 0;
        reports = 0;
        weapon_clears = 0;
        weapon_hits[0] = weapon_hits[1] = weapon_hits[2] = weapon_hits[3] = 0;
        last_draw_bound = 0;
        last_events = 0;
        last_done = false;
        idle_called = false;
        answer_count = 0;
        answer_at = 0;
        fallback = 13;
        guard_answer = sched::Guard::proceed;
        steps = 0;
        settings = made_up();
        clock = 50;
        unit_word = 0;
        draw_value = 4;
    }
};

void find_uses_the_callers_list() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& even = pool.orders[slot++];
    WideOrder& odd = pool.orders[slot++];
    even.kind = 38;
    odd.kind = 15;
    queue.first = pool.ref(even);
    queue.second = pool.ref(odd);
    OA_CHECK(sched::find_order(binder, 38) == &even);
    OA_CHECK(sched::find_order(binder, 15) == &odd);
    queue.first = none;
    OA_CHECK(sched::find_order(binder, 38) == nullptr);
    queue.first = pool.ref(even);
    queue.second = none;
    OA_CHECK(sched::find_order(binder, 15) == nullptr);
    WideOrder& later = pool.orders[slot++];
    later.kind = 38;
    even.next = pool.ref(later);
    queue.second = none;
    OA_CHECK(sched::find_order(binder, 38) == &even);
}

void remove_follows_the_callers_mark() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& head = pool.orders[slot++];
    WideOrder& side = pool.orders[slot++];
    side.marks = 0x20000;
    queue.first = pool.ref(head);
    queue.second = pool.ref(side);
    OA_CHECK(sched::remove_order(binder, side) == sched::Fault::none);
    OA_CHECK(queue.second == none);
    OA_CHECK(queue.first == pool.ref(head));
    OA_CHECK((side.marks & 0x8000) != 0);
    OA_CHECK(binder.destroys == 1);

    binder.wipe();
    head = {};
    queue.first = pool.ref(head);
    queue.second = none;
    OA_CHECK(sched::remove_order(binder, head) == sched::Fault::none);
    OA_CHECK(queue.first == none);
    OA_CHECK((head.marks & 0x8000) == 0);
    OA_CHECK(binder.destroys == 1);

    binder.wipe();
    WideOrder& decoy = pool.orders[slot++];
    decoy.list_byte = 4;
    decoy.marks = 0;
    queue.first = pool.ref(head);
    queue.second = pool.ref(decoy);
    OA_CHECK(sched::remove_order(binder, decoy) == sched::Fault::none);
    OA_CHECK(binder.destroys == 0);
    OA_CHECK(queue.second == pool.ref(decoy));
    OA_CHECK(queue.first == pool.ref(head));

    binder.wipe();
    WideOrder& missing = pool.orders[slot++];
    queue.first = pool.ref(head);
    OA_CHECK(sched::remove_order(binder, missing) == sched::Fault::none);
    OA_CHECK(binder.destroys == 0);
    OA_CHECK(queue.first == pool.ref(head));
}

void rotate_uses_the_callers_kind_and_budget() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& zero = pool.orders[slot++];
    WideOrder& tail = pool.orders[slot++];
    zero.kind = 0;
    tail.kind = 2;
    zero.next = pool.ref(tail);
    queue.first = pool.ref(zero);
    OA_CHECK(sched::rotate_primary(binder, zero) == sched::Fault::none);
    OA_CHECK(queue.first == pool.ref(zero));
    OA_CHECK(zero.next == pool.ref(tail));

    binder.wipe();
    WideOrder& head = pool.orders[slot++];
    WideOrder& middle = pool.orders[slot++];
    WideOrder& last = pool.orders[slot++];
    head.kind = 1;
    middle.kind = 2;
    last.kind = 3;
    head.next = pool.ref(middle);
    middle.next = pool.ref(last);
    queue.first = pool.ref(head);
    OA_CHECK(sched::rotate_primary(binder, head) == sched::Fault::none);
    OA_CHECK(queue.first == pool.ref(middle));
    OA_CHECK(middle.next == pool.ref(last));
    OA_CHECK(last.next == pool.ref(head));
    OA_CHECK(head.next == none);

    binder.wipe();
    head = {};
    head.kind = 2;
    queue.first = pool.ref(head);
    WideOrder& outsider = pool.orders[slot++];
    outsider.kind = 2;
    binder.settings.bound_walks = true;
    binder.settings.walk_budget = 4;
    OA_CHECK(sched::rotate_primary(binder, outsider) == sched::Fault::not_queued);
    OA_CHECK(queue.first == pool.ref(head));
    OA_CHECK(head.next == none);

    binder.wipe();
    head.kind = 2;
    queue.first = pool.ref(head);
    OA_CHECK(sched::rotate_primary(binder, head) == sched::Fault::none);
    OA_CHECK(queue.first == pool.ref(head));
    OA_CHECK(head.next == none);

    binder.wipe();
    WideOrder& a = pool.orders[slot++];
    WideOrder& b = pool.orders[slot++];
    WideOrder& c = pool.orders[slot++];
    a.kind = 1;
    b.kind = 1;
    c.kind = 1;
    a.next = pool.ref(b);
    b.next = pool.ref(c);
    queue.first = pool.ref(a);
    binder.settings.bound_walks = true;
    binder.settings.walk_budget = 1;
    OA_CHECK(sched::rotate_primary(binder, a) == sched::Fault::budget_spent);
    OA_CHECK(queue.first == pool.ref(a));
    OA_CHECK(a.next == pool.ref(b));
    OA_CHECK(b.next == pool.ref(c));
}

void clear_uses_the_callers_keep_mark() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& kept = pool.orders[slot++];
    WideOrder& gone = pool.orders[slot++];
    WideOrder& side = pool.orders[slot++];
    kept.keep_byte = 0x20;
    gone.keep_byte = 4;
    kept.next = pool.ref(gone);
    side.marks = 0x20000;
    queue.first = pool.ref(kept);
    queue.second = pool.ref(side);
    OA_CHECK(sched::clear_orders(binder, false) == sched::Fault::none);
    OA_CHECK(queue.first == pool.ref(kept));
    OA_CHECK(kept.next == none);
    OA_CHECK(queue.second == pool.ref(side));
    OA_CHECK(binder.destroys == 1);
    OA_CHECK((gone.marks & 0x8000) != 0);

    binder.wipe();
    kept.keep_byte = 0x20;
    kept.next = none;
    side.marks = 0x20000;
    queue.first = pool.ref(kept);
    queue.second = pool.ref(side);
    OA_CHECK(sched::clear_orders(binder, true) == sched::Fault::none);
    OA_CHECK(queue.first == none);
    OA_CHECK(queue.second == none);
    OA_CHECK(binder.destroys == 2);
    OA_CHECK((side.marks & 0x8000) != 0);
}

void primary_sleep_weapon_and_sentinel() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& order = pool.orders[slot++];
    order.wake = 1000;
    order.wait = 0x400;
    binder.unit_word = 0x400;
    binder.fallback = 13;
    queue.first = pool.ref(order);
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::none);
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(binder.last_events == 0x400);
    OA_CHECK(binder.weapon_clears == 1);
    OA_CHECK(binder.weapon_hits[0] == 1);
    OA_CHECK(binder.weapon_hits[1] == 0);
    OA_CHECK(binder.last_draw_bound == 30);
    OA_CHECK(order.wake == 69);
    OA_CHECK(order.wait == 0x10);
    OA_CHECK(binder.unit_word == 0);
    OA_CHECK(binder.reports == 0);

    binder.wipe();
    order = {};
    order.wake = 50;
    binder.clock = 50;
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 12;
    queue.first = pool.ref(order);
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(order.wake == 0x11111111);
    OA_CHECK((order.raised & 0x10) != 0);
    OA_CHECK(binder.dispatches == 1);

    binder.wipe();
    order = {};
    order.wait = 1;
    order.wake = 1000;
    binder.fallback = 12;
    binder.settings.count_steps = true;
    binder.steps = 4;
    queue.first = pool.ref(order);
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::none);
    OA_CHECK(binder.dispatches == 0);
    OA_CHECK(order.wait == 1);
    OA_CHECK(binder.steps == 3);

    binder.wipe();
    binder.settings.weapon_mask = 1;
    binder.settings.weapon_slots = 1;
    order = {};
    order.wait = 1;
    order.wake = 1000;
    binder.unit_word = 1;
    binder.fallback = 12;
    binder.settings.count_steps = true;
    binder.steps = 1;
    queue.first = pool.ref(order);
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(binder.weapon_clears == 1);
}

void primary_results_come_from_the_caller() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& first = pool.orders[slot++];
    WideOrder& second = pool.orders[slot++];
    WideOrder& side = pool.orders[slot++];
    first.next = pool.ref(second);
    side.marks = 0x20000;
    queue.first = pool.ref(first);
    queue.second = pool.ref(side);
    binder.settings.report_ended = true;
    binder.fallback = 3;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::none);
    OA_CHECK(queue.first == none);
    OA_CHECK(queue.second == none);
    OA_CHECK(binder.destroys == 3);
    OA_CHECK(binder.reports == 1);
    OA_CHECK(!binder.last_done);

    binder.wipe();
    first = {};
    second = {};
    first.next = pool.ref(second);
    queue.first = pool.ref(first);
    queue.second = none;
    binder.settings.report_ended = true;
    binder.fallback = 5;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::none);
    OA_CHECK(queue.first == none);
    OA_CHECK(binder.destroys == 2);
    OA_CHECK(binder.reports == 1);
    OA_CHECK(!binder.last_done);

    binder.wipe();
    first = {};
    second = {};
    first.kind = 4;
    second.kind = 5;
    first.next = pool.ref(second);
    queue.first = pool.ref(first);
    binder.settings.report_ended = true;
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 15;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(queue.first == pool.ref(second));
    OA_CHECK(binder.destroys == 1);
    OA_CHECK(binder.reports == 1);
    OA_CHECK(binder.last_done);
    OA_CHECK((first.marks & 0x8000) == 0);

    binder.wipe();
    first = {};
    second = {};
    first.next = pool.ref(second);
    queue.first = pool.ref(first);
    binder.settings.report_ended = true;
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 18;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(queue.first == pool.ref(second));
    OA_CHECK(binder.reports == 1);
    OA_CHECK(!binder.last_done);

    binder.wipe();
    first = {};
    second = {};
    first.kind = 1;
    second.kind = 2;
    first.next = pool.ref(second);
    queue.first = pool.ref(first);
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 16;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(queue.first == pool.ref(second));
    OA_CHECK(second.next == pool.ref(first));
    OA_CHECK(first.next == none);
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(binder.reports == 0);

    binder.wipe();
    first = {};
    first.phase = 4;
    first.wake = 1000;
    queue.first = pool.ref(first);
    binder.settings.report_ended = true;
    binder.fallback = 19;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::none);
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(first.phase == 0);
    OA_CHECK((first.marks & 0x400000) != 0);
    OA_CHECK((first.marks & 0x80) == 0);
    OA_CHECK(binder.reports == 0);
    OA_CHECK(binder.destroys == 0);
    OA_CHECK(binder.last_draw_bound == 8);
    OA_CHECK(first.wake == 69);
    OA_CHECK(first.wait == 0x10);
    OA_CHECK(queue.first == pool.ref(first));

    binder.wipe();
    first = {};
    second = {};
    first.next = pool.ref(second);
    queue.first = pool.ref(first);
    binder.settings.report_ended = true;
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 19;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(queue.first == pool.ref(second));
    OA_CHECK(binder.reports == 1);
    OA_CHECK(!binder.last_done);
    OA_CHECK(binder.destroys == 1);
    OA_CHECK((first.marks & 0x400000) != 0);
    OA_CHECK((first.marks & 0x8000) == 0);

    binder.wipe();
    first = {};
    first.phase = 4;
    queue.first = pool.ref(first);
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 10;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(first.phase == 0);
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(queue.first == pool.ref(first));

    binder.wipe();
    first.phase = 4;
    queue.first = pool.ref(first);
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 11;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(first.phase == 5);

    binder.wipe();
    first = {};
    queue.first = pool.ref(first);
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 14;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(queue.first == pool.ref(first));
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(binder.reports == 0);

    binder.wipe();
    first = {};
    first.phase = 4;
    queue.first = pool.ref(first);
    binder.settings.result_restart = 13;
    binder.settings.result_wait = 13;
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 13;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(first.phase == 0);
    OA_CHECK(binder.last_draw_bound == 0);
    OA_CHECK(binder.dispatches == 1);
}

void primary_limit_guard_budget_and_idle() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& order = pool.orders[slot++];
    WideOrder& side = pool.orders[slot++];
    side.marks = 0x20000;
    queue.first = pool.ref(order);
    queue.second = pool.ref(side);
    binder.settings.handler_limit = 2;
    binder.settings.report_ended = true;
    binder.fallback = 12;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::none);
    OA_CHECK(binder.dispatches == 2);
    OA_CHECK(binder.reports == 0);
    OA_CHECK(binder.destroys == 2);
    OA_CHECK(queue.first == none);
    OA_CHECK(queue.second == none);

    binder.wipe();
    order = {};
    queue.first = pool.ref(order);
    queue.second = none;
    binder.settings.guard_primary = true;
    binder.guard_answer = sched::Guard::stop;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::none);
    OA_CHECK(binder.dispatches == 0);
    OA_CHECK(!binder.idle_called);
    OA_CHECK(queue.first == pool.ref(order));

    binder.wipe();
    queue.first = none;
    binder.settings.guard_primary = true;
    binder.guard_answer = sched::Guard::stop;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::none);
    OA_CHECK(!binder.idle_called);

    binder.wipe();
    queue.first = none;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::no_type);
    OA_CHECK(binder.idle_called);
    OA_CHECK(binder.dispatches == 0);

    binder.wipe();
    order = {};
    queue.first = pool.ref(order);
    binder.settings.count_steps = true;
    binder.steps = 0;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(binder.dispatches == 0);
    OA_CHECK(queue.first == pool.ref(order));

    binder.wipe();
    queue.first = pool.ref(order);
    binder.settings.count_steps = true;
    binder.steps = 2;
    binder.fallback = 12;
    OA_CHECK(sched::primary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(binder.dispatches == 2);
    OA_CHECK(binder.steps == 0);
    OA_CHECK(queue.first == pool.ref(order));
}

void secondary_skips_stops_and_continues() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& waiting = pool.orders[slot++];
    WideOrder& ready = pool.orders[slot++];
    waiting.wait = 1;
    waiting.wake = 80;
    waiting.next = pool.ref(ready);
    queue.second = pool.ref(waiting);
    binder.fallback = 13;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::none);
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(binder.last_events == 0);
    OA_CHECK(binder.weapon_clears == 0);
    OA_CHECK(waiting.wake == 80);
    OA_CHECK(ready.wake == 69);
    OA_CHECK(ready.wait == 0x10);
    OA_CHECK(binder.last_draw_bound == 30);

    binder.wipe();
    waiting = {};
    ready = {};
    waiting.wait = 1;
    waiting.wake = 50;
    waiting.marks = 0x20000;
    queue.second = pool.ref(waiting);
    binder.fallback = 21;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::none);
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(queue.second == none);
    OA_CHECK(binder.destroys == 1);

    binder.wipe();
    waiting = {};
    ready = {};
    WideOrder& head = pool.orders[slot++];
    head.kind = 3;
    queue.first = pool.ref(head);
    waiting.marks = 0x20000;
    waiting.next = pool.ref(ready);
    ready.marks = 0x20000;
    queue.second = pool.ref(waiting);
    binder.fallback = 21;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::none);
    OA_CHECK(queue.second == pool.ref(ready));
    OA_CHECK(queue.first == pool.ref(head));
    OA_CHECK((waiting.marks & 0x8000) != 0);
    OA_CHECK(binder.dispatches == 1);

    binder.wipe();
    waiting = {};
    ready = {};
    waiting.marks = 0x20000;
    ready.marks = 0x20000;
    waiting.next = pool.ref(ready);
    queue.second = pool.ref(waiting);
    binder.fallback = 22;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::none);
    OA_CHECK(queue.second == pool.ref(ready));
    OA_CHECK(binder.dispatches == 1);

    binder.wipe();
    waiting = {};
    ready = {};
    waiting.marks = 0x20000;
    ready.marks = 0x20000;
    waiting.next = pool.ref(ready);
    queue.second = pool.ref(waiting);
    binder.fallback = 5;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::none);
    OA_CHECK(queue.second == none);
    OA_CHECK(binder.dispatches == 2);
    OA_CHECK(binder.destroys == 2);

    binder.wipe();
    waiting = {};
    waiting.phase = 4;
    waiting.marks = 0x20000;
    queue.second = pool.ref(waiting);
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 10;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(waiting.phase == 0);
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(binder.last_events == 0);

    binder.wipe();
    waiting.phase = 4;
    queue.second = pool.ref(waiting);
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 11;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(waiting.phase == 5);

    binder.wipe();
    waiting = {};
    waiting.phase = 4;
    waiting.marks = 0x20000;
    queue.second = pool.ref(waiting);
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 12;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(waiting.phase == 4);
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(binder.destroys == 0);
    OA_CHECK(queue.second == pool.ref(waiting));

    binder.wipe();
    waiting = {};
    waiting.phase = 4;
    waiting.marks = 0x20000;
    queue.second = pool.ref(waiting);
    binder.settings.count_steps = true;
    binder.steps = 1;
    binder.fallback = 14;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::budget_spent);
    OA_CHECK(waiting.phase == 4);
    OA_CHECK(binder.destroys == 0);
    OA_CHECK(queue.second == pool.ref(waiting));

    // One step to pass the sleeping order and one to run the ready one.
    binder.wipe();
    waiting = {};
    ready = {};
    waiting.wait = 1;
    waiting.wake = 80;
    waiting.marks = 0x20000;
    ready.marks = 0x20000;
    waiting.next = pool.ref(ready);
    queue.second = pool.ref(waiting);
    binder.settings.count_steps = true;
    binder.steps = 5;
    binder.fallback = 21;
    OA_CHECK(sched::secondary_orders(binder) == sched::Fault::none);
    OA_CHECK(binder.steps == 3);
    OA_CHECK(binder.dispatches == 1);
    OA_CHECK(queue.second == pool.ref(waiting));
    OA_CHECK(waiting.next == none);
    OA_CHECK((ready.marks & 0x8000) != 0);
}

void remove_walk_stops_at_the_callers_budget() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& a = pool.orders[slot++];
    WideOrder& b = pool.orders[slot++];
    WideOrder& c = pool.orders[slot++];
    a.next = pool.ref(b);
    b.next = pool.ref(c);
    queue.first = pool.ref(a);
    binder.settings.bound_walks = true;
    binder.settings.walk_budget = 1;
    OA_CHECK(sched::remove_order(binder, c) == sched::Fault::budget_spent);
    OA_CHECK(binder.destroys == 0);
    OA_CHECK(queue.first == pool.ref(a));
    OA_CHECK(a.next == pool.ref(b));
    OA_CHECK(b.next == pool.ref(c));
}

void arm_timer_wraps_the_callers_clock() {
    WideQueue queue;
    WidePool pool;
    WideBinder binder(queue, pool);
    int slot = 0;
    WideOrder& order = pool.orders[slot++];
    binder.clock = 0xfffffff0u;
    sched::arm_timer(binder, order, 0x20);
    OA_CHECK(order.wake == 0x10);
    OA_CHECK(order.wait == 0x10);
}

} // namespace

int main() {
    find_uses_the_callers_list();
    remove_follows_the_callers_mark();
    rotate_uses_the_callers_kind_and_budget();
    clear_uses_the_callers_keep_mark();
    primary_sleep_weapon_and_sentinel();
    primary_results_come_from_the_caller();
    primary_limit_guard_budget_and_idle();
    secondary_skips_stops_and_continues();
    remove_walk_stops_at_the_callers_budget();
    arm_timer_wraps_the_callers_clock();
    return oa::test::check_exit_status();
}
