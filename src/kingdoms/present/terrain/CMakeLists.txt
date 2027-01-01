# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-kingdoms-present-terrain include/oa/kingdoms/present/terrain.hpp
  include/oa/kingdoms/present/terrain/sections.hpp src/sections.cpp
  PUBLIC oa-base-threads oa-kingdoms-present-core oa-kingdoms-core-game oa-formats-tnt
  PRIVATE oa-kingdoms-sim-scenario oa-formats-hpi oa-formats-jpeg oa-formats-palette-sets
    oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-terrain tests/sections_test.cpp
    PRIVATE oa-kingdoms-present-terrain oa-kingdoms-present-core oa-kingdoms-sim-scenario
      oa-base-sha256 oa-formats-hpi oa-platform-shims oa-test-support oa-options)
endif()
