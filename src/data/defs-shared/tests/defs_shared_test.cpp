// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared TranslationTable, flag keys, YardMap compiler and footprint helpers.
#include "oa/data/defs_shared/flag_keys.hpp"
#include "oa/data/defs_shared/translation_table.hpp"
#include "oa/data/defs_shared/yard_map.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <string>

namespace {

using oa::data::defs_shared::FlagKey;
using oa::data::defs_shared::TranslationRules;
using oa::data::defs_shared::TranslationTable;
using oa::data::defs_shared::YardCode;
using oa::data::defs_shared::YardCodes;
using oa::data::defs_shared::compile_yard_map;
using oa::data::defs_shared::footprint_max;
using oa::data::defs_shared::footprint_min;
using oa::data::defs_shared::read_flags;
using oa::data::defs_shared::translation_table_adopt_language;
using oa::data::defs_shared::translation_table_find_source;
using oa::data::defs_shared::translation_table_free;
using oa::data::defs_shared::translation_table_has_language;
using oa::data::defs_shared::translation_table_include;
using oa::data::defs_shared::translation_table_init;
using oa::data::defs_shared::translation_table_set;
using oa::data::defs_shared::translation_table_translate;
using oa::data::defs_shared::translation_text_capacity;
using oa::data::defs_shared::wrapping_add;
using oa::data::defs_shared::wrapping_sub;

void translation_table_respects_rules() {
    TranslationTable table{};
    table.language[0] = 'X';
    table.count = 7;
    table.capacity = 9;
    translation_table_init(&table);
    OA_CHECK(table.language[0] == '\0');
    OA_CHECK(table.count == 0);
    OA_CHECK(table.capacity == 0);
    OA_CHECK(sizeof table.language == 0x100);
    OA_CHECK(translation_text_capacity == 0x100);

    // Language name is cut at 255 bytes (translation_text_capacity - 1).
    const std::string long_lang(300, 'L');
    translation_table_adopt_language(&table, long_lang.c_str());
    OA_CHECK(std::strlen(table.language) == 255);

    translation_table_adopt_language(&table, "French");
    OA_CHECK(translation_table_has_language(&table, "FRENCH"));
    OA_CHECK(!translation_table_has_language(&table, "German"));

    // Byte-capped rule with empty-wording preservation and empty-source skip.
    const TranslationRules capped{
        .text_limit = 4,
        .utf8_boundaries = false,
        .skip_empty_source = true,
    };
    OA_CHECK(translation_table_set(&table, "Alpha", "123456", capped));
    OA_CHECK(std::strcmp(translation_table_translate(&table, "Alph"), "1234") == 0);
    // Exact-length source and translation stay intact.
    OA_CHECK(translation_table_set(&table, "Beta", "5678", capped));
    OA_CHECK(std::strcmp(translation_table_translate(&table, "Beta"), "5678") == 0);
    // Empty wording keeps the earlier value.
    OA_CHECK(translation_table_set(&table, "Alph", "", capped));
    OA_CHECK(std::strcmp(translation_table_translate(&table, "Alph"), "1234") == 0);
    // Empty source is ignored.
    OA_CHECK(translation_table_set(&table, "", "ignored", capped));
    OA_CHECK(table.count == 2);

    // UTF-8 boundary rule avoids cutting inside a two-byte sequence (e-acute: 0xC3 0xA9).
    const TranslationRules utf8_rules{
        .text_limit = 4,
        .utf8_boundaries = true,
        .skip_empty_source = false,
    };
    OA_CHECK(translation_table_set(&table, "Key", "abc\xC3\xA9", utf8_rules));
    OA_CHECK(std::strcmp(translation_table_translate(&table, "Key"), "abc") == 0);

    // Reverse lookup matches index 0 as well as later entries, ignoring ASCII case.
    OA_CHECK(std::strcmp(translation_table_find_source(&table, "1234"), "Alph") == 0);
    OA_CHECK(std::strcmp(translation_table_find_source(&table, "ABC"), "Key") == 0);
    OA_CHECK(translation_table_find_source(&table, "missing") == nullptr);
    OA_CHECK(translation_table_find_source(&table, nullptr) == nullptr);
    OA_CHECK(translation_table_translate(&table, nullptr) == nullptr);

    // Null and empty documents are safe no-ops; valid documents load entries.
    OA_CHECK(translation_table_include(&table, nullptr, utf8_rules));
    oa::formats::tdf::Document empty_doc{};
    oa::formats::tdf::document_init(&empty_doc);
    OA_CHECK(translation_table_include(&table, &empty_doc, utf8_rules));
    oa::formats::tdf::document_free(&empty_doc);

    oa::formats::tdf::OwnedDocument doc;
    const std::string tdf = "[One]{french=Un;}[Two]{french=;}";
    OA_CHECK(
        oa::formats::tdf::parse_text(
            doc.get(), tdf.data(), static_cast<uint32_t>(tdf.size()), false, nullptr
        )
    );
    OA_CHECK(translation_table_include(&table, doc.get(), utf8_rules));
    OA_CHECK(std::strcmp(translation_table_translate(&table, "One"), "Un") == 0);
    OA_CHECK(std::strcmp(translation_table_translate(&table, "Two"), "Two") == 0);

    translation_table_free(&table);
    OA_CHECK(table.count == 0);
    OA_CHECK(table.language[0] == '\0');
}

void yard_map_compiles_with_game_code_tables() {
    static constexpr YardCode ta_entries[] = {{'G', 0x8f}, {'o', 0x2f}, {'.', 0x00}};
    static constexpr YardCode kg_entries[] = {{'S', 0x8f}, {'o', 0x2f}, {'.', 0x00}};
    constexpr YardCodes ta_codes{ta_entries};
    constexpr YardCodes kg_codes{kg_entries};

    // Short map repeats its last recognised symbol; unrecognised symbols act as separators.
    std::array<uint8_t, 4> ta_cells{};
    compile_yard_map("G o", 2, 2, ta_cells.data(), ta_codes);
    OA_CHECK(ta_cells[0] == 0x8f);
    OA_CHECK(ta_cells[1] == 0x2f);
    OA_CHECK(ta_cells[2] == 0x2f);
    OA_CHECK(ta_cells[3] == 0x2f);

    std::array<uint8_t, 4> kg_cells{};
    compile_yard_map("S.o", 2, 2, kg_cells.data(), kg_codes);
    OA_CHECK(kg_cells[0] == 0x8f);
    OA_CHECK(kg_cells[1] == 0x00);
    OA_CHECK(kg_cells[2] == 0x2f);
    OA_CHECK(kg_cells[3] == 0x2f);

    // Unrecognised map, zero dimensions and null buffer are safe no-ops.
    std::array<uint8_t, 2> empty{};
    compile_yard_map("   ", 2, 1, empty.data(), ta_codes);
    OA_CHECK(empty[0] == 0 && empty[1] == 0);
    compile_yard_map("G", 2, 0, empty.data(), ta_codes);
    OA_CHECK(empty[0] == 0 && empty[1] == 0);
    compile_yard_map("G", 2, 1, nullptr, ta_codes);
}

void footprint_and_wrapping_match_32bit_rules() {
    OA_CHECK(footprint_min(4) == -0x200000);
    OA_CHECK(footprint_max(4) == 0x200000);
    // 2048 cells wraps to 0x80000000 (-2147483648), halved toward zero -> -0x40000000.
    OA_CHECK(footprint_max(2048) == -0x40000000);
    OA_CHECK(footprint_min(2048) == -0x40000000);
    OA_CHECK(wrapping_add(0x7fffffff, 1) == static_cast<int32_t>(0x80000000u));
    OA_CHECK(wrapping_sub(static_cast<int32_t>(0x80000000u), 1) == 0x7fffffff);
}

// A flag key keeps the lowest bit of its integer, so 2 is off, and 3 and -1 are on.
void flag_keys_keep_the_lowest_bit() {
    oa::formats::tdf::OwnedDocument document;
    OA_CHECK(document.parse("[UNIT]{two=2;three=3;minus=-1;off=0;}", nullptr));
    const oa::formats::tdf::Block* block = oa::formats::tdf::find_child(document.root(), "UNIT");
    OA_CHECK(block != nullptr);
    constexpr FlagKey keys[] = {
        {"two", 0x01},
        {"three", 0x02},
        {"minus", 0x04},
        {"off", 0x08, 1},
        {"absent", 0x10},
        {"absent", 0x20, 1},
    };
    OA_CHECK(read_flags(block, keys, 0) == 0x26u);
    // A bit that is on goes off, and a bit no key names stays.
    OA_CHECK(read_flags(block, keys, 0x8000003fu) == 0x80000026u);
    OA_CHECK(read_flags(block, {}, 0x15u) == 0x15u);
}

} // namespace

int main() {
    flag_keys_keep_the_lowest_bit();
    translation_table_respects_rules();
    yard_map_compiles_with_game_code_tables();
    footprint_and_wrapping_match_32bit_rules();
    return oa::test::check_exit_status();
}
