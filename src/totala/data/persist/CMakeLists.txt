# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-data-persist
  src/save_sections.cpp
  src/save_features.cpp
  src/save_units.cpp
  src/save_orders.cpp
  src/save_profile.cpp
  src/save_enhanced_mode.cpp
  src/save_brains.cpp
  PUBLIC oa-core-types oa-sim-world-environment oa-data-save-bank oa-data-saves
  PRIVATE oa-base-text oa-base-bytes oa-options oa-data-defs oa-data-mission-types
    oa-data-save-orders)

if(BUILD_TESTING)
  oa_add_module_test(persist-orders tests/orders_test.cpp
    PRIVATE oa-data-persist oa-formats-sqsh oa-test-support oa-base-bytes oa-base-text oa-options)
  foreach(test_id IN ITEMS squash hapibank sections features profile enhanced-mode mutators brains)
    string(REPLACE "-" "_" source ${test_id})
    add_executable(oa-persist-${test_id}-test tests/${source}_test.cpp)
    target_link_libraries(oa-persist-${test_id}-test PRIVATE oa-data-persist oa-formats-sqsh oa-test-support
      oa-base-bytes oa-base-text oa-options)
    add_test(NAME persist-${test_id} COMMAND oa-persist-${test_id}-test)
  endforeach()
  # Features blobs under counts far past the records they hold.
  add_test(NAME persist-features-count-bounds COMMAND oa-persist-features-test --count-bounds)
  oa_add_module_test(persist-conditions tests/conditions_test.cpp
    PRIVATE oa-sim-scenario oa-options)

  # The SQSH packer's and bank container's bytes, pinned for every platform.
  foreach(test_id IN ITEMS squash-golden bank-golden)
    string(REPLACE "-" "_" source ${test_id})
    add_executable(oa-persist-${test_id}-test tests/${source}_test.cpp)
    target_link_libraries(oa-persist-${test_id}-test PRIVATE oa-data-persist oa-options)
    add_test(NAME persist-${test_id} COMMAND oa-persist-${test_id}-test)
  endforeach()
endif()
