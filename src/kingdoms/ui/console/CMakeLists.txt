# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms in-game console. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-ui-console src/console.cpp)
add_library(oa::kingdoms::ui::console ALIAS oa-kingdoms-ui-console)
target_include_directories(oa-kingdoms-ui-console PUBLIC include)
target_link_libraries(oa-kingdoms-ui-console PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-console PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-console-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-ui-console-test PRIVATE oa-kingdoms-ui-console oa-test-support oa-options)
  add_test(NAME kingdoms-ui-console COMMAND oa-kingdoms-ui-console-test)
endif()
