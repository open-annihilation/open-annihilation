# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# War Room player profiles. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-ui-screens-by-profile src/by_profile.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_profile ALIAS oa-boneyards-kingdoms-ui-screens-by-profile)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-profile PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-profile PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-profile PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-profile-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-profile-test PRIVATE oa-boneyards-kingdoms-ui-screens-by-profile oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-profile COMMAND oa-boneyards-kingdoms-ui-screens-by-profile-test)
endif()
