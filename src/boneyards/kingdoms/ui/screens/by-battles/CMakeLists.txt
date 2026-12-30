# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# War Room battles: the battles window and its dialogues, and Kingdoms' rules
# for the shared battle list and host panel. The multiplayer screens show the
# dialogues through WarRoomDialogue, so only that header's target is linked here.
oa_add_module_library(oa-boneyards-kingdoms-ui-screens-by-battles src/battle_dialogues.cpp
  src/battle_views.cpp
  PUBLIC oa-boneyards-screens oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-boneyards-kingdoms-ui-screens-by-profile oa-kingdoms-ui-gui
    oa-kingdoms-ui-screens-campaign oa-options)

if(BUILD_TESTING)
  oa_add_module_test(boneyards-kingdoms-ui-screens-by-battles tests/battles_test.cpp
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-battles oa-boneyards-kingdoms-ui-screens-by-profile
      oa-test-support oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-ui-screens-by-battles-test PRIVATE
    "OA_FONTS_DIR=\"${OA_FONTS_DIR}\"")
endif()
