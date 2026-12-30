# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Seat lookups and record admission both games share. The seat record, the
# seat count and the length and phase tables are the caller's.
add_library(oa-netgame-match-records INTERFACE)
add_library(oa::netgame::match_records ALIAS oa-netgame-match-records)
target_include_directories(oa-netgame-match-records INTERFACE include)
target_compile_features(oa-netgame-match-records INTERFACE cxx_std_20)
target_link_libraries(oa-netgame-match-records INTERFACE oa-netgame-transport oa-sim-match-records)

if(BUILD_TESTING)
  add_executable(oa-netgame-match-record-shape-test tests/record_shape_test.cpp)
  target_link_libraries(oa-netgame-match-record-shape-test PRIVATE oa-netgame-match-records
    oa-test-support)
  add_test(NAME net-match-record-shape COMMAND oa-netgame-match-record-shape-test)
  set_tests_properties(net-match-record-shape PROPERTIES TIMEOUT 30)
endif()
