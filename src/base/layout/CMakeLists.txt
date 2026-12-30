# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Size and offset checks shared by both games' packed records, and the small
# types records are made of. Header-only, and the headers compile as C11 and
# as C++20.
enable_language(C)

add_library(oa-base-layout INTERFACE)
add_library(oa::base::layout ALIAS oa-base-layout)
target_include_directories(oa-base-layout INTERFACE include)
target_compile_features(oa-base-layout INTERFACE cxx_std_20)
target_link_libraries(oa-base-layout INTERFACE oa-options)

if(BUILD_TESTING)
  add_executable(oa-base-layout-c-test tests/layout_test.c)
  set_target_properties(oa-base-layout-c-test PROPERTIES
    C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  target_link_libraries(oa-base-layout-c-test PRIVATE oa-base-layout oa-options)
  add_test(NAME base-layout-c COMMAND oa-base-layout-c-test)

  add_executable(oa-base-layout-cpp-test tests/layout_test.cpp)
  target_link_libraries(oa-base-layout-cpp-test PRIVATE oa-base-layout oa-options)
  add_test(NAME base-layout-cpp COMMAND oa-base-layout-cpp-test)
endif()
