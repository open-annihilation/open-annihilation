// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match's order slots: which is handed out next, and how many are left for
// orders that are only queued.

#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::orders {

KingdomsOrder& order_store_take(OrderStore* store) noexcept {
    if (store == nullptr || store->orders == nullptr || store->in_use == nullptr ||
        store->capacity < 2) {
        end_list_full("order");
    }
    const auto take = [&](uint32_t slot) -> KingdomsOrder& {
        store->in_use[slot] = 1;
        KingdomsOrder& order = store->orders[slot];
        order = KingdomsOrder{};
        return order;
    };
    // Slots 1 up to the spare ones, starting after the cursor and ending on it.
    const uint32_t ordinary = store->capacity - store->spare;
    const uint32_t slots = ordinary - 1u;
    for (uint32_t step = 1; step <= slots; ++step) {
        const uint32_t slot = (store->cursor + step - 1u) % slots + 1u;
        if (store->in_use[slot] == 0) {
            store->cursor = slot;
            return take(slot);
        }
    }
    for (uint32_t slot = ordinary; slot < store->capacity; ++slot) {
        if (store->in_use[slot] == 0)
            return take(slot);
    }
    end_list_full("order");
}

KingdomsOrder& order_store_take(OrderQueueEnv& env) noexcept {
    return order_store_take(env.orders);
}

bool order_store_has_room(const OrderStore& store) noexcept {
    uint32_t free{};
    for (uint32_t slot = store.capacity; slot > 1; --slot) {
        if (store.in_use[slot - 1u] == 0 && ++free > store.kept)
            return true;
    }
    return false;
}

} // namespace oa::kingdoms::sim::orders
