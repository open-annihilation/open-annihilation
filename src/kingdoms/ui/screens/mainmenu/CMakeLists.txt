# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms main menu. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-mainmenu src/mainmenu.cpp)
add_library(oa::kingdoms::ui::screens_mainmenu ALIAS oa-kingdoms-ui-screens-mainmenu)
target_include_directories(oa-kingdoms-ui-screens-mainmenu PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-mainmenu PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-mainmenu PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-mainmenu-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-mainmenu-test PRIVATE oa-kingdoms-ui-screens-mainmenu oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-mainmenu COMMAND oa-kingdoms-ui-screens-mainmenu-test)
endif()
