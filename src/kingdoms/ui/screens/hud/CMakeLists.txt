# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The battle desktop, the panels drawn over it, and the playback menu.
add_library(oa-kingdoms-ui-screens-hud src/hud.cpp)
add_library(oa::kingdoms::ui::screens_hud ALIAS oa-kingdoms-ui-screens-hud)
target_include_directories(oa-kingdoms-ui-screens-hud PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-hud PUBLIC oa-formats-gui PRIVATE oa-kingdoms-ui-gui)
target_compile_features(oa-kingdoms-ui-screens-hud PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-hud-test tests/navigation_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-hud-test PRIVATE
    oa-kingdoms-ui-screens-hud oa-kingdoms-ui-screens-ingame-menus oa-formats-hpi
    oa-formats-json oa-test-game-data oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-hud COMMAND oa-kingdoms-ui-screens-hud-test)
  add_test(NAME kingdoms-ui-screens-hud-data COMMAND oa-kingdoms-ui-screens-hud-test --data)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-hud-data)
endif()
