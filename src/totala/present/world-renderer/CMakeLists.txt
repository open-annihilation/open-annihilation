# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

add_library(oa-present-world-renderer src/world_renderer.cpp src/unit_renderer.cpp src/camera.cpp src/radar.cpp src/display_modes.cpp
  src/overlays.cpp src/fog.cpp src/terrain_view.cpp src/draw_order.cpp src/scene_filter.cpp src/scene_filter_reference.cpp)
add_library(oa::present::world_renderer ALIAS oa-present-world-renderer)
target_link_libraries(oa-present-world-renderer
  PUBLIC oa-formats-hpi oa-formats-tnt oa-sim-model-runtime oa-options oa-formats-gaf oa-core-types
    oa-present oa-present-drawing oa-present-scene oa-sim-visibility-state oa-platform-job-pool
  PRIVATE oa-base-geometry oa-base-game-math oa-present-colour-vision)
target_include_directories(oa-present-world-renderer PUBLIC include)

add_executable(oa-render-terrain EXCLUDE_FROM_ALL tools/render_crop.cpp)
target_link_libraries(oa-render-terrain PRIVATE oa-present-world-renderer oa-platform-shims)

add_executable(oa-render-unit EXCLUDE_FROM_ALL tools/render_unit.cpp)
target_link_libraries(oa-render-unit PRIVATE oa-present-world-renderer oa-platform-shims)

if(BUILD_TESTING)
  oa_add_module_test(world-renderer tests/world_renderer_test.cpp
    PRIVATE oa-present-world-renderer oa-test-support)
  oa_add_module_test(world-screen-span tests/world_screen_span_test.cpp
    PRIVATE oa-present-world-renderer)
  oa_add_module_test(world-camera tests/world_camera_test.cpp
    PRIVATE oa-present-world-renderer oa-test-support)
  oa_add_module_test(world-overlays tests/world_overlays_test.cpp
    PRIVATE oa-present-world-renderer oa-test-support)
  oa_add_module_test(world-fog tests/world_fog_test.cpp
    PRIVATE oa-present-world-renderer oa-test-support)
  # The terrain fill and the fog drawn in bands on pools of 2, 3, 4 and 8
  # threads give the bytes the calling thread alone draws.
  oa_add_module_test(world-draw-bands tests/world_draw_bands_test.cpp
    PRIVATE oa-present-world-renderer oa-platform-job-pool)
  # The area pass against its references, across band splits and pools of
  # 1 to 8 threads, with a pinned digest; it logs its time at 1080p. The
  # nearest resample against its mapping, and a scene of the map drawn 1:1
  # and resampled at a zoom against the terrain filled at that zoom, on
  # pools of 2, 3, 4 and 8 threads.
  oa_add_module_test(world-scene-filter tests/world_scene_filter_test.cpp
    PRIVATE oa-present-world-renderer oa-platform-job-pool oa-test-support)
  # How steady the zoomed battlefield stays as the view moves: a thin line
  # through the area pass, today's point sampling and the thin-line rule,
  # and the shimmer of the area pass and of the card's filters' references
  # against point sampling and NEAREST.
  oa_add_module_test(world-zoom-stability tests/world_zoom_stability_test.cpp
    PRIVATE oa-present-world-renderer oa-test-support)
  oa_add_module_test(world-draw-order tests/world_draw_order_test.cpp
    PRIVATE oa-present-world-renderer)
  oa_add_module_test(world-radar tests/world_radar_test.cpp
    PRIVATE oa-present-world-renderer oa-test-game-data oa-test-support)
  # The radar picture of an installed map.
  oa_add_game_data_test(world-radar-data oa-world-radar-test --data)
  oa_add_module_test(world-terrain-view tests/world_terrain_view_test.cpp
    PRIVATE oa-present-world-renderer oa-test-game-data)
  # The terrain view over the installed game's maps.
  oa_add_game_data_test(world-terrain-view-data oa-world-terrain-view-test --data)
  set_tests_properties(world-terrain-view-data PROPERTIES TIMEOUT 300)

  oa_add_module_test(world-camera-clamp tests/world_camera_clamp_test.cpp
    PRIVATE oa-present-world-renderer)
endif()
