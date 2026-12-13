# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms computer-player profiles.
add_library(oa-kingdoms-data-defs-ai src/ai.cpp)
add_library(oa::kingdoms::data::defs_ai ALIAS oa-kingdoms-data-defs-ai)
target_include_directories(oa-kingdoms-data-defs-ai PUBLIC include)
target_link_libraries(oa-kingdoms-data-defs-ai PUBLIC oa-options oa-data-profile-lines)
target_compile_features(oa-kingdoms-data-defs-ai PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-kingdoms-data-defs-ai-test tests/ai_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-ai-test PRIVATE
    oa-kingdoms-data-defs-ai oa-test-support oa-options)
  add_test(NAME kingdoms-data-defs-ai COMMAND oa-kingdoms-data-defs-ai-test)

  add_executable(oa-kingdoms-data-defs-ai-install-test tests/ai_install_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-ai-install-test PRIVATE
    oa-kingdoms-data-defs-ai oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(
    kingdoms-data-ai-profiles-data oa-kingdoms-data-defs-ai-install-test)
endif()
