// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle room and the dialogs called by the campaign and network menus.
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"

#include "slider.hpp"
#include "window_store.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/kingdoms/ui/gui/slider_list.hpp"
#include "oa/data/limits.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/present/terrain/sections.hpp"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace oa::kingdoms::ui::screens_skirmish {
/// Find a map by its internal name. Keep the two files together and the
/// rest of the package out of the installation's unit and art lookups.
std::string read_map_package(
    const AssetStore& store,
    const std::string& base,
    std::optional<AssetData>& description,
    std::optional<AssetData>& terrain
) {
    const auto file = base + ".ota";
    const auto ground = base + ".tnt";
    for (const auto& root : store.loose_roots()) {
        for (const auto& path : kingdoms_map_packages(root)) {
            auto opened = open_hpi_file(path);
            if (!opened.ok() || !opened.value->lookup(file))
                continue;
            auto text = opened.value->read(file);
            if (!text.ok())
                return file + ": " + text.error.message;
            auto data = opened.value->read(ground);
            if (!data.ok())
                return ground + ": " + data.error.message;
            description = AssetData{std::move(*text.value), path, true};
            terrain = AssetData{std::move(*data.value), path, true};
            return {};
        }
    }
    return {};
}

namespace {

using formats::gui::Kind;
using formats::gui::Widget;
using present::surface::Frame;
constexpr int32_t enter_key = 13;
constexpr int32_t escape_key = 27;

/// Changes the text in the current face without losing its alignment.
void caption(Widget& w, std::string_view text) {
    if (w.state < 0 || w.state >= formats::gui::limit::states)
        return;
    const auto slot = static_cast<size_t>(w.state);
    if (w.texts.size() <= slot)
        w.texts.resize(slot + 1);
    w.texts[slot].text = {static_cast<int32_t>(text.size()), std::string(text)};
}

/// Loads the map's description and its indexed overview from the installed files.
struct Preview {
    std::string description{};
    int32_t capacity{};
    formats::tnt::Minimap image{};
    int32_t columns{}, rows{};
    present::terrain::GroundPalette colours{};

    void read(
        const AssetStore& store, const std::string& name, const oa::data::limits::MapSide* map_side
    ) {
        *this = {};
        const std::string stem = "maps/" + name;
        auto header = store.read_if_present(stem + ".ota");
        std::optional<AssetData> terrain;
        if (!header && !read_map_package(store, "kmap/" + name, header, terrain).empty())
            return;
        if (!header)
            return;
        const auto& data = header->bytes;
        const auto parsed =
            formats::ota::parse({reinterpret_cast<const char*>(data.data()), data.size()});
        if (!parsed.ok())
            return;
        description = parsed.metadata->mission_description;
        if (parsed.metadata->kingdoms_map) {
            for (const auto& marker : parsed.metadata->kingdoms_map->specials) {
                constexpr std::string_view prefix = "startpos";
                if (marker.special_what.size() > prefix.size() &&
                    std::equal(
                        prefix.begin(),
                        prefix.end(),
                        marker.special_what.begin(),
                        [](char a, char b) {
                            return a == (b >= 'A' && b <= 'Z' ? b + 'a' - 'A' : b);
                        }
                    ))
                    ++capacity;
            }
        }
        const auto file = store.read_if_present("palettes/" + parsed.metadata->kingdom + ".pcx");
        if (!file)
            return;
        const auto palette = present::terrain::ground_palette(file->bytes);
        if (!terrain)
            terrain = store.read_if_present(stem + ".tnt");
        if (!palette || !terrain)
            return;
        auto map = formats::tnt::parse(
            terrain->bytes,
            formats::tnt::Accepted::kingdoms,
            oa::data::limits::played_map_side(map_side)
        );
        if (!map.ok() && map.error->code == formats::tnt::ErrorCode::dimension_limit) {
            description = std::string(oa::data::limits::oversized_map_sentence);
            return;
        }
        if (map.ok() && map.map->minimap) {
            // Omit the two border columns and the eight rows outside play.
            columns = static_cast<int32_t>(map.map->attribute_width) - 2;
            rows = static_cast<int32_t>(map.map->attribute_height) - 8;
            image = std::move(*map.map->minimap);
            colours = *palette;
        }
    }

    void draw(Frame& frame, const Widget& box) const {
        if (!image.width || !image.height || columns <= 0 || rows <= 0 || box.width <= 0 ||
            box.height <= 0 || box.x < 0 || box.y < 0 || box.x > frame.width() - box.width ||
            box.y > frame.height() - box.height)
            return;
        const auto longest = std::max(columns, rows);
        const auto fit = [longest](int32_t size, int32_t extent) {
            return std::max(1, static_cast<int32_t>(int64_t{size} * extent / longest));
        };
        const auto width = fit(box.width, columns);
        const auto height = fit(box.height, rows);
        const auto source_width = static_cast<int32_t>(image.width);
        const auto source_height = static_cast<int32_t>(image.height);
        constexpr uint16_t black = 0x8000;
        present::blit::Draw area{};
        area.dest_x = box.x;
        area.dest_y = box.y;
        area.dest_right = box.x + box.width;
        area.dest_bottom = box.y + box.height;
        present::blit::scale_picture(frame, {1, 1, &black}, area);
        area.dest_x += (box.width - width) / 2;
        area.dest_y += (box.height - height) / 2;
        // The textured quad ends at its last column, which is exclusive.
        area.dest_right = area.dest_x + width - 1;
        area.dest_bottom = area.dest_y + height;
        area.x_step = ((fit(source_width, columns) - 1) << 16) / width;
        area.y_step = ((fit(source_height, rows) - 1) << 16) / height;
        std::array<uint16_t, 256> ramp{};
        for (size_t i = 0; i < ramp.size(); ++i)
            ramp[i] = present::palette::pack_opaque(
                colours[3 * i], colours[3 * i + 1], colours[3 * i + 2]
            );
        present::blit::scale_picture(
            frame,
            {source_width, source_height, nullptr, image.palette_indices.data(), ramp.data()},
            area
        );
    }
};

/// The two installed lists in Choose Map scroll independently. Drawing
/// and input use the same laid-out children, including their shown flags.
struct Scroll {
    Widget* list{};
    Slider bar{};
    KingdomsListBox box{};
    std::vector<KingdomsWindow> rows{};

    /// Copies the installed row template into the list before laying it out.
    void sync(size_t count) {
        const auto entry =
            std::find_if(list->children.begin(), list->children.end(), [](const Widget& w) {
                return w.kind == Kind::group_box;
            });
        if (entry == list->children.end())
            return;
        box.window.left = list->x;
        box.window.top = list->y;
        box.window.width = list->width;
        box.window.height = list->height;
        box.window.enabled = list->enabled != 0;
        box.item_count = static_cast<int32_t>(count);
        box.first_visible = std::clamp(list->first_row, 0, static_cast<int32_t>(count));
        box.last_visible = list->last_row;
        box.selection = list->selection;
        KingdomsWindow row{};
        row.parent = window_reference(box, &box.window);
        row.width = entry->width;
        row.height = entry->height;
        rows.assign(count, row);
        bar.layout(box, rows);
        list->item_count = box.item_count;
        list->first_row = box.first_visible;
        list->last_row = box.last_visible;
    }

    /// Finds the shown child containing a press. The remaining margin is empty.
    int32_t hit(int32_t x, int32_t y) const {
        for (const auto& row : rows) {
            if (row.enabled && x >= row.left && x < row.left + row.width && y >= row.top &&
                y < row.top + row.height)
                return static_cast<int32_t>(&row - rows.data());
        }
        return -1;
    }

    void read() { list->first_row = bar.units.maximum - bar.units.value; }
};

} // namespace

namespace {

/// One little-endian word of a ground header.
uint32_t header_word(std::span<const uint8_t> bytes, std::size_t at) {
    return static_cast<uint32_t>(bytes[at]) | (static_cast<uint32_t>(bytes[at + 1]) << 8U) |
           (static_cast<uint32_t>(bytes[at + 2]) << 16U) |
           (static_cast<uint32_t>(bytes[at + 3]) << 24U);
}

/// True when a header of at least 12 bytes fits the played side.
/// An unrecognised version stays listed.
bool header_within_played_side(
    std::span<const uint8_t> bytes, const oa::data::limits::MapSide* side
) {
    if (bytes.size() < 12)
        return true;
    const uint32_t version = header_word(bytes, 0);
    if (version != static_cast<uint32_t>(formats::tnt::Version::kingdoms) &&
        version != static_cast<uint32_t>(formats::tnt::Version::total_annihilation) &&
        version != static_cast<uint32_t>(formats::tnt::Version::legacy_1020))
        return true;
    const uint32_t limit = oa::data::limits::played_map_side(side);
    return header_word(bytes, 4) <= limit && header_word(bytes, 8) <= limit;
}

} // namespace

bool map_within_played_side(
    const AssetStore& store, std::string_view stem, const oa::data::limits::MapSide* side
) {
    const std::string path = "maps/" + std::string(stem) + ".tnt";
    ResourceFile* file = store.open(path);
    if (file == nullptr)
        return true;
    std::array<uint8_t, 12> header{};
    const auto read =
        AssetStore::length(file) < header.size() ? int32_t{0} : AssetStore::read(file, header);
    AssetStore::close(file);
    if (read != static_cast<int32_t>(header.size()))
        return true;
    return header_within_played_side(header, side);
}

bool package_map_within_played_side(
    const HpiArchive& archive,
    std::string_view path,
    uint32_t size,
    const oa::data::limits::MapSide* side
) {
    // A shipped package map is far larger than its header. Leave it listed.
    if (size < 12 || size > 64)
        return true;
    const auto data = archive.read(path);
    if (!data.ok() || data.value->size() < 12)
        return true;
    return header_within_played_side({data.value->data(), data.value->size()}, side);
}

/// Network dialogs keep the mounted directory order. Local games also
/// offer standalone packages by their internal map names.
std::vector<std::string>
map_names(const AssetStore& store, bool local, const oa::data::limits::MapSide* map_side) {
    std::vector<std::string> result;
    for (const auto& file : store.find("maps\\*.ota")) {
        auto name = file.name.substr(0, file.name.rfind('.'));
        if (local && store.provider("maps/" + name + ".tnt").kind == ProviderKind::none)
            continue;
        if (!map_within_played_side(store, name, map_side))
            continue;
        for (auto i = name.find_first_not_of(' '); i != std::string::npos;) {
            const auto end = name.find(' ', i);
            const auto word = std::string_view(name).substr(i, end - i);
            if ((i == 0 || word != "and") && name[i] >= 'a' && name[i] <= 'z')
                name[i] = static_cast<char>(name[i] - 'a' + 'A');
            i = name.find_first_not_of(' ', end);
        }
        result.push_back(std::move(name));
    }
    if (!local)
        return result;
    constexpr std::string_view extension = ".ota";
    constexpr std::string_view folder = "kmap/";
    for (const auto& root : store.loose_roots()) {
        for (const auto& path : kingdoms_map_packages(root)) {
            const auto opened = open_hpi_file(path);
            if (!opened.ok())
                continue;
            for (const auto& entry : opened.value->entries()) {
                const auto& file = entry.path;
                if (file.size() <= folder.size() + extension.size() ||
                    !same_archive_file_name(file.substr(0, folder.size()), folder) ||
                    !same_archive_file_name(file.substr(file.size() - extension.size()), extension))
                    continue;
                const auto name =
                    file.substr(folder.size(), file.size() - folder.size() - extension.size());
                const auto ground = "kmap/" + name + ".tnt";
                const auto index = opened.value->lookup(ground);
                if (!index)
                    continue;
                const auto& node = opened.value->nodes()[*index];
                if (!node.directory() &&
                    package_map_within_played_side(*opened.value, ground, node.size, map_side))
                    result.push_back(name);
            }
        }
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return formats::tdf::compare_nocase(a.c_str(), b.c_str()) < 0;
    });
    result.erase(std::unique(result.begin(), result.end(), same_archive_file_name), result.end());
    return result;
}

void move_children(Widget& panel, int32_t dx, int32_t dy) {
    const auto bounds = [](const Widget& w) {
        KingdomsWindow window{};
        window.left = w.x;
        window.top = w.y;
        window.width = w.width;
        window.height = w.height;
        return window;
    };
    auto parent = bounds(panel);
    const gui::ToolkitAccess owner(window_store(parent), {});
    for (auto& child : panel.children) {
        auto window = bounds(child);
        window.parent = owner.reference(&parent);
        gui::toolkit_ops::window_move_by(
            &window, dx, dy, gui::toolkit_rules::desktop_margin, owner
        );
        // Descendants inherit the applied displacement, which can differ
        // when a control is taller than the list containing it.
        const auto horizontal = window.left - child.x;
        const auto vertical = window.top - child.y;
        child.x = window.left;
        child.y = window.top;
        move_children(child, horizontal, vertical);
    }
}

struct Setup::State {
    const AssetStore& store;
    Battle& match;
    platform::Options& live;
    Wrap wrap{};
    Page page{};
    std::array<Scroll, 2> scrolls{};
    Scroll* focused{};
    bool limit_focus{};
    std::vector<std::string> lines{};
    platform::Options edited{};
    Widget tab{};
    Widget battle{}, dialog{}, display{};
    Room room{};
    Dialogs dialogs;
    std::vector<std::string> maps{};
    const oa::data::limits::MapSide* map_side{};
    int32_t selected{};
    Preview preview{};
    std::vector<Widget*> sources{};

    State(
        const AssetStore& files,
        Battle& current,
        PlayerProfiles& users,
        platform::Options& options,
        Wrap measure,
        const oa::data::limits::MapSide* side
    )
        : store(files), match(current), live(options), wrap(std::move(measure)),
          dialogs(&files, users), map_side(side) {}

    /// A changed page or a new press ends keyboard routing to the previous slider.
    void clear_focus() {
        focused = nullptr;
        limit_focus = false;
    }

    bool bind_lists() {
        clear_focus();
        scrolls = {};
        size_t index = 0;
        for (auto& child : root().children) {
            if (child.kind != Kind::list_box)
                continue;
            auto* control = find(child, "slider");
            if (!control || index == scrolls.size())
                return false;
            auto& scroll = scrolls[index++];
            scroll.list = &child;
            control->maximum = std::max(1, control->maximum);
            if (child.name.text == "MapInfo")
                child.selection = -1;
            if (!scroll.bar.bind(*control))
                return false;
        }
        return true;
    }

    Widget& root() { return page == Page::room ? battle : dialog; }

    void select(int32_t index) {
        selected = index;
        preview.read(store, maps[index], map_side);
        if (auto* list = find(root(), "MapList"))
            list->selection = selected;
        if (auto* label = find(root(), "MapDescription"))
            caption(*label, preview.description);
        if (page == Page::room) {
            match.map = maps[index];
            match.capacity = preview.capacity;
        }
        if (auto* label = find(root(), "TextLine")) {
            std::string text = preview.description;
            if (wrap)
                wrap(*label, text);
            lines.clear();
            for (auto begin = text.find_first_not_of("\r\n"); begin != std::string::npos;) {
                const auto end = text.find_first_of("\r\n", begin);
                lines.push_back(text.substr(begin, end - begin));
                begin = text.find_first_not_of("\r\n", end);
            }
            find(root(), "MapInfo")->first_row = 0;
        }
        if (page == Page::choose_map)
            dialogs.select_map(maps[index]);
        if (page == Page::view_map)
            if (auto* label = find(root(), "MapName"))
                caption(*label, maps[index]);
    }

    /// Keeps the list template off the desktop and draws only its visible rows.
    void rows(Widget& list) {
        const auto& names = list.name.text == "MapList"   ? maps
                            : list.name.text == "MapInfo" ? lines
                                                          : dialogs.players();
        const bool info = list.name.text == "MapInfo";
        const auto label_name = info                             ? "TextLine"
                                : list.name.text == "PlayerList" ? "PlayerName"
                                : page == Page::room             ? "MapNameTemplate"
                                                                 : "MapName";
        auto* label = find(list, label_name);
        if (!label)
            return;
        auto scroll = std::find_if(scrolls.begin(), scrolls.end(), [&](const Scroll& owner) {
            return owner.list == &list;
        });
        if (scroll == scrolls.end())
            return;
        scroll->sync(names.size());
        for (size_t i = 0; i < scroll->rows.size(); ++i) {
            const auto& row = scroll->rows[i];
            if (!row.enabled)
                continue;
            auto line = *label;
            line.y = row.top;
            caption(line, names[i]);
            if (info && line.state >= 0 && static_cast<size_t>(line.state) < line.texts.size()) {
                constexpr int32_t align_left = 1;
                line.texts[static_cast<size_t>(line.state)].alignment = align_left;
            }
            line.hittable = 0;
            display.children.push_back(std::move(line));
            sources.push_back(&list);
        }
    }

    /// The menu desktop takes one flat list in canvas coordinates. Keep each
    /// sender tied to its owner even when several rows have the same names.
    void append(Widget& source) {
        if (!source.enabled)
            return;
        if (source.kind == Kind::group_box) {
            for (auto& child : source.children)
                append(child);
            return;
        }
        if (source.kind == Kind::list_box)
            rows(source);
        auto control = source;
        control.hittable = source.kind != Kind::static_widget;
        control.children.clear();
        if (source.kind == Kind::single_edit)
            caption(control, source.edit_text.text);
        if (source.name.text == "HelpText") {
            if (page == Page::players)
                caption(control, dialogs.question());
            if (page == Page::room)
                caption(control, room.notice());
        }
        display.children.push_back(std::move(control));
        sources.push_back(&source);
        for (auto& child : source.children)
            if (source.kind != Kind::list_box || child.kind == Kind::slider)
                append(child);
    }

    void refresh() {
        sources.clear();
        display = root();
        display.children.clear();
        for (auto& child : root().children)
            append(child);
        if (page == Page::options)
            for (auto& child : tab.children)
                append(child);
    }

    Outcome dialog_result(DialogAction action) {
        switch (action) {
        case DialogAction::accept:
            return Outcome::accepted;
        case DialogAction::main_menu:
            return Outcome::back;
        case DialogAction::cancel:
            return Outcome::cancelled;
        default:
            refresh();
            return Outcome::stay;
        }
    }

    Outcome finish(Outcome action) {
        page = Page::room;
        if (!bind_lists())
            return Outcome::failed;
        refresh();
        return action;
    }

    /// The controls of a page are relative to its installed panel.
    void place(Widget& widget, int32_t dx, int32_t dy) {
        widget.x += dx;
        widget.y += dy;
        move_children(widget, dx, dy);
    }

    struct Flag {
        const char* control{};
        const char* section{};
        const char* key{};
        bool reversed{};
    };

    static constexpr Flag flags[]{
        {"ShowChat", "InterfaceOptions", "ChatLevel", false},
        {"Interface", "InterfaceOptions", "UseLeftClickIface", true},
        {"MusicOn", "MusicOptions", "MusicOn", false},
        {"SoundOn", "SoundOptions", "SoundMode", false},
        {"UnitSounds", "SoundOptions", "SpeechFXOn", false},
        {"ShowDamage", "VisualOptions", "DisplayDamageBars", false},
        {"AntiAliasing", "VisualOptions", "AntiAlias", false},
        {"Shadows", "VisualOptions", "DrawShadows", false},
        {"Shading", "VisualOptions", "DoShading", false},
        {"HardwareCursor", "RendererOptions", "UseHardwareCursor", false},
        {"Filtering", "VisualOptions", "BiLinearFilter", false}
    };

    bool option_tab(const std::string& name) {
        if (!load_screen(store, name + "Options", tab))
            return false;
        const auto* anchor = find(dialog, "PlaceHolderForOptionPages");
        if (!anchor)
            return false;
        place(tab, anchor->x - tab.x, anchor->y - tab.y);
        for (const auto& flag : flags)
            if (auto* w = find(tab, flag.control))
                w->state = edited.flag(flag.section, flag.key, (w->state == 4) != flag.reversed) !=
                                   flag.reversed
                               ? 4
                               : 3;
        return true;
    }

    Outcome options(Widget& w) {
        const std::string& name = w.name.text;
        if (name == "Cancel")
            return finish(Outcome::stay);
        if (name == "Ok") {
            live = edited;
            return finish(Outcome::applied);
        }
        if (&w == find(dialog, name) &&
            (name == "Interface" || name == "Music" || name == "Sound" || name == "Visual")) {
            if (!option_tab(name))
                return Outcome::failed;
        } else {
            for (const auto& flag : flags)
                if (&w == find(tab, flag.control)) {
                    w.state = w.state == 4 ? 3 : 4;
                    edited.set_flag(flag.section, flag.key, (w.state == 4) != flag.reversed);
                }
        }
        refresh();
        return Outcome::stay;
    }

    Outcome list_click(Scroll& scroll, Widget& hit, int32_t x, int32_t y, bool twice) {
        auto& list = *scroll.list;
        if (&list == &hit && list.name.text != "MapInfo") {
            const auto row = scroll.hit(x, y);
            if (row >= 0) {
                list.selection = row;
                if (list.name.text == "MapList")
                    select(row);
                if (page != Page::room)
                    return dialog_result(dialogs.click(list, twice));
            }
        }
        refresh();
        return Outcome::stay;
    }
};

Setup::Setup(
    const AssetStore& store,
    Battle& match,
    PlayerProfiles& profiles,
    platform::Options& options,
    Wrap wrap,
    const oa::data::limits::MapSide* map_side
)
    : state_(std::make_unique<State>(store, match, profiles, options, std::move(wrap), map_side)) {
}

Setup::~Setup() = default;

int Setup::assign_brain(int seat, std::string_view id) {
    if (!state_)
        return -1;
    return state_->room.assign_brain(seat, id);
}

bool Setup::open(Page page, std::string_view current) {
    auto& s = *state_;
    s.page = page;
    if (page == Page::room) {
        if (current.empty())
            current = s.match.map;
        if (current.empty())
            current = "Abnar's Terrace";
        if (!s.room.open(s.store, s.battle, s.match))
            return false;
    } else {
        const auto name = page == Page::choose_map ? "choosemap"
                          : page == Page::view_map ? "viewmap"
                          : page == Page::players  ? "playerdialogue"
                                                   : "options";
        if (!load_screen(s.store, name, s.dialog))
            return false;
        KingdomsWindow panel{};
        panel.width = s.dialog.width;
        panel.height = s.dialog.height;
        frontend::profiles::WindowHooks hooks{};
        hooks.context = &s;
        hooks.move = [](void* context, KingdomsWindow&, int32_t x, int32_t y) {
            auto& owner = *static_cast<State*>(context);
            owner.place(owner.dialog, x - owner.dialog.x, y - owner.dialog.y);
        };
        frontend::profiles::ui_center_in_view(panel, {640, 480}, hooks);
    }
    if (!s.bind_lists())
        return false;
    if (page == Page::options) {
        s.edited = s.live;
        if (!s.option_tab("Interface"))
            return false;
    } else if (page == Page::players) {
        if (!s.dialogs.open_players(s.dialog, current))
            return false;
    } else if (page == Page::room || page == Page::choose_map || page == Page::view_map) {
        s.maps = map_names(s.store, page == Page::room, s.map_side);
        if (s.maps.empty() || s.maps.size() > INT32_MAX)
            return false;
        auto selected = std::ranges::find_if(s.maps, [&](const auto& name) {
            return same_archive_file_name(name, current);
        });
        const auto index =
            selected == s.maps.end() ? 0 : static_cast<int32_t>(selected - s.maps.begin());
        if (page != Page::room &&
            !s.dialogs.open_map(s.dialog, page == Page::view_map, s.maps[index]))
            return false;
        if (auto* list = find(s.root(), "MapList")) {
            list->first_row = index;
            list->item_count = static_cast<int32_t>(s.maps.size());
        }
        s.select(index);
    }
    s.refresh();
    return true;
}

Page Setup::page() const {
    return state_->page;
}

const Widget& Setup::panel() const {
    return state_->display;
}

std::string Setup::selection() const {
    const auto& s = *state_;
    if (s.page == Page::players)
        return s.dialogs.player();
    if (s.page == Page::choose_map || s.page == Page::view_map)
        return s.dialogs.map();
    return s.maps.empty() ? std::string{} : s.maps[s.selected];
}

int32_t Setup::list_row(size_t index, int32_t x, int32_t y) const {
    const auto& s = *state_;
    if (index < s.sources.size()) {
        for (const auto& scroll : s.scrolls)
            if (scroll.list == s.sources[index])
                return scroll.hit(x, y);
    }
    return -1;
}

Outcome Setup::click(size_t index, int32_t x, int32_t y, bool twice) {
    auto& s = *state_;
    s.clear_focus();
    if (index >= s.sources.size())
        return Outcome::stay;
    auto& w = *s.sources[index];
    if (s.page == Page::options)
        return s.options(w);
    if (s.page == Page::players && !s.dialogs.question().empty()) {
        if (w.name.text == "OK" || w.name.text == "Cancel")
            return key(w.name.text == "OK" ? enter_key : escape_key);
        return Outcome::stay;
    }
    if (press(index, x, y)) {
        release();
        return Outcome::stay;
    }
    for (auto& scroll : s.scrolls) {
        if (scroll.list && find(*scroll.list, w.name.text) == &w)
            return s.list_click(scroll, w, x, y, twice);
    }
    if (s.page != Page::room)
        return s.dialog_result(s.dialogs.click(w, twice));

    const auto action = s.room.click(w, x - w.x, y - w.y);
    if (action == Action::previous)
        return Outcome::back;
    if (action == Action::play)
        return Outcome::play;
    if (action == Action::load)
        return Outcome::load;
    if (action == Action::options)
        return open(Page::options) ? Outcome::stay : Outcome::failed;
    s.refresh();
    return Outcome::stay;
}

bool Setup::press(size_t index, int32_t x, int32_t y) {
    auto& s = *state_;
    s.clear_focus();
    if (index >= s.sources.size() || (s.page == Page::players && !s.dialogs.question().empty()))
        return false;
    auto& w = *s.sources[index];
    s.limit_focus = s.page == Page::room && s.room.press(w, x);
    if (!s.limit_focus) {
        for (auto& scroll : s.scrolls) {
            // A row takes keyboard focus but leaves selection to the click.
            if (scroll.list == &w) {
                s.focused = &scroll;
                return false;
            }
            if (scroll.list && scroll.bar.press(w, y, x)) {
                scroll.read();
                s.focused = &scroll;
                break;
            }
        }
        if (!s.focused)
            return false;
    }
    s.refresh();
    return true;
}

bool Setup::move(int32_t x, int32_t y) {
    auto& s = *state_;
    if (s.focused && s.focused->bar.move(y, x))
        s.focused->read();
    else if (!s.limit_focus || !s.room.move(x))
        return false;
    s.refresh();
    return true;
}

bool Setup::release() {
    auto& s = *state_;
    bool changed = s.focused ? s.focused->bar.release() : s.limit_focus && s.room.release();
    if (changed)
        s.refresh();
    return changed;
}

bool Setup::navigate_maps(const std::function<bool(KingdomsListBox&)>& navigate) {
    auto& s = *state_;
    if (s.page != Page::room || s.focused || s.limit_focus)
        return false;
    for (auto& scroll : s.scrolls) {
        if (!scroll.list || scroll.list->name.text != "MapList")
            continue;
        if (!navigate(scroll.box))
            return false;
        const auto next = scroll.box.selection;
        if (next < 0 || static_cast<size_t>(next) >= s.maps.size())
            return false;
        s.select(next);
        auto& list = *scroll.list;
        if (next < list.first_row)
            list.first_row = next;
        else if (next > list.last_row)
            list.first_row += next - list.last_row;
        s.refresh();
        return true;
    }
    return false;
}

Outcome Setup::key(int32_t code) {
    auto& s = *state_;
    constexpr auto keys = gui::toolkit_rules::keys();
    if (code == keys.tab)
        s.clear_focus();
    if (s.focused && s.focused->bar.key(code)) {
        s.focused->read();
        s.refresh();
        return Outcome::stay;
    }
    if (s.limit_focus && s.room.key(code)) {
        s.refresh();
        return Outcome::stay;
    }
    if (s.page == Page::players || s.page == Page::choose_map || s.page == Page::view_map)
        return s.dialog_result(s.dialogs.key(code));
    if (code == escape_key || code == enter_key) {
        const auto& name = code == escape_key ? s.display.escape_key : s.display.enter_key;
        for (size_t i = 0; i < s.sources.size(); ++i)
            if (s.sources[i]->name.text == name)
                return click(i, s.sources[i]->x, s.sources[i]->y);
    }
    return Outcome::stay;
}

void Setup::draw(Frame& frame) const {
    auto& s = *state_;
    if (auto* box = find(s.root(), s.page == Page::room ? "SelectedMapView" : "MapView"))
        s.preview.draw(frame, *box);
    for (const auto& scroll : s.scrolls) {
        const auto selected = scroll.box.selection;
        if (selected < 0 || static_cast<size_t>(selected) >= scroll.rows.size())
            continue;
        const auto& row = scroll.rows[static_cast<size_t>(selected)];
        if (!row.enabled)
            continue;
        const auto left = row.left;
        const auto top = row.top;
        const auto right = left + row.width;
        constexpr gui::ListColour focus{190, 175, 90, 100};
        const auto brush = present::palette::pack_opaque(focus.red, focus.green, focus.blue);
        constexpr auto alpha = focus.alpha;
        present::blit::Draw area{};
        area.dest_x = std::max(0, left);
        area.dest_y = std::max(0, top);
        area.dest_right = std::min(frame.width(), right);
        area.dest_bottom = std::min(frame.height(), top + row.height);
        area.blend = present::blit::Blend::weighted;
        area.shade = {alpha, alpha, alpha, alpha};
        present::blit::scale_picture(frame, {1, 1, &brush}, area);
    }
}

} // namespace oa::kingdoms::ui::screens_skirmish
