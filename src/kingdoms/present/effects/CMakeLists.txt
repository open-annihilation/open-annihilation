# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms battle effects. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-effects src/effects.cpp)
add_library(oa::kingdoms::present::effects ALIAS oa-kingdoms-present-effects)
target_include_directories(oa-kingdoms-present-effects PUBLIC include)
target_link_libraries(oa-kingdoms-present-effects PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-effects PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-effects-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-effects-test PRIVATE oa-kingdoms-present-effects oa-test-support oa-options)
  add_test(NAME kingdoms-present-effects COMMAND oa-kingdoms-present-effects-test)
endif()
