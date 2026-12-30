// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads fonts/font48.tdf from the Kingdoms installation and pins its kerning
// numbers. Without the installation the test skips.

#include "oa/formats/fnt.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <string_view>

namespace {

int32_t stored_adjustment(const oa::formats::fnt::KerningTable& table, char first, char second) {
    const auto key = static_cast<uint16_t>(
        (static_cast<uint16_t>(static_cast<unsigned char>(first)) << 8) |
        static_cast<unsigned char>(second)
    );
    const auto found = table.pairs.find(key);
    OA_CHECK(found != table.pairs.end());
    if (found == table.pairs.end())
        return 0;
    return found->second;
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("font48 kerning");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto file = store.read_if_present("fonts/font48.tdf");
    OA_CHECK(file.has_value());
    if (!file)
        return oa::test::check_exit_status();
    const auto text =
        std::string_view(reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size());
    const auto table = oa::formats::fnt::parse_kerning_table(text);
    OA_CHECK(table.ok());
    if (!table.ok())
        return oa::test::check_exit_status();
    OA_CHECK(table.value->present);
    OA_CHECK(table.value->tracking == 2);
    OA_CHECK(table.value->numeral_tracking == 0);
    OA_CHECK(table.value->pairs.size() == 30);
    OA_CHECK(stored_adjustment(*table.value, 'H', 'e') == -5);
    // The table names it twice. The later value is the one kept.
    OA_CHECK(stored_adjustment(*table.value, 'i', 't') == -3);
    OA_CHECK(stored_adjustment(*table.value, 'r', 'y') == -9);
    OA_CHECK(stored_adjustment(*table.value, 'D', 'e') == 1);
    return oa::test::check_exit_status();
}
