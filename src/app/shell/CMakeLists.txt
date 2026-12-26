# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The app shell: the window and renderer host, frame pacing, an XRGB frame
# or the card, input devices, preferences, the player's folder, video
# capture and the window icons. Callers include oa/app/shell and link
# oa-app-shell or the part library they use. The mod-package installer
# and the automation endpoint stay the shared modules the game already links.

# Include directory for the shell headers. A part library publishes the
# same directory; this target is for a caller that only needs a declaration.
add_library(oa-app-shell-includes INTERFACE)
add_library(oa::app::shell_includes ALIAS oa-app-shell-includes)
target_include_directories(oa-app-shell-includes INTERFACE include)

# The player's own folder: where it is, the folders it holds, a folder for
# each mod, the one-time moves into those folders and the main menu's
# notices. Showing a folder in the system's file manager is
# oa-app-shell-folder-open, so this library links no SDL.
add_library(oa-app-shell-user-folder src/user_folder.cpp)
add_library(oa::app::shell_user_folder ALIAS oa-app-shell-user-folder)
target_include_directories(oa-app-shell-user-folder PUBLIC include)
target_compile_features(oa-app-shell-user-folder PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-user-folder PUBLIC oa-platform-preferences oa-ui-engine-settings
  PRIVATE oa-options)

# Opening a web address for an extension of either game: the scheme rules,
# and the opener the running game installs. It links no SDL.
add_library(oa-app-shell-web-address src/web_address.cpp)
add_library(oa::app::shell_web_address ALIAS oa-app-shell-web-address)
target_include_directories(oa-app-shell-web-address PUBLIC include)
target_compile_features(oa-app-shell-web-address PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-web-address PRIVATE oa-platform-shims oa-options)

# The renderer records: what the engine has seen of each render driver on
# this machine, and the sentinel of the stage a start has reached. Their
# text and rules are pure; renderer state keeps them in their two files
# beside the preferences file.
add_library(oa-app-shell-renderer-records src/renderer_records.cpp)
add_library(oa::app::shell_renderer_records ALIAS oa-app-shell-renderer-records)
target_include_directories(oa-app-shell-renderer-records PUBLIC include)
target_compile_features(oa-app-shell-renderer-records PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-renderer-records PRIVATE oa-options)

add_library(oa-app-shell-renderer-state src/renderer_state.cpp)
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
# of the accelerated tier; the renderers' selection; the picture of a
# renderer the settings dialog draws; and the log of the first turned frame.
add_library(oa-app-shell-render-policy src/render_policy.cpp src/memory_guard.cpp
  src/renderer_registry.cpp src/renderer_picture.cpp src/turned_frame_log.cpp)
add_library(oa::app::shell_render_policy ALIAS oa-app-shell-render-policy)
target_include_directories(oa-app-shell-render-policy PUBLIC include)
target_compile_features(oa-app-shell-render-policy PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-render-policy PUBLIC oa-platform-shims oa-present-renderer
  oa-ui-engine-settings PRIVATE oa-options)

# What the settings dialog says of the renderer: Hardware acceleration's
# status and locks and Vertical sync's lock.
add_library(oa-app-shell-acceleration src/acceleration_status.cpp)
add_library(oa::app::shell_acceleration ALIAS oa-app-shell-acceleration)
target_include_directories(oa-app-shell-acceleration PUBLIC include)
target_compile_features(oa-app-shell-acceleration PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-acceleration PUBLIC oa-ui-engine-settings
  oa-app-shell-render-policy PRIVATE oa-options)

# Frame pacing over the application loop's clock, the camera scroll a
# frame's real time asks for, and the performance statistics' panel.
add_library(oa-app-shell-frame src/frame_pacing.cpp src/frame_stats_panel.cpp)
add_library(oa::app::shell_frame ALIAS oa-app-shell-frame)
target_include_directories(oa-app-shell-frame PUBLIC include)
target_compile_features(oa-app-shell-frame PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-frame PUBLIC oa-base-game-loop oa-ui-display-layout
  PRIVATE oa-options)
# The panel names this build's version.
set_property(SOURCE src/frame_stats_panel.cpp APPEND
  PROPERTY COMPILE_DEFINITIONS "OA_ENGINE_VERSION=\"${PROJECT_VERSION}\""
  "OA_ENGINE_VERSION_LABEL=\"${OA_VERSION_LABEL}\"")

# The panel's text in the interface's own small type, for a game that writes
# the panel in no font of its own.
add_library(oa-app-shell-frame-stats-text src/frame_stats_text.cpp)
add_library(oa::app::shell_frame_stats_text ALIAS oa-app-shell-frame-stats-text)
target_include_directories(oa-app-shell-frame-stats-text PUBLIC include)
target_compile_features(oa-app-shell-frame-stats-text PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-frame-stats-text PUBLIC oa-app-shell-frame
  oa-platform-text-font PRIVATE oa-ui-kit oa-options)

# The battle camera every game shares (docs/development/battle-camera.md),
# and its parts: the pointer's roles, a middle-click pan's states and its
# speed curve, how far the view zooms out and goes past the map's edges, and
# which way the mouse's camera gestures go.
add_library(oa-app-shell-battle-camera src/battle_camera.cpp src/battle_camera_roles.cpp
  src/middle_pan.cpp src/camera_view.cpp src/camera_inversion.cpp)
add_library(oa::app::shell_battle_camera ALIAS oa-app-shell-battle-camera)
target_include_directories(oa-app-shell-battle-camera PUBLIC include)
target_compile_features(oa-app-shell-battle-camera PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-battle-camera PUBLIC oa-ui-engine-settings oa-ui-key-bindings
  oa-present-live-camera PRIVATE oa-base-game-math oa-base-geometry oa-options)

# The match connects the open saved-game bank to live script machines.
add_library(oa-app-shell-script-save src/script_save.cpp)
add_library(oa::app::shell_script_save ALIAS oa-app-shell-script-save)
target_include_directories(oa-app-shell-script-save PUBLIC include)
target_compile_features(oa-app-shell-script-save PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-script-save PRIVATE oa-data-save-bank oa-sim-script-vm
  oa-formats-cob oa-options)

# Language packs read from their folders, with the faces and the warm-up text
# of the packs shown. Both games read their packs here.
add_library(oa-app-shell-language-packs STATIC src/language_packs.cpp)
add_library(oa::app::shell_language_packs ALIAS oa-app-shell-language-packs)
target_include_directories(oa-app-shell-language-packs PUBLIC include)
target_compile_features(oa-app-shell-language-packs PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-language-packs PUBLIC oa-data-languages oa-platform-text-font
  PRIVATE oa-formats-oamod oa-formats-tdf oa-platform-shims oa-options)

# One game in the process: the hooks a game fills, the session that starts
# it, drives its frames and shuts it down, and the table of the games the
# build can start (src/app/games writes the table).
add_library(oa-app-shell-game src/game_session.cpp src/game_starts.cpp)
add_library(oa::app::shell_game ALIAS oa-app-shell-game)
target_include_directories(oa-app-shell-game PUBLIC include)
target_compile_features(oa-app-shell-game PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-game PUBLIC oa-app-mod-profile oa-data-limits
  oa-present-live-camera PRIVATE oa-options)

# The kit's tone set for the game the shell is showing. No game is the
# neutral set drawn before a game is chosen.
add_library(oa-app-shell-tone src/tone_for_game.cpp)
add_library(oa::app::shell_tone ALIAS oa-app-shell-tone)
target_include_directories(oa-app-shell-tone PUBLIC include)
target_compile_features(oa-app-shell-tone PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-tone PUBLIC oa-ui-kit PRIVATE oa-options)

# Choose a game, in the neutral tones, and the start a choice asks for. The
# pictures of the two main menus (res/game-picker) are embedded as the icons
# above are.
set(oa_picker_menu_sources)
foreach(menu IN ITEMS totala kingdoms)
  set(oa_menu_jpeg "${PROJECT_SOURCE_DIR}/res/game-picker/${menu}-main-menu.jpg")
  set(oa_menu_source "${CMAKE_CURRENT_BINARY_DIR}/generated/${menu}_menu_jpeg.cpp")
  add_custom_command(OUTPUT "${oa_menu_source}"
    COMMAND ${CMAKE_COMMAND} "-DINPUT=${oa_menu_jpeg}" "-DOUTPUT=${oa_menu_source}"
      -DFUNCTION=${menu}_menu_jpeg -DHEADER=oa/app/shell/game_picker.hpp
      -P "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
    DEPENDS "${oa_menu_jpeg}" "${PROJECT_SOURCE_DIR}/cmake/OaEmbedWindowIcon.cmake"
    COMMENT "Embedding the ${menu} main menu's picture"
    VERBATIM)
  list(APPEND oa_picker_menu_sources "${oa_menu_source}")
endforeach()
set_source_files_properties(${oa_picker_menu_sources} PROPERTIES GENERATED TRUE)
add_library(oa-app-shell-picker src/game_picker.cpp ${oa_picker_menu_sources})
add_library(oa::app::shell_picker ALIAS oa-app-shell-picker)
target_include_directories(oa-app-shell-picker PUBLIC include)
target_compile_features(oa-app-shell-picker PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-picker PUBLIC oa-ui-game-picker oa-app-game-switch
  PRIVATE oa-app-shell-window-icon oa-formats-jpeg oa-platform-game-installs
    oa-platform-preferences oa-platform-shims oa-options)

# The installed graphics packs Settings lists a switch for, and the packs the
# player has turned off, which the picture's binding leaves out. Both games
# list and set them here. It links no SDL.
add_library(oa-app-shell-graphics-packs src/graphics_packs.cpp)
add_library(oa::app::shell_graphics_packs ALIAS oa-app-shell-graphics-packs)
target_include_directories(oa-app-shell-graphics-packs PUBLIC include)
target_compile_features(oa-app-shell-graphics-packs PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-graphics-packs PUBLIC oa-ui-engine-settings
  PRIVATE oa-app-package-install oa-present-materials oa-options)

# The graphics packs a battle's picture is drawn with: the player's Graphics
# folder, the standalone shaders and the packs a mod carries, read once and
# bound before a frame's models are found. Both games link it. It is no part
# of oa-app-shell, which a caller without the card's world links too.
add_library(oa-app-shell-picture-replacements src/live_picture_replacements.cpp
  src/enhancement_budgets.cpp)
add_library(oa::app::shell_picture_replacements ALIAS oa-app-shell-picture-replacements)
target_include_directories(oa-app-shell-picture-replacements PUBLIC include)
target_compile_features(oa-app-shell-picture-replacements PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-picture-replacements
  PUBLIC oa-ui-engine-settings
  PRIVATE oa-app-shell-render-policy oa-app-shell-graphics-packs oa-app-package-install
          oa-platform-preferences oa-platform-shims oa-present-gpu-world oa-present-materials
          oa-present-renderer oa-options)

# The settings store as the running game reaches it: the settings in effect,
# the game's own options and the Screen size both games share, through what
# the shell bound for this game (settings_store.hpp). It links no SDL, so a
# build without the platform layer links it too.
add_library(oa-app-shell-settings-store src/settings_store.cpp)
add_library(oa::app::shell_settings_store ALIAS oa-app-shell-settings-store)
target_include_directories(oa-app-shell-settings-store PUBLIC include)
target_compile_features(oa-app-shell-settings-store PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-settings-store PUBLIC oa-ui-settings oa-ui-engine-settings
  oa-ui-game-switch oa-ui-kit PRIVATE oa-options)

set(oa_app_shell_parts oa-app-shell-includes oa-app-shell-user-folder oa-app-shell-renderer-records
  oa-app-shell-renderer-state oa-app-shell-window-icon oa-app-shell-render-policy
  oa-app-shell-acceleration oa-app-shell-frame oa-app-shell-battle-camera oa-app-shell-game
  oa-app-shell-tone oa-app-shell-picker oa-app-shell-graphics-packs oa-app-shell-settings-store)

# A game's frames converted into the window's pixels: from the format the
# game draws in (palette indices, 1-5-5-5 samples, 32-bit words or RGB bytes)
# into XRGB8888 or RGB565 rows, through the display gamma's table, in bands
# on the drawing threads. Built with or without the platform layer.
add_library(oa-app-shell-frame-conversion src/xrgb_conversion.cpp)
add_library(oa::app::shell_frame_conversion ALIAS oa-app-shell-frame-conversion)
target_include_directories(oa-app-shell-frame-conversion PUBLIC include)
target_compile_features(oa-app-shell-frame-conversion PUBLIC cxx_std_20)
target_link_libraries(oa-app-shell-frame-conversion PUBLIC oa-platform-job-pool
  PRIVATE oa-present-output oa-options)

if(OA_BUILD_PLATFORM)
  # What the platform provides beyond SDL (haptics, the default game folder,
  # the window's opening and bringing game files in), and the touch and pen
  # hints the touch controls read input with.
  add_library(oa-app-shell-input src/platform_hooks.cpp src/input_hints.cpp src/game_files_hooks.cpp)
  add_library(oa::app::shell_input ALIAS oa-app-shell-input)
  target_include_directories(oa-app-shell-input PUBLIC include)
  target_compile_features(oa-app-shell-input PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-input PRIVATE SDL3::SDL3 oa-platform-shims oa-options)

  # The install of a package the player opened, from its question to what came
  # of it, which both games host. It is no part of oa-app-shell, whose callers
  # do not all bring oa-app-content.
  add_library(oa-app-shell-package-session src/package_session.cpp)
  add_library(oa::app::shell_package_session ALIAS oa-app-shell-package-session)
  target_include_directories(oa-app-shell-package-session PUBLIC include)
  target_compile_features(oa-app-shell-package-session PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-package-session
    PUBLIC oa-app-package-install oa-app-shell-user-folder oa-ui-engine-settings
    PRIVATE oa-app-content oa-app-mod-profile oa-app-shell-input oa-base-threads
      oa-platform-shims SDL3::SDL3 oa-options)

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

  # A run's web links: the player's browser through SDL, or a record of the
  # requests in a run nobody watches.
  add_library(oa-app-shell-web-link src/web_link.cpp)
  add_library(oa::app::shell_web_link ALIAS oa-app-shell-web-link)
  target_include_directories(oa-app-shell-web-link PUBLIC include)
  target_compile_features(oa-app-shell-web-link PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-web-link PUBLIC oa-app-shell-web-address
    PRIVATE SDL3::SDL3 oa-options)

  # The developer's video capture (--capture-video): presented frames and
  # the mix SDL plays, encoded by the ffmpeg program.
  add_library(oa-app-shell-capture src/video_capture.cpp)
  add_library(oa::app::shell_capture ALIAS oa-app-shell-capture)
  target_include_directories(oa-app-shell-capture PUBLIC include)
  target_compile_features(oa-app-shell-capture PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-capture PUBLIC SDL3::SDL3 PRIVATE oa-options)
  target_compile_definitions(oa-app-shell-capture PRIVATE
    "OA_PROCESS_SPAWNING=$<BOOL:${OA_PROCESS_SPAWNING}>")

  # The game's renderer: made by walking SDL's render drivers, described and
  # logged, its first frame's tier decided after the start-up function test;
  # window-size textures and the accelerated tier's drawing on the card,
  # with the frames' conversion for the textures
  # (oa-app-shell-frame-conversion); and what the window tells the
  # performance statistics. The known pattern's processor picture
  # is oa-app-render-pattern, which a caller links itself.
  add_library(oa-app-shell-render-host src/render_host.cpp src/graphics_report.cpp
    src/scaled_world.cpp src/window_stats.cpp)
  add_library(oa::app::shell_render_host ALIAS oa-app-shell-render-host)
  target_include_directories(oa-app-shell-render-host PUBLIC include)
  target_compile_features(oa-app-shell-render-host PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-render-host PUBLIC oa-app-shell-render-policy
    oa-app-shell-renderer-state oa-platform-render-probe oa-ui-engine-settings
    oa-app-shell-acceleration oa-platform-job-pool oa-app-shell-frame-conversion
    oa-app-shell-frame
    PRIVATE oa-platform-shims oa-base-float-precision SDL3::SDL3 oa-options)

  # The battlefield the card draws, shown as the engine's classic picture.
  add_library(oa-app-shell-card-picture src/card_picture.cpp)
  add_library(oa::app::shell_card_picture ALIAS oa-app-shell-card-picture)
  target_include_directories(oa-app-shell-card-picture PUBLIC include)
  target_compile_features(oa-app-shell-card-picture PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-card-picture PUBLIC oa-app-card-executor
    oa-ui-engine-settings SDL3::SDL3 PRIVATE oa-app-shell-render-policy oa-present-renderer oa-options)

  # The window's size in points and its drawing surface in pixels, and a
  # canvas point and a text field placed in the window.
  add_library(oa-app-shell-window-surface src/window_surface.cpp src/canvas_placement.cpp
    src/text_input_area.cpp)
  add_library(oa::app::shell_window_surface ALIAS oa-app-shell-window-surface)
  target_include_directories(oa-app-shell-window-surface PUBLIC include)
  target_compile_features(oa-app-shell-window-surface PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-window-surface PUBLIC SDL3::SDL3
    PRIVATE oa-present-output oa-options)

  # The game's window between full screen and a window, the place it is
  # remembered at, and the Screen size: how the window opens, a size applied
  # to it at once, and the size the game shows at.
  add_library(oa-app-shell-screen src/screen_mode.cpp src/screen_size.cpp src/full_screen.cpp
    src/window_place.cpp src/frame_policy.cpp)
  add_library(oa::app::shell_screen ALIAS oa-app-shell-screen)
  target_include_directories(oa-app-shell-screen PUBLIC include)
  target_compile_features(oa-app-shell-screen PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-screen PUBLIC oa-platform-display-modes-sdl
    oa-ui-engine-settings SDL3::SDL3
    PRIVATE oa-platform-preferences oa-platform-shims oa-options)
  target_compile_definitions(oa-app-shell-screen PRIVATE
    "OA_TOUCH_FIRST=$<BOOL:${OA_TOUCH_FIRST}>")

  # The one SDL window both games open, poll, present and close.
  add_library(oa-app-shell-game-window src/game_window.cpp src/kept_window.cpp
    src/window_errors.cpp)
  add_library(oa::app::shell_game_window ALIAS oa-app-shell-game-window)
  target_include_directories(oa-app-shell-game-window PUBLIC include)
  target_compile_features(oa-app-shell-game-window PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-game-window PUBLIC oa-app-automation-input oa-ui-key-bindings
    oa-app-shell-screen oa-app-shell-render-host oa-app-shell-window-surface oa-ui-kit
    oa-platform-screen-reader SDL3::SDL3
    PRIVATE oa-app-shell-window-icon oa-options)

  # The two records the OA layer reaches everything outside itself through
  # (game_surface.hpp, engine_services.hpp), with the shell's parts the layer
  # draws with: the window's surface, the tiled textures and the icons. The
  # known pattern's picture, oa-app-render-pattern, is the program's to link.
  # The pickers' feeds (picker_feeds.hpp) and the engine's download queue
  # bring oa-app-content and the two pickers' models.
  add_library(oa-app-shell-game-surface INTERFACE)
  add_library(oa::app::shell_game_surface ALIAS oa-app-shell-game-surface)
  target_include_directories(oa-app-shell-game-surface INTERFACE include)
  target_compile_features(oa-app-shell-game-surface INTERFACE cxx_std_20)
  target_link_libraries(oa-app-shell-game-surface INTERFACE oa-app-shell-window-surface
    oa-app-shell-render-host oa-app-shell-render-policy oa-app-shell-window-icon
    oa-app-shell-user-folder oa-data-mod-profile oa-ui-display-layout oa-ui-engine-settings
    oa-ui-key-bindings oa-ui-key-editor oa-ui-kit oa-ui-library oa-ui-screen-registry
    oa-platform-text-font SDL3::SDL3
    oa-app-content oa-ui-mutator-picker oa-ui-brain-picker oa-data-brain-library)

  # A game's cursor as the system pointer: one SDL cursor for each cursor
  # frame a game hands over, kept in the game's own cache.
  add_library(oa-app-shell-hardware-cursor src/hardware_cursor.cpp)
  add_library(oa::app::shell_hardware_cursor ALIAS oa-app-shell-hardware-cursor)
  target_include_directories(oa-app-shell-hardware-cursor PUBLIC include)
  target_compile_features(oa-app-shell-hardware-cursor PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-hardware-cursor PRIVATE SDL3::SDL3 oa-options)

  # The one step that puts a change of the settings in effect for whichever
  # game is running (settings_sink.hpp): the shared rows through the engine's
  # setters, then the game's own rows.
  add_library(oa-app-shell-settings-sink src/settings_sink.cpp)
  add_library(oa::app::shell_settings_sink ALIAS oa-app-shell-settings-sink)
  target_include_directories(oa-app-shell-settings-sink PUBLIC include)
  target_compile_features(oa-app-shell-settings-sink PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-settings-sink PUBLIC oa-app-shell-game-surface
    PRIVATE oa-options)

  # The servers of the Settings members of EngineServices for whichever game
  # is running (settings_services.hpp): the settings in effect, the open
  # dialog's session, OK, a change that applies at once, Cancel, and the
  # shared rows the program draws or stores, over what the program gives them.
  add_library(oa-app-shell-settings-services src/settings_services.cpp)
  add_library(oa::app::shell_settings_services ALIAS oa-app-shell-settings-services)
  target_include_directories(oa-app-shell-settings-services PUBLIC include)
  target_compile_features(oa-app-shell-settings-services PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-settings-services PUBLIC oa-app-shell-settings-sink
    oa-data-languages oa-platform-file-types oa-platform-preferences
    PRIVATE oa-platform-screen-reader oa-app-shell-window-icon oa-options)

  # The window members of EngineServices for whichever game is running
  # (window_services.hpp): the window, its renderer, the gamma, the pointer,
  # touch and the system's text input, over how the game's window stands.
  add_library(oa-app-shell-window-services src/window_services.cpp)
  add_library(oa::app::shell_window_services ALIAS oa-app-shell-window-services)
  target_include_directories(oa-app-shell-window-services PUBLIC include)
  target_compile_features(oa-app-shell-window-services PUBLIC cxx_std_20)
  target_link_libraries(oa-app-shell-window-services PUBLIC oa-app-shell-game-surface SDL3::SDL3
    PRIVATE oa-app-shell-game-window oa-app-shell-window-surface oa-app-shell-render-host oa-options)

  list(APPEND oa_app_shell_parts oa-app-shell-input oa-app-shell-folder-open oa-app-shell-web-link
    oa-app-shell-capture oa-app-shell-render-host oa-app-shell-card-picture oa-app-shell-window-surface oa-app-shell-screen
    oa-app-shell-game-window oa-app-shell-game-surface oa-app-shell-hardware-cursor
    oa-app-shell-settings-sink oa-app-shell-settings-services oa-app-shell-window-services)
endif()

add_library(oa-app-shell INTERFACE)
add_library(oa::app::shell ALIAS oa-app-shell)
target_link_libraries(oa-app-shell INTERFACE ${oa_app_shell_parts})

if(BUILD_TESTING)
  # The files a language pack answers for the game data's language folders,
  # a pack named for the other game, and the faces of the packs shown.
  add_executable(oa-app-language-packs-test tests/language_packs_test.cpp)
  target_link_libraries(oa-app-language-packs-test PRIVATE oa-app-shell-language-packs
    oa-test-support oa-options)
  add_test(NAME app-language-packs COMMAND oa-app-language-packs-test
    ${CMAKE_SOURCE_DIR}/src/data/languages/tests)

  add_executable(oa-app-window-icon-test tests/window_icon_test.cpp)
  target_link_libraries(oa-app-window-icon-test PRIVATE oa-app-shell-window-icon oa-app-headers
    oa-formats-png oa-options)
  add_test(NAME app-window-icon COMMAND oa-app-window-icon-test)

  # A screen size applied to the window at once, over made-up windows: how
  # full screen shows a size on each window system, the frame scaled to the
  # screen, and the steps for a window, a maximised window, full screen at a
  # mode of the size or on the desktop's mode, a mode the display refuses,
  # and Desktop. The steps link no SDL, so this test is built without it.
  add_executable(oa-app-screen-mode-test tests/screen_mode_test.cpp src/screen_mode.cpp)
  target_link_libraries(oa-app-screen-mode-test PRIVATE oa-app-shell-includes
    oa-platform-display-modes oa-test-support oa-options)
  add_test(NAME app-screen-mode COMMAND oa-app-screen-mode-test)

  # The player's own folder in scratch folders: where it is, each mod's
  # folders, a folder mod's without a profile and an Image Output Directory
  # the player chose, the saved games moved once and nothing overwritten,
  # renames and copies refused, the records of the moves and the notice
  # they give; and what keeps a mod's games from starting, and the warning
  # that says so.
  add_executable(oa-app-user-folder-test tests/user_folder_test.cpp)
  target_link_libraries(oa-app-user-folder-test PRIVATE oa-app-shell-user-folder oa-app-headers
    oa-app-mod-profile oa-test-support oa-options)
  add_test(NAME app-user-folder COMMAND oa-app-user-folder-test)

  # The graphics packs Settings lists, in scratch folders: none, one for
  # the game in play with its name and version, one for the other game, one
  # that cannot be read and two folders of one id; and the packs turned off,
  # kept in order with each id once.
  add_executable(oa-app-graphics-packs-test tests/graphics_packs_test.cpp)
  target_link_libraries(oa-app-graphics-packs-test PRIVATE oa-app-shell-graphics-packs
    oa-platform-preferences oa-test-support oa-options)
  add_test(NAME app-graphics-packs COMMAND oa-app-graphics-packs-test)

  # The renderer records by table: the text of every key and value, values
  # that cannot be read, strikes that become records and what clears them,
  # and the native-density key a run writes or erases as it ends.
  add_executable(oa-app-renderer-records-test tests/renderer_records_test.cpp)
  target_link_libraries(oa-app-renderer-records-test PRIVATE oa-app-shell-renderer-records oa-app-headers
    oa-test-support oa-options)
  add_test(NAME app-renderer-records COMMAND oa-app-renderer-records-test)

  # The renderer records' two files in scratch folders: missing, garbled
  # and read-only ones, writes made only on a change, the trial and the
  # sentinel.
  add_executable(oa-app-renderer-state-test tests/renderer_state_test.cpp)
  target_link_libraries(oa-app-renderer-state-test PRIVATE oa-app-shell-renderer-state oa-app-headers
    oa-platform-preferences oa-test-support oa-options)
  add_test(NAME app-renderer-state COMMAND oa-app-renderer-state-test)

  # The settings dialog's word on the renderer: Hardware acceleration's
  # status for the machine's memory against the 2 GiB threshold, the
  # setting, the flags, the environment's driver, a shared game or a replay
  # and the renderer, looked at or not, lacking a feature or failed in the
  # run, and in use at a budget; its lock; what the graphics card does at
  # each rung; and Vertical sync's lock on SDL's software renderer and on a
  # renderer whose device it resets.
  add_executable(oa-app-acceleration-status-test tests/acceleration_status_test.cpp)
  target_link_libraries(oa-app-acceleration-status-test PRIVATE oa-app-shell-acceleration
    oa-app-headers oa-test-support oa-options)
  add_test(NAME app-acceleration-status COMMAND oa-app-acceleration-status-test)

  # The memory guard by table: its thresholds, its once-a-second samples,
  # committed memory, free memory held low for 3 s, the memory pressure and
  # hard page faults standing in for it, and the check before a new buffer.
  add_executable(oa-app-memory-guard-test tests/memory_guard_test.cpp)
  target_link_libraries(oa-app-memory-guard-test PRIVATE oa-app-shell-render-policy oa-app-headers
    oa-test-support oa-options)
  add_test(NAME app-memory-guard COMMAND oa-app-memory-guard-test)

  # The application loop's pacing over a fake clock: frames evenly spaced
  # at the rate asked for, 30 ticks a second at any frame rate, the fraction
  # of a tick each frame shows, the cap just below the display's rate while
  # Vertical sync is in effect, the camera's scroll for a frame's real time,
  # and the +stats overlay's figures, frame history, grades and table.
  add_executable(oa-app-frame-pacing-test tests/frame_pacing_test.cpp)
  target_link_libraries(oa-app-frame-pacing-test PRIVATE oa-app-shell-frame oa-app-headers
    oa-base-game-loop oa-ui-hud oa-options)
  add_test(NAME app-frame-pacing COMMAND oa-app-frame-pacing-test)

  # The statistics panel as every game shares it: its place in the
  # battlefield's top right corner under the rows a game keeps there, what
  # its drawing asks of a game's painter, a game's figures counted once a
  # second, and the row of a game that counts its models' textures.
  add_executable(oa-app-shell-frame-stats-panel-test tests/frame_stats_panel_test.cpp)
  target_link_libraries(oa-app-shell-frame-stats-panel-test PRIVATE oa-app-shell-frame
    oa-test-support oa-options)
  add_test(NAME app-shell-frame-stats-panel COMMAND oa-app-shell-frame-stats-panel-test)

  # The panel's text in the interface's small type: where a capital stands in
  # its row, and the ink within the width the panel is laid out with.
  add_executable(oa-app-shell-frame-stats-text-test tests/frame_stats_text_test.cpp)
  target_link_libraries(oa-app-shell-frame-stats-text-test PRIVATE oa-app-shell-frame-stats-text
    oa-test-support oa-options)
  oa_copy_text_fonts(oa-app-shell-frame-stats-text-test
    "$<TARGET_FILE_DIR:oa-app-shell-frame-stats-text-test>")
  add_test(NAME app-shell-frame-stats-text COMMAND oa-app-shell-frame-stats-text-test)

  # A middle click's pan: its states, the dead zone and the top speed, and
  # the setting off leaving a press alone.
  add_executable(oa-app-middle-pan-test tests/middle_pan_test.cpp)
  target_link_libraries(oa-app-middle-pan-test PRIVATE oa-app-shell-battle-camera oa-options)
  add_test(NAME app-middle-pan COMMAND oa-app-middle-pan-test)

  # What the battle camera remembers, the members a game's adapter must
  # supply, and what it does where a game leaves one out.
  add_executable(oa-app-shell-battle-camera-test tests/battle_camera_test.cpp)
  target_link_libraries(oa-app-shell-battle-camera-test PRIVATE oa-app-shell-battle-camera
    oa-test-support oa-options)
  add_test(NAME app-battle-camera COMMAND oa-app-shell-battle-camera-test)

  # The render policy's decisions by table: the tier over every input, the
  # driver walk and its framebuffer hint, strikes and records, their values
  # written and read back, the sentinel and the trial through a run, present
  # stalls, the starting rung and the step-down fed synthetic frames, the
  # window's density, the chrome's filter at the display's scale, the HUD
  # strips' filter in each tier and the processor's for the interface's
  # pictures, the prescale budget and the tile grids; and acting on
  # the tier as the game does: a player's run through the setting, a shared
  # game and a failed function test, beside the runs that stay standard.
  add_executable(oa-app-render-policy-test tests/render_policy_test.cpp)
  target_link_libraries(oa-app-render-policy-test PRIVATE oa-app-shell-render-policy oa-app-headers
    oa-test-support oa-options)
  add_test(NAME app-render-policy COMMAND oa-app-render-policy-test)

  # The renderers' selection (renderer_registry.hpp): each renderer's needs
  # against what the tier and the turned view offer, the fallback chains,
  # the renderer chosen for each one asked, and what keeps Full 3D's turned
  # view off the graphics card.
  add_executable(oa-app-renderer-registry-test tests/renderer_registry_test.cpp)
  target_link_libraries(oa-app-renderer-registry-test PRIVATE oa-app-shell-render-policy oa-app-headers
    oa-test-support oa-options)
  add_test(NAME app-renderer-registry COMMAND oa-app-renderer-registry-test)

  # The log has the run's first turned frame once, before and after it.
  add_executable(oa-app-turned-frame-log-test tests/turned_frame_log_test.cpp)
  target_link_libraries(oa-app-turned-frame-log-test PRIVATE oa-app-shell-render-policy
    oa-test-support oa-options)
  add_test(NAME app-turned-frame-log COMMAND oa-app-turned-frame-log-test)

  # The picture bind reads the player's Graphics folder and a mod's own packs
  # once, and binds the models alone for the renderers the processor draws.
  add_executable(oa-app-live-picture-replacements-test tests/live_picture_replacements_test.cpp)
  target_link_libraries(oa-app-live-picture-replacements-test PRIVATE
    oa-app-shell-picture-replacements oa-app-shell-graphics-packs oa-app-shell-render-policy
    oa-present-gpu-world oa-present-renderer oa-test-support oa-options)
  target_compile_definitions(oa-app-live-picture-replacements-test PRIVATE
    "OA_GRAPHICS_PACK_EXAMPLES=\"${PROJECT_SOURCE_DIR}/src/formats/graphics-pack/examples/example-units\"")
  add_test(NAME app-live-picture-replacements COMMAND oa-app-live-picture-replacements-test)
  set_tests_properties(app-live-picture-replacements PROPERTIES TIMEOUT 30)

  if(OA_BUILD_PLATFORM)
    add_executable(oa-app-video-capture-test tests/video_capture_test.cpp)
    target_link_libraries(oa-app-video-capture-test PRIVATE oa-app-shell-capture oa-app-headers
      oa-options)
    add_test(NAME app-video-capture COMMAND oa-app-video-capture-test)
    # The same capture made by the installed ffmpeg and played back; skipped
    # where there is none, and in a build that starts no other programs.
    if(OA_PROCESS_SPAWNING)
      add_test(NAME app-video-capture-encoder COMMAND oa-app-video-capture-test --encoder)
      set_tests_properties(app-video-capture-encoder PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    endif()

    # An extension opens an http or https address through a stub opener, and
    # every other scheme is refused. Availability follows the machine. The
    # address goes to the opener the running game installed, nowhere without
    # one, and a run nobody watches keeps and logs it.
    add_executable(oa-app-web-address-test tests/web_address_test.cpp)
    target_link_libraries(oa-app-web-address-test PRIVATE oa-app-shell-web-link SDL3::SDL3
      oa-platform-shims oa-test-support oa-options)
    add_test(NAME app-web-address COMMAND oa-app-web-address-test)

    # The walk of the render drivers through stand-in hooks: SDL's order,
    # one driver at a time, every refusal logged, the first driver that
    # starts kept, recorded drivers skipped but never software, the
    # framebuffer hint before software, a hint not taken logged, a second
    # walk when nothing could present, and SDL's own call alone under
    # SDL_RENDER_DRIVER. Then on the dummy video driver: the walk ends on
    # the renderer SDL's own choice makes, with the hint set; a named
    # driver that does not exist ends the start with one attempt and no
    # hint; software named is made with no hint; the start-up function test
    # passes on SDL's software renderer; the start's tier, logged with its
    # reason, accelerated only with --hardware-acceleration and
    # --force-capable from 2 GiB; and a rebuild drops the tier. The renderer
    # records in scratch folders: the trial before the function test, the
    # sentinel, a lost device recorded, a clean end, and a profile that
    # cannot be written. app-render-host-env names the missing driver
    # through the environment variable itself.
    add_executable(oa-app-render-host-test tests/render_host_test.cpp)
    target_link_libraries(oa-app-render-host-test PRIVATE oa::app::shell_render_host oa-app-render-pattern
      SDL3::SDL3 oa-platform-preferences oa-test-support oa-options)
    add_test(NAME app-render-host COMMAND oa-app-render-host-test)
    set_tests_properties(app-render-host PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
      ENVIRONMENT_MODIFICATION "SDL_RENDER_DRIVER=unset:;SDL_FRAMEBUFFER_ACCELERATION=unset:")
    add_test(NAME app-render-host-env COMMAND oa-app-render-host-test --case named-missing)
    set_tests_properties(app-render-host-env PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=missing"
      ENVIRONMENT_MODIFICATION "SDL_FRAMEBUFFER_ACCELERATION=unset:")

    # The window's flags, at native density among them, and the edge
    # scroll's depth there; Alt+Enter: the key, the mode it asks for while
    # the window is still switching, and a window of SDL's dummy video
    # driver switched and back;
    # the pointer held on the window in full screen with the focus and let go
    # in a window or without the focus, held from the start by a window
    # opened in full screen whose first events were dropped; the game's
    # cursor only over a window with the pointer and the focus; and a pointer
    # past the edge of a full-screen window below a MacBook's camera housing
    # touching that edge for the edge scroll; a window that leaves full screen
    # brought back onto its display, at a size asked for, a window asked for
    # a size kept on its display, and the line --trace-input writes of the
    # window's place on its display and the pointer's.
    add_executable(oa-app-full-screen-test tests/full_screen_test.cpp)
    target_link_libraries(oa-app-full-screen-test PRIVATE oa-app-shell-screen oa-app-headers
      oa-ui-hud SDL3::SDL3 oa-options)
    add_test(NAME app-full-screen COMMAND oa-app-full-screen-test)
    set_tests_properties(app-full-screen PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")

    # How the game's window opens, the stored size, place and --resolution
    # each named or not; a first start's place saved, or held until the
    # player changes it, by the clock and by a size chosen at once; and the
    # size the game shows at, on windows of SDL's dummy video driver.
    add_executable(oa-app-window-start-test tests/window_start_test.cpp)
    target_link_libraries(oa-app-window-start-test PRIVATE oa-app-shell-screen
      oa-platform-preferences oa-test-support SDL3::SDL3 oa-options)
    add_test(NAME app-window-start COMMAND oa-app-window-start-test)
    set_tests_properties(app-window-start PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")

    # The frame policy over two games' traits: the battle's frame for the
    # sizes a window shows, for --resolution, a phone and a resized window;
    # the ranges --resolution is held to; and the window's start from the
    # stored size, the remembered place and --resolution, on windows of
    # SDL's dummy video driver.
    add_executable(oa-app-frame-policy-test tests/frame_policy_test.cpp)
    target_link_libraries(oa-app-frame-policy-test PRIVATE oa-app-shell-screen
      oa-platform-preferences oa-test-support SDL3::SDL3 oa-options)
    add_test(NAME app-frame-policy COMMAND oa-app-frame-policy-test)
    set_tests_properties(app-frame-policy PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")

    # One key, one text, left, middle, right, one wheel, one finger and one pad
    # through SDL_PushEvent and poll; a fractional wheel; a touch-mouse event;
    # both points from place_points; one key and one click the same through
    # input_from_script and through poll. Dummy video and audio, as app-full-screen.
    add_executable(oa-app-game-window-test tests/game_window_test.cpp)
    target_link_libraries(oa-app-game-window-test PRIVATE oa-app-shell-game-window
      oa-test-support SDL3::SDL3 oa-options)
    if(CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED)
      target_link_libraries(oa-app-game-window-test PRIVATE
        "$<LINK_GROUP:RESCAN,oa-app-shell-render-host,oa-app-render-pattern>")
    else()
      target_link_libraries(oa-app-game-window-test PRIVATE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,oa-app-shell-render-host,oa-app-render-pattern>")
    endif()
    add_test(NAME app-game-window COMMAND oa-app-game-window-test)
    set_tests_properties(app-game-window PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")

    # The window kept from the setup to a game: the same one opens again, with
    # the picture of the wait on it. Dummy video, as app-game-window.
    add_executable(oa-app-kept-window-test tests/kept_window_test.cpp)
    target_link_libraries(oa-app-kept-window-test PRIVATE oa-app-shell-game-window
      oa-test-support SDL3::SDL3 oa-options)
    if(CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED)
      target_link_libraries(oa-app-kept-window-test PRIVATE
        "$<LINK_GROUP:RESCAN,oa-app-shell-render-host,oa-app-render-pattern>")
    else()
      target_link_libraries(oa-app-kept-window-test PRIVATE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,oa-app-shell-render-host,oa-app-render-pattern>")
    endif()
    add_test(NAME app-kept-window COMMAND oa-app-kept-window-test)
    set_tests_properties(app-kept-window PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")

    # An X11 error about a window that is gone, given to the handler and, where
    # there is a display, from the server; without the X library it is skipped.
    add_executable(oa-app-window-errors-test tests/window_errors_test.cpp)
    target_include_directories(oa-app-window-errors-test PRIVATE src)
    target_link_libraries(oa-app-window-errors-test PRIVATE oa-app-shell-game-window
      oa-test-support SDL3::SDL3 oa-options)
    if(CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED)
      target_link_libraries(oa-app-window-errors-test PRIVATE
        "$<LINK_GROUP:RESCAN,oa-app-shell-render-host,oa-app-render-pattern>")
    else()
      target_link_libraries(oa-app-window-errors-test PRIVATE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,oa-app-shell-render-host,oa-app-render-pattern>")
    endif()
    add_test(NAME app-window-errors COMMAND oa-app-window-errors-test)
    set_tests_properties(app-window-errors PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    # The window members of EngineServices over a window and without one: the
    # renderer, the gamma, the pointer and a field's text input.
    add_executable(oa-app-window-services-test tests/window_services_test.cpp)
    target_link_libraries(oa-app-window-services-test PRIVATE oa-app-shell-window-services
      oa-app-shell-game-window oa-test-support SDL3::SDL3 oa-options)
    if(CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED)
      target_link_libraries(oa-app-window-services-test PRIVATE
        "$<LINK_GROUP:RESCAN,oa-app-shell-render-host,oa-app-render-pattern>")
    else()
      target_link_libraries(oa-app-window-services-test PRIVATE
        "$<LINK_LIBRARY:WHOLE_ARCHIVE,oa-app-shell-render-host,oa-app-render-pattern>")
    endif()
    add_test(NAME app-window-services COMMAND oa-app-window-services-test)
    set_tests_properties(app-window-services PROPERTIES TIMEOUT 60
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy;SDL_RENDER_DRIVER=software")

    # Window-size textures beyond the renderer's texture limit, as tiles with
    # gutters, on SDL's software renderer over a surface: tiles under a limit
    # of 1024 read back as one texture with no limit does, uploaded, updated,
    # blended and drawn in part, and rectangles updated over a picture as one
    # upload of the picture they make. Then the accelerated tier's drawing on
    # the card, on the same renderer: the battlefield's scene magnified and
    # the interface scaled, read back against that renderer's own LINEAR,
    # modelled on the processor, within 2 levels; NEAREST exact at
    # whole-number scales; PIXELART as NEAREST, as that renderer gives it;
    # scenes and prescale targets in tiles with their gutters, drawing as
    # one texture does; the overlay over a picture; no prescale target
    # made or drawn again needlessly; new textures read back cleared, and
    # the column and row past an upload's corner and past a prescale
    # target's enlarged source, one larger source drawn into it before,
    # hold the picture's edge; the menus' frame under each way of
    # Menu scaling, its rectangle whole, centred and where it is drawn, and
    # the pointer mapped onto it there; and the processor's sharp-bilinear
    # for the interface's pictures, giving a build picture enlarged 1.5
    # times the same share of the window for every column.
    add_executable(oa-app-scaled-world-test tests/scaled_world_test.cpp)
    target_link_libraries(oa-app-scaled-world-test PRIVATE oa-app-shell-render-host oa-app-render-pattern
      oa-app-headers oa-present-world-renderer SDL3::SDL3 oa-test-support oa-options)
    add_test(NAME app-scaled-world-software COMMAND oa-app-scaled-world-test)
    set_tests_properties(app-scaled-world-software PROPERTIES TIMEOUT 120
      ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy")

    # The settings' apply step over a made-up engine and game that record
    # what they are told: each shared row with the value chosen, a row that
    # did not move left alone while the rows that apply every time still
    # do, a frame rate the command line gave held and then let go, the rules
    # before the language, and the game told once, last, at a change and at
    # OK.
    add_executable(oa-app-settings-sink-test tests/settings_sink_test.cpp)
    target_link_libraries(oa-app-settings-sink-test PRIVATE oa-app-shell-settings-sink
      oa-test-support oa-options)
    add_test(NAME app-settings-sink COMMAND oa-app-settings-sink-test)

    # The settings' servers over a program made up in the test: a change
    # applies at once and is not stored, Cancel puts back, OK keeps and
    # stores, a failed save is reported, and each of the six shared rows the
    # servers own reaches the program's row.
    add_executable(oa-app-settings-services-test tests/settings_services_test.cpp)
    # The servers put back the renderer host's records, so the test links the
    # pattern the host checks a renderer with, as the program does.
    target_link_libraries(oa-app-settings-services-test PRIVATE oa-app-shell-settings-services
      oa-app-shell-render-host oa-app-render-pattern oa-test-support oa-options)
    add_test(NAME app-settings-services COMMAND oa-app-settings-services-test)

    if(TARGET SDL3::SDL3)
      # The frame's conversion into the window's 32-bit pixels: each pixel
      # packed through the gamma table, rows of any width, and the same bytes
      # on pools of 2, 3, 4 and 8 threads as on the calling thread alone.
      add_executable(oa-app-xrgb-conversion-test tests/xrgb_conversion_test.cpp)
      target_link_libraries(oa-app-xrgb-conversion-test PRIVATE oa-app-shell-frame-conversion
        oa-app-render-pattern oa-platform-job-pool SDL3::SDL3 oa-options)
      add_test(NAME app-xrgb-conversion COMMAND oa-app-xrgb-conversion-test)

      # The texture limit the render policy corrects from the probe's report,
      # the line the game logs once its renderer is made, naming the driver,
      # the adapter, the texture limit and the tier with what it does or why
      # the processor draws everything, what the render policy reads of a
      # renderer, and the adapter the +stats overlay names; SDL's software
      # renderer on the dummy video driver reported as the game reports it.
      add_executable(oa-app-graphics-report-test tests/graphics_report_test.cpp)
      target_link_libraries(oa-app-graphics-report-test PRIVATE oa-app-shell-render-host oa-app-render-pattern
        oa-platform-render-probe oa-app-shell-render-policy oa-ui-engine-settings SDL3::SDL3
        oa-test-support oa-options)
      add_test(NAME app-graphics-report COMMAND oa-app-graphics-report-test)
      set_tests_properties(app-graphics-report PROPERTIES TIMEOUT 60
        ENVIRONMENT "SDL_VIDEO_DRIVER=dummy;SDL_AUDIO_DRIVER=dummy"
        ENVIRONMENT_MODIFICATION "SDL_RENDER_DRIVER=unset:")

    endif()
  endif()
  # One session: a second start is refused until shutdown returns, a create that
  # does not start calls no shutdown, and a null produce does not end the run.
  add_executable(oa-app-shell-game-session-test tests/game_session_test.cpp)
  target_link_libraries(oa-app-shell-game-session-test PRIVATE oa-app-shell-game
    oa-test-support oa-options)
  add_test(NAME app-game-session COMMAND oa-app-shell-game-session-test)

  add_executable(oa-app-shell-game-starts-test tests/game_starts_test.cpp)
  target_link_libraries(oa-app-shell-game-starts-test PRIVATE oa-app-shell-game
    oa-test-support oa-options)
  add_test(NAME app-game-starts COMMAND oa-app-shell-game-starts-test)

  # The picker draws in the neutral set, starting each game selects its set,
  # a Total Annihilation start draws the accent it has drawn, and a touch HUD
  # colour changes when the set changes.
  add_executable(oa-app-tone-for-game-test tests/tone_for_game_test.cpp)
  # The touch HUD colour is a header of the app. Link that target so the test
  # reaches it, instead of naming src/totala/app/include.
  target_link_libraries(oa-app-tone-for-game-test PRIVATE oa-app-shell-tone oa-ui-kit
    oa-app-headers oa-test-support oa-options)
  add_test(NAME app-tone-for-game COMMAND oa-app-tone-for-game-test)

  # The picker opens in the neutral set, and each choice becomes a start.
  add_executable(oa-app-shell-picker-test tests/game_picker_test.cpp)
  target_link_libraries(oa-app-shell-picker-test PRIVATE oa-app-shell-picker oa-ui-kit
    oa-test-support oa-options)
  add_test(NAME app-game-picker COMMAND oa-app-shell-picker-test)
endif()
