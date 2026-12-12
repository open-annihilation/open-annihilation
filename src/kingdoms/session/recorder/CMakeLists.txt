# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Recording a Kingdoms game as it is played. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-session-recorder src/recorder.cpp)
add_library(oa::kingdoms::session::recorder ALIAS oa-kingdoms-session-recorder)
target_include_directories(oa-kingdoms-session-recorder PUBLIC include)
target_link_libraries(oa-kingdoms-session-recorder PRIVATE oa-options)
target_compile_features(oa-kingdoms-session-recorder PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-session-recorder-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-session-recorder-test PRIVATE oa-kingdoms-session-recorder oa-test-support oa-options)
  add_test(NAME kingdoms-session-recorder COMMAND oa-kingdoms-session-recorder-test)
endif()
