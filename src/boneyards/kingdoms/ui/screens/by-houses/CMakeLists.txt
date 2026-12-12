# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# War Room screens for houses and who belongs to them. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-ui-screens-by-houses src/by_houses.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_houses ALIAS oa-boneyards-kingdoms-ui-screens-by-houses)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-houses PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-houses PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-houses PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-houses-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-houses-test PRIVATE oa-boneyards-kingdoms-ui-screens-by-houses oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-houses COMMAND oa-boneyards-kingdoms-ui-screens-by-houses-test)
endif()
