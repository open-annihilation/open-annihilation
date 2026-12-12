# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# War Room news, ladders and help. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-ui-screens-by-nni src/by_nni.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_nni ALIAS oa-boneyards-kingdoms-ui-screens-by-nni)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-nni PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-nni PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-nni PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-nni-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-nni-test PRIVATE oa-boneyards-kingdoms-ui-screens-by-nni oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-ui-screens-by-nni COMMAND oa-boneyards-kingdoms-ui-screens-by-nni-test)
endif()
