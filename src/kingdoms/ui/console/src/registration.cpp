// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/registration.hpp"

#include "command_lookup.hpp"

#include <cstring>

namespace oa::kingdoms::ui::console {
namespace command_lookup {

/// Orders command names without regard to ASCII case.
int compare(const char* a, const char* b) {
    const auto lower = [](unsigned char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; };
    while (*a && lower(*a) == lower(*b)) {
        ++a;
        ++b;
    }
    return lower(*a) - lower(*b);
}

/// Resolves a one-based name in the registration catalogue.
const char* name_of(const CommandTable& table, oa_ref32 id) {
    if (!id || id > table.names.size())
        not_implemented("command name");
    return need(table.names[id - 1], "command name");
}

/// Finds the first name that does not sort before the requested word.
size_t lower_bound(const CommandTable& table, const char* word) {
    size_t first = 0, last = table.count;
    while (first < last) {
        const auto middle = first + (last - first) / 2;
        if (compare(name_of(table, table.rows[middle].name), word) < 0)
            first = middle + 1;
        else
            last = middle;
    }
    return first;
}

} // namespace command_lookup

using command_lookup::lower_bound;
using command_lookup::name_of;

void console_register_command(CommandTable& table, CommandBinding binding) {
    const char* key = name_of(table, binding.name);
    const size_t pos = lower_bound(table, key);
    if (pos < table.count && std::strcmp(name_of(table, table.rows[pos].name), key) == 0) {
        table.rows[pos].handler = binding.handler;
        table.rows[pos].mask = binding.mask;
        return;
    }
    if (table.count == table.rows.size())
        not_implemented("command table full");
    for (size_t i = table.count; i > pos; --i)
        table.rows[i] = table.rows[i - 1];
    table.rows[pos] = binding;
    ++table.count;
}

void console_register_command_list(CommandTable& table, std::span<const CommandBinding> rows) {
    for (auto row : rows) {
        if (!row.name)
            return;
        console_register_command(table, row);
    }
}
} // namespace oa::kingdoms::ui::console
