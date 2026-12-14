# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The game switch's screens: the first-start choice, the question, the Games
# section and the medallions, with no SDL (settings.hpp).
add_library(oa-ui-settings src/settings.cpp src/draw.cpp)
add_library(oa::ui::settings ALIAS oa-ui-settings)
target_include_directories(oa-ui-settings PUBLIC include)
target_compile_features(oa-ui-settings PUBLIC cxx_std_20)
target_link_libraries(oa-ui-settings PUBLIC oa-ui-kit PRIVATE oa-data-languages oa-options)

if(BUILD_TESTING)
  add_executable(oa-ui-settings-test tests/settings_test.cpp)
  target_link_libraries(oa-ui-settings-test PRIVATE oa-ui-settings oa-test-support oa-ui-kit
    oa-base-sha256)
  add_test(NAME ui-settings COMMAND oa-ui-settings-test
    ${CMAKE_SOURCE_DIR}/languages/interface.tdf)
endif()
