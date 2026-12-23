# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-kingdoms-present-model
  include/oa/kingdoms/present/model.hpp
  include/oa/kingdoms/present/model/geometry.hpp
  include/oa/kingdoms/present/model/faces.hpp
  include/oa/kingdoms/present/model/pieces.hpp
  include/oa/kingdoms/present/model/textures.hpp
  include/oa/kingdoms/present/model/model_cache.hpp
  include/oa/kingdoms/present/model/object_pictures.hpp
  src/object_pictures.cpp
  include/oa/kingdoms/present/model/mesh.hpp
  include/oa/kingdoms/present/model/layers.hpp
  include/oa/kingdoms/present/model/overlay.hpp
  include/oa/kingdoms/present/model/indexed_layers.hpp
  src/indexed_layers.cpp
  include/oa/kingdoms/present/model/shot.hpp
  src/shot.cpp
  src/mesh.cpp
  src/scene.cpp
  src/feature.cpp
  src/model_cache.cpp
  src/textures.cpp
  src/render-model-01.cpp
  src/render-model-05.cpp
  src/render-model-06.cpp)
add_library(oa::kingdoms::present::model ALIAS oa-kingdoms-present-model)
target_include_directories(oa-kingdoms-present-model PUBLIC include)
target_link_libraries(oa-kingdoms-present-model
  PUBLIC oa-kingdoms-core-combat oa-kingdoms-core-unit oa-base-bytes oa-kingdoms-data-defs-units
         oa-kingdoms-present-core oa-kingdoms-sim-core oa-sim-sprite-animation
         oa-kingdoms-sim-features oa-kingdoms-sim-map oa-present-model-pipeline
  PRIVATE oa-kingdoms-data-defs-effects oa-formats-objects3d oa-base-game-math oa-kingdoms-core-game oa-options)
# A model an installed graphics pack gives takes its faces from the shared
# replacements, which both games call.
target_link_libraries(oa-kingdoms-present-model PRIVATE oa-present-model-binding)
target_compile_features(oa-kingdoms-present-model PUBLIC cxx_std_20)
target_link_libraries(oa-kingdoms-present-model
  PUBLIC oa-kingdoms-core-game oa-formats-gaf oa-formats-hpi oa-kingdoms-media-video)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-model-shot-test tests/shot_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-shot-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-shot COMMAND oa-kingdoms-present-model-shot-test)

  add_executable(oa-kingdoms-present-model-feature-test tests/feature_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-feature-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-feature COMMAND oa-kingdoms-present-model-feature-test)

  add_executable(oa-kingdoms-present-model-overlay-test tests/overlay_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-overlay-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-overlay COMMAND oa-kingdoms-present-model-overlay-test)

  add_executable(oa-kingdoms-present-model-layers-test tests/layers_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-layers-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-layers COMMAND oa-kingdoms-present-model-layers-test)

  if(OA_BUILD_PLATFORM)
    # The pictures the game's own drawing makes, and the same models on a card.
    add_executable(oa-kingdoms-present-model-mesh-test tests/mesh_test.cpp)
    target_link_libraries(oa-kingdoms-present-model-mesh-test
      PRIVATE oa-kingdoms-present-model oa-kingdoms-present-scene oa-present-card-scene-test-card
              oa-formats-objects3d oa-test-support oa-options)
    add_test(NAME kingdoms-present-model-mesh COMMAND oa-kingdoms-present-model-mesh-test)
  endif()

  add_executable(oa-kingdoms-present-model-scene-test tests/scene_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-scene-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-scene COMMAND oa-kingdoms-present-model-scene-test)

  add_executable(oa-kingdoms-present-model-pictures-test tests/object_pictures_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-pictures-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-pictures COMMAND oa-kingdoms-present-model-pictures-test)

  add_executable(oa-kingdoms-present-model-cache-test tests/model_cache_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-cache-test
    PRIVATE oa-kingdoms-present-model oa-kingdoms-present-scene oa-kingdoms-data-defs-effects
            oa-present-gpu-world oa-formats-objects3d
            oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-present-model-cache COMMAND oa-kingdoms-present-model-cache-test)
  oa_add_kingdoms_game_data_test(kingdoms-present-model-cache-data
    oa-kingdoms-present-model-cache-test --data)

  add_executable(oa-kingdoms-present-model-textures-test tests/textures_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-textures-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-present-model-textures COMMAND oa-kingdoms-present-model-textures-test)
  oa_add_kingdoms_game_data_test(kingdoms-present-model-textures-data
    oa-kingdoms-present-model-textures-test --data)

  add_executable(oa-kingdoms-present-model-test tests/model_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model COMMAND oa-kingdoms-present-model-test)

  add_executable(oa-kingdoms-present-model-01-test tests/render-model-01_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-01-test
    PRIVATE oa-kingdoms-present-model oa-formats-objects3d oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-01 COMMAND oa-kingdoms-present-model-01-test)

  add_executable(oa-kingdoms-present-model-05-test tests/render-model-05_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-05-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-05 COMMAND oa-kingdoms-present-model-05-test)

  add_executable(oa-kingdoms-present-model-order-test tests/face_order_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-order-test
    PRIVATE oa-kingdoms-present-model oa-formats-objects3d oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-order COMMAND oa-kingdoms-present-model-order-test)

  add_executable(oa-kingdoms-present-model-points-test tests/point_list_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-points-test
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-points COMMAND oa-kingdoms-present-model-points-test)

  add_executable(oa-kingdoms-present-model-06-test tests/render-model-06_test.cpp)
  target_link_libraries(oa-kingdoms-present-model-06-test
    PRIVATE oa-kingdoms-present-model oa-formats-objects3d oa-test-support oa-options)
  add_test(NAME kingdoms-present-model-06 COMMAND oa-kingdoms-present-model-06-test)
endif()
