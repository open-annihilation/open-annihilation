# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms network play that has no group yet. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-netgame-unclassified src/unclassified.cpp)
add_library(oa::kingdoms::netgame::unclassified ALIAS oa-kingdoms-netgame-unclassified)
target_include_directories(oa-kingdoms-netgame-unclassified PUBLIC include)
target_link_libraries(oa-kingdoms-netgame-unclassified PRIVATE oa-options)
target_compile_features(oa-kingdoms-netgame-unclassified PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-netgame-unclassified-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-netgame-unclassified-test PRIVATE oa-kingdoms-netgame-unclassified oa-test-support oa-options)
  add_test(NAME kingdoms-netgame-unclassified COMMAND oa-kingdoms-netgame-unclassified-test)
endif()
