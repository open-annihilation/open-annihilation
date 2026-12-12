// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Optional Kingdoms features plugged into the game shell. The library is registered. The behaviour
// is not in it yet.

#include "oa/kingdoms/app/extension.hpp"

namespace oa::kingdoms::app::extension {

bool module_present() noexcept {
    return true;
}

} // namespace oa::kingdoms::app::extension
