# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_media LANGUAGES CXX)

option(OA_BUILD_INTRO_PLAYER "Build the SDL3 intro player" ON)
if(OA_BUILD_INTRO_PLAYER)
  find_package(SDL3 3.2 CONFIG QUIET)
  if(TARGET SDL3::SDL3)
    # The movies are decoded by the engine's Smacker decoder
    # (oa-formats-smacker) and shown and heard through SDL3.
    add_library(oa-media-intro-player src/intro_player.cpp)
    add_library(oa::media::intro_player ALIAS oa-media-intro-player)
    target_include_directories(oa-media-intro-player PUBLIC include)
    target_link_libraries(oa-media-intro-player PUBLIC oa-formats-smacker SDL3::SDL3
                          PRIVATE oa-audio-output oa-present-output oa-options)
    target_compile_features(oa-media-intro-player PUBLIC cxx_std_20)
    if(BUILD_TESTING)
      add_executable(oa-intro-player-test tests/intro_player_test.cpp)
      target_link_libraries(oa-intro-player-test PRIVATE oa-media-intro-player oa-test-support
        oa-formats-smacker-test-movie oa-audio-output oa-options)
      add_test(NAME intro-player COMMAND oa-intro-player-test
        ${CMAKE_CURRENT_BINARY_DIR}/intro-player)
      # A few seconds: one case waits out the player's 5 s bound on a sound
      # device that stops taking samples. A hang fails at the time limit.
      set_tests_properties(intro-player PROPERTIES TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    endif()
  else()
    set(oa_intro_player_note "oa-media-intro-player disabled: SDL3 was not found")
    if(OA_BUILD_PLATFORM)
      string(APPEND oa_intro_player_note "; oa-game skips the intro movies")
    endif()
    message(STATUS "${oa_intro_player_note}")
  endif()
endif()

# The intro player without SDL3: it checks each movie's SMK2 header and
# tables, then skips it with one logged line. oa-game links it when
# oa-media-intro-player is not built, so the game always links.
add_library(oa-media-intro-player-null src/intro_player_null.cpp)
add_library(oa::media::intro_player_null ALIAS oa-media-intro-player-null)
target_include_directories(oa-media-intro-player-null PUBLIC include)
target_link_libraries(oa-media-intro-player-null PUBLIC oa-formats-smacker PRIVATE oa-options)

# Playback is header templates over the caller's frame. The library maps
# pixel formats and does not link a game presenter. The test uses a made-up
# record and does not link one either.
add_library(oa-media-movie-surface src/movie_surface.cpp)
add_library(oa::media::movie_surface ALIAS oa-media-movie-surface)
target_include_directories(oa-media-movie-surface PUBLIC include)
target_link_libraries(oa-media-movie-surface PRIVATE oa-options)
if(BUILD_TESTING)
  add_executable(oa-movie-surface-test tests/movie_surface_test.cpp)
  target_link_libraries(oa-movie-surface-test PRIVATE oa-media-movie-surface oa-options)
  add_test(NAME movie-surface COMMAND oa-movie-surface-test)
  add_executable(oa-intro-player-null-test tests/intro_player_null_test.cpp)
  target_link_libraries(oa-intro-player-null-test PRIVATE oa-media-intro-player-null oa-options)
  add_test(NAME intro-player-null COMMAND oa-intro-player-null-test
    ${CMAKE_CURRENT_BINARY_DIR}/intro-player-null)
endif()
