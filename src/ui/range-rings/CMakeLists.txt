# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Range circles around a unit. Records, colours and the ring list are the caller's.
oa_add_module_library(oa-ui-range-rings src/range_rings.cpp)

if(BUILD_TESTING)
  oa_add_module_test(ui-range-rings tests/range_rings_test.cpp PRIVATE oa-ui-range-rings)
endif()
