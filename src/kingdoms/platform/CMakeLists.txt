# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms services the game asks of the machine it runs on. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-platform src/platform.cpp)
add_library(oa::kingdoms::platform ALIAS oa-kingdoms-platform)
target_include_directories(oa-kingdoms-platform PUBLIC include)
target_link_libraries(oa-kingdoms-platform PRIVATE oa-options)
target_compile_features(oa-kingdoms-platform PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-platform-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-platform-test PRIVATE oa-kingdoms-platform oa-test-support oa-options)
  add_test(NAME kingdoms-platform COMMAND oa-kingdoms-platform-test)
endif()
