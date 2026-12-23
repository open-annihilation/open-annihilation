# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms supplies the layout and the sight grid to the shared saved-game bank.
add_library(oa-kingdoms-data-persist src/persist.cpp src/save-01.cpp src/save-02.cpp)
add_library(oa::kingdoms::data::persist ALIAS oa-kingdoms-data-persist)
target_include_directories(oa-kingdoms-data-persist PUBLIC include)
target_link_libraries(oa-kingdoms-data-persist
  PUBLIC
    oa::data::save_bank
    oa::kingdoms::core::game
    oa::kingdoms::core::combat
    oa::kingdoms::core::unit
    oa::kingdoms::core::ui
    oa::base::bytes
    oa::base::layout
  PRIVATE
    oa-options oa-base-text)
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

  add_executable(oa-kingdoms-data-persist-sections-test tests/save-02_test.cpp)
  target_link_libraries(oa-kingdoms-data-persist-sections-test
    PRIVATE
      oa-kingdoms-data-persist
      oa::kingdoms::sim::movement
      oa::kingdoms::sim::orders
      oa::kingdoms::sim::ai
      oa-test-support
      oa-options)
  add_test(NAME kingdoms-data-persist-sections COMMAND oa-kingdoms-data-persist-sections-test)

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
