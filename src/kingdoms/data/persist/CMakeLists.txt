# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Saved Kingdoms games. The engine's bank and block codec live in a module of
# the other game's tier today and have to move before this module can use
# them. This library names the description every Kingdoms save carries.
add_library(oa-kingdoms-data-persist src/persist.cpp src/save-01.cpp)
add_library(oa::kingdoms::data::persist ALIAS oa-kingdoms-data-persist)
target_include_directories(oa-kingdoms-data-persist PUBLIC include)
target_link_libraries(oa-kingdoms-data-persist PRIVATE oa-options)
target_compile_features(oa-kingdoms-data-persist PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-persist-test tests/save-01_test.cpp)
  target_link_libraries(oa-kingdoms-data-persist-test
    PRIVATE
      oa-kingdoms-data-persist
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
