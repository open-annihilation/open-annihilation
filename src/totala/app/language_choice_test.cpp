// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --language WORD is an engine option whose word stays beside the option.
// Kingdoms reads both after its packs exist.

#include "oa/app/app.hpp"
#include "oa/app/extension.hpp"
#include "oa/test/check.hpp"

#include <exception>
#include <iostream>
#include <string>
#include <vector>

int main() {
    std::vector<std::string> storage{"open-annihilation", "--language", "Pseudo"};
    std::vector<char*> argv;
    argv.reserve(storage.size());
    for (std::string& argument : storage)
        argv.push_back(argument.data());

    bool threw = false;
    std::string reason;
    oa::app::Options options;
    try {
        options = oa::app::parse_options(
            static_cast<int>(argv.size()), argv.data(), oa::app::ShellExtension{}
        );
    } catch (const std::exception& error) {
        threw = true;
        reason = error.what();
    }
    OA_CHECK(!threw);
    if (threw)
        std::cerr << reason << '\n';
    OA_CHECK(options.command_words.size() == 2);
    if (options.command_words.size() == 2) {
        OA_CHECK(options.command_words[0] == "--language");
        OA_CHECK(options.command_words[1] == "Pseudo");
    }
    return oa::test::check_exit_status();
}
