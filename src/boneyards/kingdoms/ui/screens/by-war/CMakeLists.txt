# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# War Room battles, gatherings and the locator. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-ui-screens-by-war src/by_war.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_war ALIAS oa-boneyards-kingdoms-ui-screens-by-war)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-war PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-war PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-war PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-war-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-war-test PRIVATE oa-boneyards-kingdoms-ui-screens-by-war oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-war COMMAND oa-boneyards-kingdoms-ui-screens-by-war-test)
endif()
