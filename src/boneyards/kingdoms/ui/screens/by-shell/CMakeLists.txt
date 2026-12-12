# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# War Room login, registration and the shell around them. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-ui-screens-by-shell src/by_shell.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_shell ALIAS oa-boneyards-kingdoms-ui-screens-by-shell)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-shell PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-shell PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-shell PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-shell-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-shell-test PRIVATE oa-boneyards-kingdoms-ui-screens-by-shell oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-shell COMMAND oa-boneyards-kingdoms-ui-screens-by-shell-test)
endif()
