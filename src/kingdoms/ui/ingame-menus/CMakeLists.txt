# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Menus opened during a Kingdoms battle.
add_library(oa-kingdoms-ui-ingame-menus src/ui-ingame-menus-01.cpp)
add_library(oa::kingdoms::ui::ingame_menus ALIAS oa-kingdoms-ui-ingame-menus)
target_include_directories(oa-kingdoms-ui-ingame-menus PUBLIC include)
target_link_libraries(oa-kingdoms-ui-ingame-menus
  PUBLIC oa-kingdoms-ui-frontend oa-kingdoms-ui-gui oa-kingdoms-data-persist oa-data-save-bank
         oa-kingdoms-present-core
  PRIVATE oa-options oa-base-bytes)
target_compile_features(oa-kingdoms-ui-ingame-menus PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-ingame-menus-test tests/ui-ingame-menus-01_test.cpp)
  target_link_libraries(oa-kingdoms-ui-ingame-menus-test
    PRIVATE
      oa-kingdoms-ui-ingame-menus
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-ui-ingame-menus COMMAND oa-kingdoms-ui-ingame-menus-test)
endif()
