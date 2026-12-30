# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Send and receive rate labels and bars. Records, place and colours are the caller's.
oa_add_module_library(oa-ui-traffic-readout src/traffic_readout.cpp PRIVATE oa-base-game-math)

if(BUILD_TESTING)
  oa_add_module_test(ui-traffic-readout tests/traffic_readout_test.cpp
    PRIVATE oa-ui-traffic-readout)
endif()
