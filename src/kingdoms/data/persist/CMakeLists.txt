# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms supplies the layout and the sight grid to the shared saved-game bank.
oa_add_module_library(oa-kingdoms-data-persist src/persist.cpp src/sight_grid.cpp src/match_sections.cpp
  PUBLIC oa::data::save_bank oa::kingdoms::core::game oa::kingdoms::core::combat
    oa::kingdoms::core::unit oa::kingdoms::core::ui oa::base::bytes oa::base::layout
  PRIVATE oa-options oa-base-text)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-persist tests/sight_grid_test.cpp
    PRIVATE oa-kingdoms-data-persist oa::formats::sqsh oa-test-support oa-options)
  oa_add_module_test(kingdoms-data-persist-sections tests/match_sections_test.cpp
    PRIVATE
      oa-kingdoms-data-persist
      oa::kingdoms::sim::movement
      oa::kingdoms::sim::orders
      oa::kingdoms::sim::ai
      oa-test-support
      oa-options)

  # Reads the suite's kingdoms-saves resource. The corpus variable is set so
  # the name stays a Kingdoms test; the files are not recordings.
  oa_add_module_test(kingdoms-data-persist-saves-data tests/saves_test.cpp
    PRIVATE
      oa-kingdoms-data-persist
      oa::formats::sqsh
      oa-test-game-data
      oa-test-support
      oa-options)
  oa_kingdoms_corpus_tests(kingdoms-data-persist-saves-data)
endif()
