# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Playback of a recorded Kingdoms game. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-session-recording src/recording.cpp)
add_library(oa::kingdoms::session::recording ALIAS oa-kingdoms-session-recording)
target_include_directories(oa-kingdoms-session-recording PUBLIC include)
target_link_libraries(oa-kingdoms-session-recording PRIVATE oa-options)
target_compile_features(oa-kingdoms-session-recording PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-session-recording-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-session-recording-test PRIVATE oa-kingdoms-session-recording oa-test-support oa-options)
  add_test(NAME kingdoms-session-recording COMMAND oa-kingdoms-session-recording-test)
endif()
