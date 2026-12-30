# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms building sites. A click accepts or refuses the site under the
# pointer and plays the matching sound. No routine is declared.
oa_add_module_library(oa-kingdoms-sim-construction src/site_click.cpp PRIVATE oa-options)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-sim-construction tests/site_click_test.cpp
    PRIVATE oa-kingdoms-sim-construction oa::kingdoms::core::game oa-test-support oa-options)
endif()
