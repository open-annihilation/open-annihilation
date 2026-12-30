// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/registration.hpp"

#include "command_lookup.hpp"
#include "oa/ui/services/commands.hpp"

namespace oa::kingdoms::ui::console {
namespace command_lookup {

/// Orders command names without regard to ASCII case.
int compare(const char* a, const char* b) {
    return oa::ui::services::compare_nocase(a, b);
}

/// Resolves a one-based name in the registration catalogue.
const char* name_of(const CommandTable& table, oa_ref32 id) {
    if (!id || id > table.names.size())
        not_implemented("command name");
    return need(table.names[id - 1], "command name");
}

/// Finds the first name that does not sort before the requested word.
size_t lower_bound(const CommandTable& table, const char* word) {
    return oa::ui::services::command_lower_bound(
        table.rows.data(), table.count, word, [&](const CommandBinding& row) {
            return name_of(table, row.name);
        }
    );
}

} // namespace command_lookup

using command_lookup::name_of;

void console_register_command(CommandTable& table, CommandBinding binding) {
    const bool stored = oa::ui::services::command_insert_sorted(
        table.rows.data(), table.count, table.rows.size(), binding, [&](const CommandBinding& row) {
            return name_of(table, row.name);
        }
    );
    if (!stored)
        not_implemented("command table full");
}

void console_register_command_list(CommandTable& table, std::span<const CommandBinding> rows) {
    for (auto row : rows) {
        if (!row.name)
            return;
        console_register_command(table, row);
    }
}
} // namespace oa::kingdoms::ui::console
