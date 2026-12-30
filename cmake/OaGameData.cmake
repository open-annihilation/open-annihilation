# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The installed game that the game-data tests read.
#
# OA_GAME_DIR names an ordinary Total Annihilation 3.1c installation: the
# folder that holds totala1.hpi. It defaults to the OA_GAME_DIR environment
# variable at configure time. Tests receive it at run time through their
# environment, never as a compile definition, so one build serves any
# install. A test given no install prints one line saying what it skipped and
# exits with OA_GAME_DATA_SKIP_CODE, which ctest reports as skipped.
#
# OA_REQUIRE_GAME_DATA makes a missing install a failure, for a build that
# must prove the game data was exercised: configure fails when OA_GAME_DIR
# names no directory, and the tests see OA_REQUIRE_GAME_DATA=1 and fail
# instead of skipping when they find none. A test that skips because the
# install lacks optional content (another edition's archive, a music folder)
# or the build lacks a decoder still reports skipped.
include_guard(GLOBAL)

# Declares the cache entry <variable>, the path of what the tests read. It
# defaults to the environment variable of the same name.
#   oa_test_data_path(<variable> <type> <help> <what it names>
#     [SUFFIX <end of the example path>] [REQUIRE <option> <tests>])
# REQUIRE declares <option>, which makes a missing installation a failure of
# <tests>: with it on, configure fails when the entry names no directory.
function(oa_test_data_path variable type help what)
  cmake_parse_arguments(PARSE_ARGV 4 data "" "SUFFIX" "REQUIRE")
  set(${variable} "$ENV{${variable}}" CACHE ${type} "${help}")
  # set() never replaces an existing entry, and a build tree configured before
  # the variable was exported holds an empty one: take the environment's value.
  if("${${variable}}" STREQUAL "" AND NOT "$ENV{${variable}}" STREQUAL "")
    set_property(CACHE ${variable} PROPERTY VALUE "$ENV{${variable}}")
  endif()
  # Tests run in their own build directories, so a relative path would name a
  # different folder for each; CMake turns only an untyped -D value absolute.
  # The entry is cleared before stopping, so the next configure takes a
  # corrected -D value or the environment's.
  set(path "${${variable}}")
  if(NOT path STREQUAL "" AND NOT IS_ABSOLUTE "${path}")
    set_property(CACHE ${variable} PROPERTY VALUE "")
    message(FATAL_ERROR "${variable} (\"${path}\") is a relative path; pass the absolute path of "
      "the ${what}, as -D${variable}=/absolute/path${data_SUFFIX} "
      "or in the ${variable} environment variable")
  endif()
  if(data_REQUIRE)
    list(GET data_REQUIRE 0 require)
    list(GET data_REQUIRE 1 tests)
    option(${require} "Fail ${tests} instead of skipping them when ${variable} names no installation" OFF)
    if(${require} AND NOT IS_DIRECTORY "${path}")
      message(FATAL_ERROR "${require} is ON but ${variable} (\"${path}\") names no directory; "
        "set it to the ${what}")
    endif()
  endif()
endfunction()

oa_test_data_path(OA_GAME_DIR PATH
  "Total Annihilation 3.1c installation (the folder holding totala1.hpi) that game-data tests and native checks read"
  "Total Annihilation folder that holds totala1.hpi"
  REQUIRE OA_REQUIRE_GAME_DATA "game-data tests")

# Exit code of a skipped game-data test; ctest's SKIP_RETURN_CODE. A cache
# entry, so projects that add the engine see it too, and the one definition:
# oa-test-game-data hands it to the locator as a compile definition.
set(OA_GAME_DATA_SKIP_CODE 77 CACHE INTERNAL "Exit code of a skipped game-data test")

# The locator the game-data tests include: oa/test/game_data.hpp finds the
# installation, reading the environment through oa-platform-shims, and
# oa/test/game_assets.hpp opens its archives (link oa-formats-hpi too for that
# one).
add_library(oa-test-game-data INTERFACE)
add_library(oa::test::game_data ALIAS oa-test-game-data)
target_include_directories(oa-test-game-data INTERFACE "${CMAKE_CURRENT_LIST_DIR}/../tests/support/include")
target_compile_features(oa-test-game-data INTERFACE cxx_std_20)
target_compile_definitions(oa-test-game-data INTERFACE OA_GAME_DATA_SKIP_CODE=${OA_GAME_DATA_SKIP_CODE})
target_link_libraries(oa-test-game-data INTERFACE oa-platform-shims)

# Marks registered tests as reading what <variable> names: each sees it in its
# environment, and <require>=1 when that option is on, and reports
# OA_GAME_DATA_SKIP_CODE as skipped. With the variable empty the environment
# ctest runs in is passed through unchanged, so one build serves a path named
# when the tests run. An empty <require> is no option.
function(oa_mark_data_tests variable require)
  foreach(test IN LISTS ARGN)
    if(${variable})
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT "${variable}=${${variable}}")
    endif()
    if(require)
      if(${require})
        set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT "${require}=1")
      endif()
    endif()
    set_property(TEST ${test} PROPERTY SKIP_RETURN_CODE ${OA_GAME_DATA_SKIP_CODE})
  endforeach()
endfunction()

# Marks registered tests as reading the installed game.
function(oa_game_data_tests)
  oa_mark_data_tests(OA_GAME_DIR OA_REQUIRE_GAME_DATA ${ARGN})
endfunction()

# Registers a test that reads the installed game: add_test(NAME <name>
# COMMAND <command...>) marked by oa_game_data_tests().
function(oa_add_game_data_test name)
  add_test(NAME ${name} COMMAND ${ARGN})
  oa_game_data_tests(${name})
endfunction()
