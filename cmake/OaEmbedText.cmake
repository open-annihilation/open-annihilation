# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

# Writes the C++ source of a function that returns a text file's bytes, run
# as a script:
#   cmake -DINPUT=<file> -DOUTPUT=<source> -DFUNCTION=<name> -DNAMESPACE=<ns>
#     -DHEADER=<header> -P OaEmbedText.cmake
# The source includes HEADER, which declares
# `std::string_view NAMESPACE::FUNCTION() noexcept`, and defines it over the
# file's bytes, written as numbers so that no compiler's limit on the length
# of a string literal applies. OUTPUT is rewritten only when its text changes.
if(NOT INPUT OR NOT OUTPUT OR NOT FUNCTION OR NOT NAMESPACE OR NOT HEADER)
  message(FATAL_ERROR "OaEmbedText.cmake needs -DINPUT -DOUTPUT -DFUNCTION -DNAMESPACE -DHEADER")
endif()
file(READ "${INPUT}" hex HEX)
string(LENGTH "${hex}" hex_digits)
if(hex_digits EQUAL 0)
  message(FATAL_ERROR "${INPUT} is empty")
endif()
# Sixteen bytes to a line; CMake's expressions have no counted repeat.
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1, " bytes "${hex}")
string(REPEAT "0x[0-9a-f][0-9a-f], " 16 line)
string(REGEX REPLACE "(${line})" "\\1\n    " bytes "${bytes}")
string(REGEX REPLACE "[ \n]+$" "" bytes "${bytes}")
string(REGEX REPLACE ", \n" ",\n" bytes "${bytes}")
get_filename_component(name "${INPUT}" NAME)
file(CONFIGURE OUTPUT "${OUTPUT}" @ONLY CONTENT [[
// Written by cmake/OaEmbedText.cmake from @name@; edit that file, not this one.
#include "@HEADER@"

#include <cstddef>

namespace @NAMESPACE@ {
namespace {

// The bytes of @name@.
constexpr unsigned char file_bytes[] = {
    @bytes@
};

} // namespace

std::string_view @FUNCTION@() noexcept {
    return {reinterpret_cast<const char*>(file_bytes), sizeof file_bytes};
}

} // namespace @NAMESPACE@
]])
