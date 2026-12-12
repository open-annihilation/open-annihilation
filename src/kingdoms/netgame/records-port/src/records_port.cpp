// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms network records bound to this game's layout. The library is registered. The behaviour is
// not in it yet.

#include "oa/kingdoms/netgame/records_port.hpp"

namespace oa::kingdoms::netgame::records_port {

bool module_present() noexcept {
    return true;
}

} // namespace oa::kingdoms::netgame::records_port
