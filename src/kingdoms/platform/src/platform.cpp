// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms services the game asks of the machine it runs on. The library is registered. The
// behaviour is not in it yet.

#include "oa/kingdoms/platform/module.hpp"

namespace oa::kingdoms::platform {

bool module_present() noexcept {
    return true;
}

} // namespace oa::kingdoms::platform
