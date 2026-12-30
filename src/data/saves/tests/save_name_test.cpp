// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/saves/save_name.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <string>
#include <string_view>

namespace {

using oa::data::saves::save_file_name;

/// Names that every system can keep become the file's name as they are.
void takes_new_names() {
    for (const std::string_view name :
         {"My Battle",
          "v1.2",
          "a..b",
          "ends.",
          " spaces ",
          "a[1]+{b}=c;d,e",
          "it's 100% ~$#@!`^&()_-",
          "\xd0\x91\xd0\xb8\xd1\x82\xd0\xb2\xd0\xb0",
          "\xe5\x9c\xb0\xe5\x9b\xb3",
          "console",
          "com",
          "COM10",
          "my con",
          "x.con"})
        OA_CHECK(save_file_name(name, ".SAV", {}) == std::string(name) + ".SAV");
}

/// Names that some system cannot keep, or keeps out of the list, are refused.
void refuses_new_names() {
    for (const std::string_view name :
         {"",    " ",   "   ", ".",     "..",   ".hidden", "a/b",   "a\\b",   "x/../../y",
          "a:b", "a*",  "a?",  "\"a\"", "<a>",  "a|b",     "a\tb",  "a\nb",   "a\x7f",
          "con", "CON", "Nul", "com1",  "LPT9", "clock$",  "aux.1", "nul .x", "CON  "})
        OA_CHECK(save_file_name(name, ".tak", {}).empty());
}

/// A save that is there already is written again under the name it has.
void keeps_the_files_there_are() {
    constexpr std::array<std::string_view, 6> files{
        "fleet.tak", "Fleet.tak", "a:b.tak", "Con.TAK", ".odd.tak", "\xc3\x89t\xc3\xa9.tak"
    };
    OA_CHECK(save_file_name("Fleet", ".tak", files) == "Fleet.tak");
    OA_CHECK(save_file_name("fleet", ".tak", files) == "fleet.tak");
    OA_CHECK(save_file_name("FLEET", ".tak", files) == "fleet.tak");
    OA_CHECK(save_file_name("a:b", ".tak", files) == "a:b.tak");
    OA_CHECK(save_file_name("con", ".tak", files) == "Con.TAK");
    OA_CHECK(save_file_name(".odd", ".tak", files) == ".odd.tak");
    OA_CHECK(save_file_name("\xc3\x89T\xc3\xa9", ".tak", files) == "\xc3\x89t\xc3\xa9.tak");
    OA_CHECK(save_file_name("Fleet 2", ".tak", files) == "Fleet 2.tak");
    OA_CHECK(save_file_name("a:c", ".tak", files).empty());
}

} // namespace

int main() {
    takes_new_names();
    refuses_new_names();
    keeps_the_files_there_are();
    return oa::test::check_exit_status();
}
