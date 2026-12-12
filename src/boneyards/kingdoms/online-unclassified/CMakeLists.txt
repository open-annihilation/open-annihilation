# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms online play that has no screen of its own yet. Registered empty; the behaviour is not here yet.
add_library(oa-boneyards-kingdoms-online-unclassified src/online_unclassified.cpp)
add_library(oa::boneyards::kingdoms_online_unclassified ALIAS oa-boneyards-kingdoms-online-unclassified)
target_include_directories(oa-boneyards-kingdoms-online-unclassified PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-online-unclassified PRIVATE oa-options)
target_compile_features(oa-boneyards-kingdoms-online-unclassified PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-online-unclassified-test tests/module_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-online-unclassified-test PRIVATE oa-boneyards-kingdoms-online-unclassified oa-test-support oa-options)
  add_test(NAME boneyards-kingdoms-online-unclassified COMMAND oa-boneyards-kingdoms-online-unclassified-test)
endif()
