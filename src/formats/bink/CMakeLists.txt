# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms movies. Draws Bink f pictures as blue, green, red and a zero byte,
# and decodes each sound track to interleaved signed 16-bit samples.
add_library(oa-formats-bink src/picture.cpp src/sound.cpp)
add_library(oa::formats::bink ALIAS oa-formats-bink)
target_include_directories(oa-formats-bink PUBLIC include)
target_link_libraries(oa-formats-bink PRIVATE oa-options oa-base-bytes)
target_compile_features(oa-formats-bink PUBLIC cxx_std_20)
target_link_libraries(oa-formats-bink PRIVATE oa-base-game-math)

if(BUILD_TESTING)
  add_executable(oa-formats-bink-test tests/picture_test.cpp)
  target_link_libraries(oa-formats-bink-test PRIVATE oa-formats-bink oa-test-support oa-options)
  add_test(NAME formats-bink COMMAND oa-formats-bink-test)

  if(COMMAND oa_add_kingdoms_game_data_test)
    add_executable(oa-kingdoms-bink-sweep-test tests/sweep_test.cpp)
    target_link_libraries(oa-kingdoms-bink-sweep-test PRIVATE oa-formats-bink oa-base-sha256
      oa-test-game-data oa-options)
    oa_add_kingdoms_game_data_test(kingdoms-bink-sweep-data oa-kingdoms-bink-sweep-test)
    set_tests_properties(kingdoms-bink-sweep-data PROPERTIES TIMEOUT 1800)
  endif()
endif()
