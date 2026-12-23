# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# TA: Kingdoms' own side of Settings, with no SDL: the pages it adds
# (pages.hpp), the settings in effect for it (settings.hpp) and its profile.
# The OA layer hosts the dialog itself.
add_library(oa-ui-settings src/settings.cpp src/pages.cpp src/profile.cpp)
add_library(oa::ui::settings ALIAS oa-ui-settings)
target_include_directories(oa-ui-settings PUBLIC include)
target_compile_features(oa-ui-settings PUBLIC cxx_std_20)
target_link_libraries(oa-ui-settings PUBLIC oa-ui-kit
    oa-platform-preferences oa-ui-engine-settings oa-ui-game-switch
  PRIVATE oa-platform-shims oa-data-languages oa-options)

if(BUILD_TESTING)
  add_executable(oa-ui-settings-test tests/settings_test.cpp)
  target_link_libraries(oa-ui-settings-test PRIVATE oa-ui-settings
    oa-ui-game-picker oa-test-support oa-ui-kit oa-ui-engine-settings oa-platform-preferences
    oa-ui-game-switch oa-app-shell-settings-store)
  add_test(NAME ui-settings COMMAND oa-ui-settings-test
    ${CMAKE_SOURCE_DIR}/languages/interface.tdf)
endif()
