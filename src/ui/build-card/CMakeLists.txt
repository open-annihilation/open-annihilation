# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The card of the build picture under the pointer: its lines and its place.
# Each game gives the facts and draws the card in its own font and colours.
oa_add_module_library(oa-ui-build-card src/build_card.cpp)
target_link_libraries(oa-ui-build-card PUBLIC oa-ui-display-layout)

if(BUILD_TESTING)
  oa_add_module_test(ui-build-card tests/build_card_test.cpp
    PRIVATE oa-ui-build-card oa-test-support)
endif()
