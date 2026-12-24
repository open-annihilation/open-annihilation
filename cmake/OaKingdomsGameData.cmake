# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The installed Kingdoms game and the recorded games that Kingdoms tests read.
#
# OA_KINGDOMS_GAME_DIR names an ordinary Kingdoms installation: the folder
# that holds data.hpi and IPData.hpi. OA_KINGDOMS_CORPUS_DIR names recorded
# Kingdoms games. Both default to the environment variables of the same
# names at configure time. Tests receive them at run time through their
# environment, never as a compile definition, so one build serves any
# install. A test given no directory prints one line saying what it skipped
# and exits with OA_GAME_DATA_SKIP_CODE (77), the same skip code as a Total
# Annihilation game-data test, which ctest reports as skipped.
#
# OA_REQUIRE_KINGDOMS_GAME_DATA makes a missing Kingdoms installation a
# failure, for a build that must prove that game data was exercised:
# configure fails when OA_KINGDOMS_GAME_DIR names no directory, and the
# tests see OA_REQUIRE_KINGDOMS_GAME_DATA=1 and fail instead of skipping
# when they find none. A missing corpus stays a skip: recorded games are
# not required to build. A test that skips because the install lacks
# optional content still reports skipped.
#
# OA_KINGDOMS_ENHANCED_MODELS names the graphics pack of the enhanced Kingdoms
# models: the built .oagfx file, which is kept out of the repository. It
# defaults to the environment variable of the same name, and the tests that
# read the pack receive it through their environment as they receive the
# installation. Without it each prints one line saying what it skipped and
# exits with OA_GAME_DATA_SKIP_CODE, also when the installation is required.
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/OaGameData.cmake")

set(OA_KINGDOMS_GAME_DIR "$ENV{OA_KINGDOMS_GAME_DIR}" CACHE PATH
  "Kingdoms installation (the folder holding data.hpi and IPData.hpi) that Kingdoms game-data tests and native checks read")
# set() never replaces an existing entry, and a build tree configured before
# OA_KINGDOMS_GAME_DIR was exported holds an empty one: take the environment's
# value.
if(OA_KINGDOMS_GAME_DIR STREQUAL "" AND NOT "$ENV{OA_KINGDOMS_GAME_DIR}" STREQUAL "")
  set_property(CACHE OA_KINGDOMS_GAME_DIR PROPERTY VALUE "$ENV{OA_KINGDOMS_GAME_DIR}")
endif()
# Tests run in their own build directories, so a relative path would name a
# different folder for each; CMake turns only an untyped -D value absolute.
# The entry is cleared before stopping, so the next configure takes a
# corrected -D value or the environment's.
if(NOT OA_KINGDOMS_GAME_DIR STREQUAL "" AND NOT IS_ABSOLUTE "${OA_KINGDOMS_GAME_DIR}")
  set(oa_relative_kingdoms_game_dir "${OA_KINGDOMS_GAME_DIR}")
  set_property(CACHE OA_KINGDOMS_GAME_DIR PROPERTY VALUE "")
  message(FATAL_ERROR "OA_KINGDOMS_GAME_DIR (\"${oa_relative_kingdoms_game_dir}\") is a relative path; pass the absolute "
    "path of the Kingdoms folder that holds data.hpi and IPData.hpi, as -DOA_KINGDOMS_GAME_DIR=/absolute/path "
    "or in the OA_KINGDOMS_GAME_DIR environment variable")
endif()
option(OA_REQUIRE_KINGDOMS_GAME_DATA
  "Fail Kingdoms game-data tests instead of skipping them when OA_KINGDOMS_GAME_DIR names no installation" OFF)
if(OA_REQUIRE_KINGDOMS_GAME_DATA AND NOT IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
  message(FATAL_ERROR "OA_REQUIRE_KINGDOMS_GAME_DATA is ON but OA_KINGDOMS_GAME_DIR (\"${OA_KINGDOMS_GAME_DIR}\") names no directory; "
    "set it to the Kingdoms folder that holds data.hpi and IPData.hpi")
endif()

set(OA_KINGDOMS_CORPUS_DIR "$ENV{OA_KINGDOMS_CORPUS_DIR}" CACHE PATH
  "Recorded Kingdoms games that corpus tests read")
if(OA_KINGDOMS_CORPUS_DIR STREQUAL "" AND NOT "$ENV{OA_KINGDOMS_CORPUS_DIR}" STREQUAL "")
  set_property(CACHE OA_KINGDOMS_CORPUS_DIR PROPERTY VALUE "$ENV{OA_KINGDOMS_CORPUS_DIR}")
endif()
if(NOT OA_KINGDOMS_CORPUS_DIR STREQUAL "" AND NOT IS_ABSOLUTE "${OA_KINGDOMS_CORPUS_DIR}")
  set(oa_relative_kingdoms_corpus_dir "${OA_KINGDOMS_CORPUS_DIR}")
  set_property(CACHE OA_KINGDOMS_CORPUS_DIR PROPERTY VALUE "")
  message(FATAL_ERROR "OA_KINGDOMS_CORPUS_DIR (\"${oa_relative_kingdoms_corpus_dir}\") is a relative path; pass the absolute "
    "path of the folder of recorded Kingdoms games, as -DOA_KINGDOMS_CORPUS_DIR=/absolute/path "
    "or in the OA_KINGDOMS_CORPUS_DIR environment variable")
endif()

set(OA_KINGDOMS_ENHANCED_MODELS "$ENV{OA_KINGDOMS_ENHANCED_MODELS}" CACHE FILEPATH
  "Graphics pack of the enhanced Kingdoms models (a built .oagfx file) that the checks of those models read")
if(OA_KINGDOMS_ENHANCED_MODELS STREQUAL "" AND NOT "$ENV{OA_KINGDOMS_ENHANCED_MODELS}" STREQUAL "")
  set_property(CACHE OA_KINGDOMS_ENHANCED_MODELS PROPERTY VALUE "$ENV{OA_KINGDOMS_ENHANCED_MODELS}")
endif()
if(NOT OA_KINGDOMS_ENHANCED_MODELS STREQUAL "" AND NOT IS_ABSOLUTE "${OA_KINGDOMS_ENHANCED_MODELS}")
  set(oa_relative_kingdoms_enhanced_models "${OA_KINGDOMS_ENHANCED_MODELS}")
  set_property(CACHE OA_KINGDOMS_ENHANCED_MODELS PROPERTY VALUE "")
  message(FATAL_ERROR "OA_KINGDOMS_ENHANCED_MODELS (\"${oa_relative_kingdoms_enhanced_models}\") is a relative path; pass the "
    "absolute path of the built graphics pack, as -DOA_KINGDOMS_ENHANCED_MODELS=/absolute/path.oagfx "
    "or in the OA_KINGDOMS_ENHANCED_MODELS environment variable")
endif()

# Marks registered tests as reading the Kingdoms installation: each sees
# OA_KINGDOMS_GAME_DIR in its environment, and OA_REQUIRE_KINGDOMS_GAME_DATA=1
# when that option is on, and reports OA_GAME_DATA_SKIP_CODE (77) as skipped.
# With OA_KINGDOMS_GAME_DIR empty the environment ctest runs in is passed
# through unchanged.
function(oa_kingdoms_game_data_tests)
  foreach(test IN LISTS ARGN)
    if(OA_KINGDOMS_GAME_DIR)
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT "OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
    endif()
    if(OA_REQUIRE_KINGDOMS_GAME_DATA)
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT "OA_REQUIRE_KINGDOMS_GAME_DATA=1")
    endif()
    set_property(TEST ${test} PROPERTY SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
  endforeach()
endfunction()

# Registers a test that reads the Kingdoms installation:
# add_test(NAME <name> COMMAND <command...>) marked by
# oa_kingdoms_game_data_tests(). The name ends in -data and starts with
# kingdoms-.
function(oa_add_kingdoms_game_data_test name)
  add_test(NAME ${name} COMMAND ${ARGN})
  oa_kingdoms_game_data_tests(${name})
endfunction()

# Marks registered tests as reading the graphics pack of the enhanced
# Kingdoms models: each sees OA_KINGDOMS_ENHANCED_MODELS in its environment
# when the build names the pack, and reports OA_GAME_DATA_SKIP_CODE (77) as
# skipped. With the variable empty the environment ctest runs in is passed
# through unchanged, so one build serves a pack named when the tests run.
function(oa_kingdoms_enhanced_models_tests)
  foreach(test IN LISTS ARGN)
    if(OA_KINGDOMS_ENHANCED_MODELS)
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT
        "OA_KINGDOMS_ENHANCED_MODELS=${OA_KINGDOMS_ENHANCED_MODELS}")
    endif()
    set_property(TEST ${test} PROPERTY SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
  endforeach()
endfunction()

# Marks registered tests as reading recorded Kingdoms games. A missing
# corpus stays a skip even when OA_REQUIRE_KINGDOMS_GAME_DATA is on.
function(oa_kingdoms_corpus_tests)
  foreach(test IN LISTS ARGN)
    if(OA_KINGDOMS_CORPUS_DIR)
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT "OA_KINGDOMS_CORPUS_DIR=${OA_KINGDOMS_CORPUS_DIR}")
    endif()
    set_property(TEST ${test} PROPERTY SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
  endforeach()
endfunction()

# Registers a test that reads recorded Kingdoms games.
function(oa_add_kingdoms_corpus_test name)
  add_test(NAME ${name} COMMAND ${ARGN})
  oa_kingdoms_corpus_tests(${name})
endfunction()

# Registers a native check of the Kingdoms installation. The check is added
# only when OA_KINGDOMS_GAME_DIR names a directory at configure time; without
# one it is left out, as a Total Annihilation native check is left out
# without OA_GAME_DIR. The name starts with native-kingdoms- and the command
# is the game, passing --game kingdoms.
function(oa_add_kingdoms_native_check name)
  if(NOT IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
    return()
  endif()
  if(NOT name MATCHES "^native-kingdoms-[a-z0-9]+(-[a-z0-9]+)*$")
    message(FATAL_ERROR "oa_add_kingdoms_native_check: \"${name}\" must start with native-kingdoms-")
  endif()
  add_test(NAME ${name} COMMAND ${ARGN})
  set_property(TEST ${name} APPEND PROPERTY ENVIRONMENT "OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
endfunction()

# Makes the registered checks among these names, whose games host a network
# game, take turns. One program at a time can listen for players on an address,
# and only Linux gives each check an address of its own.
function(oa_kingdoms_hosting_checks)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
  endif()
  foreach(check IN LISTS ARGN)
    if(TEST ${check})
      set_property(TEST ${check} APPEND PROPERTY RESOURCE_LOCK kingdoms-host-port)
    endif()
  endforeach()
endfunction()
