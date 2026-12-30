# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# 8-bit PCX pictures read and written, and the BMP written strip by strip.
add_library(oa-present-pcx src/pcx.cpp)
add_library(oa::present::pcx ALIAS oa-present-pcx)
target_include_directories(oa-present-pcx PUBLIC include)
target_compile_features(oa-present-pcx PUBLIC cxx_std_20)
target_link_libraries(oa-present-pcx PUBLIC oa-present-drawing oa-present-surface
  PRIVATE oa-base-bytes oa-options)

if(BUILD_TESTING)
  add_executable(oa-present-pcx-test tests/pcx_test.cpp)
  target_link_libraries(oa-present-pcx-test PRIVATE oa-present-pcx oa-formats-hpi oa-test-game-data
    oa-options)
  add_test(NAME present-pcx COMMAND oa-present-pcx-test)
  set_tests_properties(present-pcx PROPERTIES TIMEOUT 120)
  # Every PCX image of the installed game, decoded and encoded again.
  oa_add_game_data_test(present-pcx-data oa-present-pcx-test --data)
  set_tests_properties(present-pcx-data PROPERTIES TIMEOUT 300)
endif()
