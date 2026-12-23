# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The game's render profile (ta_render_profile.hpp), which its drawing reads
# its palette and tables from.
add_library(oa-app-ta-render-profile ta_render_profile.cpp ta_terrain_source.cpp)
add_library(oa::app::ta_render_profile ALIAS oa-app-ta-render-profile)
target_include_directories(oa-app-ta-render-profile PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(oa-app-ta-render-profile PUBLIC oa-present-scene oa-formats-hpi
  oa-present-gpu-world
  PRIVATE oa-present oa-present-model oa-options)
if(BUILD_TESTING)
  add_executable(oa-app-random-streams-test random_streams_test.cpp)
  target_link_libraries(oa-app-random-streams-test PRIVATE
    oa-app-headers oa-audio oa-sim-unit-effects oa-present-model
    oa-ui-frontend-renderer oa-ui-frontend-state oa-app-command-line oa-test-support oa-options)
  add_test(NAME app-random-streams COMMAND oa-app-random-streams-test)

  # Every picture's tables, and the gray table against the one the fog on the
  # processor is drawn by, over made-up palettes; with --data, over the
  # installed game's.
  add_executable(oa-app-ta-render-profile-test ta_render_profile_test.cpp)
  target_link_libraries(oa-app-ta-render-profile-test PRIVATE oa-app-ta-render-profile
    oa-present oa-present-world-renderer oa-formats-hpi oa-test-game-data oa-test-support
    oa-options)
  add_test(NAME app-ta-render-profile COMMAND oa-app-ta-render-profile-test)
  add_test(NAME app-ta-render-profile-data COMMAND oa-app-ta-render-profile-test --data)
  oa_game_data_tests(app-ta-render-profile-data)

  # Bind the example shaders through Full 3D without opening a graphics device.
  add_executable(oa-app-live-unit-shading-test live_unit_shading_test.cpp live_unit_shading.cpp)
  target_link_libraries(oa-app-live-unit-shading-test PRIVATE oa-present-materials
    oa-present-shader-packs oa-data-defs oa-sim-unit-health oa-test-support oa-options)
  target_compile_definitions(oa-app-live-unit-shading-test PRIVATE
    "OA_EXAMPLE_SHADERS=\"${PROJECT_SOURCE_DIR}/src/formats/graphics-pack/examples/example-units/shaders\"")
  add_test(NAME app-live-unit-shading COMMAND oa-app-live-unit-shading-test)
endif()

# The running game, with one face in a scratch Graphics folder. Full 3D
# packs the lit picture; Software and Hardware 2D stay on the classic
# picture. The game is built with this program.
if(BUILD_TESTING AND OA_SELF_CHECKS AND IS_DIRECTORY "${OA_GAME_DIR}")
  add_executable(oa-app-installed-face-test installed_face_test.cpp)
  target_link_libraries(oa-app-installed-face-test PRIVATE oa-test-support oa-options
    oa-platform-shims)
  add_test(NAME app-installed-face
    COMMAND oa-app-installed-face-test "${OA_GAME_DIR}" $<TARGET_FILE:oa-game>)
  set_tests_properties(app-installed-face PROPERTIES TIMEOUT 300
    ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy")
  # The running game, with a pack that stores a sun. The check reads the
  # mask and the darkened brightness the game printed, including where no
  # card opened. It is not registered on Windows: the launch uses posix_spawn.
  # The game is the second word, so the launch carries a private data folder
  # and preferences that leave the online checks off.
  if(NOT WIN32)
    set(oa_sun_shadow_offline "${CMAKE_BINARY_DIR}/offline-preferences/app-sun-shadow-frame")
    file(MAKE_DIRECTORY "${oa_sun_shadow_offline}/data")
    oa_ensure_offline_preferences("${oa_sun_shadow_offline}/preferences.conf" FALSE "never")
    add_executable(oa-app-sun-shadow-frame-test sun_shadow_frame_test.cpp)
    target_link_libraries(oa-app-sun-shadow-frame-test PRIVATE oa-test-support oa-options
      oa-platform-shims)
    add_test(NAME games-sun-shadow-frame
      COMMAND oa-app-sun-shadow-frame-test $<TARGET_FILE:oa-game> "${OA_GAME_DIR}"
        --data-dir "${oa_sun_shadow_offline}/data"
        --preferences-file "${oa_sun_shadow_offline}/preferences.conf")
    set_tests_properties(games-sun-shadow-frame PROPERTIES TIMEOUT 600
      ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy;OA_GAME_DIR=${OA_GAME_DIR}")
    # A light machine lays none, whatever the setting. It has a data folder and
    # preferences of its own, as the two checks may run at the same time.
    set(oa_light_sun_offline "${CMAKE_BINARY_DIR}/offline-preferences/games-sun-shadow-light-machine")
    file(MAKE_DIRECTORY "${oa_light_sun_offline}/data")
    oa_ensure_offline_preferences("${oa_light_sun_offline}/preferences.conf" FALSE "never")
    add_test(NAME games-sun-shadow-light-machine
      COMMAND oa-app-sun-shadow-frame-test $<TARGET_FILE:oa-game> "${OA_GAME_DIR}" --light-machine
        --data-dir "${oa_light_sun_offline}/data"
        --preferences-file "${oa_light_sun_offline}/preferences.conf")
    set_tests_properties(games-sun-shadow-light-machine PROPERTIES TIMEOUT 600
      ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy;OA_GAME_DIR=${OA_GAME_DIR}")
    # A Kingdoms battle lays the same shadows in its turned view.
    if(IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
      set(oa_kingdoms_sun_offline "${CMAKE_BINARY_DIR}/offline-preferences/kingdoms-sun-shadow-frame")
      file(MAKE_DIRECTORY "${oa_kingdoms_sun_offline}/data")
      oa_ensure_offline_preferences("${oa_kingdoms_sun_offline}/preferences.conf" FALSE "never")
      add_test(NAME kingdoms-sun-shadow-frame
        COMMAND oa-app-sun-shadow-frame-test $<TARGET_FILE:oa-game> "${OA_KINGDOMS_GAME_DIR}" --kingdoms
          --data-dir "${oa_kingdoms_sun_offline}/data"
          --preferences-file "${oa_kingdoms_sun_offline}/preferences.conf")
      set_tests_properties(kingdoms-sun-shadow-frame PROPERTIES TIMEOUT 600
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy;OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
      set(oa_kingdoms_light_sun_offline
        "${CMAKE_BINARY_DIR}/offline-preferences/kingdoms-sun-shadow-light-machine")
      file(MAKE_DIRECTORY "${oa_kingdoms_light_sun_offline}/data")
      oa_ensure_offline_preferences("${oa_kingdoms_light_sun_offline}/preferences.conf" FALSE "never")
      add_test(NAME kingdoms-sun-shadow-light-machine
        COMMAND oa-app-sun-shadow-frame-test $<TARGET_FILE:oa-game> "${OA_KINGDOMS_GAME_DIR}" --kingdoms
          --light-machine
          --data-dir "${oa_kingdoms_light_sun_offline}/data"
          --preferences-file "${oa_kingdoms_light_sun_offline}/preferences.conf")
      set_tests_properties(kingdoms-sun-shadow-light-machine PROPERTIES TIMEOUT 600
        ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy;OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
    endif()
  endif()
  # The running game with graphics packs past the old limits: a long
  # manifest beside an unreadable pack, a glTF commander and one too large
  # for the card, which the card refuses naming its limit. The log names the
  # pack passed over and the pack the glTF model came from.
  add_executable(oa-app-pack-limits-test pack_limits_test.cpp)
  target_link_libraries(oa-app-pack-limits-test PRIVATE oa-test-support oa-options
    oa-platform-shims)
  add_test(NAME app-pack-limits
    COMMAND oa-app-pack-limits-test "${OA_GAME_DIR}" $<TARGET_FILE:oa-game>)
  set_tests_properties(app-pack-limits PROPERTIES TIMEOUT 300
    ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy")
  # The running game with the example pack, whose model lists surfaces: two
  # commanders of different owners in Full 3D's default view show the pack's
  # own picture and each owner's colour, and the frame without the surfaces
  # is the same before and after.
  add_executable(oa-app-pack-surfaces-test pack_surfaces_test.cpp)
  target_link_libraries(oa-app-pack-surfaces-test PRIVATE oa-test-support oa-options
    oa-platform-shims)
  add_test(NAME app-pack-surfaces
    COMMAND oa-app-pack-surfaces-test "${OA_GAME_DIR}" $<TARGET_FILE:oa-game>
      "${PROJECT_SOURCE_DIR}/src/formats/graphics-pack/examples/example-units")
  set_tests_properties(app-pack-surfaces PROPERTIES TIMEOUT 300
    ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy")
  # The running game with the example pack and Settings worked by keys in a
  # match: the pack's row turns it off and on, the frame after OK draws the
  # game's own model or the pack's, and a second start finds the pack off;
  # in Full 3D and in Software, side by side.
  add_executable(oa-app-graphics-pack-switch-test graphics_pack_switch_test.cpp)
  target_link_libraries(oa-app-graphics-pack-switch-test PRIVATE oa-test-support oa-options
    oa-platform-shims)
  add_test(NAME app-graphics-pack-switch
    COMMAND oa-app-graphics-pack-switch-test "${OA_GAME_DIR}" $<TARGET_FILE:oa-game>
      "${PROJECT_SOURCE_DIR}/src/formats/graphics-pack/examples/example-units")
  set_tests_properties(app-graphics-pack-switch PROPERTIES TIMEOUT 300
    ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy")
  # The running game with mods that carry graphics packs in sub-folders: a
  # pack and its shader drawn while its mod plays, none for another mod or
  # none, a pack that cannot be read passed over alone, and the key in
  # neither of the profile's hashes.
  add_executable(oa-app-mod-packs-test mod_packs_test.cpp)
  target_link_libraries(oa-app-mod-packs-test PRIVATE oa-test-support oa-options)
  add_test(NAME app-mod-packs
    COMMAND oa-app-mod-packs-test "${OA_GAME_DIR}" $<TARGET_FILE:oa-game>
      "${PROJECT_SOURCE_DIR}/src/formats/graphics-pack/examples/example-units/shaders/predator-cloak")
  set_tests_properties(app-mod-packs PROPERTIES TIMEOUT 600
    ENVIRONMENT "SDL_AUDIO_DRIVER=dummy;SDL_VIDEO_DRIVER=dummy")
endif()

if(BUILD_TESTING)
  # The files a language pack answers for the game data's language folders,
  # and a pack named for the other game is left out of the list.
  add_executable(oa-app-language-packs-test language_packs_test.cpp)
  target_link_libraries(oa-app-language-packs-test PRIVATE oa-app-language-packs
    oa-test-support oa-options)
  add_test(NAME app-language-packs COMMAND oa-app-language-packs-test
    ${CMAKE_SOURCE_DIR}/src/data/languages/tests)

  # --language WORD stays in the command words. Kingdoms reads it after packs exist.
  add_executable(oa-app-language-choice-test language_choice_test.cpp)
  target_link_libraries(oa-app-language-choice-test PRIVATE oa-app-game-options
    oa-test-support oa-options)
  add_test(NAME app-language-choice COMMAND oa-app-language-choice-test)
endif()

# The rules of the render corpus (render_corpus_rules.hpp) over made-up
# frames and manifests. The scenes themselves are drawn by native-render-corpus.
if(BUILD_TESTING AND OA_SELF_CHECKS AND OA_BUILD_PLATFORM)
  add_executable(oa-app-render-corpus-test
    tests/render-corpus/render_corpus_test.cpp
    render_corpus_rules.cpp
    world_bands.cpp
    world_draws.cpp)
  target_include_directories(oa-app-render-corpus-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(oa-app-render-corpus-test PRIVATE oa-base-sha256 oa-present
    oa-present-effects-shared
    oa-present-card-scene-includes
    oa-present-model oa-present-world-renderer oa-ui-frontend-renderer oa-formats-gaf
    oa-sim-effect-particles oa-sim-model-runtime oa-platform-job-pool oa-platform-shims
    oa-present-shader-packs oa-test-support oa-options)
  add_test(NAME app-render-corpus-rules COMMAND oa-app-render-corpus-test)
  set_tests_properties(app-render-corpus-rules PROPERTIES TIMEOUT 60 LABELS ta)
endif()

if(BUILD_TESTING AND OA_BUILD_PLATFORM AND TARGET SDL3::SDL3)
  # The OA layer over a game that is only its two records (GameSurface and
  # EngineServices, docs/development/game-surface.md): what each member
  # gives reaches the player, and a member left out takes its documented
  # default. No object of the Total Annihilation runtime is linked.
  add_executable(oa-app-game-surface-test game_surface_test.cpp)
  target_link_libraries(oa-app-game-surface-test PRIVATE oa-ui-oa-layer oa-app-render-pattern
    oa-ui-engine-settings oa-ui-key-bindings oa-ui-kit oa-ui-library oa-ui-settings
    oa-ui-display-layout oa-platform-text-font SDL3::SDL3 oa-test-support oa-options)
  oa_copy_text_fonts(oa-app-game-surface-test "$<TARGET_FILE_DIR:oa-app-game-surface-test>")
  add_test(NAME app-game-surface COMMAND oa-app-game-surface-test)
  set_tests_properties(app-game-surface PROPERTIES TIMEOUT 120
    ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")
endif()
