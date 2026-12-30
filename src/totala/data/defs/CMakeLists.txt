# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

cmake_minimum_required(VERSION 3.24)
project(oa_data_defs LANGUAGES C CXX)

include(CTest)
include("${open_annihilation_SOURCE_DIR}/cmake/OaOptions.cmake")

oa_add_module_library(oa-data-defs
  src/categories.cpp
  src/files.cpp
  src/gamedata_tables.cpp
  src/locale.cpp
  src/move_classes.cpp
  src/palette.cpp
  src/rule_keys.cpp
  src/sides.cpp
  src/sound_categories.cpp
  src/unit_catalog.cpp
  src/unit_def_loader.cpp
  src/unit_header.cpp
  src/unit_records.cpp
  src/unit_texts.cpp
  src/version.cpp
  src/weapons.cpp
  PUBLIC oa-data-defs-layout oa-formats-tdf oa-core-types oa-data-defs-shared oa-data-limits
    oa-data-match-rules
  PRIVATE oa-base-text oa-base-game-math oa-data-mission-types oa-data-move-classes)
if(TARGET oa-options)
  target_link_libraries(oa-data-defs PUBLIC oa-options)
endif()

if(TARGET oa-formats-hpi)
  add_library(oa-data-defs-assets src/asset_files.cpp)
  add_library(oa::data::defs_assets ALIAS oa-data-defs-assets)
  target_link_libraries(oa-data-defs-assets PUBLIC oa-data-defs oa-formats-hpi)
endif()

if(BUILD_TESTING)
  oa_add_module_test(defs tests/defs_test.cpp
    PRIVATE oa-base-text oa-data-defs oa-data-mission-types)
endif()

if(BUILD_TESTING AND TARGET oa-data-defs-assets)
  # Every loader reads the directories the data layout names, and with a
  # renamed layout never a base directory.
  oa_add_module_test(defs-layout tests/layout_test.cpp PRIVATE oa-data-defs oa-data-defs-assets)
endif()

if(BUILD_TESTING)
  oa_add_module_test(defs-file-loaders tests/file_loaders_test.cpp PRIVATE oa-data-defs)
  oa_add_module_test(defs-rule-keys tests/rule_keys_test.cpp PRIVATE oa-data-defs oa-test-support)
endif()

# The rule keys over an installed mod's own files: the game folder
# OA_MOD_GAME_DIR names, with a mod installed over it, and the reference
# profiles in OA_MOD_PROFILES_DIR. Skipped without them.
if(BUILD_TESTING AND TARGET oa-data-defs-assets AND TARGET oa-data-mod-profile)
  oa_add_module_test(defs-rule-keys-mod-install tests/rule_keys_mod_test.cpp
    PRIVATE oa-data-defs-assets oa-data-mod-profile oa-formats-hpi oa-platform-shims
      oa-test-support)
  set_tests_properties(defs-rule-keys-mod-install PROPERTIES SKIP_RETURN_CODE 77)
  set(oa_mod_install_environment)
  if(DEFINED OA_MOD_GAME_DIR)
    list(APPEND oa_mod_install_environment "OA_MOD_GAME_DIR=${OA_MOD_GAME_DIR}")
  endif()
  if(DEFINED OA_MOD_PROFILES_DIR)
    list(APPEND oa_mod_install_environment "OA_MOD_PROFILES_DIR=${OA_MOD_PROFILES_DIR}")
  endif()
  if(oa_mod_install_environment)
    set_tests_properties(defs-rule-keys-mod-install PROPERTIES
      ENVIRONMENT "${oa_mod_install_environment}")
  endif()
endif()
