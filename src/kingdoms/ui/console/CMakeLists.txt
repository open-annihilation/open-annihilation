# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms in-game console. Status labels, profile commands and dialog input.
oa_add_module_library(oa-kingdoms-ui-console src/labels.cpp src/dialog.cpp
  src/commands.cpp src/message_ring.cpp src/registration.cpp src/unit_commands.cpp
  src/startup.cpp
  PUBLIC oa::kingdoms::core::game oa::kingdoms::core::ui oa::kingdoms::ui::gui
    oa::kingdoms::core::net oa::kingdoms::ui::frontend oa::kingdoms::sim::orders oa::ui::services
    oa::kingdoms::ui::hud oa::kingdoms::audio::sound oa-kingdoms-netgame-records
    oa-kingdoms-sim-economy oa::kingdoms::data::languages oa::data::match_rules
  PRIVATE oa-options oa::ui::label_table oa-base-text oa-base-game-math oa-kingdoms-data-defs-misc
    oa-formats-hpi oa::data::mission_bind oa-netgame-transport)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-console-startup tests/startup_test.cpp
    PRIVATE oa-kingdoms-ui-console oa-formats-hpi oa-ui-services oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-console-dispatch tests/command_dispatch_test.cpp
    PRIVATE oa-kingdoms-ui-console oa-formats-hpi oa-ui-services oa-test-support oa-options)

  oa_add_module_test(kingdoms-ui-console-unit-commands tests/unit_commands_test.cpp
    PRIVATE oa-kingdoms-ui-console oa-kingdoms-data-defs-misc oa-formats-hpi oa-test-support
      oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-ui-console-unit-commands-data
    oa-kingdoms-ui-console-unit-commands-test --data)

  oa_add_module_test(kingdoms-ui-console-ring tests/message_ring_test.cpp
    PRIVATE oa-kingdoms-ui-console oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-console tests/labels_test.cpp
    PRIVATE oa-kingdoms-ui-console oa-test-support oa-options oa::ui::label_table)
  oa_add_module_test(kingdoms-ui-console-dialog tests/dialog_test.cpp
    PRIVATE oa-kingdoms-ui-console oa-test-support oa-options)
  oa_add_module_test(kingdoms-ui-console-commands tests/commands_test.cpp
    PRIVATE oa-kingdoms-ui-console oa-ui-services oa-test-support oa-options
      oa::kingdoms::sim::combat)
  oa_add_module_test(kingdoms-ui-console-atm tests/console-atm_test.cpp
    PRIVATE oa-kingdoms-ui-console oa-test-support oa-options)
endif()
