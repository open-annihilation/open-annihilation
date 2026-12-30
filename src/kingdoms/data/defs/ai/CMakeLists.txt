# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms computer-player profiles.
oa_add_module_library(oa-kingdoms-data-defs-ai src/ai.cpp PUBLIC oa-options oa-data-profile-lines)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-defs-ai tests/ai_test.cpp
    PRIVATE oa-kingdoms-data-defs-ai oa-test-support oa-options)

  # Plain CMake, since tests/kingdoms names this program.
  add_executable(oa-kingdoms-data-defs-ai-install-test tests/ai_install_test.cpp)
  target_link_libraries(oa-kingdoms-data-defs-ai-install-test PRIVATE
    oa-kingdoms-data-defs-ai oa-formats-hpi oa-test-game-data oa-test-support oa-options)
  oa_add_kingdoms_game_data_test(
    kingdoms-data-ai-profiles-data oa-kingdoms-data-defs-ai-install-test)
endif()
