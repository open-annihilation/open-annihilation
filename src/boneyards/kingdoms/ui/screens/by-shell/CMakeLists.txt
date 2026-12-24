# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The page Register opens and its code show. One value makes the address, the
# caption and the picture, so they cannot differ.
set(OA_KINGDOMS_REGISTRATION_URL "https://register.coreprime.net" CACHE STRING
  "Registration address TA: Kingdoms' War Room opens and draws as a QR code")
set(oa_by_shell_generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(oa_by_shell_code "${oa_by_shell_generated}/registration_code.hpp")
# Rewritten only when the address changes, so that the code is drawn again.
file(CONFIGURE OUTPUT "${oa_by_shell_generated}/address.txt" @ONLY
  CONTENT "@OA_KINGDOMS_REGISTRATION_URL@\n")
set(oa_by_shell_code_tool "${PROJECT_SOURCE_DIR}/tools/boneyards/build_coreprime_ccx.py")
add_custom_command(OUTPUT "${oa_by_shell_code}"
  COMMAND ${Python3_EXECUTABLE} "${oa_by_shell_code_tool}"
    --registration-url "${OA_KINGDOMS_REGISTRATION_URL}" --kingdoms-code "${oa_by_shell_code}"
  DEPENDS "${oa_by_shell_code_tool}" "${PROJECT_SOURCE_DIR}/tools/boneyards/qr.py"
    "${oa_by_shell_generated}/address.txt"
  VERBATIM)

# The registration consoles' panels, built into the program as text.
set(oa_by_shell_panels)
foreach(oa_by_shell_panel IN ITEMS "oa_by_register|web_console"
    "oa_by_register_deck|deck_console" "byregisterconsole|form_console")
  string(REPLACE "|" ";" oa_by_shell_panel "${oa_by_shell_panel}")
  list(GET oa_by_shell_panel 0 oa_by_shell_file)
  list(GET oa_by_shell_panel 1 oa_by_shell_function)
  set(oa_by_shell_input "${CMAKE_CURRENT_SOURCE_DIR}/gui/${oa_by_shell_file}.gui")
  set(oa_by_shell_output "${oa_by_shell_generated}/${oa_by_shell_function}.cpp")
  add_custom_command(OUTPUT "${oa_by_shell_output}"
    COMMAND ${CMAKE_COMMAND} "-DINPUT=${oa_by_shell_input}" "-DOUTPUT=${oa_by_shell_output}"
      "-DFUNCTION=${oa_by_shell_function}"
      "-DNAMESPACE=oa::boneyards::kingdoms_ui_screens_by_shell::panels"
      "-DHEADER=${CMAKE_CURRENT_SOURCE_DIR}/src/panels.hpp"
      -P "${PROJECT_SOURCE_DIR}/cmake/OaEmbedText.cmake"
    DEPENDS "${oa_by_shell_input}" "${PROJECT_SOURCE_DIR}/cmake/OaEmbedText.cmake"
    VERBATIM)
  list(APPEND oa_by_shell_panels "${oa_by_shell_output}")
endforeach()

# The War Room's update, login and registration consoles: one dialogue of the
# game's multiplayer screens over the shared login, update-pass and
# registration models. The shared panel parts read the console's controls and
# paint its progress bar.
add_library(oa-boneyards-kingdoms-ui-screens-by-shell src/by_shell.cpp
  "${oa_by_shell_code}" ${oa_by_shell_panels})
add_library(oa::boneyards::kingdoms_ui_screens_by_shell ALIAS oa-boneyards-kingdoms-ui-screens-by-shell)
target_include_directories(oa-boneyards-kingdoms-ui-screens-by-shell PUBLIC include
  PRIVATE "${oa_by_shell_generated}")
target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-shell
  PUBLIC oa-boneyards-screens oa-kingdoms-ui-screens-multiplayer-dialogue
  PRIVATE oa-formats-gui oa-formats-hpi oa-kingdoms-ui-gui oa-options)
target_compile_features(oa-boneyards-kingdoms-ui-screens-by-shell PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-boneyards-kingdoms-ui-screens-by-shell-test tests/shell_test.cpp)
  target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-shell-test
    PRIVATE oa-boneyards-kingdoms-ui-screens-by-shell oa-boneyards-kingdoms-ui-screens-by-war-stage
      oa-boneyards-client oa-kingdoms-app oa-kingdoms-ui-gui oa-kingdoms-ui-language
      oa-kingdoms-present-palette
      oa-platform-shims oa-test-support oa-test-game-data oa-options)
  if(OA_BUILD_PLATFORM)
    # A static link reads in order: the fixture, the game library it uses, the
    # renderer host that library reaches, and the host's pattern.
    target_link_libraries(oa-boneyards-kingdoms-ui-screens-by-shell-test PRIVATE
      oa-kingdoms-app-multiplayer-fixture oa-kingdoms-app oa-app-shell-render-host
      oa-app-render-pattern)
  endif()
  oa_copy_text_fonts(oa-boneyards-kingdoms-ui-screens-by-shell-test
    "$<TARGET_FILE_DIR:oa-boneyards-kingdoms-ui-screens-by-shell-test>")
  add_test(NAME boneyards-kingdoms-ui-screens-by-shell
    COMMAND oa-boneyards-kingdoms-ui-screens-by-shell-test)
  add_test(NAME kingdoms-ui-screens-by-shell-data
    COMMAND oa-boneyards-kingdoms-ui-screens-by-shell-test --data)
  set_tests_properties(boneyards-kingdoms-ui-screens-by-shell
    kingdoms-ui-screens-by-shell-data PROPERTIES TIMEOUT 60)
  oa_kingdoms_game_data_tests(kingdoms-ui-screens-by-shell-data)
endif()
