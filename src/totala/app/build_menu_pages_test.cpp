// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The players' menu reader and a direct HUD page load name the same units.
#include "oa/app/build_menu_pages.hpp"

#include "oa/base/text.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/data/defs/sides.hpp"
#include "oa/data/defs/unit_catalog.hpp"
#include "oa/data/defs/unit_records.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/hud/order_panel.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace {
namespace defs = oa::data::defs;
namespace hud = oa::ui::hud;
namespace gui = oa::ui::gui_layout;

struct MemoryFile {
    std::string path;
    std::string text;
};

std::string fold_path(std::string path) {
    for (char& letter : path) {
        if (letter == '/')
            letter = '\\';
        else if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter + 32);
    }
    return path;
}

struct MemoryFiles {
    std::vector<MemoryFile> files;

    const MemoryFile* find(const char* path) const {
        const std::string key = fold_path(path);
        for (const MemoryFile& file : files)
            if (fold_path(file.path) == key)
                return &file;
        return nullptr;
    }

    defs::Files view() {
        return defs::Files{
            this,
            [](void* context, const char* path, uint8_t** data, uint32_t* size, bool* archived) {
                const MemoryFile* file = static_cast<MemoryFiles*>(context)->find(path);
                if (file == nullptr)
                    return false;
                *data = static_cast<uint8_t*>(std::malloc(file->text.size() + 1));
                if (*data == nullptr)
                    return false;
                std::memcpy(*data, file->text.data(), file->text.size());
                *size = static_cast<uint32_t>(file->text.size());
                *archived = false;
                return true;
            },
            [](void*, uint8_t* data) { std::free(data); },
            [](void* context, const char* path) {
                return static_cast<MemoryFiles*>(context)->find(path) != nullptr;
            },
            [](void* context,
               const char* directory,
               const char* extension,
               void (*visit)(void*, const char*),
               void* user) {
                const std::string prefix = fold_path(directory) + "\\";
                const std::string suffix = std::string(".") + fold_path(extension);
                for (const MemoryFile& file : static_cast<MemoryFiles*>(context)->files) {
                    const std::string key = fold_path(file.path);
                    if (key.rfind(prefix, 0) == 0 && key.size() > suffix.size() &&
                        key.compare(key.size() - suffix.size(), suffix.size(), suffix) == 0 &&
                        key.find('\\', prefix.size()) == std::string::npos)
                        visit(user, file.path.c_str() + prefix.size());
                }
            },
        };
    }
};

struct PageRead {
    const defs::Files* files{};
    std::vector<defs::BuildMenuGadget> gadgets{};
    bool opened{false};
};

void copy_gadget_name(char* out, std::size_t capacity, const char* text) {
    if (capacity == 0)
        return;
    std::size_t index = 0;
    if (text != nullptr) {
        while (text[index] != '\0' && index + 1 < capacity) {
            out[index] = text[index];
            ++index;
        }
    }
    out[index] = '\0';
}

void panel_stem(char* out, std::size_t capacity, const char* name) {
    if (capacity == 0)
        return;
    out[0] = '\0';
    if (name == nullptr)
        return;
    std::size_t length = 0;
    while (name[length] != '\0' && length + 1 < capacity)
        ++length;
    std::memcpy(out, name, length);
    out[length] = '\0';
    char* dot = nullptr;
    for (char* cursor = out; *cursor != '\0'; ++cursor) {
        if (*cursor == '.')
            dot = cursor;
    }
    if (dot != nullptr)
        *dot = '\0';
}

void gui_file_path(char* out, std::size_t capacity, const PageRead& page, const char* panel) {
    char stem[256]{};
    panel_stem(stem, sizeof stem, panel);
    defs::build_variant_path(
        page.files,
        out,
        capacity,
        defs::directory_name(defs::DataDirectory::guis),
        stem,
        "GUI",
        nullptr
    );
}

bool page_exists(void* user, const char* name) {
    const auto& page = *static_cast<const PageRead*>(user);
    if (page.files == nullptr || page.files->read == nullptr)
        return false;
    char path[defs::path_capacity]{};
    gui_file_path(path, sizeof path, page, name);
    uint8_t* data = nullptr;
    uint32_t size = 0;
    bool archived = false;
    const bool read = page.files->read(page.files->context, path, &data, &size, &archived);
    const bool present = read && data != nullptr && size != 0;
    if (data != nullptr && page.files->release != nullptr)
        page.files->release(page.files->context, data);
    return present;
}

struct HeldFile {
    const defs::Files* files{};
    uint8_t* data{nullptr};

    ~HeldFile() {
        if (data != nullptr && files != nullptr && files->release != nullptr)
            files->release(files->context, data);
    }
};

bool load_panel(void* user, const char* name, const oa::Unit*, int32_t) {
    auto& page = *static_cast<PageRead*>(user);
    page.gadgets.clear();
    page.opened = false;
    if (page.files == nullptr || page.files->read == nullptr)
        return false;
    char path[defs::path_capacity]{};
    gui_file_path(path, sizeof path, page, name);
    HeldFile held{page.files, nullptr};
    uint32_t size = 0;
    bool archived = false;
    if (!page.files->read(page.files->context, path, &held.data, &size, &archived) ||
        held.data == nullptr || size == 0)
        return false;
    const gui::ParseResult parsed =
        gui::parse(std::span<const uint8_t>(held.data, size), gui::game_translation_lookup());
    if (!parsed.ok() || !parsed.layout || parsed.layout->gadgets.empty())
        return false;
    page.gadgets.reserve(parsed.layout->gadgets.size());
    for (const gui::Gadget& gadget : parsed.layout->gadgets) {
        defs::BuildMenuGadget slot{};
        slot.type = static_cast<uint8_t>(gadget.common.type);
        slot.active = gadget.common.active;
        slot.width = gadget.common.width;
        slot.height = gadget.common.height;
        if (const auto* button = std::get_if<gui::ButtonFields>(&gadget.fields))
            slot.grayed = button->grayed_out;
        copy_gadget_name(slot.name, sizeof slot.name, gadget.common.name.c_str());
        page.gadgets.push_back(slot);
    }
    page.opened = true;
    return true;
}

void link_button(void* user, int32_t index, const char* unit_name) {
    auto& page = *static_cast<PageRead*>(user);
    if (index < 0 || static_cast<std::size_t>(index) >= page.gadgets.size())
        return;
    defs::BuildMenuGadget& slot = page.gadgets[static_cast<std::size_t>(index)];
    slot.grayed = false;
    copy_gadget_name(slot.name, sizeof slot.name, unit_name);
}

int menu_pages(uint8_t counted) {
    if (counted > 1)
        return static_cast<int>(counted) - 1;
    if (counted == 1)
        return 1;
    return 0;
}

/// Buildable type ids from hud::load_build_page, not from read_players_menu_page.
std::vector<uint16_t> hud_buildables(
    const defs::Files& files,
    const defs::UnitDefTables& tables,
    const oa::UnitDef& unit,
    const char* prefix
) {
    std::vector<uint16_t> ids;
    const int pages = menu_pages(unit.gui_page_count);
    for (int page = 1; page <= pages; ++page) {
        PageRead read{&files, {}, false};
        oa::Unit builder{};
        builder.id = 1;
        hud::OrderPanelState state{};
        hud::PanelControls controls{};
        hud::PanelLoader loader{};
        loader.user = &read;
        loader.exists = page_exists;
        loader.load = load_panel;
        loader.downloads = tables.downloads.groups;
        loader.download_count = tables.downloads.count;
        loader.link_button = link_button;
        char page_name[256]{};
        hud::format_build_page_name(page_name, sizeof page_name, unit, static_cast<uint32_t>(page));
        hud::load_build_page(state, builder, unit, page_name, page, prefix, controls, loader);
        if (!read.opened)
            continue;
        for (std::size_t index = 1; index < read.gadgets.size(); ++index) {
            const defs::BuildMenuGadget& gadget = read.gadgets[index];
            if (!defs::build_page_unit_gadget(
                    gadget.active,
                    gadget.type,
                    gadget.width,
                    gadget.height,
                    gadget.grayed,
                    gadget.name
                ))
                continue;
            const uint16_t type_id =
                defs::unit_defs_type_id(tables.records, tables.count, gadget.name);
            bool seen = false;
            for (uint16_t kept : ids)
                seen = seen || kept == type_id;
            if (type_id != 0 && !seen)
                ids.push_back(type_id);
        }
    }
    return ids;
}

const uint16_t*
menu_ids(const uint16_t* runs, uint32_t words, uint32_t types, uint32_t type, uint32_t* count) {
    *count = 0;
    const uint16_t* run = runs;
    const uint16_t* end = runs + words;
    for (uint32_t index = 0; index < types && run < end; ++index) {
        const uint32_t listed = *run++;
        const auto present = static_cast<uint32_t>(end - run);
        const uint32_t length = listed < present ? listed : present;
        if (index == type) {
            *count = length;
            return run;
        }
        run += length;
    }
    return nullptr;
}

void players_menu_matches_the_hud_page() {
    std::string sidedata = "[CANBUILD]{[CON]{";
    for (int entry = 1; entry <= 30; ++entry)
        sidedata += "canbuild" + std::to_string(entry) + "=ARMSOLAR;";
    sidedata += "}}";
    const char* page =
        "[GADGET0]{[COMMON]{id=0;name=CON;active=1;width=64;height=20;}totalgadgets=12;}"
        "[GADGET1]{[COMMON]{id=1;name=PREV;active=1;width=64;height=20;}}"
        "[GADGET2]{[COMMON]{id=1;name=NEXT;active=1;width=64;height=20;}}"
        "[GADGET3]{[COMMON]{id=1;name=OK;active=1;width=64;height=20;}}"
        "[GADGET4]{[COMMON]{id=1;name=ARMSOLAR;commonattribs=4;active=1;width=64;height=20;}}"
        "[GADGET5]{[COMMON]{id=1;name=ARMSOLAR;commonattribs=4;active=1;width=64;height=20;}}"
        "[GADGET6]{[COMMON]{id=1;name=ARMONLY;commonattribs=4;active=0;width=64;height=20;}}"
        "[GADGET7]{[COMMON]{id=1;name=ARMLAB;commonattribs=4;active=1;width=64;height=20;}"
        "grayedout=1;}"
        "[GADGET8]{[COMMON]{id=1;name=NOPE;commonattribs=4;active=1;width=64;height=20;}}"
        "[GADGET9]{[COMMON]{id=1;name=PLAIN;commonattribs=0;active=1;width=64;height=20;}}"
        "[GADGET10]{[COMMON]{id=1;name=ARMBUILD;commonattribs=4;active=1;width=64;height=20;}}"
        "[GADGET11]{[COMMON]{id=1;name=ZERO;commonattribs=4;active=1;width=0;height=20;}}"
        "[GADGET12]{[COMMON]{id=7;name=FONTNAME;active=1;width=64;height=20;}}";
    const char* download_page =
        "[GADGET0]{[COMMON]{id=0;name=DL;active=1;width=64;height=20;}}"
        "[GADGET1]{[COMMON]{id=1;name=PREV;active=1;width=64;height=20;}}"
        "[GADGET2]{[COMMON]{id=1;name=NEXT;active=1;width=64;height=20;}}"
        "[GADGET3]{[COMMON]{id=1;name=OK;active=1;width=64;height=20;}}"
        "[GADGET4]{[COMMON]{id=1;name=OLD;active=1;width=64;height=20;}grayedout=1;}"
        "[GADGET5]{[COMMON]{id=5;name=SLOT;active=1;width=64;height=20;}}"
        "[GADGET6]{[COMMON]{id=1;name=ARMLAB;commonattribs=4;active=1;width=64;height=20;}}";
    const char* downloads = "[MENUENTRY1]{UNITMENU=CON; MENU=3; BUTTON=0; UNITNAME=ARMLAB;}"
                            "[MENUENTRY2]{UNITMENU=CON; MENU=3; BUTTON=0; UNITNAME=ARMMEX;}"
                            "[MENUENTRY3]{UNITMENU=CON; MENU=3; BUTTON=1; UNITNAME=BROKEN;}";
    MemoryFiles memory;
    memory.files = {
        {"gamedata\\sidedata.tdf", sidedata},
        {"download\\menus.tdf", downloads},
        {"guis\\CON1.GUI", page},
        {"guis\\ZZDL.GUI", download_page},
        {"guis\\BROKEN1.GUI", "not tdf {{{"},
    };
    const defs::Files files = memory.view();
    defs::UnitDefTables tables;
    defs::unit_def_tables_init(&tables);
    OA_CHECK(defs::unit_def_tables_allocate(&tables, 11));
    const char* names[] = {
        "None",
        "ARMBUILD",
        "ARMLAB",
        "ARMMEX",
        "ARMONLY",
        "ARMSOLAR",
        "BROKEN",
        "CON",
        "FONTNAME",
        "PLAIN",
        "ZERO",
    };
    for (uint16_t index = 0; index < 11; ++index) {
        oa::base::text::copy_terminated(tables.records[index].unit_name, names[index]);
        tables.records[index].type_id = index;
    }
    constexpr uint16_t lab = 2;
    constexpr uint16_t mex = 3;
    constexpr uint16_t solar = 5;
    constexpr uint16_t broken = 6;
    constexpr uint16_t con = 7;
    constexpr uint16_t plain = 9;
    tables.records[con].flags = OA_UNIT_DEF_FLAG_BUILDER;
    tables.records[con].gui_page_count = 2;
    tables.records[broken].gui_page_count = 1;
    oa::base::text::copy_terminated(tables.records[con].side, "Arm");
    defs::SideTable sides{};
    sides.count = 1;
    oa::base::text::copy_terminated(sides.sides[0].name, "Arm");
    oa::base::text::copy_terminated(sides.sides[0].name_prefix, "ZZ");
    OA_CHECK(defs::load_build_lists(&files, nullptr, &tables));
    OA_CHECK(defs::load_download_menu(&files, nullptr, &tables));
    OA_CHECK(tables.records[con].gui_page_count == 3);
    const defs::BuildMenuPageReader closed{};
    OA_CHECK(!defs::load_build_menus(&files, nullptr, &tables, closed, &sides));
    OA_CHECK(tables.build_menu_runs == nullptr);
    OA_CHECK(
        defs::load_build_menus(&files, nullptr, &tables, oa::app::players_menu_reader(), &sides)
    );
    uint32_t count = 0;
    const uint16_t* menu =
        menu_ids(tables.build_menu_runs, tables.build_menu_run_length, tables.count, con, &count);
    const uint16_t expected[] = {solar, plain, mex, broken, lab};
    bool menu_matches = menu != nullptr && count == 5;
    for (uint32_t index = 0; menu_matches && index < count; ++index)
        menu_matches = menu[index] == expected[index];
    if (!menu_matches) {
        std::fprintf(stderr, "stored menu count %u\n", count);
        for (uint32_t index = 0; menu != nullptr && index < count; ++index)
            std::fprintf(stderr, "  %u\n", menu[index]);
    }
    OA_CHECK(menu_matches);
    // ZERO is a unit button written at width 0. The menu keeps that authored
    // size and leaves it off. The HUD would fit a frame before the press rule.
    constexpr uint16_t zero = 10;
    bool omits_authored_zero = menu != nullptr;
    for (uint32_t index = 0; omits_authored_zero && index < count; ++index)
        omits_authored_zero = menu[index] != zero;
    OA_CHECK(omits_authored_zero);
    bool same = true;
    for (uint32_t index = 0; index < tables.count; ++index) {
        const oa::UnitDef& unit = tables.records[index];
        const char* prefix = unit.side[0] == '\0' ? "" : "ZZ";
        const std::vector<uint16_t> hud_ids = hud_buildables(files, tables, unit, prefix);
        uint32_t stored_count = 0;
        const uint16_t* stored = menu_ids(
            tables.build_menu_runs,
            tables.build_menu_run_length,
            tables.count,
            unit.type_id,
            &stored_count
        );
        if (stored == nullptr || stored_count != hud_ids.size()) {
            std::fprintf(
                stderr,
                "hud mismatch %s stored %u hud %zu\n",
                unit.unit_name,
                stored_count,
                hud_ids.size()
            );
            same = false;
            continue;
        }
        for (uint32_t slot = 0; slot < stored_count; ++slot) {
            if (stored[slot] == hud_ids[slot])
                continue;
            std::fprintf(
                stderr,
                "hud mismatch %s at %u stored %u hud %u\n",
                unit.unit_name,
                slot,
                stored[slot],
                hud_ids[slot]
            );
            same = false;
        }
    }
    OA_CHECK(same);
    OA_CHECK(!defs::load_build_menus(&files, nullptr, &tables, closed, &sides));
    OA_CHECK(tables.build_menu_runs != nullptr && tables.build_menu_run_length == 16);
    defs::unit_def_tables_free(&tables);
}

} // namespace

int main() {
    players_menu_matches_the_hud_page();
    return oa::test::check_exit_status();
}
