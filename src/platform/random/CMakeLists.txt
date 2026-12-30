# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Random bytes from the system's generator. No SDL.
oa_add_module_library(oa-platform-random src/random.cpp PUBLIC oa-options)

if(BUILD_TESTING)
  oa_add_module_test(platform-random tests/random_test.cpp
    PRIVATE oa-platform-random oa-test-support)
  set_tests_properties(platform-random PROPERTIES TIMEOUT 30)
endif()
