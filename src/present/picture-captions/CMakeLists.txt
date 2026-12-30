# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Captions a language pack draws over the player's own pictures, for every game.
add_library(oa-present-picture-captions src/caption_pictures.cpp src/picture_captions.cpp)
add_library(oa::present::picture_captions ALIAS oa-present-picture-captions)
target_include_directories(oa-present-picture-captions PUBLIC include)
target_link_libraries(oa-present-picture-captions
  PUBLIC oa-formats-gaf oa-platform-text-font PRIVATE oa-present-drawing oa-options)
target_compile_features(oa-present-picture-captions PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-present-picture-captions-test tests/picture_captions_test.cpp)
  target_link_libraries(oa-present-picture-captions-test
    PRIVATE oa-present-picture-captions oa-options oa-test-support)
  add_test(NAME present-picture-captions COMMAND oa-present-picture-captions-test)
  set_tests_properties(present-picture-captions PROPERTIES TIMEOUT 120)
endif()
