# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Binds a high-detail replacement model to the pieces a unit script moves, and
# gives its faces the pack's own coordinates and pictures.
add_library(oa-present-model-binding src/model_binding.cpp src/replacements.cpp)
add_library(oa::present::model_binding ALIAS oa-present-model-binding)
target_include_directories(oa-present-model-binding PUBLIC include)
target_link_libraries(oa-present-model-binding
  PUBLIC oa-formats-gltf oa-formats-objects3d oa-present-materials oa-present-scene
  PRIVATE oa-base-game-math oa-formats-graphics-pack oa-present-model-pipeline oa-options)
target_compile_features(oa-present-model-binding PUBLIC cxx_std_20)

if(BUILD_TESTING)
  # A script poses a replacement, and the shipped bytes stay with the match.
  # A match's replacements give a pack's model its coordinates and pictures;
  # Total Annihilation's team shades are the ones the cases order.
  add_executable(oa-present-model-binding-test tests/model_binding_test.cpp)
  target_link_libraries(oa-present-model-binding-test PRIVATE oa-present-model-binding oa-present-model
                                                              oa-formats-gaf oa-sim-script-vm
                                                              oa-test-support oa-options)
  add_test(NAME present-model-binding COMMAND oa-present-model-binding-test)
  set_tests_properties(present-model-binding PROPERTIES TIMEOUT 60)
endif()
