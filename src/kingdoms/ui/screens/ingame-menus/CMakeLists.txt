# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms menu screens opened during a battle. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-ingame-menus src/ingame_menus.cpp)
add_library(oa::kingdoms::ui::screens_ingame_menus ALIAS oa-kingdoms-ui-screens-ingame-menus)
target_include_directories(oa-kingdoms-ui-screens-ingame-menus PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-ingame-menus PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-ingame-menus PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-ingame-menus-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-ingame-menus-test PRIVATE oa-kingdoms-ui-screens-ingame-menus oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-ingame-menus COMMAND oa-kingdoms-ui-screens-ingame-menus-test)
endif()
