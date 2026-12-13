# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms definitions that belong to no other group: god timing, the clear
# colour, menu music, key commands and the sentences shown before game data loads.
add_library(oa-kingdoms-data-defs-misc src/misc.cpp)
add_library(oa::kingdoms::data::defs_misc ALIAS oa-kingdoms-data-defs-misc)
target_include_directories(oa-kingdoms-data-defs-misc PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-misc PRIVATE oa-options oa-formats-tdf)
target_compile_features(oa-kingdoms-data-defs-misc PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-misc-test tests/misc_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-misc-test PRIVATE oa-kingdoms-data-defs-misc oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-misc COMMAND oa-kingdoms-data-defs-misc-test)

  add_executable(oa-kingdoms-data-defs-misc-install-test tests/install_test.cpp)
  target_link_libraries(
    oa-kingdoms-data-defs-misc-install-test
    PRIVATE oa-kingdoms-data-defs-misc oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-misc-data
    oa-kingdoms-data-defs-misc-install-test)
endif()
