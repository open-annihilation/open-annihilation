# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Photo mode for every game (README.md): the state of a visit, the panel's
# screen on the OA layer, the sizes and posters it chooses among, the look it
# paints, and the file a photo becomes. The game hosts it. It uses the OA
# layer and the system's clipboard, so it is built where the window is.
if(OA_BUILD_PLATFORM)
  add_library(oa-app-photo
    src/photo_clipboard.cpp
    src/photo_painting.cpp
    src/photo_saving.cpp
    src/photo_screen.cpp
    src/photo_sizing.cpp
    src/photo_writer.cpp)
  add_library(oa::app::photo ALIAS oa-app-photo)
  target_include_directories(oa-app-photo PUBLIC include)
  target_compile_features(oa-app-photo PUBLIC cxx_std_20)
  target_link_libraries(oa-app-photo
    PUBLIC oa-present-photo oa-ui-kit oa-ui-oa-layer oa-ui-photo-panel
    PRIVATE oa-app-shell-battle-camera oa-base-sha256 oa-data-languages oa-formats-png
      oa-options oa-platform-shims oa-platform-text-font oa-ui-replay-viewer SDL3::SDL3)

  if(BUILD_TESTING)
    # A saved photo offered to the clipboard, through a hook that stands in
    # for it.
    add_executable(oa-app-photo-clipboard-test tests/photo_clipboard_test.cpp)
    target_link_libraries(oa-app-photo-clipboard-test PRIVATE oa-app-photo oa-formats-png
      SDL3::SDL3 oa-test-support oa-options)
    add_test(NAME app-photo-clipboard COMMAND oa-app-photo-clipboard-test)
  endif()
endif()
