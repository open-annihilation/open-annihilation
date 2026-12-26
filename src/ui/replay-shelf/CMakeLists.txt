# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The Library's replay shelf (README.md): a Recordings folder's index, the
# worker that reads the folder, the kept and exported marks, the rows the
# Replays section is given, Keep, Delete and Export, for whichever game is running.
# It hangs off the OA layer's Library host, so it is built where that is.
if(OA_BUILD_PLATFORM)
  add_library(oa-ui-replay-shelf src/export.cpp src/replay_shelf.cpp src/share.cpp)
  add_library(oa::ui::replay_shelf ALIAS oa-ui-replay-shelf)
  target_include_directories(oa-ui-replay-shelf PUBLIC include)
  target_compile_features(oa-ui-replay-shelf PUBLIC cxx_std_20)
  target_link_libraries(oa-ui-replay-shelf
    PUBLIC oa-data-replays oa-ui-library oa-ui-oa-layer oa-base-threads
    PRIVATE oa-netgame-http oa-base-text oa-data-languages oa-platform-game-installs oa-platform-shims
      oa-ui-folder-chooser SDL3::SDL3)

  if(BUILD_TESTING)
    # A bare Library host with no game behind it, over a scratch Recordings
    # folder of two made-up recordings: a scan and a pump list both rows and
    # save the index, with nothing to read for timelines; Keep writes
    # kept.json; Delete takes a file, its row and its index entry.
    add_executable(oa-ui-replay-shelf-test tests/replay_shelf_test.cpp)
    target_link_libraries(oa-ui-replay-shelf-test PRIVATE oa-ui-replay-shelf oa-formats-oademo
      oa-formats-tad oa-base-zstd oa-base-sha256 oa-test-support)
    add_test(NAME ui-replay-shelf COMMAND oa-ui-replay-shelf-test)
    set_tests_properties(ui-replay-shelf PROPERTIES TIMEOUT 120)
  endif()
endif()
