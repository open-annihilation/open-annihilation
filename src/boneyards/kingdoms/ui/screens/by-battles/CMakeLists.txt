# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# War Room battles: the battles window and its dialogues, and Kingdoms' rules
# for the shared battle list and host panel. The multiplayer screens show the
# dialogues through WarRoomDialogue, so only that header's target is linked here.
add_library(oa-boneyards-kingdoms-ui-screens-by-battles
  src/battle_dialogues.cpp
  src/battle_views.cpp)
add_library(oa::boneyards::kingdoms_ui_screens_by_battles ALIAS oa-boneyards-kingdoms-ui-screens-by-battles)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-battles PUBLIC include)
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-battles
  PUBLIC oa-boneyards-screens oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-boneyards-kingdoms-ui-screens-by-profile oa-kingdoms-ui-gui
    oa-kingdoms-ui-screens-campaign oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-battles PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-battles-test tests/battles_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-battles-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-battles oa-boneyards-kingdoms-ui-screens-by-profile
      oa-test-support oa-options)
  target_compile_definitions(oa-boneyards-kingdoms-ui-screens-by-battles-test PRIVATE
    "OA_FONTS_DIR=\"${OA_FONTS_DIR}\"")
  add_test(NAME boneyards-kingdoms-ui-screens-by-battles COMMAND oa-boneyards-kingdoms-ui-screens-by-battles-test)
endif()
