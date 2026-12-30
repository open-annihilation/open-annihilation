// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/saves/save_mod.hpp"

#include "account_blob.hpp"

#include <array>
#include <utility>

namespace oa::data::saves {

bool save_write_mod(save_bank::Bank* bank, const SavedMod& mod) {
    if (mod.id.empty() && mod.name.empty())
        return false;
    const std::array<std::pair<std::string_view, const std::string*>, 4> lines{{
        {"id", &mod.id},
        {"name", &mod.name},
        {"version", &mod.version},
        {"profile", &mod.profile},
    }};
    std::string text;
    for (const auto& [key, value] : lines) {
        if (value->find_first_of("\r\n") != std::string::npos)
            return false;
        text.append(key);
        text.push_back('=');
        text.append(*value);
        text.push_back('\n');
    }
    return write_account_text(bank, mod_key::account, mod_key::mod, text, save_mod_most_bytes);
}

std::optional<SavedMod> save_read_mod(save_bank::Bank* bank) {
    const auto text = read_account_text(bank, mod_key::account, mod_key::mod, save_mod_most_bytes);
    if (!text)
        return std::nullopt;
    SavedMod mod;
    std::string_view rest = *text;
    while (!rest.empty()) {
        const auto end = rest.find('\n');
        const std::string_view line = rest.substr(0, end);
        rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
        const auto equals = line.find('=');
        if (equals == std::string_view::npos)
            continue;
        const std::string_view key = line.substr(0, equals);
        const std::string value(line.substr(equals + 1));
        if (key == "id")
            mod.id = value;
        else if (key == "name")
            mod.name = value;
        else if (key == "version")
            mod.version = value;
        else if (key == "profile")
            mod.profile = value;
    }
    if (mod.id.empty() && mod.name.empty())
        return std::nullopt;
    return mod;
}

} // namespace oa::data::saves
