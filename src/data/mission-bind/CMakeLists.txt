# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Mission name, size and index, and the schema's unit, start and feature tables.
add_library(oa-data-mission-bind INTERFACE)
add_library(oa::data::mission_bind ALIAS oa-data-mission-bind)
target_include_directories(oa-data-mission-bind INTERFACE include)
target_compile_features(oa-data-mission-bind INTERFACE cxx_std_20)
target_link_libraries(oa-data-mission-bind INTERFACE oa-formats-tdf oa-options)

if(BUILD_TESTING)
  add_executable(oa-data-mission-bind-record tests/record_shape_test.cpp)
  target_link_libraries(oa-data-mission-bind-record PRIVATE oa-data-mission-bind oa-data-campaign oa-test-support)
  add_test(NAME data-mission-bind COMMAND oa-data-mission-bind-record)
endif()
