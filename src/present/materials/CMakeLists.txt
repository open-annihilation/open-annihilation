# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# How a surface is drawn, and the lookup from an original asset to an enhanced one.
add_library(oa-present-materials src/materials.cpp src/installed_pack.cpp src/lighting.cpp
  src/picture_effects.cpp)
add_library(oa::present::materials ALIAS oa-present-materials)
target_include_directories(oa-present-materials PUBLIC include)
target_link_libraries(oa-present-materials PUBLIC oa-formats-graphics-pack oa-formats-content-needs
  oa-present-shader-packs PRIVATE oa-options)
target_compile_features(oa-present-materials PUBLIC cxx_std_20)

if(BUILD_TESTING)
  # Nothing installed returns the original picture. A set that replaces one
  # texture and one model is what the lookup returns until it is removed.
  add_executable(oa-present-materials-test tests/materials_test.cpp)
  target_link_libraries(oa-present-materials-test PRIVATE oa-present-materials oa-test-support
    oa-options)
  target_compile_definitions(oa-present-materials-test PRIVATE
    "OA_GRAPHICS_PACK_EXAMPLES=\"${PROJECT_SOURCE_DIR}/src/formats/graphics-pack/examples/example-units\"")
  add_test(NAME present-materials COMMAND oa-present-materials-test)
  set_tests_properties(present-materials PROPERTIES TIMEOUT 60)
  # A texel under a map's sun, with each extra picture, and the sun off.
  add_executable(oa-present-materials-lighting-test tests/lighting_test.cpp)
  target_link_libraries(oa-present-materials-lighting-test PRIVATE oa-present-materials
    oa-test-support oa-options)
  add_test(NAME present-materials-lighting COMMAND oa-present-materials-lighting-test)
  set_tests_properties(present-materials-lighting PROPERTIES TIMEOUT 60)
  # Each declared parameter and each whole-picture effect, as stored bytes.
  add_executable(oa-present-materials-declared-test tests/declared_test.cpp)
  target_link_libraries(oa-present-materials-declared-test PRIVATE oa-present-materials
    oa-test-support oa-options)
  add_test(NAME present-materials-declared COMMAND oa-present-materials-declared-test)
  set_tests_properties(present-materials-declared PROPERTIES TIMEOUT 60)
endif()
