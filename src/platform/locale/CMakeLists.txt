# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The languages the user prefers, as the operating system gives them:
# SDL's preferred locales, else the system's own query.
if(NOT TARGET SDL3::SDL3)
  return()
endif()
oa_add_module_library(oa-platform-locale src/locale.cpp PRIVATE SDL3::SDL3 oa-options)

if(BUILD_TESTING)
  # The locale environment variables read in their order, each locale once,
  # and SDL's list, which a hint the test sets stands in for the system's.
  oa_add_module_test(platform-locale tests/locale_test.cpp
    PRIVATE oa-platform-locale SDL3::SDL3 oa-test-support oa-options)
endif()
