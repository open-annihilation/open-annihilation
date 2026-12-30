// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The graphics packs Settings lists a switch for, from pack folders written
// into a scratch Graphics folder, and the packs turned off.
#include "oa/app/shell/graphics_packs.hpp"

#include "oa/platform/preferences/identity.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

namespace fs = std::filesystem;

void write_manifest(const fs::path& folder, const std::string& text) {
    fs::create_directories(folder);
    std::ofstream out(folder / "oagfx.yaml", std::ios::binary);
    out << text;
    OA_CHECK(static_cast<bool>(out));
}

/// A pack's manifest with one picture. `games` is its supportedGames line, or
/// empty for a pack of the base game alone.
std::string manifest(
    std::string_view id, std::string_view name, std::string_view version, std::string_view games
) {
    std::string text = "oagfx: 1\nid: ";
    text += id;
    text += "\nname: ";
    text += name;
    text += "\nversion: \"";
    text += version;
    text += "\"\nauthor:\n  name: The Open Annihilation Authors\nlicence: Original work.\n";
    text += games;
    text += "assets:\n  - original: panel\n    file: panel.rgba\n    role: texture\n"
            "    format: rgba8\n    width: 1\n    height: 1\n";
    return text;
}

std::vector<std::string> ids_of(std::span<const oa::ui::engine_settings::GraphicsPackRow> rows) {
    std::vector<std::string> ids;
    for (const auto& row : rows)
        ids.push_back(row.id);
    return ids;
}

/// The rows for each game: none without a pack, one for a pack of the game
/// in play with its name and version, none for the other game's pack or for
/// one that cannot be read, and one for two folders of one id.
void check_the_rows() {
    const fs::path user = oa::test::make_scratch_directory("oa-graphics-pack-rows-");

    struct Guard {
        fs::path path;

        ~Guard() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    } guard{user};

    const std::string_view totala = oa::platform::total_annihilation().id;
    const std::string_view kingdoms = oa::platform::kingdoms().id;
    const fs::path graphics = user / "Graphics";

    // No Graphics folder, then one that holds no pack.
    OA_CHECK(oa::app::graphics_pack_rows(user, totala).empty());
    fs::create_directories(graphics / "loose");
    OA_CHECK(oa::app::graphics_pack_rows(user, totala).empty());
    OA_CHECK(oa::app::graphics_pack_rows(user, kingdoms).empty());

    // A pack that names no game is the base game's: Total Annihilation's.
    write_manifest(graphics / "b-units", manifest("units", "Better units", "1.2.3", ""));
    auto rows = oa::app::graphics_pack_rows(user, totala);
    OA_CHECK(rows.size() == 1);
    if (rows.size() == 1) {
        OA_CHECK(rows[0].id == "units");
        OA_CHECK(rows[0].name == "Better units");
        OA_CHECK(rows[0].version == "1.2.3");
    }
    OA_CHECK(oa::app::graphics_pack_rows(user, kingdoms).empty());

    // A pack for the other game has a row only there.
    write_manifest(
        graphics / "c-stone",
        manifest("stone", "Stone and ice", "2.0", "supportedGames: [kingdoms]\n")
    );
    OA_CHECK(
        ids_of(oa::app::graphics_pack_rows(user, totala)) == std::vector<std::string>{"units"}
    );
    rows = oa::app::graphics_pack_rows(user, kingdoms);
    OA_CHECK(rows.size() == 1);
    if (rows.size() == 1) {
        OA_CHECK(rows[0].id == "stone" && rows[0].name == "Stone and ice");
        OA_CHECK(rows[0].version == "2.0");
    }

    // One for both games has a row in each, after the folders before it.
    write_manifest(
        graphics / "d-both",
        manifest("both", "Both games", "0.9", "supportedGames: [totala, kingdoms]\n")
    );
    OA_CHECK(
        ids_of(oa::app::graphics_pack_rows(user, totala)) ==
        (std::vector<std::string>{"units", "both"})
    );
    OA_CHECK(
        ids_of(oa::app::graphics_pack_rows(user, kingdoms)) ==
        (std::vector<std::string>{"stone", "both"})
    );

    // A manifest that cannot be read, and a second folder of an id already
    // listed, add no row. A name that is no game lists nothing.
    write_manifest(graphics / "a-broken", "oagfx: 2\n");
    write_manifest(graphics / "e-units-again", manifest("units", "Units again", "9.9", ""));
    rows = oa::app::graphics_pack_rows(user, totala);
    OA_CHECK(ids_of(rows) == (std::vector<std::string>{"units", "both"}));
    OA_CHECK(rows.size() == 2 && rows[0].name == "Better units");
    OA_CHECK(oa::app::graphics_pack_rows(user, "nope").empty());
}

/// The packs that are off: none until set, then in order with each id once.
void check_the_switches() {
    OA_CHECK(oa::app::graphics_packs_off().empty());
    const std::vector<std::string> chosen{"units", "both", "units"};
    oa::app::set_graphics_packs_off(chosen);
    const std::span<const std::string> off = oa::app::graphics_packs_off();
    OA_CHECK(off.size() == 2);
    OA_CHECK(off.size() == 2 && off[0] == "both" && off[1] == "units");
    oa::app::set_graphics_packs_off({});
    OA_CHECK(oa::app::graphics_packs_off().empty());
}

} // namespace

int main() {
    check_the_rows();
    check_the_switches();
    return oa::test::check_exit_status();
}
