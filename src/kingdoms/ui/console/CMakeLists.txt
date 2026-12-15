# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms in-game console. Status labels, profile commands and dialog input.
add_library(oa-kingdoms-ui-console src/console-01.cpp src/console-03.cpp src/console-04.cpp)
add_library(oa::kingdoms::ui::console ALIAS oa-kingdoms-ui-console)
target_include_directories(oa-kingdoms-ui-console PUBLIC include)
target_link_libraries(oa-kingdoms-ui-console
  PUBLIC oa::kingdoms::core::game oa::kingdoms::core::ui oa::kingdoms::ui::gui
  PUBLIC oa::kingdoms::ui::hud oa::kingdoms::audio::sound
  PUBLIC oa-kingdoms-ui-frontend oa-kingdoms-netgame-records oa-kingdoms-sim-economy
  PUBLIC oa::kingdoms::core::net oa::kingdoms::sim::orders oa::ui::services
  PRIVATE oa-options oa-base-text oa-base-game-math oa::ui::label_table)
target_compile_features(oa-kingdoms-ui-console PUBLIC cxx_std_20)
target_sources(oa-kingdoms-ui-console PRIVATE src/message_ring.cpp)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-console-test tests/console-01_test.cpp)
  target_link_libraries(oa-kingdoms-ui-console-test
    PRIVATE oa-kingdoms-ui-console oa-test-support oa-options oa::ui::label_table)
  add_test(NAME kingdoms-ui-console COMMAND oa-kingdoms-ui-console-test)

  add_executable(oa-kingdoms-ui-console-dialog-check tests/console-03_test.cpp)
  target_link_libraries(oa-kingdoms-ui-console-dialog-check
    PRIVATE oa-kingdoms-ui-console oa-test-support oa-options)
  add_test(NAME kingdoms-ui-console-dialog COMMAND oa-kingdoms-ui-console-dialog-check)

  add_executable(oa-kingdoms-ui-console-commands-check tests/console-04_test.cpp)
  target_link_libraries(oa-kingdoms-ui-console-commands-check
    PRIVATE oa-kingdoms-ui-console oa-ui-services oa-test-support oa-options
    oa::kingdoms::sim::combat)
  add_test(NAME kingdoms-ui-console-commands COMMAND oa-kingdoms-ui-console-commands-check)
endif()
