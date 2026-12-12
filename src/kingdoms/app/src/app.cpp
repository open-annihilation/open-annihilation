// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms game shell: startup, the running game and how it stops. The library is registered.
// The behaviour is not in it yet.

#include "oa/kingdoms/app/module.hpp"

namespace oa::kingdoms::app {

bool module_present() noexcept {
    return true;
}

} // namespace oa::kingdoms::app
