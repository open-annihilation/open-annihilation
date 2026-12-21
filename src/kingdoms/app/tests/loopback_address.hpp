// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Loopback addresses that let several rooms bind in one process.
#pragma once

#include <string>

#ifndef _WIN32
#include <unistd.h>

namespace oa::kingdoms::app::tests {

/// Names a loopback address of this test process, so that tests run side by side never share one.
///
/// @param base the address's second number, one for each room of the process
inline std::string loopback_address(int base) {
    const auto pid = static_cast<unsigned>(::getpid());
    return "127." + std::to_string(base) + "." + std::to_string((pid >> 8) & 255) + "." +
           std::to_string(pid & 255);
}

} // namespace oa::kingdoms::app::tests
#endif
