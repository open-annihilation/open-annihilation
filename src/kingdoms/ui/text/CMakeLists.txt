# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms on-screen text. The kerning table and the 1-bit raster already exist.
add_library(oa-kingdoms-ui-text
  src/text-01.cpp
  src/text-02.cpp
  src/text-03.cpp
  src/text-04.cpp)
add_library(oa::kingdoms::ui::text ALIAS oa-kingdoms-ui-text)
target_include_directories(oa-kingdoms-ui-text PUBLIC include)
target_link_libraries(oa-kingdoms-ui-text PRIVATE oa-options)
target_compile_features(oa-kingdoms-ui-text PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-ui-text-test
    tests/text-01_test.cpp
    tests/text-02_test.cpp
    tests/text-03_test.cpp
    tests/text-04_test.cpp)
  target_link_libraries(oa-kingdoms-ui-text-test
    PRIVATE
      oa-kingdoms-ui-text
      oa-test-support
      oa-options
      oa::formats::fnt
      oa::present)
  add_test(NAME kingdoms-ui-text COMMAND oa-kingdoms-ui-text-test)
endif()
