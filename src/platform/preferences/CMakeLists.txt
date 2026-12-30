# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-platform-preferences src/preferences.cpp
  PUBLIC oa-options
  PRIVATE oa-base-threads oa-platform-shims)
if(APPLE)
  enable_language(OBJCXX)
  target_sources(oa-platform-preferences PRIVATE src/apple_location.mm)
  set_target_properties(oa-platform-preferences PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED ON)
  target_link_libraries(oa-platform-preferences PRIVATE "-framework Foundation")
elseif(WIN32)
  target_link_libraries(oa-platform-preferences PRIVATE shell32)
endif()
if(BUILD_TESTING)
  oa_add_module_test(preferences tests/preferences_test.cpp tests/identity_test.cpp
    PRIVATE oa-platform-preferences)
endif()
