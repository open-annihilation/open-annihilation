# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Drawing a Kingdoms battle in software. Each unit registers the routines
# that have no body yet. Engine code that already draws some of these
# pictures is not linked yet.
oa_add_module_library(oa-kingdoms-present-core
  src/gif_playback.cpp
  src/image_slots.cpp
  src/interface_drawing.cpp
  src/packed_models.cpp
  src/picture_animation.cpp
  src/picture_copies.cpp
  src/picture_files.cpp
  src/picture_plane.cpp
  src/picture_points.cpp
  src/polygon.cpp
  src/renderer_resources.cpp
  src/scaled_pictures.cpp
  src/software_backend.cpp
  src/software_drawing.cpp
  src/software_textures.cpp
  src/sprites.cpp
  src/texture_size.cpp
  PUBLIC oa-base-geometry oa-base-layout oa-present-drawing oa-kingdoms-core-ui
    oa-kingdoms-present-surface oa-kingdoms-present-blit oa-formats-jpeg oa-formats-png
    oa-data-save-bank oa-kingdoms-platform oa-kingdoms-core-combat oa-kingdoms-sim-core
    oa-kingdoms-sim-map oa-kingdoms-sim-script oa-formats-gaf oa-formats-gif
  PRIVATE oa-kingdoms-sim-features oa-present-model-pipeline oa-sim-sprite-animation
    oa-kingdoms-data-defs-misc oa-base-bytes oa-base-game-math oa::formats::palette_sets oa-options
    oa-base-text oa-kingdoms-present-palette oa-formats-hpi oa-platform-shims)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-present-core-polygon tests/polygon_test.cpp
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)

  oa_add_module_test(kingdoms-present-core
    tests/core_test.cpp
    tests/cursor_pixels_test.cpp
    tests/gif_playback_test.cpp
    tests/image_slots_test.cpp
    tests/interface_drawing_test.cpp
    tests/packed_models_test.cpp
    tests/picture_animation_test.cpp
    tests/picture_copies_test.cpp
    tests/picture_files_test.cpp
    tests/picture_points_test.cpp
    tests/renderer_resources_test.cpp
    tests/scaled_pictures_test.cpp
    tests/software_backend_test.cpp
    tests/software_drawing_test.cpp
    tests/software_textures_test.cpp
    tests/sprites_test.cpp
    tests/texture_size_test.cpp
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options oa-base-geometry oa-base-bytes
      oa-kingdoms-present-palette oa::formats::jpeg oa-formats-hpi oa-base-sha256 oa-platform-shims)
  # The pictures and surfaces drawn through the shared drawing code, against
  # the game's own results.
  oa_add_module_test(kingdoms-present-core-plane tests/picture_plane_test.cpp
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)

  oa_add_module_test(kingdoms-present-core-allocation tests/surface_allocation_test.cpp
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-core-picture-surface tests/picture_surface_test.cpp
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)
  oa_add_module_test(kingdoms-present-core-picture-draw tests/picture_draw_test.cpp
    PRIVATE oa-kingdoms-present-core oa-test-support oa-options)
endif()
