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

oa_test_data_path(OA_KINGDOMS_GAME_DIR PATH
  "Kingdoms installation (the folder holding data.hpi and IPData.hpi) that Kingdoms game-data tests and native checks read"
  "Kingdoms folder that holds data.hpi and IPData.hpi"
  REQUIRE OA_REQUIRE_KINGDOMS_GAME_DATA "Kingdoms game-data tests")
oa_test_data_path(OA_KINGDOMS_CORPUS_DIR PATH "Recorded Kingdoms games that corpus tests read"
  "folder of recorded Kingdoms games")
oa_test_data_path(OA_KINGDOMS_ENHANCED_MODELS FILEPATH
  "Graphics pack of the enhanced Kingdoms models (a built .oagfx file) that the checks of those models read"
  "built graphics pack" SUFFIX .oagfx)

# Marks registered tests as reading the Kingdoms installation.
function(oa_kingdoms_game_data_tests)
  oa_mark_data_tests(OA_KINGDOMS_GAME_DIR OA_REQUIRE_KINGDOMS_GAME_DATA ${ARGN})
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
# Kingdoms models.
function(oa_kingdoms_enhanced_models_tests)
  oa_mark_data_tests(OA_KINGDOMS_ENHANCED_MODELS "" ${ARGN})
endfunction()

# Marks registered tests as reading recorded Kingdoms games. A missing
# corpus stays a skip even when OA_REQUIRE_KINGDOMS_GAME_DATA is on.
function(oa_kingdoms_corpus_tests)
  oa_mark_data_tests(OA_KINGDOMS_CORPUS_DIR "" ${ARGN})
endfunction()

# Registers a test that reads recorded Kingdoms games.
function(oa_add_kingdoms_corpus_test name)
  add_test(NAME ${name} COMMAND ${ARGN})
  oa_kingdoms_corpus_tests(${name})
endfunction()

# Registers a native check of the Kingdoms installation:
#   oa_add_kingdoms_native_check(<name> <command>... [HOSTS] [CORPUS] [ENHANCED_MODELS]
#     [PROPERTIES <property> <value>...])
# The check is added only when OA_KINGDOMS_GAME_DIR names a directory at
# configure time; without one it is left out, as a Total Annihilation native
# check is left out without OA_GAME_DIR, and so is all the call says of it.
# The name starts with native-kingdoms- and the command is the game, passing
# --game kingdoms. HOSTS, CORPUS and ENHANCED_MODELS hand it to
# oa_kingdoms_hosting_checks(), oa_kingdoms_corpus_tests() and
# oa_kingdoms_enhanced_models_tests(). PROPERTIES reads as in
# set_tests_properties().
function(oa_add_kingdoms_native_check name)
  if(NOT IS_DIRECTORY "${OA_KINGDOMS_GAME_DIR}")
    return()
  endif()
  if(NOT name MATCHES "^native-kingdoms-[a-z0-9]+(-[a-z0-9]+)*$")
    message(FATAL_ERROR "oa_add_kingdoms_native_check: \"${name}\" must start with native-kingdoms-")
  endif()
  cmake_parse_arguments(PARSE_ARGV 1 check "HOSTS;CORPUS;ENHANCED_MODELS" "" "PROPERTIES")
  add_test(NAME ${name} COMMAND ${check_UNPARSED_ARGUMENTS})
  if(check_PROPERTIES)
    set_tests_properties(${name} PROPERTIES ${check_PROPERTIES})
  endif()
  set_property(TEST ${name} APPEND PROPERTY ENVIRONMENT "OA_KINGDOMS_GAME_DIR=${OA_KINGDOMS_GAME_DIR}")
  # The game writes UTF-8. Python reads files and pipes in the player's code page on Windows.
  set_property(TEST ${name} APPEND PROPERTY ENVIRONMENT_MODIFICATION "PYTHONUTF8=set:1")
  if(check_HOSTS)
    oa_kingdoms_hosting_checks(${name})
  endif()
  if(check_CORPUS)
    oa_kingdoms_corpus_tests(${name})
  endif()
  if(check_ENHANCED_MODELS)
    oa_kingdoms_enhanced_models_tests(${name})
  endif()
endfunction()

set(OA_KINGDOMS_HOST_ADDRESSES "" CACHE STRING
  "Loopback addresses of this computer for the checks that host a Kingdoms game (not needed on Linux)")

# Keeps apart the registered checks among these names, whose games host a
# network game. One program at a time can listen for players on an address.
# On Linux each check takes an address of its own. Elsewhere the checks share
# out OA_KINGDOMS_HOST_ADDRESSES, and two with the same address take turns;
# without that list all of them use 127.0.0.1 and take turns.
function(oa_kingdoms_hosting_checks)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    return()
  endif()
  list(LENGTH OA_KINGDOMS_HOST_ADDRESSES address_count)
  foreach(check IN LISTS ARGN)
    if(NOT TEST ${check})
      continue()
    endif()
    if(address_count EQUAL 0)
      set_property(TEST ${check} APPEND PROPERTY RESOURCE_LOCK kingdoms-host-port)
      continue()
    endif()
    oa_kingdoms_take_address(${check} address)
    set_property(TEST ${check} APPEND PROPERTY ENVIRONMENT "OA_KINGDOMS_BIND_ADDRESS=${address}")
  endforeach()
endfunction()

# Sets out_address to the next of OA_KINGDOMS_HOST_ADDRESSES, and keeps the
# check apart from any other that gets the same one.
function(oa_kingdoms_take_address check out_address)
  list(LENGTH OA_KINGDOMS_HOST_ADDRESSES address_count)
  get_property(shared_out GLOBAL PROPERTY oa_kingdoms_host_addresses_used)
  if(NOT shared_out)
    set(shared_out 0)
  endif()
  math(EXPR index "${shared_out} % ${address_count}")
  list(GET OA_KINGDOMS_HOST_ADDRESSES ${index} address)
  set_property(TEST ${check} APPEND PROPERTY RESOURCE_LOCK "kingdoms-host-${address}")
  math(EXPR shared_out "${shared_out} + 1")
  set_property(GLOBAL PROPERTY oa_kingdoms_host_addresses_used ${shared_out})
  set(${out_address} ${address} PARENT_SCOPE)
endfunction()

# Gives a hosting check that plays several network games at once count more
# addresses, in OA_KINGDOMS_MORE_ADDRESSES with commas between them. It gets
# none when the list is too short for them to differ, and on Linux.
function(oa_kingdoms_more_addresses check count)
  list(LENGTH OA_KINGDOMS_HOST_ADDRESSES address_count)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TEST ${check} OR address_count LESS_EQUAL count)
    return()
  endif()
  set(more "")
  foreach(taken RANGE 1 ${count})
    oa_kingdoms_take_address(${check} address)
    list(APPEND more ${address})
  endforeach()
  list(JOIN more "," more)
  set_property(TEST ${check} APPEND PROPERTY ENVIRONMENT "OA_KINGDOMS_MORE_ADDRESSES=${more}")
endfunction()
