# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms computer players written as scripts. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-sim-brains src/brains.cpp)
add_library(oa::kingdoms::sim::brains ALIAS oa-kingdoms-sim-brains)
target_include_directories(oa-kingdoms-sim-brains PUBLIC include)
target_link_libraries(oa-kingdoms-sim-brains PRIVATE oa-options)
target_compile_features(oa-kingdoms-sim-brains PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-sim-brains-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-sim-brains-test PRIVATE oa-kingdoms-sim-brains oa-test-support oa-options)
  add_test(NAME kingdoms-sim-brains COMMAND oa-kingdoms-sim-brains-test)
endif()
