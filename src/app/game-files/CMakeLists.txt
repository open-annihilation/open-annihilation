# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

if(BUILD_TESTING)
  add_executable(oa-app-kingdoms-disk-image-test tests/kingdoms_disk_image_test.cpp)
  target_link_libraries(oa-app-kingdoms-disk-image-test PRIVATE oa-app-kingdoms-files oa-formats-hpi
    oa-base-sha256 oa-formats-json oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-disk-image COMMAND oa-app-kingdoms-disk-image-test)
  oa_add_kingdoms_game_data_test(kingdoms-game-files-disk-image-data oa-app-kingdoms-disk-image-test
    --data)
  set_tests_properties(kingdoms-game-files-disk-image-data PROPERTIES TIMEOUT 1800)

  add_executable(oa-app-kingdoms-installer-test tests/kingdoms_installer_test.cpp)
  target_link_libraries(oa-app-kingdoms-installer-test PRIVATE oa-app-kingdoms-files oa-formats-hpi
    oa-base-sha256 oa-formats-pe-test-image ZLIB::ZLIB oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-installer COMMAND oa-app-kingdoms-installer-test)
  oa_add_kingdoms_game_data_test(kingdoms-game-files-installer-data oa-app-kingdoms-installer-test
    --data)
  set_tests_properties(kingdoms-game-files-installer-data PROPERTIES TIMEOUT 1800)

  add_executable(oa-app-kingdoms-start-test tests/kingdoms_start_test.cpp)
  target_link_libraries(oa-app-kingdoms-start-test PRIVATE oa-app-kingdoms-files oa-test-support
    oa-options oa-app-netgame-options oa-app-game-options)
  add_test(NAME kingdoms-game-files-start COMMAND oa-app-kingdoms-start-test)

  add_executable(oa-app-kingdoms-profile-test tests/kingdoms_profile_test.cpp)
  target_link_libraries(oa-app-kingdoms-profile-test PRIVATE oa-app-mod-profile oa-test-support
    oa-options)
  add_test(NAME kingdoms-game-files-profile COMMAND oa-app-kingdoms-profile-test)

  add_executable(oa-app-kingdoms-demo-test tests/kingdoms_demo_test.cpp)
  target_link_libraries(oa-app-kingdoms-demo-test PRIVATE oa-app-kingdoms-files oa-formats-zip
    oa-base-bytes oa-formats-pe-test-image oa-test-support oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-demo COMMAND oa-app-kingdoms-demo-test)

  add_executable(oa-app-kingdoms-screen-test tests/kingdoms_screen_test.cpp)
  target_link_libraries(oa-app-kingdoms-screen-test PRIVATE oa-app-kingdoms-files oa-test-support
    oa-test-game-data oa-options)
  add_test(NAME kingdoms-game-files-screen COMMAND oa-app-kingdoms-screen-test)

  add_executable(oa-app-kingdoms-check-test tests/kingdoms_check_test.cpp)
  target_link_libraries(oa-app-kingdoms-check-test PRIVATE oa-app-kingdoms-files oa-test-support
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
endif()
