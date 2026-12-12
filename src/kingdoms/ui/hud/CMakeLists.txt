# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms battle display. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-hud src/hud.cpp)
add_library(oa::kingdoms::ui::hud ALIAS oa-kingdoms-ui-hud)
target_include_directories(oa-kingdoms-ui-hud PUBLIC include)
target_link_libraries(oa-kingdoms-ui-hud PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-hud PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-hud-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-hud-test PRIVATE oa-kingdoms-ui-hud oa-test-support oa-options)
  add_test(NAME kingdoms-ui-hud COMMAND oa-kingdoms-ui-hud-test)
endif()
