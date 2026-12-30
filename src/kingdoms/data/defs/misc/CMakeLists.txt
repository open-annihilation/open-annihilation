# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms definitions that belong to no other group: god timing, the clear
# colour, menu music, key commands and the sentences shown before game data loads.
oa_add_module_library(oa-kingdoms-data-defs-misc src/misc.cpp src/key_text.cpp
  PRIVATE oa-options oa-formats-hpi oa-formats-tdf oa-base-text)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-defs-misc tests/misc_test.cpp
    PRIVATE oa-kingdoms-data-defs-misc oa-test-support oa-options)

  # Plain CMake, since tests/kingdoms names this program.
  add_executable(oa-kingdoms-data-defs-misc-install-test tests/install_test.cpp)
  target_link_libraries(
    oa-kingdoms-data-defs-misc-install-test
    PRIVATE oa-kingdoms-data-defs-misc oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-data-defs-misc-data
    oa-kingdoms-data-defs-misc-install-test)
endif()
