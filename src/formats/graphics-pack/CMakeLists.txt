# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# A graphics pack manifest (oagfx.yaml): which pictures and models a pack replaces.
add_library(oa-formats-graphics-pack src/manifest.cpp src/model_surfaces.cpp)
add_library(oa::formats::graphics_pack ALIAS oa-formats-graphics-pack)
target_include_directories(oa-formats-graphics-pack PUBLIC include)
target_compile_features(oa-formats-graphics-pack PUBLIC cxx_std_20)
target_link_libraries(oa-formats-graphics-pack PUBLIC oa-base-fnv1a oa-formats-oamut oa-formats-oamod
  oa-formats-content-needs oa-formats-gltf PRIVATE oa-base-text oa-options)

if(BUILD_TESTING)
  add_executable(oa-formats-graphics-pack-test tests/graphics_pack_test.cpp)
  target_link_libraries(oa-formats-graphics-pack-test PRIVATE oa-formats-graphics-pack
    oa-data-languages oa-data-map-pack oa-data-mod-profile oa-test-support oa-options)
  target_compile_definitions(oa-formats-graphics-pack-test PRIVATE
    "OA_GRAPHICS_PACK_EXAMPLES=\"${CMAKE_CURRENT_SOURCE_DIR}/examples/example-units\"")
  add_test(NAME formats-graphics-pack COMMAND oa-formats-graphics-pack-test)
  set_tests_properties(formats-graphics-pack PROPERTIES TIMEOUT 30)

  add_executable(oa-formats-graphics-pack-names-test tests/archive_names_test.cpp)
  target_link_libraries(oa-formats-graphics-pack-names-test PRIVATE oa-formats-hpi oa-test-support
    oa-test-game-data oa-options)
  oa_add_kingdoms_game_data_test(kingdoms-graphics-pack-names-data oa-formats-graphics-pack-names-test)
endif()
