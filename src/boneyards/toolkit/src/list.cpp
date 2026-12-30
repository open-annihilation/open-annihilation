// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Growable window pointer arrays.
#include <cstdlib>
#include <cstring>

#include "list.hpp"
#include "oa/ui/toolkit/scroll.hpp"

namespace oa::boneyards {

namespace {
/// Native storage for the desktop and child pointer lists.
struct WindowListAccess {
    int32_t window_count(WindowList* list) const { return list->count; }

    int32_t window_capacity(WindowList* list) const { return list->capacity; }

    Window* window_at(WindowList* list, int32_t i) const { return list->items[i]; }

    void grow_windows(WindowList* list, int32_t capacity) const {
        auto* items = static_cast<Window**>(std::realloc(list->items, sizeof(Window*) * capacity));
        if (!items)
            std::abort();
        list->items = items;
        list->capacity = capacity;
    }

    void insert_window(WindowList* list, int32_t position, Window* window) const {
        std::memmove(
            list->items + position + 1,
            list->items + position,
            sizeof(Window*) * (list->count - position)
        );
        list->items[position] = window;
        ++list->count;
    }
};
} // namespace

void list_add_unique(WindowList* list, Window* window) {
    list_insert_unique(list, window, list->count);
}

void list_insert_unique(WindowList* list, Window* window, int32_t position) {
    ops::list_add_unique(list, window, position, WindowListAccess{});
}

bool list_remove(WindowList* list, Window* window) {
    if (window == nullptr) {
        return false;
    }
    for (int32_t i = 0; i < list->count; ++i) {
        if (list->items[i] == window) {
            list_remove_at(list, i);
            return true;
        }
    }
    return false;
}

void list_remove_at(WindowList* list, int32_t index) {
    if (index < 0 || index >= list->count) {
        return;
    }
    std::memmove(
        list->items + index, list->items + index + 1, sizeof(Window*) * (list->count - index - 1)
    );
    --list->count;
}

void list_free(WindowList* list) {
    std::free(list->items);
    *list = WindowList{};
}

} // namespace oa::boneyards
