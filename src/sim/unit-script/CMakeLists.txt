# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Unit-script calls over a caller-supplied record and name table.
add_library(oa-sim-unit-script INTERFACE)
add_library(oa::sim::unit_script ALIAS oa-sim-unit-script)
target_include_directories(oa-sim-unit-script INTERFACE include)
target_compile_features(oa-sim-unit-script INTERFACE cxx_std_20)
target_link_libraries(oa-sim-unit-script INTERFACE oa-data-enhanced-mode oa-data-limits oa-options)
if(BUILD_TESTING)
  add_executable(oa-unit-script-test tests/unit_script_test.cpp)
  target_link_libraries(oa-unit-script-test PRIVATE oa-sim-unit-script oa-sim-script-vm oa-core-types
    oa-formats-cob oa-options)
  add_test(NAME unit-script COMMAND oa-unit-script-test)

  add_executable(oa-unit-script-record-shape-test tests/record_shape_test.cpp)
  target_link_libraries(oa-unit-script-record-shape-test PRIVATE oa-sim-unit-script oa-core-types
    oa-test-support oa-options)
  add_test(NAME unit-script-record-shape COMMAND oa-unit-script-record-shape-test)

  add_executable(oa-unit-script-extensions-test tests/script_extensions_test.cpp)
  target_link_libraries(oa-unit-script-extensions-test PRIVATE oa-sim-unit-script oa-sim-script-vm
    oa-core-types oa-formats-cob oa-data-match-rules oa-test-support oa-options)
  add_test(NAME unit-script-extensions COMMAND oa-unit-script-extensions-test)

  # The extensions under an installed mod's own scripts: the game folder
  # OA_MOD_GAME_DIR names, with a mod installed over it, and the reference
  # profiles in OA_MOD_PROFILES_DIR. Skipped without them.
  add_executable(oa-unit-script-extensions-mod-install-test tests/script_extensions_mod_test.cpp)
  target_link_libraries(oa-unit-script-extensions-mod-install-test PRIVATE oa-sim-unit-script
    oa-sim-script-vm oa-core-types oa-formats-cob oa-data-match-rules oa-data-defs-assets
    oa-data-mod-profile oa-formats-hpi oa-platform-shims oa-test-support oa-options)
  add_test(NAME unit-script-extensions-mod-install COMMAND oa-unit-script-extensions-mod-install-test)
  set_tests_properties(unit-script-extensions-mod-install PROPERTIES SKIP_RETURN_CODE 77)
  set(oa_mod_install_environment)
  if(DEFINED OA_MOD_GAME_DIR)
    list(APPEND oa_mod_install_environment "OA_MOD_GAME_DIR=${OA_MOD_GAME_DIR}")
  endif()
  if(DEFINED OA_MOD_PROFILES_DIR)
    list(APPEND oa_mod_install_environment "OA_MOD_PROFILES_DIR=${OA_MOD_PROFILES_DIR}")
  endif()
  if(oa_mod_install_environment)
    set_tests_properties(unit-script-extensions-mod-install PROPERTIES
      ENVIRONMENT "${oa_mod_install_environment}")
  endif()
endif()
