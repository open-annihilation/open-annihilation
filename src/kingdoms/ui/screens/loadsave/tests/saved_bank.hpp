// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A disposable bank for the installed menu and application input journeys.
#pragma once

#include "oa/kingdoms/data/persist/sight_grid.hpp"
#include "oa/test/check.hpp"

#include <filesystem>
#include <fstream>

namespace oa::kingdoms::ui::screens_loadsave::test {
namespace bank = oa::data::save_bank;

/// Writes a saved game with a small radar image to a scratch profile.
/// @param path file to create
/// @param side displayed faction
/// @param map displayed map label
/// @param mission mission file to validate on load
/// @param first low byte of the first radar sample
/// @param last high byte of the last radar sample
inline void write_bank(
    const std::filesystem::path& path,
    const char* side,
    const char* map,
    const char* mission,
    uint8_t first,
    uint8_t last = 12
) {
    bank::Bank account{};
    OA_CHECK(bank::bank_reset(&account));
    (void)bank::bank_open_account(&account, "Summary");
    OA_CHECK(bank::bank_set_text(&account, "Side", side));
    OA_CHECK(bank::bank_set_text(&account, "Map", map));
    OA_CHECK(bank::bank_set_text(&account, "Mission", mission));
    OA_CHECK(bank::bank_set_int(&account, "Game Time", 111690));
    OA_CHECK(bank::bank_set_int(&account, "BetweenMissions", 0));
    OA_CHECK(bank::bank_set_int(&account, "MaxUnits", 321));
    OA_CHECK(bank::bank_set_text(&account, "Campaign", "the iron plague.tdf"));
    OA_CHECK(!bank::bank_open_blob_name(&account, "Radar Image"));
    uint8_t radar[] = {2, 0, 0, 0, 3, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, last};
    radar[8] = first;
    OA_CHECK(bank::bank_blob_write(&account, radar, 20) == 20);
    bank::ByteImage image{};
    OA_CHECK(
        bank::bank_write_image(
            &account, "Kingdoms Saved Game v1", false, &image, data::persist::bank_layout
        )
    );
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(image.data), image.size);
    file.close();
    OA_CHECK(file.good());
    bank::byte_image_free(&image);
    bank::bank_destroy(&account);
}

} // namespace oa::kingdoms::ui::screens_loadsave::test
