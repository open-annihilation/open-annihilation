# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms demo as its own game. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-session-demo src/demo.cpp)
add_library(oa::kingdoms::session::demo ALIAS oa-kingdoms-session-demo)
target_include_directories(oa-kingdoms-session-demo PUBLIC include)
target_link_libraries(oa-kingdoms-session-demo PRIVATE oa-options)
target_compile_features(oa-kingdoms-session-demo PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-session-demo-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-session-demo-test PRIVATE oa-kingdoms-session-demo oa-test-support oa-options)
  add_test(NAME kingdoms-session-demo COMMAND oa-kingdoms-session-demo-test)
endif()
