# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The model pipeline every game shares, over its ModelPolicy.
add_library(oa-present-model-pipeline src/model_pipeline.cpp src/mesh_raster.cpp src/ground_shadow.cpp)
add_library(oa::present::model_pipeline ALIAS oa-present-model-pipeline)
target_include_directories(oa-present-model-pipeline PUBLIC include)
target_link_libraries(oa-present-model-pipeline
  PUBLIC oa-present-scene oa-present-drawing oa-formats-objects3d oa-formats-gaf
  PRIVATE oa-base-layout oa-base-game-math oa-present-colour-vision oa-options)
target_compile_features(oa-present-model-pipeline PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-present-model-pipeline-test tests/model_pipeline_test.cpp)
  target_link_libraries(oa-present-model-pipeline-test
    PRIVATE oa-present-model-pipeline oa-test-support oa-options)
  add_test(NAME present-model-pipeline COMMAND oa-present-model-pipeline-test)
  # The processor's drawing of a posed model's faces, and a graphics pack's
  # picture as a game's palette indices.
  add_executable(oa-present-model-pipeline-raster-test tests/mesh_raster_test.cpp)
  target_link_libraries(oa-present-model-pipeline-raster-test
    PRIVATE oa-present-model-pipeline oa-test-support oa-options)
  add_test(NAME present-model-pipeline-raster COMMAND oa-present-model-pipeline-raster-test)
endif()
