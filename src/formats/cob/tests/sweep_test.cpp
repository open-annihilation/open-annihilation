// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every COB in the Kingdoms installation: 204 unit scripts and 63 mission
// scripts. Each is version 6 with its code eight bytes after the header, and
// the strings and instruction counts are the ones those files hold.

#include "oa/formats/cob.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace {

bool mission_script(std::string_view path) {
    return path.size() >= 9 && path.substr(0, 9) == "missions/";
}

bool hex_digit(unsigned char character) {
    return (character >= '0' && character <= '9') || (character >= 'A' && character <= 'F') ||
           (character >= 'a' && character <= 'f');
}

/// Counts listing lines whose opcode is `opcode`, as a whole word. The offset
/// may be any run of hex digits, so an instruction past byte 0xFFFF still counts.
void count_opcode(std::string_view listing, std::string_view opcode, uint32_t& count) {
    std::size_t pos = 0;
    while (pos < listing.size()) {
        const auto newline = listing.find('\n', pos);
        const auto line_end = newline == std::string_view::npos ? listing.size() : newline;
        const auto line = listing.substr(pos, line_end - pos);
        std::size_t index = 0;
        while (index < line.size() && hex_digit(static_cast<unsigned char>(line[index])))
            ++index;
        if (index > 0 && index + 2U + opcode.size() <= line.size() && line[index] == ' ' &&
            line[index + 1U] == ' ' && line.substr(index + 2U, opcode.size()) == opcode) {
            const auto after = index + 2U + opcode.size();
            if (after == line.size() || line[after] == ' ')
                ++count;
        }
        if (newline == std::string_view::npos)
            break;
        pos = newline + 1U;
    }
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("Kingdoms COB scripts");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto names = store.list_effective_recursive("", ".cob", false);

    uint32_t units = 0;
    uint32_t missions = 0;
    uint32_t strings = 0;
    uint32_t files_with_strings = 0;
    uint32_t play_sound = 0;
    uint32_t mission_command = 0;
    uint32_t shift_left = 0;
    uint32_t shift_right = 0;
    uint32_t remainder = 0;
    uint32_t dont_shadow = 0;
    auto limits = oa::formats::cob::ParseLimits{};
    limits.rules = oa::formats::cob::Rules::kingdoms;

    for (const auto& name : names) {
        if (mission_script(name))
            ++missions;
        else
            ++units;
        const oa::AssetData file = store.read(name);
        const auto parsed = oa::formats::cob::parse_cob(file.bytes, limits);
        if (!parsed.ok()) {
            std::fprintf(stderr, "%s: %s\n", name.c_str(), parsed.error.message);
            OA_CHECK(parsed.ok());
            continue;
        }
        const auto& program = *parsed.value;
        if (program.header.version_signature != oa::formats::cob::version_kingdoms ||
            program.header.code_offset != 52U) {
            std::fprintf(
                stderr,
                "%s: version %u code offset %u\n",
                name.c_str(),
                program.header.version_signature,
                program.header.code_offset
            );
            OA_CHECK(program.header.version_signature == oa::formats::cob::version_kingdoms);
            OA_CHECK(program.header.code_offset == 52U);
        }
        strings += static_cast<uint32_t>(program.strings.size());
        if (!program.strings.empty())
            ++files_with_strings;
        const auto listing = oa::formats::cob::assembly_listing(program);
        count_opcode(listing, "PLAY_SOUND", play_sound);
        count_opcode(listing, "MISSION_COMMAND", mission_command);
        count_opcode(listing, "SHIFT_LEFT", shift_left);
        count_opcode(listing, "ARITHMETIC_SHIFT_RIGHT", shift_right);
        count_opcode(listing, "SIGNED_REMAINDER", remainder);
        count_opcode(listing, "DONT_SHADOW", dont_shadow);
    }

    std::fprintf(
        stderr,
        "cob %zu unit %u mission %u strings %u files_with_strings %u "
        "PLAY_SOUND %u MISSION_COMMAND %u SHIFT_LEFT %u ARITHMETIC_SHIFT_RIGHT %u "
        "SIGNED_REMAINDER %u DONT_SHADOW %u\n",
        names.size(),
        units,
        missions,
        strings,
        files_with_strings,
        play_sound,
        mission_command,
        shift_left,
        shift_right,
        remainder,
        dont_shadow
    );
    OA_CHECK(units == 204U);
    OA_CHECK(missions == 63U);
    OA_CHECK(strings == 1248U);
    OA_CHECK(files_with_strings == 202U);
    OA_CHECK(play_sound == 407U);
    OA_CHECK(mission_command == 3885U);
    OA_CHECK(shift_left == 264U);
    OA_CHECK(shift_right == 161U);
    OA_CHECK(remainder == 66U);
    OA_CHECK(dont_shadow == 66U);
    return oa::test::check_exit_status();
}
