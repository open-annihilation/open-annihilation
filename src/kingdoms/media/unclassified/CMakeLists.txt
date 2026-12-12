# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms pictures and movies that have no group yet. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-media-unclassified src/unclassified.cpp)
add_library(oa::kingdoms::media::unclassified ALIAS oa-kingdoms-media-unclassified)
target_include_directories(oa-kingdoms-media-unclassified PUBLIC include)
target_link_libraries(oa-kingdoms-media-unclassified PRIVATE oa-options)
target_compile_features(oa-kingdoms-media-unclassified PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-media-unclassified-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-media-unclassified-test PRIVATE oa-kingdoms-media-unclassified oa-test-support oa-options)
  add_test(NAME kingdoms-media-unclassified COMMAND oa-kingdoms-media-unclassified-test)
endif()
