# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Version 5 InstallShield cabinets: the header's file table and each file's bytes.
add_library(oa-formats-installshield src/cabinet.cpp)
add_library(oa::formats::installshield ALIAS oa-formats-installshield)
target_include_directories(oa-formats-installshield PUBLIC include)
target_link_libraries(oa-formats-installshield PUBLIC oa-base-bytes
  PRIVATE oa-base-md5 oa-options ZLIB::ZLIB)
target_compile_features(oa-formats-installshield PUBLIC cxx_std_20)

if(BUILD_TESTING)
  add_executable(oa-formats-installshield-test tests/installshield_test.cpp)
  target_link_libraries(oa-formats-installshield-test PRIVATE oa-formats-installshield oa-test-support
    oa-base-sha256 oa-test-game-data ZLIB::ZLIB oa-options)
  add_test(NAME formats-installshield COMMAND oa-formats-installshield-test)
  add_test(NAME formats-installshield-data COMMAND oa-formats-installshield-test --data)
  set_property(TEST formats-installshield-data PROPERTY SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
  if(NOT "$ENV{OA_KINGDOMS_DEMO_DIR}" STREQUAL "")
    set_property(TEST formats-installshield-data APPEND PROPERTY ENVIRONMENT
      "OA_KINGDOMS_DEMO_DIR=$ENV{OA_KINGDOMS_DEMO_DIR}")
  endif()
endif()
