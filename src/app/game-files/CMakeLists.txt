# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The module's headers with no link to its libraries, for those that name
# their types and call nothing.
add_library(oa-app-game-files-includes INTERFACE)
add_library(oa::app::game_files_includes ALIAS oa-app-game-files-includes)
target_include_directories(oa-app-game-files-includes INTERFACE include)
target_link_libraries(oa-app-game-files-includes INTERFACE oa-app-mod-profile oa-app-shell-includes
  oa-base-sha256 oa-data-content-bundles oa-platform-game-installs oa-platform-preferences oa-platform-shims)

# The folder a game plays from: --game-dir, the remembered folder, a folder
# found where Steam, Heroic or Lutris put it, or the folder dialog's choice,
# the installation checks, the installer of the Total Annihilation demo
# (1997) recognised and its archive unpacked, and the Library's summary of a
# mod folder.
add_library(oa-app-game-files-folder src/game_directory.cpp src/demo_installer.cpp src/mod_summary.cpp)
add_library(oa::app::game_files_folder ALIAS oa-app-game-files-folder)
target_link_libraries(oa-app-game-files-folder PUBLIC oa-app-game-files-includes
  PRIVATE oa-formats-hpi oa-formats-oamod oa-formats-pe oa-formats-zip oa-formats-installshield
  oa-formats-png oa-ui-engine-settings oa-options)

# Bringing the player's game files into the game's own storage, with no SDL:
# the files copied and left out, the name check, the plan, the space it
# needs, the listing and the copy on worker threads, the state file, the
# commit and recovery, and the additions and removals of the management
# state (game_files_import.hpp, docs/game-files.md). The managed copy of a
# base game and its expansions, and the source reader an installer
# implements, are content_copy.hpp.
add_library(oa-app-game-files src/game_files_import.cpp src/game_files_scan.cpp src/game_files_run.cpp
  src/game_files_state.cpp src/content_copy.cpp src/copy_steps.cpp src/windows_installer.cpp
  src/disk_image_source.cpp src/macos_installer.cpp)
add_library(oa::app::game_files ALIAS oa-app-game-files)
target_link_libraries(oa-app-game-files PUBLIC oa-app-game-files-folder oa-base-threads
  PRIVATE oa-formats-zip oa-formats-inno-setup oa-formats-udif oa-formats-hfsplus oa-formats-xar
  oa-formats-cpio oa-formats-hpi oa-data-languages oa-app-shell-user-folder oa-app-package-install
  oa-options)

# Deciding which Kingdoms folder to play, the screen it opens and its native
# check use the same game files and model as the app, without a window.
add_library(oa-app-game-files-kingdoms src/kingdoms_start.cpp src/kingdoms_screen.cpp src/kingdoms_check.cpp)
add_library(oa::app::game_files_kingdoms ALIAS oa-app-game-files-kingdoms)
target_link_libraries(oa-app-game-files-kingdoms PUBLIC oa-app-game-files oa-ui-game-files
  oa-app-shell-user-folder oa-app-shell-game PRIVATE oa-data-languages oa-options)

if(BUILD_TESTING)
  add_executable(oa-app-kingdoms-disk-image-test tests/kingdoms_disk_image_test.cpp)
  target_link_libraries(oa-app-kingdoms-disk-image-test PRIVATE oa-app-game-files-kingdoms oa-formats-hpi
    oa-base-sha256 oa-formats-json oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-disk-image COMMAND oa-app-kingdoms-disk-image-test)
  oa_add_kingdoms_game_data_test(kingdoms-game-files-disk-image-data oa-app-kingdoms-disk-image-test
    --data)
  set_tests_properties(kingdoms-game-files-disk-image-data PROPERTIES TIMEOUT 1800)

  add_executable(oa-app-kingdoms-installer-test tests/kingdoms_installer_test.cpp)
  target_link_libraries(oa-app-kingdoms-installer-test PRIVATE oa-app-game-files-kingdoms oa-formats-hpi
    oa-base-sha256 oa-formats-pe-test-image ZLIB::ZLIB oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-installer COMMAND oa-app-kingdoms-installer-test)
  oa_add_kingdoms_game_data_test(kingdoms-game-files-installer-data oa-app-kingdoms-installer-test
    --data)
  set_tests_properties(kingdoms-game-files-installer-data PROPERTIES TIMEOUT 1800)

  add_executable(oa-app-kingdoms-start-test tests/kingdoms_start_test.cpp)
  target_link_libraries(oa-app-kingdoms-start-test PRIVATE oa-app-game-files-kingdoms oa-test-support
    oa-ui-game-switch oa-options)
  add_test(NAME kingdoms-game-files-start COMMAND oa-app-kingdoms-start-test)

  add_executable(oa-app-kingdoms-profile-test tests/kingdoms_profile_test.cpp)
  target_link_libraries(oa-app-kingdoms-profile-test PRIVATE oa-app-mod-profile oa-test-support
    oa-options)
  add_test(NAME kingdoms-game-files-profile COMMAND oa-app-kingdoms-profile-test)

  add_executable(oa-app-kingdoms-demo-test tests/kingdoms_demo_test.cpp)
  target_link_libraries(oa-app-kingdoms-demo-test PRIVATE oa-app-game-files-kingdoms oa-formats-zip
    oa-base-bytes oa-formats-pe-test-image oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-demo COMMAND oa-app-kingdoms-demo-test)

  add_executable(oa-app-kingdoms-screen-test tests/kingdoms_screen_test.cpp)
  target_link_libraries(oa-app-kingdoms-screen-test PRIVATE oa-app-game-files-kingdoms oa-test-support
    oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-screen COMMAND oa-app-kingdoms-screen-test)

  add_executable(oa-app-kingdoms-check-test tests/kingdoms_check_test.cpp)
  target_link_libraries(oa-app-kingdoms-check-test PRIVATE oa-app-game-files-kingdoms oa-test-support
    oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-check COMMAND oa-app-kingdoms-check-test)

  add_executable(oa-app-game-files-kingdoms-test tests/game_files_kingdoms_test.cpp)
  target_link_libraries(oa-app-game-files-kingdoms-test PRIVATE oa-app-game-files oa-formats-hpi
    oa-app-package-install oa-base-sha256 oa-platform-game-installs oa-kingdoms-ui-frontend-players
    oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-import COMMAND oa-app-game-files-kingdoms-test)
  oa_add_kingdoms_game_data_test(kingdoms-game-files-import-data oa-app-game-files-kingdoms-test
    --data)
  set_tests_properties(kingdoms-game-files-import-data PROPERTIES TIMEOUT 1800)

  oa_add_module_test(game-directory tests/game_directory_test.cpp
    PRIVATE oa-app-game-files-folder oa-ui-engine-settings oa-formats-hpi oa-platform-preferences
      oa-platform-shims oa-test-game-data oa-options)
  # Mod folders' summaries over scratch folders: a profile's name, version and
  # description, a folder without a profile or with a damaged one, and
  # badges of each colour type, scaled down, damaged or too large.
  oa_add_module_test(app-mod-summary tests/mod_summary_test.cpp
    PRIVATE oa-app-game-files-folder oa-app-mod-profile oa-formats-png oa-test-support oa-options)
  # A copy of a 0.7 home folder, written as that release wrote it. The
  # engine's own lookups find the preferences, the saved games and the
  # imported files, and the copy is left unchanged.
  oa_add_module_test(app-installed-release tests/installed_release_test.cpp
    PRIVATE oa-app-game-files oa-app-shell-user-folder oa-platform-game-installs oa-platform-shims
      oa-test-support oa-options)
  # The composed mount of the chosen bundles, in the game's own order, matches
  # a scan of one folder that holds the same files. Battle Tactics off keeps
  # totala4.hpi inside the first ten plain archives. Music and movies are
  # found in the bundle folders without regard to case.
  oa_add_module_test(app-content-mount tests/content_mount_test.cpp
    PRIVATE oa-app-game-files-folder oa-app-game-files oa-ui-engine-settings oa-formats-hpi
      oa-formats-tdf oa-base-sha256 oa-audio oa-test-support oa-options)
  target_compile_definitions(oa-app-content-mount-test PRIVATE
    OA_STOCK_FILES_FIXTURE="${PROJECT_SOURCE_DIR}/tests/data/stock-files")
  # A profile names installation archives: a file resolves from the mod's
  # archive, then the named archive, then the base archive, the same for a
  # mod folder and a copied install. A missing named archive makes the
  # folder unusable.
  oa_add_module_test(app-installation-archives tests/installation_archives_test.cpp
    PRIVATE oa-app-game-files-folder oa-formats-hpi oa-test-support oa-options)
  # The installation OA_GAME_DIR names passes the folder dialog's check.
  oa_add_game_data_test(game-directory-install oa-game-directory-test --install)
  # The demo's installer recognised and its archive unpacked, over a
  # synthetic installer; with --data, over the one OA_DEMO_INSTALLER names.
  oa_add_module_test(demo-installer tests/demo_installer_test.cpp
    PRIVATE oa-app-game-files oa-app-game-files-folder oa-base-sha256 oa-formats-hpi
      oa-formats-pe-test-image oa-test-game-data oa-options)
  add_test(NAME demo-installer-data COMMAND oa-demo-installer-test --data)
  set_tests_properties(demo-installer-data PROPERTIES TIMEOUT 300)
  oa_demo_installer_tests(demo-installer-data)
  # The import core over synthetic folders: the leave-out table, the name
  # check, the plan and its space, the copy, stopping and resuming, the
  # commit, recovery, adopting and the additions and removals; with --data,
  # a subset of OA_GAME_DIR and the demo route over OA_DEMO_INSTALLER.
  oa_add_module_test(app-game-files-import tests/game_files_import_test.cpp
    PRIVATE oa-app-game-files oa-test-support oa-test-game-data oa-options)
  oa_add_game_data_test(app-game-files-import-data oa-app-game-files-import-test --data)
  set_tests_properties(app-game-files-import-data PROPERTIES TIMEOUT 300)
  oa_demo_installer_tests(app-game-files-import-data)
  # The managed copy of a fixture install: an interrupted copy resumed, the
  # source left unchanged, and the content-copy check. A base game left
  # incomplete is not taken as copied.
  oa_add_module_test(app-content-copy tests/content_copy_test.cpp
    PRIVATE oa-app-game-files oa-platform-shims oa-test-support oa-options)
  set_tests_properties(app-content-copy PROPERTIES TIMEOUT 60)
  # The disk image for older Macs: a fixture image opens without being the
  # known installer, the game folder is chosen over a decoy, and a file streams.
  oa_add_module_test(app-disk-image tests/disk_image_test.cpp
    PRIVATE oa-app-game-files oa-platform-shims oa-test-support oa-base-sha256 oa-options)
  target_compile_definitions(oa-app-disk-image-test PRIVATE
    OA_UDIF_FIXTURE="${PROJECT_SOURCE_DIR}/src/formats/udif/tests/data/fixture.dmg")
  # The macOS installer reader: a small package copied in one pass, and the
  # check that reports its files.
  oa_add_module_test(app-macos-installer tests/macos_installer_test.cpp
    PRIVATE oa-app-game-files oa-platform-shims ZLIB::ZLIB oa-test-support oa-options)
  set_tests_properties(app-macos-installer PROPERTIES TIMEOUT 60)
endif()
