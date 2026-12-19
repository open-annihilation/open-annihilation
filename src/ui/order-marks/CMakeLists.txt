# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Marks drawn for a unit's queued orders. Records and drawing are the caller's.
add_library(oa-ui-order-marks src/order_marks.cpp)
add_library(oa::ui::order_marks ALIAS oa-ui-order-marks)
target_include_directories(oa-ui-order-marks PUBLIC include)
target_link_libraries(oa-ui-order-marks PRIVATE oa-base-game-math)
target_compile_features(oa-ui-order-marks PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-ui-order-marks-test tests/order_marks_test.cpp)
  target_link_libraries(oa-ui-order-marks-test PRIVATE oa-ui-order-marks)
  add_test(NAME ui-order-marks COMMAND oa-ui-order-marks-test)
endif()
