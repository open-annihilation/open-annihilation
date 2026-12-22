# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-kingdoms-present-terrain
  include/oa/kingdoms/present/terrain.hpp
  include/oa/kingdoms/present/terrain/sections.hpp
  src/render-terrain-01.cpp)
add_library(oa::kingdoms::present::terrain ALIAS oa-kingdoms-present-terrain)
target_include_directories(oa-kingdoms-present-terrain PUBLIC include)
target_link_libraries(oa-kingdoms-present-terrain
  PUBLIC oa-kingdoms-present-core oa-kingdoms-core-game oa-formats-tnt
  PRIVATE oa-kingdoms-sim-scenario oa-formats-hpi oa-formats-jpeg oa-formats-palette-sets
          oa-options)
target_compile_features(oa-kingdoms-present-terrain PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-terrain-test tests/render-terrain-01_test.cpp)
  target_link_libraries(oa-kingdoms-present-terrain-test
    PRIVATE oa-kingdoms-present-terrain oa-kingdoms-present-core oa-kingdoms-sim-scenario
            oa-base-sha256 oa-formats-hpi oa-platform-shims oa-test-support oa-options)
  add_test(NAME kingdoms-present-terrain COMMAND oa-kingdoms-present-terrain-test)
endif()
