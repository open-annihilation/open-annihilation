# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# The games oa-game can start.
#
# Each game registers its start once, before src/app/games is added:
#
#   oa_add_game_start(<id>
#     [WORDS <word>...]             # more words --game takes for it
#     [LIBRARY <target>             # the library that holds the start
#      START <function>             # int <function>(const oa::app::GameStartFacts&,
#                                   #     oa::ui::game_switch::GameServices&)
#      HEADER <header>              # the header that declares <function>
#      [UNIT_LIMITS <constant>]     # its oa::data::limits::UnitsPerPlayer, from <header>
#      [HOOKS <constant>            # its oa::app::GameStartHooks
#       HOOKS_LIBRARY <target>      # the library that holds the hooks
#       HOOKS_HEADER <header>]])    # the header that declares <constant>
#
# <id> is the game's id and the first word --game takes for it. A game with
# no LIBRARY is the one the program starts itself when --game names no other
# game. src/app/games writes the table of registered starts
# (oa::app::registered_game_starts, src/app/shell/include/oa/app/shell/game_starts.hpp),
# includes each HEADER so a START that does not match its declaration does
# not compile, and links each LIBRARY and HOOKS_LIBRARY. It is the one module that links a
# library of every game, and tools/layout/tiers.txt tags it composition.
include_guard(GLOBAL)

function(oa_add_game_start id)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" 
    "LIBRARY;START;HEADER;UNIT_LIMITS;HOOKS;HOOKS_LIBRARY;HOOKS_HEADER" "WORDS")
  if(arg_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "oa_add_game_start(${id}): unknown arguments ${arg_UNPARSED_ARGUMENTS}")
  endif()
  get_property(closed GLOBAL PROPERTY OA_GAME_STARTS_WRITTEN)
  if(closed)
    message(FATAL_ERROR "oa_add_game_start(${id}): the table of game starts is already written; "
      "register before src/app/games is added")
  endif()
  set(words ${id} ${arg_WORDS})
  foreach(word IN LISTS words)
    if(NOT word MATCHES "^[a-z][a-z0-9-]*$")
      message(FATAL_ERROR "oa_add_game_start(${id}): \"${word}\" is not a word of lower-case "
        "letters, digits and hyphens")
    endif()
  endforeach()
  get_property(registered GLOBAL PROPERTY OA_GAME_STARTS)
  foreach(other IN LISTS registered)
    get_property(other_words GLOBAL PROPERTY "OA_GAME_START_WORDS_${other}")
    foreach(word IN LISTS words)
      if(word IN_LIST other_words)
        message(FATAL_ERROR "oa_add_game_start(${id}): ${other} already takes the word ${word}")
      endif()
    endforeach()
  endforeach()
  if(arg_LIBRARY OR arg_START OR arg_HEADER)
    if(NOT arg_LIBRARY OR NOT arg_START OR NOT arg_HEADER)
      message(FATAL_ERROR "oa_add_game_start(${id}): LIBRARY, START and HEADER go together")
    endif()
    if(NOT TARGET "${arg_LIBRARY}")
      message(FATAL_ERROR "oa_add_game_start(${id}): no such target ${arg_LIBRARY}")
    endif()
    if(NOT arg_START MATCHES "^[A-Za-z_][A-Za-z0-9_]*(::[A-Za-z_][A-Za-z0-9_]*)*$")
      message(FATAL_ERROR "oa_add_game_start(${id}): START must name a C++ function, not \"${arg_START}\"")
    endif()
    if(arg_HOOKS OR arg_HOOKS_LIBRARY OR arg_HOOKS_HEADER)
      if(NOT arg_HOOKS OR NOT arg_HOOKS_LIBRARY OR NOT arg_HOOKS_HEADER)
        message(FATAL_ERROR "oa_add_game_start(${id}): HOOKS, HOOKS_LIBRARY and HOOKS_HEADER go together")
      endif()
      if(NOT TARGET "${arg_HOOKS_LIBRARY}")
        message(FATAL_ERROR "oa_add_game_start(${id}): no such target ${arg_HOOKS_LIBRARY}")
      endif()
    endif()
  elseif(arg_HOOKS OR arg_HOOKS_LIBRARY OR arg_HOOKS_HEADER)
    message(FATAL_ERROR "oa_add_game_start(${id}): HOOKS needs a START")
  elseif(arg_UNIT_LIMITS)
    message(FATAL_ERROR "oa_add_game_start(${id}): UNIT_LIMITS needs the HEADER that declares it")
  else()
    foreach(other IN LISTS registered)
      get_property(other_library GLOBAL PROPERTY "OA_GAME_START_LIBRARY_${other}")
      if(NOT other_library)
        message(FATAL_ERROR "oa_add_game_start(${id}): ${other} is already the game the program "
          "starts itself")
      endif()
    endforeach()
  endif()
  set_property(GLOBAL APPEND PROPERTY OA_GAME_STARTS "${id}")
  set_property(GLOBAL PROPERTY "OA_GAME_START_WORDS_${id}" "${words}")
  set_property(GLOBAL PROPERTY "OA_GAME_START_LIBRARY_${id}" "${arg_LIBRARY}")
  set_property(GLOBAL PROPERTY "OA_GAME_START_FUNCTION_${id}" "${arg_START}")
  set_property(GLOBAL PROPERTY "OA_GAME_START_HEADER_${id}" "${arg_HEADER}")
  set_property(GLOBAL PROPERTY "OA_GAME_START_UNIT_LIMITS_${id}" "${arg_UNIT_LIMITS}")
  set_property(GLOBAL PROPERTY "OA_GAME_START_HOOKS_${id}" "${arg_HOOKS}")
  set_property(GLOBAL PROPERTY "OA_GAME_START_HOOKS_LIBRARY_${id}" "${arg_HOOKS_LIBRARY}")
  set_property(GLOBAL PROPERTY "OA_GAME_START_HOOKS_HEADER_${id}" "${arg_HOOKS_HEADER}")
endfunction()

# Writes the table of registered starts to <output> and sets <libraries> in
# the caller's scope to the libraries it needs. src/app/games calls it once.
function(oa_write_game_starts output libraries)
  get_property(registered GLOBAL PROPERTY OA_GAME_STARTS)
  set(includes "")
  set(word_lists "")
  set(entries "")
  set(needed "")
  set(index 0)
  foreach(id IN LISTS registered)
    get_property(words GLOBAL PROPERTY "OA_GAME_START_WORDS_${id}")
    get_property(library GLOBAL PROPERTY "OA_GAME_START_LIBRARY_${id}")
    get_property(start GLOBAL PROPERTY "OA_GAME_START_FUNCTION_${id}")
    get_property(header GLOBAL PROPERTY "OA_GAME_START_HEADER_${id}")
    get_property(units GLOBAL PROPERTY "OA_GAME_START_UNIT_LIMITS_${id}")
    get_property(hooks GLOBAL PROPERTY "OA_GAME_START_HOOKS_${id}")
    get_property(hooks_library GLOBAL PROPERTY "OA_GAME_START_HOOKS_LIBRARY_${id}")
    get_property(hooks_header GLOBAL PROPERTY "OA_GAME_START_HOOKS_HEADER_${id}")
    set(quoted "")
    foreach(word IN LISTS words)
      list(APPEND quoted "\"${word}\"")
    endforeach()
    list(LENGTH words count)
    list(JOIN quoted ", " quoted)
    string(APPEND word_lists
      "constexpr std::array<std::string_view, ${count}> kWords${index}{${quoted}};\n")
    if(library)
      string(APPEND includes "#include \"${header}\"\n")
      string(APPEND entries "    {\"${id}\", kWords${index}, &${start}, {${units}}, {${hooks}}},\n")
      list(APPEND needed "${library}")
      if(hooks)
        string(APPEND includes "#include \"${hooks_header}\"\n")
        list(APPEND needed "${hooks_library}")
      endif()
    else()
      string(APPEND entries "    {\"${id}\", kWords${index}, nullptr},\n")
    endif()
    math(EXPR index "${index} + 1")
  endforeach()
  if(registered)
    set(body "${word_lists}\nconst GameStart kStarts[] = {\n${entries}};\n\n} // namespace\n\n"
      "std::span<const GameStart> registered_game_starts() noexcept {\n    return kStarts;\n}\n")
  else()
    set(body "} // namespace\n\n"
      "std::span<const GameStart> registered_game_starts() noexcept {\n    return {};\n}\n")
  endif()
  file(CONFIGURE OUTPUT "${output}" @ONLY CONTENT
"// Generated by cmake/OaGameStarts.cmake from the games this build registers;
// changes are lost at the next configure.
#include \"oa/app/shell/game_starts.hpp\"

@includes@
#include <array>
#include <span>
#include <string_view>

namespace oa::app {
namespace {

@body@
} // namespace oa::app
")
  set_property(GLOBAL PROPERTY OA_GAME_STARTS_WRITTEN TRUE)
  set(${libraries} "${needed}" PARENT_SCOPE)
endfunction()
