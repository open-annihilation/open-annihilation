# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Director and the index pass for every game (README.md). Director is a pure
# function of a timeline. The pass starts another process, so it is built
# with the platform layer.
oa_add_module_library(oa-app-replay-index-shared src/replay_director.cpp
  PUBLIC oa-formats-oademo)

if(OA_BUILD_PLATFORM OR BUILD_TESTING)
  # The pass refuses to compile until it knows whether this build may start
  # another program. A source property set in the root does not reach here.
  set_property(SOURCE src/replay_index_pass.cpp src/replay_index_pump.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS "OA_PROCESS_SPAWNING=${oa_OA_PROCESS_SPAWNING_value}")
endif()

if(OA_BUILD_PLATFORM)
  target_sources(oa-app-replay-index-shared PRIVATE src/replay_index_pass.cpp
    src/replay_index_pump.cpp)
  target_link_libraries(oa-app-replay-index-shared PRIVATE oa-app-game-files-folder oa-formats-hpi
    oa-platform-preferences oa-ui-engine-settings SDL3::SDL3)
endif()

if(BUILD_TESTING)
  # The pass names a game folder only when a start would find a different one.
  oa_add_module_test(app-replay-index-pass tests/replay_index_pass_test.cpp
    src/replay_index_pass.cpp
    PRIVATE oa-app-game-files-folder oa-formats-hpi oa-platform-preferences oa-ui-engine-settings
      SDL3::SDL3 oa-test-support oa-options)
  target_include_directories(oa-app-replay-index-pass-test PRIVATE include)
endif()
