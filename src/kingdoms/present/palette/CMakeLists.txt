# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The colours a Kingdoms frame is drawn in. Registered empty; the behaviour is not here yet.
add_library(oa-kingdoms-present-palette src/palette.cpp)
add_library(oa::kingdoms::present::palette ALIAS oa-kingdoms-present-palette)
target_include_directories(oa-kingdoms-present-palette PUBLIC include)
target_link_libraries(oa-kingdoms-present-palette PRIVATE oa-options)
target_compile_features(oa-kingdoms-present-palette PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-palette-test tests/module_test.cpp)
  target_link_libraries(oa-kingdoms-present-palette-test PRIVATE oa-kingdoms-present-palette oa-test-support oa-options)
  add_test(NAME kingdoms-present-palette COMMAND oa-kingdoms-present-palette-test)
endif()
