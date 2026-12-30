# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Marks drawn for a unit's queued orders. Records and drawing are the caller's.
oa_add_module_library(oa-ui-order-marks src/order_marks.cpp PRIVATE oa-base-game-math)

if(BUILD_TESTING)
  oa_add_module_test(ui-order-marks tests/order_marks_test.cpp PRIVATE oa-ui-order-marks)
endif()
