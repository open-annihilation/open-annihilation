// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/defs/unit_catalog.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/defs/sides.hpp"

#include "oa/data/defs/unit_records.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/base/text.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::data::defs {
namespace {

// GadgetType::hot_surface. A font, a file or an image has no click.
constexpr uint8_t build_page_hot_surface = 6;

// The GUI record stores active as a signed byte and the sizes as signed words.
int gui_low_i8(int value) noexcept {
    return static_cast<int8_t>(static_cast<uint8_t>(static_cast<uint32_t>(value) & 0xffu));
}

int gui_low_i16(int value) noexcept {
    return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(value) & 0xffffu));
}

} // namespace

BuildPageControl build_page_control(const char* name) noexcept {
    if (name == nullptr)
        return BuildPageControl::none;
    if (std::strstr(name, "PREV") != nullptr)
        return BuildPageControl::previous;
    if (std::strstr(name, "NEXT") != nullptr)
        return BuildPageControl::next;
    if (std::strstr(name, "ORDERS") != nullptr)
        return BuildPageControl::orders;
    if (std::strstr(name, "BUILD") != nullptr)
        return BuildPageControl::build;
    return BuildPageControl::none;
}

bool build_page_unit_gadget(
    int active, uint8_t type, int width, int height, bool grayed, const char* name
) noexcept {
    if (name == nullptr || gui_low_i8(active) == 0 || type > build_page_hot_surface ||
        gui_low_i16(width) <= 0 || gui_low_i16(height) <= 0 || grayed)
        return false;
    return build_page_control(name) == BuildPageControl::none;
}

namespace {

constexpr std::size_t key_capacity = 0x20;

struct NameList {
    char (*names)[path_capacity];
    uint32_t count{};
    uint32_t capacity{};
    bool failed{};
};

void collect_name(void* user, const char* name) {
    auto* list = static_cast<NameList*>(user);
    if (list->failed)
        return;
    if (list->count == list->capacity) {
        const uint32_t grown = list->capacity == 0 ? 64u : list->capacity * 2u;
        if (grown > max_download_files) {
            list->failed = true;
            return;
        }
        auto* names = static_cast<char (*)[path_capacity]>(
            std::realloc(list->names, sizeof *list->names * grown)
        );
        if (names == nullptr) {
            list->failed = true;
            return;
        }
        list->names = names;
        list->capacity = grown;
    }
    oa::base::text::copy_padded(list->names[list->count], name, path_capacity - 1);
    list->names[list->count][path_capacity - 1] = '\0';
    ++list->count;
}

/// Frees the download menu table and clears its pointer and count.
///
/// @param[in,out] downloads table to release
void download_menu_table_free(DownloadMenuTable* downloads) noexcept {
    std::free(downloads->groups);
    downloads->groups = nullptr;
    downloads->count = 0;
}

// Section i of one DOWNLOAD file: the entry names the first unit whose unitname matches UNITMENU.
// An entry whose UNITMENU is missing or names no unit is left zeroed.
void load_download_entry(
    const formats::tdf::Block* section, const UnitDefTables* tables, DownloadMenuEntry& entry
) noexcept {
    char builder[key_capacity];
    if (!formats::tdf::get_string(section, "UNITMENU", builder, sizeof builder, ""))
        return;
    for (uint32_t index = 0; index < tables->count; ++index) {
        if (formats::tdf::compare_nocase(tables->records[index].unit_name, builder) != 0)
            continue;
        entry.builder_index = static_cast<uint16_t>(index);
        entry.menu = static_cast<uint8_t>(formats::tdf::get_int(section, "MENU", 0));
        entry.button = static_cast<uint8_t>(formats::tdf::get_int(section, "BUTTON", 0));
        formats::tdf::get_string(
            section, "UNITNAME", entry.unit_name, download_unit_name_capacity, ""
        );
        return;
    }
}

constexpr uint8_t menu_gadget_panel = 0;
constexpr uint8_t menu_gadget_button = 1;
constexpr uint32_t menu_first_build_button = 4;
constexpr uint32_t menu_name_capacity = 33;
// gui_layout::limit::name_bytes. A page file's name is this many characters.
constexpr std::size_t menu_gui_name_bytes = 15;
constexpr uint32_t menu_page_gadgets = 1024;

struct MenuGadget {
    uint8_t type{};
    int active{};
    int width{};
    int height{};
    bool grayed{};
    char name[menu_name_capacity]{};
};

struct MenuIds {
    uint16_t* data{};
    uint32_t count{};
    uint32_t capacity{};
    bool failed{};
};

void menu_ids_free(MenuIds* ids) noexcept {
    std::free(ids->data);
    ids->data = nullptr;
    ids->count = 0;
    ids->capacity = 0;
}

void menu_ids_push(MenuIds* ids, uint16_t value) noexcept {
    if (ids->failed)
        return;
    if (ids->count == ids->capacity) {
        if (ids->capacity > (0xffffffffu / 2u)) {
            ids->failed = true;
            return;
        }
        const uint32_t grown = ids->capacity == 0 ? 64u : ids->capacity * 2u;
        const std::size_t bytes = sizeof(uint16_t) * static_cast<std::size_t>(grown);
        if (bytes / sizeof(uint16_t) != grown) {
            ids->failed = true;
            return;
        }
        auto* next = static_cast<uint16_t*>(std::realloc(ids->data, bytes));
        if (next == nullptr) {
            ids->failed = true;
            return;
        }
        ids->data = next;
        ids->capacity = grown;
    }
    ids->data[ids->count++] = value;
}

bool menu_holds(const uint16_t* ids, uint32_t count, uint16_t id) noexcept {
    for (uint32_t index = 0; index < count; ++index)
        if (ids[index] == id)
            return true;
    return false;
}

/// True when the bytes hold a zero. A compiled GUI does, and the HUD does not draw it.
bool text_has_nul(const uint8_t* data, uint32_t size) noexcept {
    for (uint32_t index = 0; index < size; ++index)
        if (data[index] == 0)
            return true;
    return false;
}

/// Copies a fixed field into a zero-terminated buffer.
void copy_field(char* out, std::size_t capacity, const char* text, std::size_t text_size) noexcept {
    if (capacity == 0)
        return;
    const std::size_t kept = capacity - 1 < text_size ? capacity - 1 : text_size;
    oa::base::text::copy_padded(out, text, kept);
    out[kept] = '\0';
}

/// The download-page stem prefix: the matching side's name prefix, or the
/// unit's own side text when no side matches.
void download_prefix(
    const UnitDef& unit, const SideTable* sides, char* out, std::size_t capacity
) noexcept {
    char side_name[sizeof unit.side + 1];
    copy_field(side_name, sizeof side_name, unit.side, sizeof unit.side);
    if (sides != nullptr) {
        for (uint32_t side_index = 0; side_index < sides->count; ++side_index) {
            const Side* side = side_at(*sides, side_index);
            if (side == nullptr)
                continue;
            char recorded[sizeof side->name + 1];
            char prefix[sizeof side->name_prefix + 1];
            copy_field(recorded, sizeof recorded, side->name, sizeof side->name);
            copy_field(prefix, sizeof prefix, side->name_prefix, sizeof side->name_prefix);
            const bool named =
                side_name[0] != '\0' && (formats::tdf::compare_nocase(side_name, recorded) == 0 ||
                                         formats::tdf::compare_nocase(side_name, prefix) == 0);
            if (!named || prefix[0] == '\0')
                continue;
            copy_field(out, capacity, prefix, sizeof prefix);
            return;
        }
    }
    copy_field(out, capacity, side_name, sizeof side_name);
}

/// Reads one GUI the way the build page does. `shown` is false when the HUD
/// would not draw the file. Returns false only when out of memory.
bool read_menu_gadgets(
    const formats::tdf::Document* document, MenuGadget** gadgets, uint32_t* count, bool* shown
) noexcept {
    *gadgets = nullptr;
    *count = 0;
    *shown = false;
    const uint32_t children = formats::tdf::child_count(document->root);
    if (children == 0 || children > menu_page_gadgets)
        return true;
    auto* parsed = static_cast<MenuGadget*>(std::calloc(children, sizeof(MenuGadget)));
    if (parsed == nullptr)
        return false;
    for (uint32_t gadget_index = 0; gadget_index < children; ++gadget_index) {
        const formats::tdf::Block* gadget = formats::tdf::child_at(document->root, gadget_index);
        const formats::tdf::Block* common = formats::tdf::find_child(gadget, "COMMON");
        if (common == nullptr) {
            std::free(parsed);
            return true;
        }
        MenuGadget& slot = parsed[gadget_index];
        const auto id = static_cast<uint32_t>(formats::tdf::get_int(common, "id", 0));
        slot.type = static_cast<uint8_t>(id & 0xffu);
        slot.active = formats::tdf::get_int(common, "active", 0);
        slot.width = formats::tdf::get_int(common, "width", 0);
        slot.height = formats::tdf::get_int(common, "height", 0);
        // grayedout is a button field. A label's copy is ignored, as the HUD's is.
        slot.grayed = slot.type == menu_gadget_button &&
                      (formats::tdf::get_int(gadget, "grayedout", 0) & 1) != 0;
        formats::tdf::get_string(common, "name", slot.name, menu_gui_name_bytes + 1, "");
    }
    if (parsed[0].type != menu_gadget_panel) {
        std::free(parsed);
        return true;
    }
    *gadgets = parsed;
    *count = children;
    *shown = true;
    return true;
}

enum class MenuPage : uint8_t { missing, unshown, ready, no_memory };

MenuPage open_menu_page(
    const Files* files, const char* variant, const char* stem, MenuGadget** gadgets, uint32_t* count
) noexcept {
    *gadgets = nullptr;
    *count = 0;
    if (stem == nullptr || stem[0] == '\0' || files == nullptr || files->read == nullptr)
        return MenuPage::missing;
    char path[path_capacity];
    build_variant_path(
        files, path, sizeof path, directory_name(DataDirectory::guis), stem, "GUI", variant
    );
    uint8_t* data = nullptr;
    uint32_t size = 0;
    bool from_archive = false;
    if (!files->read(files->context, path, &data, &size, &from_archive) || size == 0 ||
        data == nullptr) {
        if (data != nullptr && files->release != nullptr)
            files->release(files->context, data);
        return MenuPage::missing;
    }
    const bool binary = text_has_nul(data, size);
    if (files->release != nullptr)
        files->release(files->context, data);
    if (binary)
        return MenuPage::unshown;
    formats::tdf::Document document;
    formats::tdf::document_init(&document);
    const bool parsed = load_tdf_file(files, path, &document, nullptr);
    bool shown = false;
    bool stored = true;
    if (parsed)
        stored = read_menu_gadgets(&document, gadgets, count, &shown);
    formats::tdf::document_free(&document);
    if (!stored)
        return MenuPage::no_memory;
    return shown ? MenuPage::ready : MenuPage::unshown;
}

void offer_menu_button(
    const UnitDefTables* tables, MenuIds* offered, const MenuGadget& gadget
) noexcept {
    if (!build_page_unit_gadget(
            gadget.active, gadget.type, gadget.width, gadget.height, gadget.grayed, gadget.name
        ))
        return;
    const uint16_t type_id = unit_defs_type_id(tables->records, tables->count, gadget.name);
    if (type_id == 0 || menu_holds(offered->data, offered->count, type_id))
        return;
    menu_ids_push(offered, type_id);
}

void overlay_download_buttons(
    const UnitDefTables* tables, uint16_t builder, int page, MenuGadget* gadgets, uint32_t count
) noexcept {
    for (uint32_t file_index = 0; file_index < tables->downloads.count; ++file_index) {
        const DownloadMenuGroup& group = tables->downloads.groups[file_index];
        for (int32_t entry_index = 0; entry_index < group.count; ++entry_index) {
            const DownloadMenuEntry& entry = group.entries[entry_index];
            if (entry.builder_index != builder || static_cast<int>(entry.menu) - 1 != page)
                continue;
            // link_button relinks any gadget index and leaves its type alone.
            const uint32_t slot = static_cast<uint32_t>(entry.button) + menu_first_build_button;
            if (slot >= count)
                continue;
            gadgets[slot].grayed = false;
            copy_field(
                gadgets[slot].name,
                sizeof gadgets[slot].name,
                entry.unit_name,
                sizeof entry.unit_name
            );
        }
    }
}

int menu_page_count(uint8_t counted) noexcept {
    if (counted > 1)
        return static_cast<int>(counted) - 1;
    if (counted == 1)
        return 1;
    return 0;
}

void menu_page_stem(char* out, std::size_t size, const UnitDef& unit, uint32_t page) noexcept {
    char name[32];
    std::memcpy(name, unit.unit_name, 31);
    name[31] = '\0';
    std::snprintf(out, size, "%s%u", name, page);
}

} // namespace

void unit_def_tables_init(UnitDefTables* tables) noexcept {
    tables->records = nullptr;
    tables->count = 0;
    unit_def_blocks_init(&tables->blocks);
    category_registry_init(&tables->categories);
    tables->downloads = {nullptr, 0};
    tables->build_menu_runs = nullptr;
    tables->build_menu_run_length = 0;
}

bool unit_def_tables_allocate(UnitDefTables* tables, uint32_t count) noexcept {
    unit_def_tables_free(tables);
    if (count == 0 || count > max_unit_defs)
        return false;
    tables->records = static_cast<UnitDef*>(std::calloc(count, sizeof(UnitDef)));
    if (tables->records == nullptr)
        return false;
    oa::base::text::copy_terminated(tables->records[0].unit_name, reserved_unit_name);
    tables->records[0].flags = OA_UNIT_DEF_FLAG_AVAILABLE;
    tables->count = count;
    return true;
}

void unit_def_tables_free(UnitDefTables* tables) noexcept {
    for (uint32_t index = 1; index < tables->count; ++index) {
        UnitDef& unit = tables->records[index];
        unit.yard_map = 0;
        unit.script = 0;
        if (unit.build_ids != 0) {
            unit.build_id_count = 0;
            unit.build_ids = 0;
        }
    }
    for (uint32_t block = 0; block < tables->blocks.count; ++block)
        std::free(tables->blocks.blocks[block].bytes);
    std::free(tables->blocks.blocks);
    std::free(tables->records);
    category_registry_clear(&tables->categories);
    download_menu_table_free(&tables->downloads);
    std::free(tables->build_menu_runs);
    unit_def_tables_init(tables);
}

uint16_t* unit_def_build_ids(const UnitDefTables* tables, const UnitDef& unit) noexcept {
    return reinterpret_cast<uint16_t*>(unit_def_block(&tables->blocks, unit.build_ids));
}

bool load_build_lists(
    const Files* files,
    const char* variant,
    UnitDefTables* tables,
    const data::limits::BuildLists& lists
) noexcept {
    const uint32_t kept = data::limits::build_list_kept(lists);
    const auto list_bytes = static_cast<uint32_t>(build_list_entries(lists) * sizeof(uint16_t));
    char path[path_capacity];
    build_variant_path(
        files,
        path,
        sizeof path,
        directory_name(DataDirectory::gamedata),
        "sidedata",
        "tdf",
        variant
    );
    formats::tdf::Document sidedata;
    formats::tdf::document_init(&sidedata);
    if (!load_tdf_file(files, path, &sidedata, nullptr)) {
        formats::tdf::document_free(&sidedata);
        return false;
    }
    uint16_t scratch[data::limits::highest_build_list_copy + 1] = {};
    bool allocated = true;
    for (uint32_t index = 1; index < tables->count; ++index) {
        UnitDef& unit = tables->records[index];
        unit.build_id_count = 0;
        unit.build_ids = 0;
        if ((unit.flags & OA_UNIT_DEF_FLAG_BUILDER) == 0)
            continue;
        formats::tdf::reset_cursor(&sidedata);
        if (formats::tdf::select_section(&sidedata, "CANBUILD") &&
            formats::tdf::select_section(&sidedata, unit.unit_name)) {
            const formats::tdf::Block* list = formats::tdf::cursor(&sidedata);
            uint32_t found = 0;
            char key[key_capacity];
            char name[key_capacity];
            for (uint32_t entry = 1;; ++entry) {
                std::snprintf(key, sizeof key, "canbuild%u", entry);
                if (!formats::tdf::get_string(list, key, name, sizeof name, ""))
                    break;
                const uint16_t type_id = unit_defs_type_id(tables->records, tables->count, name);
                if (type_id != 0 && found < kept)
                    scratch[found++] = type_id;
            }
            unit.build_id_count = found;
        }
        unit.build_ids = unit_def_blocks_alloc(&tables->blocks, list_bytes);
        if (unit.build_ids == 0) {
            allocated = false;
            continue;
        }
        std::memcpy(unit_def_build_ids(tables, unit), scratch, kept * sizeof(uint16_t));
    }
    formats::tdf::document_free(&sidedata);
    return allocated;
}

bool load_download_menu(
    const Files* files,
    const char* variant,
    UnitDefTables* tables,
    const data::limits::BuildLists& lists
) noexcept {
    download_menu_table_free(&tables->downloads);
    NameList names{nullptr, 0, 0, false};
    files->list(
        files->context, directory_name(DataDirectory::download), "tdf", collect_name, &names
    );
    if (names.failed) {
        std::free(names.names);
        return false;
    }
    if (names.count != 0) {
        tables->downloads.groups =
            static_cast<DownloadMenuGroup*>(std::calloc(names.count, sizeof(DownloadMenuGroup)));
        if (tables->downloads.groups == nullptr) {
            std::free(names.names);
            return false;
        }
        tables->downloads.count = names.count;
    }
    for (uint32_t file = 0; file < names.count; ++file) {
        DownloadMenuGroup& group = tables->downloads.groups[file];
        char path[path_capacity];
        build_variant_path(
            files,
            path,
            sizeof path,
            directory_name(DataDirectory::download),
            names.names[file],
            "tdf",
            variant
        );
        formats::tdf::Document document;
        formats::tdf::document_init(&document);
        if (load_tdf_file(files, path, &document, nullptr)) {
            for (uint32_t section = 0; section < download_menu_entries; ++section) {
                formats::tdf::reset_cursor(&document);
                if (!formats::tdf::step_entry(&document, section))
                    break;
                group.count = static_cast<int32_t>(section + 1);
                load_download_entry(
                    formats::tdf::cursor(&document), tables, group.entries[section]
                );
            }
        }
        formats::tdf::document_free(&document);
    }
    std::free(names.names);
    for (uint32_t index = 0; index < tables->count; ++index) {
        UnitDef& unit = tables->records[index];
        for (uint32_t file = 0; file < tables->downloads.count; ++file) {
            const DownloadMenuGroup& group = tables->downloads.groups[file];
            for (int32_t entry = 0; entry < group.count; ++entry) {
                const DownloadMenuEntry& button = group.entries[entry];
                if (button.builder_index == static_cast<uint16_t>(index) &&
                    unit.gui_page_count < button.menu)
                    unit.gui_page_count = button.menu;
            }
        }
    }
    mark_downloadable_units(tables);
    append_download_build_ids(tables, lists);
    return true;
}

bool update_unit_def(
    const Files* files,
    UnitDefTables* tables,
    uint16_t type,
    const UnitDefSources& sources,
    const UnitScriptLoader& scripts
) noexcept {
    if (type == 0 || type >= tables->count)
        return false;
    UnitDef& unit = tables->records[type];
    if ((unit.flags & OA_UNIT_DEF_FLAG_AVAILABLE) == 0)
        return false;
    char path[path_capacity];
    build_variant_path(
        files,
        path,
        sizeof path,
        directory_name(DataDirectory::units),
        unit.unit_name,
        unit_extension(),
        nullptr
    );
    if (!load_unit_def(files, path, unit, sources))
        return false;
    build_variant_path(files, path, sizeof path, "scripts", unit.unit_name, "COB", nullptr);
    if (scripts.load != nullptr)
        scripts.load(scripts.context, type, path);
    return true;
}

void mark_downloadable_units(UnitDefTables* tables) noexcept {
    for (uint32_t index = 0; index < tables->count; ++index) {
        UnitDef& unit = tables->records[index];
        for (uint32_t file = 0; file < tables->downloads.count; ++file) {
            const char* name = tables->downloads.groups[file].entries[0].unit_name;
            if (formats::tdf::compare_nocase(unit.unit_name, name) == 0 &&
                (unit.flags & OA_UNIT_DEF_FLAG_DOWNLOADABLE) == 0)
                unit.flags |= OA_UNIT_DEF_FLAG_DOWNLOADABLE;
        }
    }
}

void append_download_build_ids(
    UnitDefTables* tables, const data::limits::BuildLists& lists
) noexcept {
    const uint32_t entries = download_build_list_entries(lists);
    for (uint32_t index = 0; index < tables->count; ++index) {
        UnitDef& unit = tables->records[index];
        uint16_t* list = unit_def_build_ids(tables, unit);
        if (list == nullptr)
            continue;
        for (uint32_t file = 0; file < tables->downloads.count; ++file) {
            const DownloadMenuGroup& group = tables->downloads.groups[file];
            for (int32_t entry = 0; entry < group.count; ++entry) {
                const DownloadMenuEntry& button = group.entries[entry];
                if (button.builder_index != index || unit.build_id_count >= entries)
                    continue;
                const uint16_t type_id =
                    unit_defs_type_id(tables->records, tables->count, button.unit_name);
                if (type_id != 0)
                    list[unit.build_id_count++] = type_id;
            }
        }
    }
}

bool load_build_menus(
    const Files* files, const char* variant, UnitDefTables* tables, const SideTable* sides
) noexcept {
    if (tables == nullptr || (tables->count != 0 && tables->records == nullptr))
        return false;
    std::free(tables->build_menu_runs);
    tables->build_menu_runs = nullptr;
    tables->build_menu_run_length = 0;
    MenuIds runs{};
    bool failed = false;
    for (uint32_t index = 0; index < tables->count && !failed; ++index) {
        const UnitDef& unit = tables->records[index];
        MenuIds offered{};
        char prefix[sizeof unit.side + 1];
        download_prefix(unit, sides, prefix, sizeof prefix);
        const int pages = menu_page_count(unit.gui_page_count);
        for (int page = 1; page <= pages && !offered.failed; ++page) {
            char stem[40];
            menu_page_stem(stem, sizeof stem, unit, static_cast<uint32_t>(page));
            MenuGadget* gadgets = nullptr;
            uint32_t gadget_count = 0;
            MenuPage opened = open_menu_page(files, variant, stem, &gadgets, &gadget_count);
            if (opened == MenuPage::missing) {
                char download_stem[sizeof prefix + 2];
                std::snprintf(download_stem, sizeof download_stem, "%sDL", prefix);
                opened = open_menu_page(files, variant, download_stem, &gadgets, &gadget_count);
            }
            if (opened == MenuPage::no_memory)
                offered.failed = true;
            else if (opened == MenuPage::ready) {
                // The HUD links a download entry when its builder index equals the type id.
                overlay_download_buttons(tables, unit.type_id, page, gadgets, gadget_count);
                // hit_test starts at the first child. The root panel is not a build button.
                for (uint32_t gadget_index = 1; gadget_index < gadget_count; ++gadget_index)
                    offer_menu_button(tables, &offered, gadgets[gadget_index]);
            }
            std::free(gadgets);
        }
        if (offered.failed || offered.count > 0xffffu)
            failed = true;
        else {
            menu_ids_push(&runs, static_cast<uint16_t>(offered.count));
            for (uint32_t slot = 0; slot < offered.count; ++slot)
                menu_ids_push(&runs, offered.data[slot]);
            if (runs.failed)
                failed = true;
        }
        menu_ids_free(&offered);
    }
    if (failed) {
        menu_ids_free(&runs);
        return false;
    }
    if (runs.count == 0) {
        tables->build_menu_runs = static_cast<uint16_t*>(std::malloc(sizeof(uint16_t)));
        if (tables->build_menu_runs == nullptr)
            return false;
        tables->build_menu_run_length = 0;
        return true;
    }
    tables->build_menu_runs = runs.data;
    tables->build_menu_run_length = runs.count;
    return true;
}

} // namespace oa::data::defs
