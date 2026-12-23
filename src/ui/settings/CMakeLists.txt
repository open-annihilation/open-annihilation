# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The game switch's screens: the Games section and the OA buttons,
# with no SDL (settings.hpp). Choose a game is the picker.
add_library(oa-ui-settings src/settings.cpp src/draw.cpp src/settings_dialog.cpp src/profile.cpp
  src/tour.cpp)
add_library(oa::ui::settings ALIAS oa-ui-settings)
target_include_directories(oa-ui-settings PUBLIC include)
target_compile_features(oa-ui-settings PUBLIC cxx_std_20)
set_property(SOURCE src/settings_dialog.cpp APPEND
  PROPERTY COMPILE_DEFINITIONS "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")
target_link_libraries(oa-ui-settings PUBLIC oa-ui-kit oa-ui-library oa-ui-first-run oa-ui-game-picker
    oa-platform-preferences oa-ui-engine-settings oa-ui-game-switch
  PRIVATE oa-platform-shims oa-data-languages oa-options)

if(BUILD_TESTING)
  # Clicks the Settings dialog's controls by name, for the tests of this
  # library and of the game that shows it.
  add_library(oa-ui-settings-pointer INTERFACE)
  add_library(oa::ui::settings_pointer ALIAS oa-ui-settings-pointer)
  target_include_directories(oa-ui-settings-pointer INTERFACE tests/include)
  target_link_libraries(oa-ui-settings-pointer INTERFACE oa-ui-settings oa-ui-kit oa-test-support)

  add_executable(oa-ui-settings-test tests/settings_test.cpp)
  target_link_libraries(oa-ui-settings-test PRIVATE oa-ui-settings oa-ui-settings-pointer
    oa-test-support oa-ui-kit oa-ui-engine-settings oa-platform-preferences
    oa-ui-game-switch oa-app-shell-settings-store)
  add_test(NAME ui-settings COMMAND oa-ui-settings-test
    ${CMAKE_SOURCE_DIR}/languages/interface.tdf)
endif()
