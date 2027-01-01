// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/build_menu_pages.hpp"

#include "oa/base/text.hpp"
#include "oa/data/defs/files.hpp"
#include "oa/data/defs/layout.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/hud/order_panel.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <new>
#include <span>
#include <variant>
#include <vector>

namespace oa::app {
namespace {

namespace hud = oa::ui::hud;
namespace gui = oa::ui::gui_layout;

/// A file read through the boundary, which is given back when it goes.
struct HeldFile {
    const oa::data::defs::Files* files{};
    uint8_t* data{nullptr};
    uint32_t size{};
    char path[oa::data::defs::path_capacity]{}; ///< the path it was read from

    HeldFile() = default;
    HeldFile(const HeldFile&) = delete;
    HeldFile& operator=(const HeldFile&) = delete;

    ~HeldFile() { release(); }

    /// Gives the bytes back.
    void release() noexcept {
        if (data != nullptr && files != nullptr && files->release != nullptr)
            files->release(files->context, data);
        data = nullptr;
        size = 0;
    }

    /// Reads a file, unless it is the one held.
    ///
    /// @param from the boundary, whose read is set
    /// @param name the file's path
    /// @return true when it has bytes
    bool read(const oa::data::defs::Files& from, const char* name) {
        if (data != nullptr && std::strcmp(path, name) == 0)
            return true;
        release();
        files = &from;
        oa::base::text::copy_terminated(path, name);
        bool archived = false;
        if (from.read(from.context, name, &data, &size, &archived) && data != nullptr && size != 0)
            return true;
        release();
        return false;
    }
};

struct PageRead {
    const oa::data::defs::Files* files{};
    const char* variant{};
    std::vector<oa::data::defs::BuildMenuGadget> gadgets{};
    bool opened{false};
    bool out_of_memory{false};
    HeldFile file{}; ///< the last panel looked for, which is mostly the one loaded next
};

/// Copies `text` into `out` and terminates it. A null text clears `out`.
void copy_name(char* out, std::size_t capacity, const char* text) noexcept {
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
    while (index + 1 < capacity)
        out[++index] = '\0';
}

/// The panel stem: the name with its extension removed.
void panel_stem(char* out, std::size_t capacity, const char* name) noexcept {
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

/// The GUI path the HUD builds for a panel name.
void gui_file_path(
    char* out, std::size_t capacity, const PageRead& page, const char* panel
) noexcept {
    char stem[256];
    panel_stem(stem, sizeof stem, panel);
    oa::data::defs::build_variant_path(
        page.files,
        out,
        capacity,
        oa::data::defs::directory_name(oa::data::defs::DataDirectory::guis),
        stem,
        "GUI",
        page.variant
    );
}

/// Whether the named panel's GUI file has bytes. A zero-size file is missing,
/// as the HUD's page loader treats a file whose size is zero.
bool page_exists(void* user, const char* name) {
    auto& page = *static_cast<PageRead*>(user);
    if (page.files == nullptr || page.files->read == nullptr)
        return false;
    char path[oa::data::defs::path_capacity];
    gui_file_path(path, sizeof path, page, name);
    return page.file.read(*page.files, path);
}

/// Parses the named panel into the page's gadgets. False when it cannot be shown.
bool load_panel(void* user, const char* name, const oa::Unit*, int32_t) {
    auto& page = *static_cast<PageRead*>(user);
    page.gadgets.clear();
    page.opened = false;
    if (page.files == nullptr || page.files->read == nullptr)
        return false;
    char path[oa::data::defs::path_capacity];
    gui_file_path(path, sizeof path, page, name);
    if (!page.file.read(*page.files, path))
        return false;
    try {
        const auto parsed = gui::parse(
            std::span<const uint8_t>(page.file.data, page.file.size), gui::game_translation_lookup()
        );
        if (!parsed.ok() || !parsed.layout)
            return false;
        page.gadgets.reserve(parsed.layout->gadgets.size());
        for (const gui::Gadget& gadget : parsed.layout->gadgets) {
            oa::data::defs::BuildMenuGadget slot{};
            slot.type = static_cast<uint8_t>(gadget.common.type);
            slot.active = gadget.common.active;
            slot.width = gadget.common.width;
            slot.height = gadget.common.height;
            if (const auto* button = std::get_if<gui::ButtonFields>(&gadget.fields))
                slot.grayed = button->grayed_out;
            copy_name(slot.name, sizeof slot.name, gadget.common.name.c_str());
            page.gadgets.push_back(slot);
        }
    } catch (const std::bad_alloc&) {
        page.out_of_memory = true;
        page.gadgets.clear();
        return false;
    } catch (const std::exception&) {
        page.gadgets.clear();
        return false;
    }
    if (page.gadgets.empty())
        return false;
    page.opened = true;
    return true;
}

/// Writes a download entry onto the gadget the HUD's link names.
void link_button(void* user, int32_t index, const char* unit_name) {
    auto& page = *static_cast<PageRead*>(user);
    if (index < 0 || static_cast<std::size_t>(index) >= page.gadgets.size())
        return;
    oa::data::defs::BuildMenuGadget& slot = page.gadgets[static_cast<std::size_t>(index)];
    slot.grayed = false;
    copy_name(slot.name, sizeof slot.name, unit_name);
}

} // namespace

oa::data::defs::BuildMenuPageStatus read_players_menu_page(
    void* context,
    const oa::data::defs::BuildMenuPageQuery* query,
    oa::data::defs::BuildMenuGadget** gadgets,
    uint32_t* count
) noexcept {
    (void)context;
    if (gadgets != nullptr)
        *gadgets = nullptr;
    if (count != nullptr)
        *count = 0;
    if (query == nullptr || query->unit == nullptr || query->files == nullptr ||
        gadgets == nullptr || count == nullptr)
        return oa::data::defs::BuildMenuPageStatus::missing;
    PageRead page{};
    page.files = query->files;
    page.variant = query->variant;
    try {
        oa::Unit unit{};
        unit.id = 1;
        hud::OrderPanelState state{};
        hud::PanelControls controls{};
        hud::PanelLoader loader{};
        loader.user = &page;
        loader.exists = page_exists;
        loader.load = load_panel;
        loader.downloads = query->downloads;
        loader.download_count = query->download_count;
        loader.link_button = link_button;
        char page_name[256];
        hud::format_build_page_name(
            page_name, sizeof page_name, *query->unit, static_cast<uint32_t>(query->page)
        );
        hud::load_build_page(
            state, unit, *query->unit, page_name, query->page, query->side_prefix, controls, loader
        );
    } catch (const std::bad_alloc&) {
        return oa::data::defs::BuildMenuPageStatus::no_memory;
    } catch (const std::exception&) {
        return oa::data::defs::BuildMenuPageStatus::unshown;
    }
    if (page.out_of_memory)
        return oa::data::defs::BuildMenuPageStatus::no_memory;
    if (!page.opened || page.gadgets.empty())
        return oa::data::defs::BuildMenuPageStatus::unshown;
    const std::size_t stored_count = page.gadgets.size();
    if (stored_count > 0xffffffffu)
        return oa::data::defs::BuildMenuPageStatus::no_memory;
    auto* stored = static_cast<oa::data::defs::BuildMenuGadget*>(
        std::malloc(sizeof(oa::data::defs::BuildMenuGadget) * stored_count)
    );
    if (stored == nullptr)
        return oa::data::defs::BuildMenuPageStatus::no_memory;
    std::memcpy(
        stored, page.gadgets.data(), sizeof(oa::data::defs::BuildMenuGadget) * stored_count
    );
    *gadgets = stored;
    *count = static_cast<uint32_t>(stored_count);
    return oa::data::defs::BuildMenuPageStatus::ready;
}

} // namespace oa::app
