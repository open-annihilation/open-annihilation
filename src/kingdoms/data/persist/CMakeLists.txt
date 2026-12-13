# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Saved Kingdoms games. The bank and block codec are not linked. Sight-grid
# and command-line save calls go through hooks until that module can be called.
add_library(oa-kingdoms-data-persist src/persist.cpp src/save-01.cpp)
add_library(oa::kingdoms::data::persist ALIAS oa-kingdoms-data-persist)
target_include_directories(oa-kingdoms-data-persist PUBLIC include)
target_link_libraries(oa-kingdoms-data-persist
  PUBLIC
    oa::kingdoms::core::game
  PRIVATE
    oa-options)
target_compile_features(oa-kingdoms-data-persist PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-persist-test tests/save-01_test.cpp)
  target_link_libraries(oa-kingdoms-data-persist-test
    PRIVATE
      oa-kingdoms-data-persist
      oa::formats::sqsh
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-data-persist COMMAND oa-kingdoms-data-persist-test)

  # Reads the suite's kingdoms-saves resource. The corpus variable is set so
  # the name stays a Kingdoms test; the files are not recordings.
  add_executable(oa-kingdoms-data-persist-saves-test tests/saves_test.cpp)
  target_link_libraries(oa-kingdoms-data-persist-saves-test
    PRIVATE
      oa-kingdoms-data-persist
      oa::formats::sqsh
      oa-test-game-data
      oa-test-support
      oa-options)
  oa_add_kingdoms_corpus_test(
    kingdoms-data-persist-saves-data oa-kingdoms-data-persist-saves-test)
endif()
