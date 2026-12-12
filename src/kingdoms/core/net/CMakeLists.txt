# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Kingdoms network records shared by the simulation. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-core-net src/net.cpp)
add_library(oa::kingdoms::core::net ALIAS oa-kingdoms-core-net)
target_include_directories(oa-kingdoms-core-net PUBLIC include)
target_link_libraries(oa-kingdoms-core-net PRIVATE oa-options)
target_compile_features(oa-kingdoms-core-net PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-core-net-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-core-net-test PRIVATE oa-kingdoms-core-net oa-test-support oa-options)
  add_test(NAME kingdoms-core-net COMMAND oa-kingdoms-core-net-test)
endif()
