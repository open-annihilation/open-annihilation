# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Palette selection and interface pictures.
add_library(oa-kingdoms-present-palette src/palette.cpp)
add_library(oa::kingdoms::present::palette ALIAS oa-kingdoms-present-palette)
target_include_directories(oa-kingdoms-present-palette PUBLIC include)
target_link_libraries(
  oa-kingdoms-present-palette PUBLIC oa-kingdoms-present-surface oa-formats-palette-sets
)
target_link_libraries(
  oa-kingdoms-present-palette PRIVATE oa-options
)
target_compile_features(oa-kingdoms-present-palette PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-present-palette-test tests/blend.cpp)
  target_link_libraries(
    oa-kingdoms-present-palette-test PRIVATE oa-kingdoms-present-palette oa-kingdoms-present-core
            oa-test-support oa-options
  )
  add_test(NAME kingdoms-present-palette COMMAND oa-kingdoms-present-palette-test)

  add_executable(oa-kingdoms-present-palette-install tests/install.cpp)
  target_link_libraries(
    oa-kingdoms-present-palette-install
    PRIVATE oa-kingdoms-present-palette oa-kingdoms-present-core
            oa-formats-hpi oa-base-sha256 oa-test-game-data oa-test-support
            oa-options
  )
  add_test(NAME kingdoms-present-palette-data COMMAND oa-kingdoms-present-palette-install)
  oa_kingdoms_game_data_tests(kingdoms-present-palette-data)
  set_tests_properties(kingdoms-present-palette-data PROPERTIES TIMEOUT 300)
endif()
