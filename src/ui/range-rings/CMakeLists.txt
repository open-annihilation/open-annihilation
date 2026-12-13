# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Range circles around a unit. Records, colours and the ring list are the caller's.
add_library(oa-ui-range-rings src/range_rings.cpp)
add_library(oa::ui::range_rings ALIAS oa-ui-range-rings)
target_include_directories(oa-ui-range-rings PUBLIC include)
target_compile_features(oa-ui-range-rings PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-ui-range-rings-test tests/range_rings_test.cpp)
  target_link_libraries(oa-ui-range-rings-test PRIVATE oa-ui-range-rings)
  add_test(NAME ui-range-rings COMMAND oa-ui-range-rings-test)
endif()
