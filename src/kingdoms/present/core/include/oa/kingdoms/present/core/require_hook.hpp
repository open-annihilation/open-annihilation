// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The one guard for a service a routine needs from its owner.
#pragma once

namespace oa::kingdoms::present::core {

/// Hands back a service the caller needs, or stops when the owner has not bound it.
///
/// The check is made where the routine reaches the service, so a path that
/// never uses a service runs without it.
///
/// @param hook the owner's binding; unset when it converts to false
/// @param name what the stop reports
/// @param stop the module's stop function, called with `name` for an unset
///        binding; it does not return
/// @return `hook`
template <class Hook, class Name, class Stop>
Hook require_hook(Hook hook, Name name, Stop stop) {
    if (!hook)
        stop(name);
    return hook;
}

} // namespace oa::kingdoms::present::core
