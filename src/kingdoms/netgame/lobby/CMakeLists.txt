# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms battle room before a network game starts.
add_library(oa-kingdoms-netgame-lobby src/net-lobby-01.cpp src/net-lobby-02.cpp src/net-lobby-03.cpp)
add_library(oa::kingdoms::netgame::lobby ALIAS oa-kingdoms-netgame-lobby)
target_sources(oa-kingdoms-netgame-lobby PRIVATE src/net-lobby-04.cpp)
target_sources(oa-kingdoms-netgame-lobby PRIVATE src/net-lobby-05.cpp src/colours.cpp)
target_link_libraries(oa-kingdoms-netgame-lobby PRIVATE oa::netgame::match_records)
target_link_libraries(oa-kingdoms-netgame-lobby PUBLIC oa::kingdoms::ui::frontend)
target_include_directories(oa-kingdoms-netgame-lobby PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-lobby PRIVATE oa::kingdoms::core::net)
target_link_libraries(oa-kingdoms-netgame-lobby
  PUBLIC oa::kingdoms::core::game oa::data::save_bank
         oa::kingdoms::ui::frontend oa::kingdoms::ui::gui
         oa::kingdoms::platform oa::netgame::transport
  PRIVATE oa::kingdoms::sim::core oa-options)
target_link_libraries(oa-kingdoms-netgame-lobby
  PUBLIC oa::kingdoms::netgame::records oa::kingdoms::ui::frontend
  PRIVATE oa::base::text)
target_compile_features(oa-kingdoms-netgame-lobby PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-lobby-test tests/net-lobby-01_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-lobby-test
    PRIVATE
      oa-kingdoms-netgame-lobby
      oa-test-support
      oa::kingdoms::core::net)
  add_test(NAME kingdoms-netgame-lobby COMMAND oa-kingdoms-netgame-lobby-test)

  add_executable(oa-kingdoms-netgame-lobby-roster-test tests/net-lobby-02_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-lobby-roster-test
    PRIVATE oa-kingdoms-netgame-lobby oa::kingdoms::core::net oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-lobby-roster COMMAND oa-kingdoms-netgame-lobby-roster-test)

  add_executable(oa-kingdoms-netgame-lobby-selection-test tests/net-lobby-03_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-lobby-selection-test
    PRIVATE oa-kingdoms-netgame-lobby oa::base::bytes oa::formats::tdf oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-lobby-selection COMMAND oa-kingdoms-netgame-lobby-selection-test)

  add_executable(oa-kingdoms-netgame-lobby-settings-test tests/net-lobby-04_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-lobby-settings-test
    PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-lobby-settings COMMAND oa-kingdoms-netgame-lobby-settings-test)

  add_executable(oa-kingdoms-netgame-lobby-seats-test tests/net-lobby-05_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-lobby-seats-test
    PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-lobby-seats COMMAND oa-kingdoms-netgame-lobby-seats-test)

  add_executable(oa-kingdoms-netgame-lobby-groups-test tests/groups_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-lobby-groups-test
    PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-lobby-groups COMMAND oa-kingdoms-netgame-lobby-groups-test)

  add_executable(oa-kingdoms-netgame-lobby-colours-test tests/colours_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-lobby-colours-test
    PRIVATE oa-kingdoms-netgame-lobby oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-lobby-colours COMMAND oa-kingdoms-netgame-lobby-colours-test)
endif()
