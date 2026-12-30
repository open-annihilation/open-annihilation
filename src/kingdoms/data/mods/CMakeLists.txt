# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Kingdoms lists the profiles a player placed in the Mods folder.
oa_add_module_library(oa-kingdoms-data-mods src/mods.cpp src/archive_mount.cpp
  PRIVATE oa-options oa-data-mod-profile oa-formats-hpi oa-platform-shims)

if(BUILD_TESTING)
  oa_add_module_test(kingdoms-data-mods tests/profiles_test.cpp
    PRIVATE oa-kingdoms-data-mods oa-data-mod-profile oa-app-mod-profile oa-formats-hpi
      oa-kingdoms-ui-settings oa-ui-settings oa-platform-preferences oa-platform-shims
      oa-test-support oa-options)

  if(IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}" AND TARGET oa-game AND TARGET oa-tool)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
      oa_add_kingdoms_native_check(native-kingdoms-mod-archives ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_native_mod_archives.py"
        $<TARGET_FILE:oa-tool> $<TARGET_FILE:oa-game>)
      set_tests_properties(native-kingdoms-mod-archives PROPERTIES TIMEOUT 1800)
    endif()
  endif()
endif()
