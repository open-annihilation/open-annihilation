# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms computer players. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-ai src/ai.cpp)
add_library(oa::kingdoms::sim::ai ALIAS oa-kingdoms-sim-ai)
target_include_directories(oa-kingdoms-sim-ai PUBLIC include)
target_link_libraries(oa-kingdoms-sim-ai PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-ai PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-ai-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-ai-test PRIVATE oa-kingdoms-sim-ai oa-test-support oa-options)
  add_test(NAME kingdoms-sim-ai COMMAND oa-kingdoms-sim-ai-test)
endif()
