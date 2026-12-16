// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Helpers shared by command registration and dispatch.
#pragma once

#include "oa/kingdoms/ui/console/labels.hpp"
#include "oa/kingdoms/ui/console/registration.hpp"

namespace oa::kingdoms::ui::console {
namespace command_lookup {

/// Requires the owner to supply each service its command reaches.
template <class T>
T need(T value, const char* name) {
    if (!value)
        not_implemented(name);
    return value;
}

/// Orders command names without regard to ASCII case.
int compare(const char* a, const char* b);

/// Resolves a one-based name in the registration catalogue.
const char* name_of(const CommandTable& table, oa_ref32 id);

/// Finds the first name that does not sort before the requested word.
size_t lower_bound(const CommandTable& table, const char* word);

} // namespace command_lookup

} // namespace oa::kingdoms::ui::console
