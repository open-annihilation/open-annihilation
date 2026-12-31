// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <filesystem>
#include <fstream>

namespace oa::kingdoms::app::tests {

/// Installs Far Shot, which sets the Aramon monarch's first weapon range to 40.
/// @param mutators the player's Mutators folder
inline void install_far_shot(const std::filesystem::path& mutators) {
    const auto folder = mutators / "far-shot";
    std::filesystem::create_directories(folder);
    std::ofstream(
        folder / "oamut.yaml", std::ios::binary
    ) << "oamut: 1\nid: far-shot\nname: \"Far Shot\"\nversion: \"1.0\"\nauthor:\n"
         "  name: \"Ada\"\ntags: [\"gameplay\"]\nworks-with: [\"tak-30bb\"]\nlayers: [\"units\"]\n";
    std::ofstream(folder / "mutator.lua", std::ios::binary)
        << "function mutate(ctx)\n  return {\n    units = function(units, ctx)\n"
           "      ctx.kingdoms:weapon(\"ARAKING\", 1).range = 40\n    end\n  }\nend\n";
}

} // namespace oa::kingdoms::app::tests
