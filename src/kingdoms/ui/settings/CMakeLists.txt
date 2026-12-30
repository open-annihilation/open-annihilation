# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms' own Settings pages: Games and Mods. The test keeps the name
# ui-settings and the interface catalogue it is given.
oa_add_module_library(oa-kingdoms-ui-settings src/pages.cpp
  PUBLIC oa-ui-settings oa-ui-kit oa-ui-game-switch oa-platform-preferences
    oa-ui-engine-settings)

if(BUILD_TESTING)
  add_executable(oa-ui-settings-test tests/settings_test.cpp)
  target_link_libraries(oa-ui-settings-test PRIVATE oa-kingdoms-ui-settings
    oa-ui-settings oa-ui-game-picker oa-test-support oa-ui-kit oa-ui-engine-settings
    oa-platform-preferences oa-ui-game-switch oa-app-shell-settings-store)
  add_test(NAME ui-settings COMMAND oa-ui-settings-test
    ${CMAKE_SOURCE_DIR}/languages/interface.tdf)
endif()
