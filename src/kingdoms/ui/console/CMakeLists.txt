# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms in-game console. Status labels, profile commands and dialog input.
add_library(oa-kingdoms-ui-console src/console-01.cpp src/console-03.cpp src/console-04.cpp)
add_library(oa::kingdoms::ui::console ALIAS oa-kingdoms-ui-console)
target_include_directories(oa-kingdoms-ui-console PUBLIC include)
target_link_libraries(oa-kingdoms-ui-console
  PUBLIC oa::kingdoms::core::game oa::kingdoms::core::ui oa::kingdoms::ui::gui
         oa::kingdoms::core::net oa::kingdoms::ui::frontend oa::kingdoms::sim::orders
         oa::ui::services oa::kingdoms::ui::hud oa::kingdoms::audio::sound
         oa-kingdoms-netgame-records oa-kingdoms-sim-economy oa::kingdoms::data::languages
  PRIVATE oa-options oa::ui::label_table oa-base-text oa-base-game-math)
target_compile_features(oa-kingdoms-ui-console PUBLIC cxx_std_20)
target_sources(oa-kingdoms-ui-console PRIVATE src/message_ring.cpp)
target_sources(oa-kingdoms-ui-console PRIVATE src/registration.cpp src/unit_commands.cpp)
target_link_libraries(oa-kingdoms-ui-console PRIVATE oa-kingdoms-data-defs-misc oa-formats-hpi oa::data::mission_bind)

target_sources(oa-kingdoms-ui-console PRIVATE src/startup.cpp)
target_link_libraries(oa-kingdoms-ui-console PRIVATE oa-netgame-transport)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-console-startup-test tests/startup_test.cpp)
  target_link_libraries(oa-kingdoms-ui-console-startup-test
    PRIVATE oa-kingdoms-ui-console oa-formats-hpi oa-ui-services oa-test-support oa-options)
  add_test(NAME kingdoms-ui-console-startup COMMAND oa-kingdoms-ui-console-startup-test)

  add_executable(oa-kingdoms-ui-console-dispatch-test tests/command_dispatch_test.cpp)
  target_link_libraries(oa-kingdoms-ui-console-dispatch-test
    PRIVATE oa-kingdoms-ui-console oa-formats-hpi oa-ui-services oa-test-support oa-options)
  add_test(NAME kingdoms-ui-console-dispatch COMMAND oa-kingdoms-ui-console-dispatch-test)

  add_executable(oa-kingdoms-ui-console-unit-commands-test tests/unit_commands_test.cpp)
  target_link_libraries(oa-kingdoms-ui-console-unit-commands-test
    PRIVATE oa-kingdoms-ui-console oa-kingdoms-data-defs-misc oa-formats-hpi
      oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-ui-console-unit-commands COMMAND oa-kingdoms-ui-console-unit-commands-test)
  oa_add_kingdoms_game_data_test(kingdoms-ui-console-unit-commands-data
    oa-kingdoms-ui-console-unit-commands-test --data)

  add_executable(oa-kingdoms-ui-console-ring-test tests/message_ring_test.cpp)
  target_link_libraries(oa-kingdoms-ui-console-ring-test
    PRIVATE oa-kingdoms-ui-console oa-test-support oa-options)
  add_test(NAME kingdoms-ui-console-ring COMMAND oa-kingdoms-ui-console-ring-test)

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

  add_executable(oa-kingdoms-ui-console-atm-check tests/console-atm_test.cpp)
  target_link_libraries(oa-kingdoms-ui-console-atm-check
    PRIVATE oa-kingdoms-ui-console oa-test-support oa-options)
  add_test(NAME kingdoms-ui-console-atm COMMAND oa-kingdoms-ui-console-atm-check)
endif()
