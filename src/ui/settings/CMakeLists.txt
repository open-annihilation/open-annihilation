# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The game switch's screens: the Games section and the medallions,
# with no SDL (settings.hpp). Choose a game is the picker.
add_library(oa-ui-settings src/settings.cpp src/draw.cpp src/settings_dialog.cpp)
add_library(oa::ui::settings ALIAS oa-ui-settings)
target_include_directories(oa-ui-settings PUBLIC include)
target_compile_features(oa-ui-settings PUBLIC cxx_std_20)
set_property(SOURCE src/settings_dialog.cpp APPEND
  PROPERTY COMPILE_DEFINITIONS "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\"")
target_link_libraries(oa-ui-settings PUBLIC oa-ui-kit oa-ui-library oa-ui-game-picker
  PRIVATE oa-platform-shims oa-platform-preferences oa-data-languages
    oa-ui-engine-settings oa-options)

if(BUILD_TESTING)
  add_executable(oa-ui-settings-test tests/settings_test.cpp)
  target_link_libraries(oa-ui-settings-test PRIVATE oa-ui-settings oa-test-support oa-ui-kit
    oa-base-sha256)
  add_test(NAME ui-settings COMMAND oa-ui-settings-test
    ${CMAKE_SOURCE_DIR}/languages/interface.tdf)
endif()
