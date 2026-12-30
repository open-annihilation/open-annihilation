# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The live settings of a Kingdoms network game.
oa_add_module_library(oa-kingdoms-netgame-launch src/launch.cpp
  PUBLIC oa::kingdoms::ui::frontend
  PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-netgame-launch tests/launch_test.cpp
    PRIVATE oa-kingdoms-netgame-launch oa-test-support oa-options)
endif()
