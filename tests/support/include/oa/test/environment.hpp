// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// An environment variable that a test sets for the code it calls.
#pragma once

#include <cstdlib>

namespace oa::test {

/// Sets an environment variable, or removes it, where the C library, SDL and the system all see it.
///
/// On Windows the C library keeps its own copy of the variables, which SDL's own functions for
/// this leave as it was.
///
/// @param name the variable
/// @param value its value; null or empty removes it
inline void set_environment(const char* name, const char* value) {
    const bool there = value != nullptr && *value != '\0';
#if defined(_WIN32)
    (void)_putenv_s(name, there ? value : "");
#else
    (void)(there ? ::setenv(name, value, 1) : ::unsetenv(name));
#endif
}

} // namespace oa::test
