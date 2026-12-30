// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms installation's font pictures, kerning tables and palettes,
// and the widths of twenty captions from the interface flow map.

#include "oa/formats/fnt.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdio>
#include <string>
#include <string_view>

namespace {

struct Caption {
    const char* file = nullptr;
    const char* text = nullptr;
    int32_t width = 0;
};

// Twenty captions, each a control label in the interface flow map, and the
// width layout_width gives for that font once the shipped table is applied.
constexpr Caption captions[] = {
    {"fonts/lombardic (cd).gaf",
     "You are about to exit the Darien Crusades.  Are you sure you want to do this?",
     586},
    {"fonts/times new roman (100).gaf",
     "Custom gatherings require at least one player. Empty gatherings will need to be recreated.",
     524},
    {"fonts/times new roman (100).gaf",
     "Chat:Adj space 'tween the name&mesg name is adj&chat follows",
     374},
    {"fonts/times new roman (100b).gaf", "Player Name", 68},
    {"fonts/times new roman (100b).gaf", "Game Time:", 65},
    {"fonts/font48.gaf", "Paused", 205},
    {"fonts/decorativesm.gaf", "Victory", 141},
    {"fonts/decorativesm.gaf", "Defeat", 127},
    {"fonts/bodfontbody.gaf", "HAPTER", 104},
    {"fonts/boneyard_heading.gaf", "House Name Goes Here", 271},
    {"fonts/boneyard_heading.gaf", "News and Information", 261},
    {"fonts/boneyard_heading.gaf", "Boneyards Help", 188},
    {"fonts/ig_times new roman (100).gaf", "HelpText", 42},
    {"fonts/b_times new roman (100).gaf", "Games in Progress:", 109},
    {"fonts/b_times new roman (100).gaf", "Players in Chat:", 90},
    {"fonts/b_times new roman (100).gaf", "Games Forming:", 91},
    {"fonts/b_times new roman (100b).gaf", "Checking Crusade Status...", 148},
    {"fonts/times new roman (100).gaf", "500", 21},
    {"fonts/lombardic (cd).gaf", "Message from Jellopolis", 187},
    {"fonts/times new roman (100).gaf", "Team 1", 40},
};

} // namespace

int main() {
    const auto folder =
        oa::test::require_kingdoms_game_directory("Kingdoms fonts and kerning tables");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());

    const auto gafs = store.find("fonts\\*.gaf");
    const auto tables = store.find("fonts\\*.tdf");
    std::size_t gaf_count = 0;
    std::size_t table_count = 0;
    std::size_t with_table = 0;
    std::size_t with_palette = 0;
    for (const auto& entry : gafs) {
        if (entry.directory)
            continue;
        ++gaf_count;
        const auto path = std::string("fonts/") + entry.name;
        const auto font = oa::formats::fnt::load_text_font(store, path);
        if (!font.ok()) {
            std::fprintf(stderr, "font %s: %s\n", path.c_str(), font.error.message);
            OA_CHECK(font.ok());
            continue;
        }
        if (font.value->kerning.present)
            ++with_table;
        if (font.value->palette)
            ++with_palette;
        OA_CHECK(font.value->gaf_backed);
    }
    for (const auto& entry : tables) {
        if (!entry.directory)
            ++table_count;
    }
    OA_CHECK(gaf_count == 13);
    OA_CHECK(table_count == 11);
    OA_CHECK(with_table == 11);
    OA_CHECK(with_palette == 13);

    for (const auto& caption : captions) {
        const auto font = oa::formats::fnt::load_text_font(store, caption.file);
        OA_CHECK(font.ok());
        if (!font.ok())
            continue;
        const auto width = oa::formats::fnt::layout_width(*font.value, caption.text);
        OA_CHECK(width == caption.width);
    }
    return oa::test::check_exit_status();
}
