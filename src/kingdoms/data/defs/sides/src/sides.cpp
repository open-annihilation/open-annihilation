// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_sides.hpp"

#include <cstdlib>
#include <cstdio>
#include <cstring>

namespace oa::kingdoms::data::defs_sides {
namespace {

constexpr std::size_t side_text_capacity = OA_KINGDOMS_SIDE_TEXT_BYTES;
constexpr std::size_t side_prefix_capacity = OA_KINGDOMS_SIDE_PREFIX_BYTES;
constexpr float default_under_attack_delay = 30.0f;

bool separator(char character) noexcept {
    return character == ' ' || character == ',' || character == ';' || character == '\t' ||
           character == '\n';
}

// Copies a present key. An absent key leaves dest untouched and returns false.
bool copy_present(const formats::tdf::Block* block, const char* key, char* dest, std::size_t size) {
    char buffer[side_asset_name_capacity];
    if (size == 0 || size > sizeof buffer)
        return false;
    if (!formats::tdf::get_string(block, key, buffer, size, ""))
        return false;
    std::memcpy(dest, buffer, size);
    return true;
}

void store_tracks(char* field, std::size_t field_size, char* text) noexcept {
    std::size_t count = 0;
    char* cursor = text;
    while (*cursor != '\0' && count + 1 < field_size) {
        while (separator(*cursor))
            ++cursor;
        if (*cursor == '\0')
            break;
        char* start = cursor;
        while (*cursor != '\0' && !separator(*cursor))
            ++cursor;
        const char saved = *cursor;
        *cursor = '\0';
        field[count++] = static_cast<char>(formats::tdf::parse_int(start));
        *cursor = saved;
    }
    if (count < field_size)
        field[count] = '\0';
}

uint32_t fog_of(const formats::tdf::Block* block) noexcept {
    // Absent fog is white. A present colour is three decimal bytes; the stored
    // word keeps red in the high byte and drops anything past blue.
    constexpr uint32_t white = 0x00ffffffu;
    const char* text = formats::tdf::find_value(block, "FogColor");
    if (text == nullptr)
        return white;
    uint8_t channel[3]{};
    const char* cursor = text;
    for (uint8_t& byte : channel) {
        char* end = nullptr;
        const unsigned long value = std::strtoul(cursor, &end, 10);
        byte = static_cast<uint8_t>(value);
        cursor = end == nullptr ? cursor : end;
    }
    return (uint32_t{channel[0]} << 16) | (uint32_t{channel[1]} << 8) | uint32_t{channel[2]};
}

bool take_picture(
    const formats::tdf::Block* block,
    const char* file_key,
    const char* frame_key,
    SidePicture* picture
) {
    char file[side_asset_name_capacity];
    char frame[side_asset_name_capacity];
    if (!formats::tdf::get_string(block, file_key, file, sizeof file, ""))
        return false;
    if (!formats::tdf::get_string(block, frame_key, frame, sizeof frame, ""))
        return false;
    std::memcpy(picture->file, file, sizeof file);
    std::memcpy(picture->frame, frame, sizeof frame);
    return true;
}

void load_side(SideTable* table, uint32_t index, const formats::tdf::Block* block) {
    oa::kingdoms::KingdomsSide* side = &table->sides[index];
    SideAssets* assets = &table->assets[index];
    copy_present(block, "name", side->name, side_text_capacity);
    copy_present(block, "nameprefix", side->nameprefix, side_prefix_capacity);
    copy_present(block, "commander", side->commander, side_text_capacity);
    copy_present(block, "god", side->god, side_text_capacity);
    copy_present(block, "underattack_sound", side->underattack_sound, side_text_capacity);
    side->underattack_delay = static_cast<float>(
        formats::tdf::get_double(block, "underattack_delay", default_under_attack_delay)
    );

    char tracks[side_asset_name_capacity];
    formats::tdf::get_string(block, "musictracks", tracks, sizeof tracks, "");
    store_tracks(side->musictracks, sizeof side->musictracks, tracks);

    formats::tdf::get_string(block, "palette", assets->palette, sizeof assets->palette, "");
    side->palette = side_asset_ref(index, SideAsset::palette);
    side->shade_file = side_asset_ref(index, SideAsset::shade);
    side->blue_file = side_asset_ref(index, SideAsset::blue);
    side->alpha_file = side_asset_ref(index, SideAsset::alpha);

    char build_palette[side_asset_name_capacity];
    formats::tdf::get_string(block, "buildpalette", build_palette, sizeof build_palette, "");
    if (build_palette[0] != '\0') {
        std::memcpy(assets->build_palette, build_palette, sizeof build_palette);
        side->build_palette = side_asset_ref(index, SideAsset::build_palette);
    }

    side->fog_color = fog_of(block);

    if (take_picture(block, "logogaf", "logoart", &assets->logo))
        side->logo = side_asset_ref(index, SideAsset::logo);
    if (take_picture(block, "stonegaf", "stoneanim", &assets->stone))
        side->stone = side_asset_ref(index, SideAsset::stone);
    if (take_picture(block, "frozengaf", "frozenanim", &assets->frozen))
        side->frozen = side_asset_ref(index, SideAsset::frozen);
    if (take_picture(block, "buildsparklygaf", "buildsparklyanim", &assets->build_sparkle))
        side->build_sparkle = side_asset_ref(index, SideAsset::build_sparkle);
    if (take_picture(block, "resurrectsparklygaf", "resurrectsparklyanim", &assets->resurrect))
        side->resurrect_sparkle = side_asset_ref(index, SideAsset::resurrect);
    if (copy_present(block, "nimbus", assets->nimbus, sizeof assets->nimbus))
        side->nimbus = side_asset_ref(index, SideAsset::nimbus);
}

} // namespace

void reset(SideTable* table) noexcept {
    std::memset(static_cast<void*>(table), 0, sizeof *table);
}

void load_table(SideTable* table, const formats::tdf::Document* document) noexcept {
    reset(table);
    if (document == nullptr || document->root == nullptr)
        return;
    for (uint32_t index = 0; index < OA_KINGDOMS_SIDE_SLOT_COUNT; ++index) {
        table->sides[index].side_index = static_cast<int32_t>(index);
        char section[16];
        std::snprintf(section, sizeof section, "SIDE%u", index);
        const formats::tdf::Block* block = formats::tdf::find_child(document->root, section);
        if (block == nullptr) {
            table->count = static_cast<int32_t>(index);
            return;
        }
        load_side(table, index, block);
    }
    table->count = static_cast<int32_t>(OA_KINGDOMS_SIDE_SLOT_COUNT);
}

bool load_text(
    const char* text, uint32_t length, SideTable* table, formats::tdf::ParseError* error
) noexcept {
    reset(table);
    if (text == nullptr || length == 0)
        return false;
    formats::tdf::Document document;
    formats::tdf::document_init(&document);
    const bool parsed = formats::tdf::parse_text(&document, text, length, true, error);
    if (parsed)
        load_table(table, &document);
    formats::tdf::document_free(&document);
    return parsed;
}

void store(oa::kingdoms::KingdomsGame* game, const SideTable* table) noexcept {
    game->side_count = table->count;
    std::memcpy(game->sides, table->sides, sizeof table->sides);
}

} // namespace oa::kingdoms::data::defs_sides
