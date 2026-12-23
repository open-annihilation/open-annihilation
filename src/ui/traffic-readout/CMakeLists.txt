# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Send and receive rate labels and bars. Records, place and colours are the caller's.
add_library(oa-ui-traffic-readout src/traffic_readout.cpp)
add_library(oa::ui::traffic_readout ALIAS oa-ui-traffic-readout)
target_include_directories(oa-ui-traffic-readout PUBLIC include)
target_compile_features(oa-ui-traffic-readout PUBLIC cxx_std_20)
target_link_libraries(oa-ui-traffic-readout PRIVATE oa-base-game-math)

if(BUILD_TESTING)
  add_executable(oa-ui-traffic-readout-test tests/traffic_readout_test.cpp)
  target_link_libraries(oa-ui-traffic-readout-test PRIVATE oa-ui-traffic-readout)
  add_test(NAME ui-traffic-readout COMMAND oa-ui-traffic-readout-test)
endif()
