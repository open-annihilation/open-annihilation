// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The X library's own declarations, as its binary interface fixes them. SDL
// loads that library as the game runs, so a build needs none of its headers.
// The handler and its test share them, so both call it by one function type.
#pragma once

namespace oa::app::x_library {

struct Display;

/// The X library's record of an error.
struct ErrorEvent {
    int type{};
    Display* display{};
    unsigned long resource{};
    unsigned long serial{};
    unsigned char error_code{};
    unsigned char request_code{};
    unsigned char minor_code{};
};

using ErrorHandler = int (*)(Display*, ErrorEvent*);

} // namespace oa::app::x_library
