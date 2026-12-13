# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Saved orders both games write into a saved-game bank. The caller supplies
# the record layout and the key text; this module compiles none of either
# game's records.
add_library(oa-data-save-orders src/orders.cpp)
add_library(oa::data::save_orders ALIAS oa-data-save-orders)
target_include_directories(oa-data-save-orders PUBLIC include)
target_compile_features(oa-data-save-orders PUBLIC cxx_std_20)
target_link_libraries(oa-data-save-orders PUBLIC oa-data-save-bank)

if(BUILD_TESTING)
  add_executable(oa-save-orders-record-shape-test tests/record_shape_test.cpp)
  target_link_libraries(oa-save-orders-record-shape-test PRIVATE oa-data-save-orders oa-test-support)
  add_test(NAME save-orders-record-shape COMMAND oa-save-orders-record-shape-test)
endif()
