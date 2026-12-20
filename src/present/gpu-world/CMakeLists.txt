# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The world the graphics card draws: card-ready data built from the game's
# assets, one library whose parts each have their own header, source and
# test, so that a part lands and is tested alone. A unit frame can be drawn
# here when a truecolour picture stands in for a palette frame.
add_library(oa-present-gpu-world src/terrain_atlas.cpp src/terrain_pictures.cpp src/sprite_pages.cpp
  src/sprite_pictures.cpp src/model_meshes.cpp src/face_textures.cpp src/card_rotation.cpp
  src/sun_shadows.cpp)
add_library(oa::present::gpu_world ALIAS oa-present-gpu-world)
target_include_directories(oa-present-gpu-world PUBLIC include)
# The terrain atlas reads a parsed TNT map and the palette bytes; the sprite
# pages read rendered GAF frames and the present layer's surfaces; the model
# meshes read loaded 3DO models with the primitives the model library
# prepares for them, and place corners as the model runtime transforms a
# piece's vertices; the card rotation writes a model instance's pieces as the
# card's records and turns them as the game's arithmetic does.
target_link_libraries(oa-present-gpu-world
  PUBLIC oa-present oa-present-model oa-present-model-pipeline oa-present-materials oa-present-renderer
    oa-present-scene oa-formats-gaf oa-formats-hpi oa-formats-objects3d oa-formats-tnt oa-core-types oa-sim-model-runtime
  PRIVATE oa-base-geometry oa-base-game-math oa-options)
target_compile_features(oa-present-gpu-world PUBLIC cxx_std_20)

if(BUILD_TESTING)
  # The terrain atlas: page planning within every page edge, packing and
  # gutters, zoom 1 against today's terrain fill, the mip levels against the
  # area pass and today's box filter, the whole chain's exact reduction,
  # pinned digests, malformed maps and the memory figures; with --data, the
  # same over every map of the installed game, a quarter of them in name
  # order in each of the four tests (--part K/4).
  add_executable(oa-gpu-world-terrain-atlas-test tests/terrain_atlas_test.cpp)
  target_link_libraries(oa-gpu-world-terrain-atlas-test PRIVATE oa-present-gpu-world oa-present-world-renderer
    oa-present oa-formats-hpi oa-test-support oa-test-game-data oa-options)
  add_test(NAME gpu-world-terrain-atlas COMMAND oa-gpu-world-terrain-atlas-test)
  set_tests_properties(gpu-world-terrain-atlas PROPERTIES TIMEOUT 300)
  # The four build and check the atlas of every map of the installed game,
  # 13.6 GB of texels over 3.1c's 275 maps: about a minute in all in a
  # Check build, about 1,130 s in a Debug build, and about 2,500 s in a
  # Debug build with the sanitizers, which check every read and write.
  foreach(oa_atlas_part RANGE 1 4)
    oa_add_game_data_test(gpu-world-terrain-atlas-part${oa_atlas_part}-data
      oa-gpu-world-terrain-atlas-test --data --part ${oa_atlas_part}/4)
    set_tests_properties(gpu-world-terrain-atlas-part${oa_atlas_part}-data PROPERTIES TIMEOUT 900)
    if(OA_SANITIZERS)
      set_tests_properties(gpu-world-terrain-atlas-part${oa_atlas_part}-data PROPERTIES TIMEOUT 5400)
    elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
      set_tests_properties(gpu-world-terrain-atlas-part${oa_atlas_part}-data PROPERTIES TIMEOUT 2700)
    endif()
  endforeach()

  # The sprite pages: frames through the palette and gamma in each draw
  # mode, RLE edge cases through the GAF reader, malformed frames refused,
  # packing, eviction under the memory limit and the memory figures; with
  # --data, every frame of the installed game's GAF files against today's
  # sprite drawers.
  add_executable(oa-present-gpu-world-sprite-pages-test tests/sprite_pages_test.cpp)
  target_link_libraries(oa-present-gpu-world-sprite-pages-test PRIVATE oa-present-gpu-world
    oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  add_test(NAME present-gpu-world-sprite-pages COMMAND oa-present-gpu-world-sprite-pages-test)
  set_tests_properties(present-gpu-world-sprite-pages PROPERTIES TIMEOUT 120)
  oa_add_game_data_test(present-gpu-world-sprite-pages-data oa-present-gpu-world-sprite-pages-test --data)
  set_tests_properties(present-gpu-world-sprite-pages-data PROPERTIES TIMEOUT 300)

  # The model meshes: the projection against today's placement, synthetic
  # models rasterised from their meshes against today's images at rest and
  # turned, the quad split, malformed models refused and the memory figure;
  # with --data, every unit model of the installed game against today's
  # images, at rest and turned, with its texture archives and palette.
  add_executable(oa-present-gpu-world-model-meshes-test tests/model_meshes_test.cpp)
  target_link_libraries(oa-present-gpu-world-model-meshes-test PRIVATE oa-present-gpu-world
    oa-sim-model-runtime oa-formats-hpi oa-formats-tdf oa-test-game-data oa-test-support oa-options)
  add_test(NAME present-gpu-world-model-meshes COMMAND oa-present-gpu-world-model-meshes-test)
  set_tests_properties(present-gpu-world-model-meshes PROPERTIES TIMEOUT 120)
  oa_add_game_data_test(present-gpu-world-model-meshes-data oa-present-gpu-world-model-meshes-test --data)
  set_tests_properties(present-gpu-world-model-meshes-data PROPERTIES TIMEOUT 300)

  # Truecolour faces: a replacement of any size in place of a palette frame,
  # team frames kept, and the classic model image left unchanged.
  add_executable(oa-present-gpu-world-face-textures-test tests/face_textures_test.cpp)
  target_link_libraries(oa-present-gpu-world-face-textures-test PRIVATE oa-present-gpu-world
    oa-app-package-install oa-formats-zip oa-formats-gltf oa-present-model-binding
    oa-base-sha256 ZLIB::ZLIB oa-test-support)
  target_compile_definitions(oa-present-gpu-world-face-textures-test PRIVATE
    "OA_GRAPHICS_PACK_EXAMPLES=\"${PROJECT_SOURCE_DIR}/src/formats/graphics-pack/examples/example-units\"")
  add_test(NAME present-gpu-world-face-textures COMMAND oa-present-gpu-world-face-textures-test)
  set_tests_properties(present-gpu-world-face-textures PROPERTIES TIMEOUT 60)

  # Truecolour sprites: a feature and an explosion drawn from pictures with
  # their own alpha, held to stored frames, on the original animation's clock.
  add_executable(oa-present-gpu-world-sprite-pictures-test tests/sprite_pictures_test.cpp)
  target_link_libraries(oa-present-gpu-world-sprite-pictures-test PRIVATE oa-present-gpu-world
    oa-sim-sprite-animation oa-test-support)
  add_test(NAME present-gpu-world-sprite-pictures COMMAND oa-present-gpu-world-sprite-pictures-test)
  set_tests_properties(present-gpu-world-sprite-pictures PROPERTIES TIMEOUT 60)

  # Truecolour terrain: a replacement picture sharper than the tiles, the
  # stored frame, and the byte budget of the largest shipped map.
  add_executable(oa-present-gpu-world-terrain-pictures-test tests/terrain_pictures_test.cpp)
  target_link_libraries(oa-present-gpu-world-terrain-pictures-test PRIVATE oa-present-gpu-world
    oa-test-support)
  add_test(NAME present-gpu-world-terrain-pictures COMMAND oa-present-gpu-world-terrain-pictures-test)
  set_tests_properties(present-gpu-world-terrain-pictures PROPERTIES TIMEOUT 60)

  # Sun shadows: a stored frame of two volumes on a height grid, the same
  # brightness bytes for both pictures, and a wide crop that grows its cell.
  add_executable(oa-present-gpu-world-sun-shadows-test tests/sun_shadows_test.cpp)
  target_link_libraries(oa-present-gpu-world-sun-shadows-test PRIVATE oa-present-gpu-world
    oa-test-support)
  add_test(NAME present-gpu-world-sun-shadows COMMAND oa-present-gpu-world-sun-shadows-test)
  set_tests_properties(present-gpu-world-sun-shadows PROPERTIES TIMEOUT 60)

  # The card rotation: the angle table against the game's sines and cosines,
  # the pair turn against rotate_pair and llrint for every angle word and for
  # random pairs, and every vertex of synthetic piece chains in random poses
  # against rebuild_transforms; with --data, every 3DO model of the installed
  # game in random poses.
  add_executable(oa-present-gpu-world-card-rotation-test tests/card_rotation_test.cpp)
  target_link_libraries(oa-present-gpu-world-card-rotation-test PRIVATE oa-present-gpu-world
    oa-sim-model-runtime oa-base-game-math oa-formats-hpi oa-test-game-data oa-test-support)
  add_test(NAME present-gpu-world-card-rotation COMMAND oa-present-gpu-world-card-rotation-test)
  set_tests_properties(present-gpu-world-card-rotation PROPERTIES TIMEOUT 120)
  oa_add_game_data_test(present-gpu-world-card-rotation-data oa-present-gpu-world-card-rotation-test --data)
  set_tests_properties(present-gpu-world-card-rotation-data PROPERTIES TIMEOUT 300)
endif()
