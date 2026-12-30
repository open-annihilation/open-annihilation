# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms battle room before a network game starts.
oa_add_module_library(oa-kingdoms-netgame-lobby src/battle_room.cpp src/roster.cpp
  src/selection.cpp src/settings.cpp src/seats.cpp src/colours.cpp
  PUBLIC oa::kingdoms::ui::frontend oa::kingdoms::core::net oa::kingdoms::core::game
    oa::data::save_bank oa::kingdoms::ui::gui oa::kingdoms::platform oa::netgame::transport
    oa::kingdoms::netgame::records
  PRIVATE oa::netgame::match_records oa::kingdoms::sim::core oa-options oa::base::text)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-netgame-lobby tests/battle_room_test.cpp
    PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa::kingdoms::core::net)
  oa_add_module_test(kingdoms-netgame-lobby-roster tests/roster_test.cpp
    PRIVATE oa-kingdoms-netgame-lobby oa::kingdoms::core::net oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-lobby-selection tests/selection_test.cpp
    PRIVATE oa-kingdoms-netgame-lobby oa::base::bytes oa::formats::tdf oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-lobby-settings tests/settings_test.cpp
    PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-lobby-seats tests/seats_test.cpp
    PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-lobby-groups tests/groups_test.cpp
    PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa-options)
  oa_add_module_test(kingdoms-netgame-lobby-colours tests/colours_test.cpp
    PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa-options)
endif()
