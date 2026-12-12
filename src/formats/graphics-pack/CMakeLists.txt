# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Packages of enhanced graphics a mod can install. Registered empty; the behaviour is not here yet.
add_library(oa-formats-graphics-pack src/graphics_pack.cpp)
add_library(oa::formats::graphics_pack ALIAS oa-formats-graphics-pack)
target_include_directories(oa-formats-graphics-pack PUBLIC include)
target_link_libraries(oa-formats-graphics-pack PRIVATE oa-options)
target_compile_features(oa-formats-graphics-pack PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-graphics-pack-test tests/module_test.cpp)
  target_link_libraries(oa-formats-graphics-pack-test PRIVATE oa-formats-graphics-pack oa-test-support oa-options)
  add_test(NAME formats-graphics-pack COMMAND oa-formats-graphics-pack-test)
endif()
