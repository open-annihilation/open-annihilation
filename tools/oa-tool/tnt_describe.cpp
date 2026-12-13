// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// `oa-tool tnt-describe`: the text summary of a Kingdoms map file.

#include "command.hpp"
#include "files.hpp"

#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"

#include <cctype>
#include <filesystem>
#include <ostream>
#include <string>

namespace oa::tool {
namespace {

std::string kingdom_for(const std::filesystem::path& tnt_path) {
    auto ota_path = tnt_path;
    ota_path.replace_extension(".ota");
    if (!std::filesystem::is_regular_file(ota_path))
        return {};
    std::vector<uint8_t> bytes;
    try {
        bytes = read_file(ota_path);
    } catch (const std::exception&) {
        return {};
    }
    const std::string text(bytes.begin(), bytes.end());
    const auto parsed = oa::formats::ota::parse(text);
    if (!parsed.ok())
        return {};
    auto kingdom = parsed.metadata->kingdom;
    const auto begin = kingdom.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos)
        return {};
    const auto end = kingdom.find_last_not_of(" \t\r\n");
    kingdom = kingdom.substr(begin, end - begin + 1);
    for (char& character : kingdom)
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    return kingdom;
}

} // namespace

int run_tnt_describe(std::span<const std::string> arguments, Output& output) {
    const auto bytes = read_file(arguments[0]);
    const auto parsed =
        oa::formats::tnt::parse(bytes, oa::formats::tnt::Accepted::kingdoms);
    if (!parsed.ok())
        throw Failure(parsed.error ? parsed.error->message : "not a kingdoms map");
    output.out << oa::formats::tnt::describe_kingdoms(
        *parsed.map, bytes.size(), arguments[0], kingdom_for(arguments[0])
    );
    return exit_done;
}

} // namespace oa::tool
