// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_movement.hpp"

#include "oa/data/move_classes/read.hpp"

namespace oa::kingdoms::data::defs_movement {
namespace {

static_assert(move_class_count == oa::data::move_classes::slot_count);
static_assert(move_class_name_capacity == oa::data::move_classes::name_capacity);

void clear_carried_words(MovementClass* record) noexcept {
    record->noted_unit = 0;
    record->near_tick = 0;
    record->far_tick = 0;
}

} // namespace

void reset(MovementTable* table) noexcept {
    oa::data::move_classes::table_init(table);
    for (uint32_t slot = 0; slot < move_class_count; ++slot) {
        table->classes[slot].bad_max_water_depth = oa::data::move_classes::default_max_water_depth;
        table->classes[slot].bad_min_water_depth = oa::data::move_classes::default_min_water_depth;
    }
}

void load_limits(MovementClass* move_class, const formats::tdf::Block* section) noexcept {
    oa::data::move_classes::load_limits(move_class, section);
    move_class->bad_max_water_depth = static_cast<int16_t>(
        formats::tdf::get_int(section, "badmaxwaterdepth", move_class->max_water_depth)
    );
    move_class->bad_min_water_depth = static_cast<int16_t>(
        formats::tdf::get_int(section, "badminwaterdepth", move_class->min_water_depth)
    );
    clear_carried_words(move_class);
}

void load_table(MovementTable* table, formats::tdf::Document* document) noexcept {
    reset(table);
    if (document == nullptr || document->root == nullptr)
        return;
    oa::data::move_classes::table_load(
        table, document, [](MovementClass* record, const formats::tdf::Block* section) {
            load_limits(record, section);
        }
    );
}

bool load_text(
    const char* text, uint32_t length, MovementTable* table, formats::tdf::ParseError* error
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

int find(const MovementTable* table, const char* name) noexcept {
    if (table == nullptr || name == nullptr)
        return -1;
    return oa::data::move_classes::find_name(table, name);
}

} // namespace oa::kingdoms::data::defs_movement
