# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-formats-gif src/gif.cpp)
add_library(oa::formats::gif ALIAS oa-formats-gif)
target_include_directories(oa-formats-gif PUBLIC include)
target_link_libraries(oa-formats-gif PRIVATE oa-options)
target_compile_features(oa-formats-gif PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-gif-test tests/gif_test.cpp)
  target_link_libraries(oa-formats-gif-test PRIVATE oa-formats-gif oa-test-support oa-options)
  add_test(NAME formats-gif COMMAND oa-formats-gif-test)
endif()
