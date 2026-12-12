# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms screens drawn over a battle. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-screens-hud src/hud.cpp)
add_library(oa::kingdoms::ui::screens_hud ALIAS oa-kingdoms-ui-screens-hud)
target_include_directories(oa-kingdoms-ui-screens-hud PUBLIC include)
target_link_libraries(oa-kingdoms-ui-screens-hud PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-screens-hud PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-screens-hud-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-screens-hud-test PRIVATE oa-kingdoms-ui-screens-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-screens-hud COMMAND oa-kingdoms-ui-screens-hud-test)
endif()
