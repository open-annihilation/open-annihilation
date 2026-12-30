// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One order scheduler for both games. The caller supplies the order record,
// the link a list head and an order hold, the two list heads, the draw's
// bound and bias, the marks and the result numbers. Nothing here chooses a
// game's values.
//
// A binder names its link type `Link` and turns links into orders and back:
// `at(link)` gives the order a link names, or null for the empty link;
// `of(order)` gives the link that names an order; `empty()` gives the empty
// link. `primary()`, `secondary()` and `link(order)` return references to the
// links the caller's records hold, so the lists are changed in place.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace oa::sim::order_scheduler {

/// Maximum nodes tracked by the cycle guard of a bounded primary-queue walk.
inline constexpr std::size_t cycle_guard_limit = 256;

/// Command bytes that never take the unit under the pointer as their target:
/// unload (5), stop (10) and build (14).
inline constexpr uint8_t unload_command = 5;
inline constexpr uint8_t stop_command = 10;
inline constexpr uint8_t build_command = 0x0e;

/// Half-width in 16.16 world units (16 pixels) within which a queued order
/// matches a click on the same coordinate axis.
inline constexpr uint32_t cancel_reach = 0x100000u;

/// Tests whether an armed command binds the unit under the pointer as its target.
///
/// @param command armed command byte
/// @return false for unload (5), stop (10) and build (14), true otherwise
[[nodiscard]] inline constexpr bool command_binds_cursor_unit(uint8_t command) noexcept {
    return command != unload_command && command != stop_command && command != build_command;
}

/// Tests whether two 16.16 world coordinates on one axis lie within
/// `cancel_reach` of each other, using 32-bit wrap-around subtraction.
///
/// @param a first signed 16.16 coordinate
/// @param b second signed 16.16 coordinate
/// @return true when `uint32_t(a) - uint32_t(b)` lies in `[-cancel_reach, cancel_reach]`
[[nodiscard]] inline constexpr bool within_cancel_reach(int32_t a, int32_t b) noexcept {
    return static_cast<uint32_t>(a) - static_cast<uint32_t>(b) + cancel_reach <= 2u * cancel_reach;
}

/// Sums the counts of a unit's orders that count builds of one type.
///
/// @param type build type to match
/// @param walk called with a visitor; it passes each order of both lists to
///        the visitor as whether the order counts builds, its type and its count
/// @return the sum, 0 when nothing matches
/// @quirk The signed sum wraps at 32 bits.
template <typename Walk>
[[nodiscard]] int32_t queued_count(uint32_t type, Walk&& walk) {
    uint32_t total = 0;
    walk([&](bool counts_builds, uint32_t order_type, int32_t count) {
        if (counts_builds && order_type == type)
            total += static_cast<uint32_t>(count);
    });
    return static_cast<int32_t>(total);
}

/// Why a pass stopped before the lists were finished.
enum class Fault : uint8_t {
    none,         ///< the pass finished
    budget_spent, ///< a walk or a pass took more steps than its budget
    not_queued,   ///< the order to rotate is not on the primary list
    no_type,      ///< the caller's idle unit has no type
};

/// Whether a primary pass may look at the list.
enum class Guard : uint8_t {
    proceed, ///< look at the primary list
    stop,    ///< leave the lists as they are
};

/// The numbers a caller supplies. A zero weapon mask clears no weapon, a zero
/// handler limit does not count calls, and a repeated result number takes the
/// earlier outcome.
struct Parameters {
    uint32_t timer_bit{};       ///< bit set in the wait word while an order sleeps
    uint32_t weapon_mask{};     ///< bit of the waking events that clears weapon targets
    uint32_t weapon_slots{};    ///< weapon targets cleared, from slot 0
    uint32_t wake_sent{};       ///< wake word stored once the deadline has passed
    uint32_t sleep_bias{};      ///< added to a draw when an order sleeps
    uint32_t wait_bound{};      ///< exclusive bound of the draw for a wait result
    uint32_t retry_bound{};     ///< exclusive bound of the draw for a retry that stays
    uint32_t keep_mask{};       ///< bit of the keep word that survives a partial clear
    uint32_t secondary_mask{};  ///< bit of the list word that selects the second list
    uint32_t detached_mask{};   ///< bit set when a removed order was not the primary head
    uint32_t retry_mask{};      ///< bit set when a result asks to try the order again
    uint32_t result_restart{};  ///< handler result that sets the phase back to 0
    uint32_t result_advance{};  ///< handler result that advances the phase
    uint32_t result_keep{};     ///< handler result that leaves the order
    uint32_t result_keep_too{}; ///< second handler result that leaves the order
    uint32_t result_wait{};     ///< handler result that sleeps for wait_bound
    uint32_t result_done{};     ///< primary result that removes the order, finished
    uint32_t result_drop{};     ///< primary result that removes the order, not finished
    uint32_t result_rotate{};   ///< primary result that moves the order to the tail
    uint32_t result_retry{};    ///< primary result that tries the order again
    uint32_t result_stop{};     ///< secondary result that removes the order and stops
    uint32_t result_stop_too{}; ///< second secondary result that removes and stops
    uint32_t handler_limit{};   ///< ready calls allowed; the next ready call clears both lists
    bool count_steps{};         ///< the step budget is spent at each primary and secondary step
    bool bound_walks{};         ///< a list walk stops at walk_budget
    bool report_ended{};        ///< tell the caller before removing an order a handler ended
    bool skip_zero_kind{};      ///< a rotate of an order whose kind is 0 does nothing
    bool guard_primary{};       ///< ask the caller whether each primary step may run
    std::size_t walk_budget{};  ///< steps one list walk may take when walks are bounded
};

/// Sets an order to sleep for `delay` ticks from the caller's clock.
///
/// The timer bit is set in the wait word and the wake word becomes the clock
/// plus the delay.
///
/// @tparam Binder supplies the order's wait and wake words and the clock
/// @param binder the caller's order and clock
/// @param order order that sleeps
/// @param delay ticks added to the clock
/// @quirk The sum wraps at 32 bits.
template <typename Binder>
void arm_timer(Binder& binder, typename Binder::Order& order, uint32_t delay) {
    binder.wait(order) |= binder.parameters().timer_bit;
    binder.wake(order) = binder.tick() + delay;
}

namespace detail {

/// Takes one step from the pass budget. A pass that does not count steps always may.
///
/// @tparam Binder supplies the step budget and the parameters
/// @param binder the caller's budget
/// @return false when the budget is already spent
template <typename Binder>
[[nodiscard]] bool take_step(Binder& binder) {
    if (!binder.parameters().count_steps)
        return true;
    std::size_t& budget = binder.step_budget();
    if (budget == 0)
        return false;
    --budget;
    return true;
}

/// Takes one step from a list walk. An unbounded walk always may.
///
/// @param settings the caller's walk bound
/// @param[in,out] budget steps still left in this walk
/// @return false when the walk is bounded and the budget is already spent
[[nodiscard]] inline bool take_walk(const Parameters& settings, std::size_t& budget) {
    if (!settings.bound_walks)
        return true;
    if (budget == 0)
        return false;
    --budget;
    return true;
}

} // namespace detail

/// Unlinks an order and hands it to the caller to destroy.
///
/// The list is the one the order's list mark selects. An order that is not on
/// that list is left alone. An order other than the primary head is marked
/// detached before it is destroyed. A bounded walk that runs out of steps
/// leaves the lists unchanged.
///
/// @tparam Binder supplies the lists, the marks and the destruction
/// @param binder the caller's lists
/// @param order order to remove
/// @return budget_spent, or none
template <typename Binder>
[[nodiscard]] Fault remove_order(Binder& binder, typename Binder::Order& order) {
    const Parameters& settings = binder.parameters();
    typename Binder::Order* const saved_head = binder.at(binder.primary());
    typename Binder::Link& selected =
        binder.on_secondary(order) ? binder.secondary() : binder.primary();
    typename Binder::Link* link = &selected;
    std::size_t budget = settings.walk_budget;
    while (binder.at(*link) != nullptr && binder.at(*link) != &order) {
        if (!detail::take_walk(settings, budget))
            return Fault::budget_spent;
        link = &binder.link(*binder.at(*link));
    }
    if (binder.at(*link) == nullptr)
        return Fault::none;
    *link = binder.link(order);
    if (&order != saved_head)
        binder.mark_detached(order);
    binder.destroy(order);
    return Fault::none;
}

/// Moves a primary order to the tail of the primary list.
///
/// An order whose kind is 0 is left where it is when the caller asks for that.
/// The tail is found before the order is unlinked, so a walk that runs out of
/// steps leaves the list unchanged. An order that is already the tail is left
/// where it is.
///
/// @tparam Binder supplies the primary list and the kind
/// @param binder the caller's lists
/// @param order order to move
/// @return not_queued when the order is not on the primary list, budget_spent
///         when a bounded walk runs out, else none
template <typename Binder>
[[nodiscard]] Fault rotate_primary(Binder& binder, typename Binder::Order& order) {
    const Parameters& settings = binder.parameters();
    if (settings.skip_zero_kind && binder.kind(order) == 0)
        return Fault::none;
    typename Binder::Link* link = &binder.primary();
    std::size_t budget = settings.walk_budget;
    while (binder.at(*link) != &order) {
        if (!detail::take_walk(settings, budget))
            return Fault::budget_spent;
        if (binder.at(*link) == nullptr)
            return Fault::not_queued;
        link = &binder.link(*binder.at(*link));
    }
    typename Binder::Link& next = binder.link(order);
    typename Binder::Link* tail = &next;
    while (binder.at(*tail) != nullptr) {
        if (!detail::take_walk(settings, budget))
            return Fault::budget_spent;
        tail = &binder.link(*binder.at(*tail));
    }
    if (tail == &next)
        return Fault::none;
    *link = next;
    *tail = binder.of(order);
    next = binder.empty();
    return Fault::none;
}

/// Destroys orders on the primary list, and on the second list when `all` is set.
///
/// A partial clear keeps an order whose keep mark is set and destroys the
/// others. A full clear then removes whatever is at the head of the second
/// list until that list is empty. An order other than the primary head saved
/// at the start is marked detached.
///
/// @tparam Binder supplies the lists, the keep mark and the destruction
/// @param binder the caller's lists
/// @param all true destroys every order on both lists
/// @return budget_spent when a bounded walk runs out, with the orders reached
///         by then destroyed, else none
template <typename Binder>
[[nodiscard]] Fault clear_orders(Binder& binder, bool all) {
    const Parameters& settings = binder.parameters();
    typename Binder::Order* const saved_head = binder.at(binder.primary());
    typename Binder::Link* link = &binder.primary();
    std::size_t budget = settings.walk_budget;
    while (binder.at(*link) != nullptr) {
        if (!detail::take_walk(settings, budget))
            return Fault::budget_spent;
        typename Binder::Order& node = *binder.at(*link);
        if (!all && binder.kept(node)) {
            link = &binder.link(node);
        } else {
            *link = binder.link(node);
            if (&node != saved_head)
                binder.mark_detached(node);
            binder.destroy(node);
        }
    }
    if (all) {
        while (binder.at(binder.secondary()) != nullptr) {
            if (!detail::take_walk(settings, budget))
                return Fault::budget_spent;
            if (const Fault fault = remove_order(binder, *binder.at(binder.secondary()));
                fault != Fault::none)
                return fault;
        }
    }
    return Fault::none;
}

/// Runs the primary order until a handler yields.
///
/// An order runs once its wake has passed or an awaited event is raised. The
/// handler's result then restarts, advances, delays, removes, rotates, retries
/// or clears it. An empty list is the caller's idle case. A caller that counts
/// steps stops when the step budget is spent. A caller that limits handler
/// calls clears both lists on the next ready order.
///
/// @tparam Binder supplies the order, the events, the handler and the clock
/// @param binder the caller's order and handler
/// @return the fault of a removal, a rotation, a clear, the idle case, or a
///         spent step budget, else none
template <typename Binder>
[[nodiscard]] Fault primary_orders(Binder& binder) {
    const Parameters& settings = binder.parameters();
    uint32_t ready = 0;
    for (;;) {
        if (settings.guard_primary && binder.guard() == Guard::stop)
            return Fault::none;
        if (!detail::take_step(binder))
            return Fault::budget_spent;
        typename Binder::Order* const order = binder.at(binder.primary());
        if (order == nullptr)
            return binder.on_idle();
        if (binder.wake(*order) <= binder.tick()) {
            binder.wake(*order) = settings.wake_sent;
            binder.raised(*order) |= settings.timer_bit;
        }
        const uint32_t events =
            (binder.unit_events() | binder.raised(*order)) & binder.wait(*order);
        if (binder.wait(*order) != 0 && events == 0)
            return Fault::none;
        binder.clear_unit_events(events);
        binder.wait(*order) = 0;
        binder.raised(*order) &= ~events;
        if (settings.handler_limit != 0) {
            ++ready;
            if (ready > settings.handler_limit)
                return clear_orders(binder, true);
        }
        if (settings.weapon_mask != 0 && (events & settings.weapon_mask) != 0) {
            for (uint32_t slot = 0; slot < settings.weapon_slots; ++slot)
                binder.clear_weapon(slot);
        }
        const uint32_t result = binder.dispatch(*order, events);
        if (result == settings.result_restart) {
            binder.phase(*order) = 0;
        } else if (result == settings.result_advance) {
            ++binder.phase(*order);
        } else if (result == settings.result_keep || result == settings.result_keep_too) {
            // The handler keeps the order. The pass comes back to it.
        } else if (result == settings.result_wait) {
            arm_timer(binder, *order, binder.draw(settings.wait_bound) + settings.sleep_bias);
        } else if (result == settings.result_done || result == settings.result_drop) {
            if (settings.report_ended)
                binder.report(*order, result == settings.result_done);
            if (const Fault fault = remove_order(binder, *order); fault != Fault::none)
                return fault;
        } else if (result == settings.result_rotate) {
            if (const Fault fault = rotate_primary(binder, *order); fault != Fault::none)
                return fault;
        } else if (result == settings.result_retry) {
            binder.mark_retry(*order);
            if (binder.at(binder.link(*order)) != nullptr) {
                if (settings.report_ended)
                    binder.report(*order, false);
                if (const Fault fault = remove_order(binder, *order); fault != Fault::none)
                    return fault;
            } else {
                binder.phase(*order) = 0;
                arm_timer(binder, *order, binder.draw(settings.retry_bound) + settings.sleep_bias);
            }
        } else {
            if (settings.report_ended)
                binder.report(*order, false);
            return clear_orders(binder, true);
        }
    }
}

/// Runs every ready order on the second list.
///
/// An order whose wait word is set and whose wake is still ahead is skipped.
/// Results that stop remove the order and return. Any other result that does
/// not keep, restart, advance or wait removes the order and continues from
/// the head.
///
/// @tparam Binder supplies the second list, the handler and the clock
/// @param binder the caller's order and handler
/// @return the fault of a removal or a spent step budget, else none
template <typename Binder>
[[nodiscard]] Fault secondary_orders(Binder& binder) {
    const Parameters& settings = binder.parameters();
    for (;;) {
        typename Binder::Order* order = binder.at(binder.secondary());
        while (order != nullptr && binder.wait(*order) != 0 &&
               binder.wake(*order) > binder.tick()) {
            if (!detail::take_step(binder))
                return Fault::budget_spent;
            order = binder.at(binder.link(*order));
        }
        if (order == nullptr)
            return Fault::none;
        if (!detail::take_step(binder))
            return Fault::budget_spent;
        binder.wait(*order) = 0;
        const uint32_t result = binder.dispatch(*order, 0);
        if (result == settings.result_restart) {
            binder.phase(*order) = 0;
        } else if (result == settings.result_advance) {
            ++binder.phase(*order);
        } else if (result == settings.result_keep || result == settings.result_keep_too) {
            // The handler keeps the order. The pass comes back to the head.
        } else if (result == settings.result_wait) {
            arm_timer(binder, *order, binder.draw(settings.wait_bound) + settings.sleep_bias);
        } else if (result == settings.result_stop || result == settings.result_stop_too) {
            return remove_order(binder, *order);
        } else if (const Fault fault = remove_order(binder, *order); fault != Fault::none) {
            return fault;
        }
    }
}

/// Returns the first order of a kind on the list the caller chooses for that kind.
///
/// @tparam Binder supplies the list head for a kind, each order's next link,
///         the way from a link to its order, and the kind word
/// @param binder the caller's lists
/// @param kind kind to find
/// @return the order, or null
template <typename Binder>
[[nodiscard]] typename Binder::Order* find_order(Binder& binder, uint8_t kind) {
    for (typename Binder::Order* order = binder.at(binder.list_for_kind(kind)); order != nullptr;
         order = binder.at(binder.next_of(*order))) {
        if (binder.kind(*order) == kind)
            return order;
    }
    return nullptr;
}

/// Inserts an order before `before` on the list its list mark selects.
///
/// Passing null for `before` appends the order at the tail of that list. When
/// `before` is non-null, `order` inherits the overlay mark of `before`. An
/// unbounded walk that reaches the end without finding a non-null `before`
/// leaves the list unchanged and returns `not_queued`.
///
/// @tparam Binder supplies the lists, link resolution and overlay inheritance
/// @param binder the caller's lists
/// @param order order to insert
/// @param before successor in the selected list, or null to append
/// @return `not_queued` when an unbounded walk cannot find `before`, else `none`
template <typename Binder>
[[nodiscard]] Fault
insert_before(Binder& binder, typename Binder::Order& order, typename Binder::Order* before) {
    const Parameters& settings = binder.parameters();
    typename Binder::Link& selected =
        binder.on_secondary(order) ? binder.secondary() : binder.primary();
    typename Binder::Link* link = &selected;
    std::size_t budget = settings.walk_budget;
    while (binder.at(*link) != nullptr && binder.at(*link) != before) {
        if (!detail::take_walk(settings, budget))
            break;
        link = &binder.link(*binder.at(*link));
    }
    if (!settings.bound_walks && before != nullptr && binder.at(*link) == nullptr)
        return Fault::not_queued;
    *link = binder.of(order);
    binder.link(order) = before != nullptr ? binder.of(*before) : binder.empty();
    if (before != nullptr)
        binder.inherit_overlay(order, *before);
    return Fault::none;
}

/// Queues an order after the primary order carrying the queue-tail mark,
/// moving that mark to it, or appends it at the end of the primary list.
///
/// When walks are bounded, the scan tracks visited nodes up to the lesser of
/// `walk_budget` and `cycle_guard_limit`, breaks a cycle by linking `order`
/// after the repeated node, and links `order` in place of any node the caller
/// does not own.
///
/// @tparam Binder supplies the primary list, queue-tail mark and ownership test
/// @param binder the caller's lists
/// @param order order to queue; receives the queue-tail mark
template <typename Binder>
void insert_after_tail(Binder& binder, typename Binder::Order& order) {
    const Parameters& settings = binder.parameters();
    binder.mark_queue_tail(order);
    binder.link(order) = binder.empty();
    typename Binder::Link* link = &binder.primary();
    if (!settings.bound_walks) {
        for (typename Binder::Order* current = binder.at(*link); current != nullptr;
             current = binder.at(*link)) {
            if (binder.is_queue_tail(*current)) {
                binder.clear_queue_tail(*current);
                binder.link(order) = binder.link(*current);
                binder.link(*current) = binder.of(order);
                return;
            }
            link = &binder.link(*current);
        }
        *link = binder.of(order);
        return;
    }
    typename Binder::Order* seen[cycle_guard_limit]{};
    const std::size_t limit = std::min(settings.walk_budget, cycle_guard_limit);
    std::size_t count = 0;
    while (binder.at(*link) != nullptr && count < limit) {
        typename Binder::Order* const current = binder.at(*link);
        if (current == &order)
            break;
        if (std::find(seen, seen + count, current) != seen + count) {
            binder.link(*current) = binder.of(order);
            return;
        }
        seen[count++] = current;
        if (!binder.owned(*current)) {
            *link = binder.of(order);
            return;
        }
        if (binder.is_queue_tail(*current)) {
            binder.clear_queue_tail(*current);
            typename Binder::Order* next = binder.at(binder.link(*current));
            if (next == &order || next == current ||
                std::find(seen, seen + count, next) != seen + count) {
                next = nullptr;
            }
            binder.link(order) = next != nullptr ? binder.of(*next) : binder.empty();
            binder.link(*current) = binder.of(order);
            return;
        }
        link = &binder.link(*current);
    }
    *link = binder.of(order);
}

/// Removes overlay orders from the head of the primary list until a non-overlay
/// order, `stop_at`, an empty list or the walk bound is reached.
///
/// When walks are bounded, an unowned head empties the primary list and stops
/// the walk.
///
/// @tparam Binder supplies the primary list, overlay test, ownership test and
///         head removal
/// @param binder the caller's lists
/// @param stop_at optional order at which the scan stops without removing it
/// @return any fault returned by `remove_head`, else `none`
template <typename Binder>
[[nodiscard]] Fault drop_head_overlays(Binder& binder, typename Binder::Order* stop_at = nullptr) {
    const Parameters& settings = binder.parameters();
    std::size_t budget = settings.walk_budget;
    for (;;) {
        typename Binder::Order* const head = binder.at(binder.primary());
        if (head == nullptr || head == stop_at)
            return Fault::none;
        if (!detail::take_walk(settings, budget))
            return Fault::none;
        if (settings.bound_walks && !binder.owned(*head)) {
            binder.primary() = binder.empty();
            return Fault::none;
        }
        if (!binder.is_overlay(*head))
            return Fault::none;
        if (const Fault fault = binder.remove_head(*head); fault != Fault::none)
            return fault;
        if (binder.at(binder.primary()) == head)
            return Fault::none;
    }
}

/// Ensures one patrol-return anchor order is queued on the primary list, then
/// marks `order` as cloned.
///
/// Scans the primary list for an order already carrying the patrol-cloned mark.
/// If found, marks `order` and returns. Otherwise, when `order` has a nonzero
/// kind, asks the caller to append a patrol copy at the unit's current position
/// and marks `order` when that copy was queued.
///
/// @tparam Binder supplies the primary list, patrol-cloned mark, kind and copy
///         creation
/// @param binder the caller's lists
/// @param order patrol order being anchored
template <typename Binder>
void ensure_patrol_cloned(Binder& binder, typename Binder::Order& order) {
    const Parameters& settings = binder.parameters();
    bool cloned = false;
    if (!settings.bound_walks) {
        for (typename Binder::Order* node = binder.at(binder.primary()); node != nullptr;
             node = binder.at(binder.link(*node))) {
            if (binder.is_patrol_cloned(*node)) {
                cloned = true;
                break;
            }
        }
    } else {
        typename Binder::Order* seen[cycle_guard_limit]{};
        const std::size_t limit = std::min(settings.walk_budget, cycle_guard_limit);
        std::size_t count = 0;
        for (typename Binder::Order* node = binder.at(binder.primary());
             node != nullptr && count < limit;
             node = binder.at(binder.link(*node))) {
            if (std::find(seen, seen + count, node) != seen + count)
                break;
            seen[count++] = node;
            if (binder.is_patrol_cloned(*node)) {
                cloned = true;
                break;
            }
        }
    }
    if (cloned) {
        binder.mark_patrol_cloned(order);
        return;
    }
    if (binder.kind(order) == 0)
        return;
    if (binder.append_patrol_copy(order))
        binder.mark_patrol_cloned(order);
}

} // namespace oa::sim::order_scheduler
