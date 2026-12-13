// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/defs/move_classes.hpp"

#include "oa/data/defs/layout.hpp"
#include "oa/data/move_classes/read.hpp"

namespace oa::data::defs {
namespace {

static_assert(OA_MOVE_CLASS_COUNT == move_classes::slot_count);
static_assert(move_class_name_capacity == move_classes::name_capacity);

} // namespace

void move_class_init_defaults(MoveClass* move_class) noexcept {
    move_classes::init_defaults(move_class);
}

void move_class_load(MoveClass* move_class, const formats::tdf::Block* section) noexcept {
    move_classes::load_limits(move_class, section);
}

void move_class_table_init(MoveClassTable* table) noexcept {
    move_classes::table_init(table);
}

void move_class_table_load(MoveClassTable* table, formats::tdf::Document* moveinfo) noexcept {
    move_classes::table_load(table, moveinfo);
}

bool load_move_classes(
    const Files* files, MoveClassTable* table, const char* variant, formats::tdf::ParseError* error
) noexcept {
    move_class_table_init(table);
    char path[path_capacity];
    build_variant_path(
        files,
        path,
        sizeof path,
        directory_name(DataDirectory::gamedata),
        "moveinfo",
        "tdf",
        variant
    );
    formats::tdf::Document document;
    formats::tdf::document_init(&document);
    const bool loaded = load_tdf_file(files, path, &document, error);
    if (loaded)
        move_class_table_load(table, &document);
    formats::tdf::document_free(&document);
    return loaded;
}

int move_class_find(const MoveClassTable* table, const char* name) noexcept {
    return move_classes::find_name(table, name);
}

} // namespace oa::data::defs
