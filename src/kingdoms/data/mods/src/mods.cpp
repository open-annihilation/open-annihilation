// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which mods a Kingdoms game accepts. The library is registered. The behaviour is not in it yet.

#include "oa/kingdoms/data/mods.hpp"

namespace oa::kingdoms::data::mods {

bool module_present() noexcept {
    return true;
}

} // namespace oa::kingdoms::data::mods
