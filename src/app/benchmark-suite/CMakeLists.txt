# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Benchmark Suite (--benchmark-suite): its scenes, the battle every
# scaled scene plays, the files and command line of each run, the bench's
# lines and battle reports read back, result schema 1, the machine's
# provenance and the pre-flight, and the runner that plays each run in a
# child process of the game. The frame bench's files (tools/bench) the
# classic and idle scenes play are built in, so that a game without the
# source tree plays them.
set(oa_benchmark_suite_generated)
foreach(oa_embedded IN ITEMS
    "battle.stage|classic_battle_stage"
    "idle.stage|classic_idle_stage"
    "low-across.bench|classic_low_across_view"
    "turning.bench|classic_turning_view"
    "idle.bench|classic_idle_view"
    "preferences.conf|classic_preferences")
  string(REPLACE "|" ";" oa_embedded "${oa_embedded}")
  list(GET oa_embedded 0 oa_embedded_file)
  list(GET oa_embedded 1 oa_embedded_function)
  set(oa_embedded_input "${PROJECT_SOURCE_DIR}/tools/bench/${oa_embedded_file}")
  set(oa_embedded_output "${CMAKE_CURRENT_BINARY_DIR}/generated/${oa_embedded_function}.cpp")
  add_custom_command(OUTPUT "${oa_embedded_output}"
    COMMAND ${CMAKE_COMMAND} "-DINPUT=${oa_embedded_input}" "-DOUTPUT=${oa_embedded_output}"
      "-DFUNCTION=${oa_embedded_function}" "-DNAMESPACE=oa::app::benchmark_suite"
      "-DHEADER=${CMAKE_CURRENT_SOURCE_DIR}/src/classic_files.hpp"
      -P "${PROJECT_SOURCE_DIR}/cmake/OaEmbedText.cmake"
    DEPENDS "${oa_embedded_input}" "${PROJECT_SOURCE_DIR}/cmake/OaEmbedText.cmake"
    VERBATIM)
  list(APPEND oa_benchmark_suite_generated "${oa_embedded_output}")
endforeach()
add_library(oa-app-benchmark-suite src/scenes.cpp src/runs.cpp src/result.cpp
  ${oa_benchmark_suite_generated})
add_library(oa::app::benchmark_suite ALIAS oa-app-benchmark-suite)
target_include_directories(oa-app-benchmark-suite PUBLIC include PRIVATE src)
target_compile_features(oa-app-benchmark-suite PUBLIC cxx_std_20)
target_link_libraries(oa-app-benchmark-suite PRIVATE oa-formats-json oa-platform-shims oa-options)
# The machine's description and the runner use SDL's system and process
# calls. A build without the platform layer (OA_BUILD_PLATFORM OFF, as the
# host oa-tool is built) keeps the scenes, the battle and the result file,
# which the command line's checks use, and has no read_machine,
# look_at_machine or run: only the game calls them.
if(OA_BUILD_PLATFORM)
  target_sources(oa-app-benchmark-suite PRIVATE src/machine.cpp src/runner.cpp)
  target_link_libraries(oa-app-benchmark-suite PRIVATE SDL3::SDL3)
endif()

if(BUILD_TESTING)
  # The scenes and the choice of them, the battle at every count, each run's
  # files (its view read by the bench's own parser) and command line, the
  # bench's lines and a battle report read back, the medians, and a result
  # written and read again.
  add_executable(oa-app-benchmark-suite-test tests/benchmark_suite_test.cpp)
  target_link_libraries(oa-app-benchmark-suite-test PRIVATE oa-app-benchmark-suite oa-app-bench
    oa-platform-shims oa-test-support oa-options)
  add_test(NAME app-benchmark-suite COMMAND oa-app-benchmark-suite-test)
  set_tests_properties(app-benchmark-suite PROPERTIES TIMEOUT 60)
endif()
