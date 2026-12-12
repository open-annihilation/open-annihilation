# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The app shell: the window and renderer host, frame pacing, an XRGB frame
# or the card, input devices, preferences, the player's folder, video
# capture and the window icons. The declarations keep their old names
# through headers in src/app/include and the aliases below. The mod-package
# installer and the automation endpoint stay the shared modules the game
# already links.

# Include directory only, so a forwarder in src/app/include can name a
# header here without taking this module's libraries.
add_library(oa-app-shell-includes INTERFACE)
add_library(oa::app::shell_includes ALIAS oa-app-shell-includes)
target_include_directories(oa-app-shell-includes INTERFACE include)

# The player's own folder: where it is, the folders it holds, a folder for
# each mod, the one-time moves into those folders and the main menu's
# notices. Showing a folder in the system's file manager is
# oa-app-shell-folder-open, so this library links no SDL.
add_library(oa-app-shell-user-folder src/user_folder.cpp)
add_library(oa-app-user-folder ALIAS oa-app-shell-user-folder)
add_library(oa::app::user_folder ALIAS oa-app-shell-user-folder)
add_library(oa::app::shell_user_folder ALIAS oa-app-shell-user-folder)
target_include_directories(oa-app-shell-user-folder PUBLIC include)
target_compile_features(oa-app-shell-user-folder PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-user-folder PUBLIC oa-platform-preferences oa-ui-engine-settings
  PRIVATE oa-options)

# The renderer records: what the engine has seen of each render driver on
# this machine, and the sentinel of the stage a start has reached. Their
# text and rules are pure; renderer state keeps them in their two files
# beside the preferences file.
add_library(oa-app-shell-renderer-records src/renderer_records.cpp)
add_library(oa-app-renderer-records ALIAS oa-app-shell-renderer-records)
add_library(oa::app::renderer_records ALIAS oa-app-shell-renderer-records)
add_library(oa::app::shell_renderer_records ALIAS oa-app-shell-renderer-records)
target_include_directories(oa-app-shell-renderer-records PUBLIC include)
target_compile_features(oa-app-shell-renderer-records PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-renderer-records PRIVATE oa-options)

add_library(oa-app-shell-renderer-state src/renderer_state.cpp)
add_library(oa-app-renderer-state ALIAS oa-app-shell-renderer-state)
add_library(oa::app::renderer_state ALIAS oa-app-shell-renderer-state)
add_library(oa::app::shell_renderer_state ALIAS oa-app-shell-renderer-state)
target_include_directories(oa-app-shell-renderer-state PUBLIC include)
target_compile_features(oa-app-shell-renderer-state PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-renderer-state PUBLIC oa-app-shell-renderer-records
  PRIVATE oa-platform-preferences oa-options)

# The game's three icons (branding/, made by tools/make_icons.py), each
# embedded as a PNG file. The 256-pixel pictures: the app icon is the
# window icon, decoded when the window opens, and the badge of every OA
# dialog and notice but Settings and the Library. The settings icon, the
# plates over two gears, is what the Settings button, the in-game menu's
# OA button and the Settings dialog's header draw. The mods icon, the
# plates over drive bays, is what the Library button and the Library's
# header draw. The 512-pixel settings and mods pictures are what the main
# menu's buttons draw when the window shows them larger than 256 pixels.
# The commands live in this file so the library below is the target that
# generates the sources. A custom command in the parent list does not run
# for a target added here.
set(oa_window_icon_png "${PROJECT_SOURCE_DIR}/branding/open-annihilation-256.png")
set(oa_window_icon_source "${CMAKE_CURRENT_BINARY_DIR}/generated/window_icon_png.cpp")
add_custom_command(OUTPUT "${oa_window_icon_source}"
  COMMAND ${CMAKE_COMMAND} "-DINPUT=${oa_window_icon_png}" "-DOUTPUT=${oa_window_icon_source}"
    -P "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  DEPENDS "${oa_window_icon_png}" "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  COMMENT "Embedding the window icon"
  VERBATIM)
set(oa_settings_icon_png "${PROJECT_SOURCE_DIR}/branding/open-annihilation-settings-256.png")
set(oa_settings_icon_source "${CMAKE_CURRENT_BINARY_DIR}/generated/settings_icon_png.cpp")
add_custom_command(OUTPUT "${oa_settings_icon_source}"
  COMMAND ${CMAKE_COMMAND} "-DINPUT=${oa_settings_icon_png}" "-DOUTPUT=${oa_settings_icon_source}"
    -DFUNCTION=settings_icon_png
    -P "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  DEPENDS "${oa_settings_icon_png}" "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  COMMENT "Embedding the settings icon"
  VERBATIM)
set(oa_mods_icon_png "${PROJECT_SOURCE_DIR}/branding/open-annihilation-mods-256.png")
set(oa_mods_icon_source "${CMAKE_CURRENT_BINARY_DIR}/generated/mods_icon_png.cpp")
add_custom_command(OUTPUT "${oa_mods_icon_source}"
  COMMAND ${CMAKE_COMMAND} "-DINPUT=${oa_mods_icon_png}" "-DOUTPUT=${oa_mods_icon_source}"
    -DFUNCTION=mods_icon_png
    -P "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  DEPENDS "${oa_mods_icon_png}" "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  COMMENT "Embedding the mods icon"
  VERBATIM)
set(oa_settings_icon_512_png "${PROJECT_SOURCE_DIR}/branding/open-annihilation-settings-512.png")
set(oa_settings_icon_512_source "${CMAKE_CURRENT_BINARY_DIR}/generated/settings_icon_512_png.cpp")
add_custom_command(OUTPUT "${oa_settings_icon_512_source}"
  COMMAND ${CMAKE_COMMAND} "-DINPUT=${oa_settings_icon_512_png}" "-DOUTPUT=${oa_settings_icon_512_source}"
    -DFUNCTION=settings_icon_512_png
    -P "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  DEPENDS "${oa_settings_icon_512_png}" "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  COMMENT "Embedding the 512-pixel settings icon"
  VERBATIM)
set(oa_mods_icon_512_png "${PROJECT_SOURCE_DIR}/branding/open-annihilation-mods-512.png")
set(oa_mods_icon_512_source "${CMAKE_CURRENT_BINARY_DIR}/generated/mods_icon_512_png.cpp")
add_custom_command(OUTPUT "${oa_mods_icon_512_source}"
  COMMAND ${CMAKE_COMMAND} "-DINPUT=${oa_mods_icon_512_png}" "-DOUTPUT=${oa_mods_icon_512_source}"
    -DFUNCTION=mods_icon_512_png
    -P "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  DEPENDS "${oa_mods_icon_512_png}" "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
  COMMENT "Embedding the 512-pixel mods icon"
  VERBATIM)
add_library(oa-app-shell-window-icon src/window_icon.cpp "${oa_window_icon_source}"
  "${oa_settings_icon_source}" "${oa_mods_icon_source}" "${oa_settings_icon_512_source}"
  "${oa_mods_icon_512_source}")
add_library(oa-app-window-icon ALIAS oa-app-shell-window-icon)
add_library(oa::app::window_icon ALIAS oa-app-shell-window-icon)
add_library(oa::app::shell_window_icon ALIAS oa-app-shell-window-icon)
set_source_files_properties("${oa_window_icon_source}" "${oa_settings_icon_source}"
  "${oa_mods_icon_source}" "${oa_settings_icon_512_source}" "${oa_mods_icon_512_source}"
  PROPERTIES GENERATED TRUE)
target_include_directories(oa-app-shell-window-icon PUBLIC include)
target_compile_features(oa-app-shell-window-icon PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-window-icon PRIVATE oa-formats-png oa-options)

# The render policy: the walk of SDL's render drivers, the tier each frame
# is drawn in, the records, the step-down ladder, the chrome's filter and
# the tiles of a texture larger than the renderer allows; the memory guard
# of the accelerated tier; the renderers' selection; and the picture of a
# renderer the settings dialog draws.
add_library(oa-app-shell-render-policy src/render_policy.cpp src/memory_guard.cpp
  src/renderer_registry.cpp src/renderer_picture.cpp)
add_library(oa-app-render-policy ALIAS oa-app-shell-render-policy)
add_library(oa::app::render_policy ALIAS oa-app-shell-render-policy)
add_library(oa::app::shell_render_policy ALIAS oa-app-shell-render-policy)
target_include_directories(oa-app-shell-render-policy PUBLIC include)
target_compile_features(oa-app-shell-render-policy PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-render-policy PUBLIC oa-platform-shims oa-present-renderer
  oa-ui-engine-settings PRIVATE oa-options)

# What the settings dialog says of the renderer: Hardware acceleration's
# status and locks and Vertical sync's lock.
add_library(oa-app-shell-acceleration src/acceleration_status.cpp)
add_library(oa-app-acceleration-status ALIAS oa-app-shell-acceleration)
add_library(oa::app::acceleration_status ALIAS oa-app-shell-acceleration)
add_library(oa::app::shell_acceleration ALIAS oa-app-shell-acceleration)
target_include_directories(oa-app-shell-acceleration PUBLIC include)
target_compile_features(oa-app-shell-acceleration PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-acceleration PUBLIC oa-ui-engine-settings
  oa-app-shell-render-policy PRIVATE oa-options)

# Frame pacing over the application loop's clock, and the camera scroll a
# frame's real time asks for.
add_library(oa-app-shell-frame src/frame_pacing.cpp)
add_library(oa::app::shell_frame ALIAS oa-app-shell-frame)
target_include_directories(oa-app-shell-frame PUBLIC include)
target_compile_features(oa-app-shell-frame PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-frame PUBLIC oa-base-game-loop PRIVATE oa-options)

set(oa_app_shell_parts oa-app-shell-includes oa-app-shell-user-folder oa-app-shell-renderer-records
  oa-app-shell-renderer-state oa-app-shell-window-icon oa-app-shell-render-policy
  oa-app-shell-acceleration oa-app-shell-frame)

if(OA_BUILD_PLATFORM)
  # What the platform provides beyond SDL (haptics, the default game folder,
  # the window's opening and bringing game files in), and the touch and pen
  # hints the touch controls read input with.
  add_library(oa-app-shell-input src/platform_hooks.cpp src/input_hints.cpp src/game_files_hooks.cpp)
  add_library(oa-app-platform-hooks ALIAS oa-app-shell-input)
  add_library(oa::app::platform_hooks ALIAS oa-app-shell-input)
  add_library(oa::app::shell_input ALIAS oa-app-shell-input)
  target_include_directories(oa-app-shell-input PUBLIC include)
  target_compile_features(oa-app-shell-input PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-input PRIVATE SDL3::SDL3 oa-options)

  # Showing a folder in the system's file manager. Kept apart from the
  # user-folder library so SDL does not follow that library to the mod
  # installer.
  add_library(oa-app-shell-folder-open src/user_folder_open.cpp)
  add_library(oa::app::shell_folder_open ALIAS oa-app-shell-folder-open)
  target_include_directories(oa-app-shell-folder-open PUBLIC include)
  target_compile_features(oa-app-shell-folder-open PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-folder-open PRIVATE SDL3::SDL3 oa-app-shell-input
    oa-app-shell-user-folder oa-options)
  # A source property set in the root list does not reach a target added
  # here, so the flag is set on the library that starts the file manager.
  target_compile_definitions(oa-app-shell-folder-open PRIVATE
    "OA_PROCESS_SPAWNING=$<BOOL:${OA_PROCESS_SPAWNING}>")

  # The developer's video capture (--capture-video): presented frames and
  # the mix SDL plays, encoded by the ffmpeg program.
  add_library(oa-app-shell-capture src/video_capture.cpp)
  add_library(oa-app-video-capture ALIAS oa-app-shell-capture)
  add_library(oa::app::video_capture ALIAS oa-app-shell-capture)
  add_library(oa::app::shell_capture ALIAS oa-app-shell-capture)
  target_include_directories(oa-app-shell-capture PUBLIC include)
  target_compile_features(oa-app-shell-capture PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-capture PUBLIC SDL3::SDL3 PRIVATE oa-options)
  target_compile_definitions(oa-app-shell-capture PRIVATE
    "OA_PROCESS_SPAWNING=$<BOOL:${OA_PROCESS_SPAWNING}>")

  # The game's renderer: made by walking SDL's render drivers, described and
  # logged, its first frame's tier decided after the start-up function test;
  # window-size textures and the accelerated tier's drawing on the card,
  # with the frames' conversion for the textures. The known pattern's
  # processor picture is oa-app-render-pattern, which a caller links itself.
  add_library(oa-app-shell-render-host src/render_host.cpp src/graphics_report.cpp
    src/scaled_world.cpp src/xrgb_conversion.cpp)
  add_library(oa-app-render-host ALIAS oa-app-shell-render-host)
  add_library(oa::app::render_host ALIAS oa-app-shell-render-host)
  add_library(oa::app::shell_render_host ALIAS oa-app-shell-render-host)
  target_include_directories(oa-app-shell-render-host PUBLIC include)
  target_compile_features(oa-app-shell-render-host PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-render-host PUBLIC oa-app-shell-render-policy
    oa-app-shell-renderer-state oa-platform-render-probe oa-ui-engine-settings
    oa-app-shell-acceleration oa-platform-job-pool
    PRIVATE oa-platform-shims oa-base-float-precision SDL3::SDL3 oa-options)

  list(APPEND oa_app_shell_parts oa-app-shell-input oa-app-shell-folder-open oa-app-shell-capture
    oa-app-shell-render-host)
endif()

add_library(oa-app-shell INTERFACE)
add_library(oa::app::shell ALIAS oa-app-shell)
target_link_libraries(oa-app-shell INTERFACE ${oa_app_shell_parts})
