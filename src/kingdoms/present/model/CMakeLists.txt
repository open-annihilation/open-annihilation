# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

oa_add_module_library(oa-kingdoms-present-model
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
  src/geometry.cpp
  src/faces.cpp
  src/pieces.cpp
  PUBLIC oa-kingdoms-core-combat oa-kingdoms-core-unit oa-base-bytes oa-kingdoms-data-defs-units
    oa-kingdoms-present-core oa-kingdoms-sim-core oa-sim-sprite-animation oa-kingdoms-sim-features
    oa-kingdoms-sim-map oa-present-model-pipeline oa-kingdoms-core-game oa-formats-gaf
    oa-formats-hpi oa-kingdoms-media-video
  PRIVATE oa-kingdoms-data-defs-effects oa-formats-objects3d oa-base-game-math oa-options)
# A model an installed graphics pack gives takes its faces from the shared
# replacements, which both games call.
target_link_libraries(oa-kingdoms-present-model PRIVATE oa-present-model-binding)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-model-shot tests/shot_test.cpp
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-model-feature tests/feature_test.cpp
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-model-overlay tests/overlay_test.cpp
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-model-layers tests/layers_test.cpp
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)

  if(OA_BUILD_PLATFORM)
    # The pictures the game's own drawing makes, and the same models on a card.
    oa_add_module_test(kingdoms-present-model-mesh tests/mesh_test.cpp
      PRIVATE oa-kingdoms-present-model oa-kingdoms-present-scene oa-present-card-scene-test-card
        oa-formats-objects3d oa-test-support oa-options)
  endif()

  oa_add_module_test(kingdoms-present-model-scene tests/scene_test.cpp
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-model-pictures tests/object_pictures_test.cpp
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)

  oa_add_module_test(kingdoms-present-model-cache tests/model_cache_test.cpp
    PRIVATE oa-kingdoms-present-model oa-kingdoms-present-scene oa-kingdoms-data-defs-effects
      oa-present-gpu-world oa-formats-objects3d oa-test-support oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-present-model-cache-data
    oa-kingdoms-present-model-cache-test --data)

  oa_add_module_test(kingdoms-present-model-textures tests/textures_test.cpp
    PRIVATE oa-kingdoms-present-model oa-test-support oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-present-model-textures-data
    oa-kingdoms-present-model-textures-test --data)

  oa_add_module_test(kingdoms-present-model-01 tests/geometry_test.cpp
    PRIVATE oa-kingdoms-present-model oa-formats-objects3d oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-model-05 tests/faces_test.cpp
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-model-order tests/face_order_test.cpp
    PRIVATE oa-kingdoms-present-model oa-formats-objects3d oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-model-points tests/point_list_test.cpp
    PRIVATE oa-kingdoms-present-model oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-model-06 tests/pieces_test.cpp
    PRIVATE oa-kingdoms-present-model oa-formats-objects3d oa-test-support oa-options)
endif()
