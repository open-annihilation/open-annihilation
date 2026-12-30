# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# What most modules are made of: a library with public headers in include/,
# and test programs of which each is one test. A target of another shape is
# written in plain CMake, and what else a target needs is set after the call.
include_guard(GLOBAL)

# Stops at a word in capitals among the libraries to link: a mistyped keyword,
# or an option these calls do not have, would be linked as a library of that name.
function(oa_check_module_links name)
  if(";${ARGN};" MATCHES ";([A-Z_]+);")
    message(FATAL_ERROR "${name}: \"${CMAKE_MATCH_1}\" is not a library")
  endif()
endfunction()

# Adds a library of a module, static unless the build shares its libraries:
#   oa_add_module_library(<name> [STATIC] <source>... [PUBLIC <library>...] [PRIVATE <library>...])
# It gets its ALIAS (docs/development/conventions.md, Naming), the public
# include directory include/, C++20, and links the libraries named.
function(oa_add_module_library name)
  cmake_parse_arguments(PARSE_ARGV 1 module "" "" "PUBLIC;PRIVATE")
  oa_check_module_links(${name} ${module_PUBLIC} ${module_PRIVATE})
  add_library(${name} ${module_UNPARSED_ARGUMENTS})
  # oa-<group>-<rest>, or oa-kingdoms-<group>-<rest>: the hyphens of the rest are underscores.
  if(NOT name MATCHES "^oa-((kingdoms-)?[a-z0-9]+)(-(.+))?$")
    message(FATAL_ERROR "oa_add_module_library: \"${name}\" is not named oa-<group>-<module>")
  endif()
  string(REPLACE "-" "::" alias "oa-${CMAKE_MATCH_1}")
  if(CMAKE_MATCH_4)
    string(REPLACE "-" "_" part "${CMAKE_MATCH_4}")
    string(APPEND alias "::${part}")
  endif()
  add_library(${alias} ALIAS ${name})
  target_include_directories(${name} PUBLIC include)
  target_compile_features(${name} PUBLIC cxx_std_20)
  target_link_libraries(${name} PUBLIC ${module_PUBLIC} PRIVATE ${module_PRIVATE})
endfunction()

# Adds the program oa-<test>-test and registers it as <test>:
#   oa_add_module_test(<test> <source>... [PRIVATE <library>...])
function(oa_add_module_test test)
  cmake_parse_arguments(PARSE_ARGV 1 program "" "" "PRIVATE")
  oa_check_module_links(${test} ${program_PRIVATE})
  add_executable(oa-${test}-test ${program_UNPARSED_ARGUMENTS})
  target_link_libraries(oa-${test}-test PRIVATE ${program_PRIVATE})
  add_test(NAME ${test} COMMAND oa-${test}-test)
endfunction()
