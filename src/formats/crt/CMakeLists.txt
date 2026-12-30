# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms scenario files: placed units, player rules and trigger regions.
add_library(oa-formats-crt src/crt.cpp)
add_library(oa::formats::crt ALIAS oa-formats-crt)
target_include_directories(oa-formats-crt PUBLIC include)
target_link_libraries(oa-formats-crt PUBLIC oa-base-bytes)
target_link_libraries(oa-formats-crt PRIVATE oa-options)
target_compile_features(oa-formats-crt PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-crt-test tests/crt_test.cpp)
  target_link_libraries(oa-formats-crt-test PRIVATE oa-formats-crt oa-test-support oa-options)
  add_test(NAME formats-crt COMMAND oa-formats-crt-test)
endif()
