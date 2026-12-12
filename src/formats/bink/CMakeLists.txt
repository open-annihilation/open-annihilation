# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movies. Registered empty; the behaviour is not here yet.
add_library(oa-formats-bink src/bink.cpp)
add_library(oa::formats::bink ALIAS oa-formats-bink)
target_include_directories(oa-formats-bink PUBLIC include)
target_link_libraries(oa-formats-bink PRIVATE oa-options)
target_compile_features(oa-formats-bink PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-bink-test tests/module_test.cpp)
  target_link_libraries(oa-formats-bink-test PRIVATE oa-formats-bink oa-test-support oa-options)
  add_test(NAME formats-bink COMMAND oa-formats-bink-test)
endif()
