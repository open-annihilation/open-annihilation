# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms multiplayer screens: command-line host names.
oa_add_module_library(oa-kingdoms-ui-multiplayer src/multiplayer.cpp
  PUBLIC oa-kingdoms-core-game oa-kingdoms-netgame-lobby
  PRIVATE oa::formats::tdf oa-base-bytes oa::kingdoms::data::languages)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-ui-multiplayer tests/multiplayer_test.cpp
    PRIVATE oa-kingdoms-ui-multiplayer oa-test-support)
endif()
