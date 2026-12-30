// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle room and the dialogs called by the campaign and network menus.
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish/preview.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"

#include "slider.hpp"
#include "window_store.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/kingdoms/ui/gui/slider_list.hpp"
#include "oa/data/limits.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iterator>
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
using gui::panel::find_deep;

constexpr std::string_view package_folder = "kmap/";
constexpr std::string_view description_extension = ".ota";

/// The packages of the installation, then those other players sent.
std::vector<std::filesystem::path>
all_packages(const AssetStore& store, const std::filesystem::path& downloads) {
    std::vector<std::filesystem::path> result;
    const auto add = [&](const std::filesystem::path& root) {
        auto found = kingdoms_map_packages(root);
        std::ranges::move(found, std::back_inserter(result));
    };
    for (const auto& root : store.loose_roots())
        add(root);
    if (!downloads.empty())
        add(downloads);
    return result;
}

std::string package_name(const std::filesystem::path& path) {
    return oa::platform::path_to_utf8(path.stem());
}

/// Finds the package named by the room, including maps received from the host.
std::filesystem::path network_package(
    const AssetStore& store, std::string_view name, const std::filesystem::path& downloads
) {
    for (const auto& path : all_packages(store, downloads))
        if (same_archive_file_name(package_name(path), name))
            return path;
    return {};
}

/// Returns the first map's path inside its package, without the extension.
std::string package_map_base(const HpiArchive& archive) {
    for (const auto& entry : archive.entries()) {
        const std::string_view file = entry.path;
        if (file.size() <= package_folder.size() + description_extension.size() ||
            !same_archive_file_name(file.substr(0, package_folder.size()), package_folder) ||
            !same_archive_file_name(
                file.substr(file.size() - description_extension.size()), description_extension
            ))
            continue;
        return entry.path.substr(0, file.size() - description_extension.size());
    }
    return {};
}

/// Reads the briefing beside the selected map. A package's file name can differ
/// from the map's, and its files belong only to this selection.
std::string map_briefing(
    const AssetStore& store, const std::string& name, const std::filesystem::path& downloads
) {
    const auto read = [](const AssetStore& files, const std::string& base) {
        const auto path =
            screens_campaign::mission_asset(files, language::active_word(), base, ".txt");
        return screens_campaign::read_briefing(files, path);
    };
    const auto path = network_package(store, name, downloads);
    if (path.empty()) {
        const auto file = language::map_text_file(name);
        return read(store, file.substr(0, file.rfind('.')));
    }
    AssetStore package(path);
    if (!package.try_mount(path))
        return {};
    const auto base = package_map_base(package.mounted(0));
    return base.empty() ? std::string{} : read(package, base);
}

} // namespace

std::string read_map_package_file(
    const AssetStore& store,
    std::string_view name,
    const std::filesystem::path& downloads,
    std::string& base,
    std::optional<AssetData>& description,
    std::optional<AssetData>& terrain
) {
    const auto path = network_package(store, name, downloads);
    if (path.empty())
        return {};
    const auto opened = open_hpi_file(path);
    if (!opened.ok())
        return package_name(path) + ": " + opened.error.message;
    base = package_map_base(*opened.value);
    if (base.empty())
        return package_name(path) + ": no map in the package.";
    auto text = opened.value->read(base + ".ota");
    if (!text.ok())
        return base + ".ota: " + text.error.message;
    auto data = opened.value->read(base + ".tnt");
    if (!data.ok())
        return base + ".tnt: " + data.error.message;
    description = AssetData{std::move(*text.value), path, true};
    terrain = AssetData{std::move(*data.value), path, true};
    return {};
}

namespace {

/// Gives each word of a map's name a capital.
void capitalise(std::string& name) {
    for (std::size_t i = 0; i < name.size(); ++i)
        if ((i == 0 || name[i - 1] == ' ') && name[i] >= 'a' && name[i] <= 'z')
            name[i] = static_cast<char>(name[i] - 'a' + 'A');
}

} // namespace

std::vector<std::string>
network_packages(const AssetStore& store, const std::filesystem::path& downloads) {
    std::vector<std::string> result;
    for (const auto& path : all_packages(store, downloads)) {
        auto name = package_name(path);
        capitalise(name);
        result.push_back(std::move(name));
    }
    return result;
}

void sort_network_maps(std::vector<std::string>& names) {
    std::ranges::sort(names, [](const auto& a, const auto& b) {
        const bool a_last = a.starts_with(' '), b_last = b.starts_with(' ');
        return a_last != b_last ? b_last : formats::tdf::compare_nocase(a.c_str(), b.c_str()) < 0;
    });
    names.erase(std::unique(names.begin(), names.end(), same_archive_file_name), names.end());
}

std::string_view shown_map_name(std::string_view name) {
    return name.starts_with(' ') ? name.substr(1) : name;
}

std::string titled_map_name(std::string_view name) {
    std::string titled(name);
    for (auto i = titled.find_first_not_of(' '); i != std::string::npos;) {
        const auto end = titled.find(' ', i);
        const auto word = std::string_view(titled).substr(i, end - i);
        if ((i == 0 || word != "and") && titled[i] >= 'a' && titled[i] <= 'z')
            titled[i] = static_cast<char>(titled[i] - 'a' + 'A');
        i = titled.find_first_not_of(' ', end);
    }
    return titled;
}

namespace {

/// Gives a map's name in small letters, as the words and the archives name it.
std::string map_key(std::string_view name) {
    std::string key(shown_map_name(name));
    for (auto& letter : key)
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter - 'A' + 'a');
    return key;
}

} // namespace

std::optional<std::string> packed_map_name(std::string_view name) {
    const auto key = map_key(name);
    const std::string_view packed = data::languages::pack_wording(key.c_str());
    return packed == key ? std::nullopt : std::optional<std::string>(packed);
}

std::string map_title(std::string_view name) {
    return packed_map_name(name).value_or(titled_map_name(shown_map_name(name)));
}

std::string map_caption(
    const AssetStore& store, const data::languages::TranslationTable& words, std::string_view name
) {
    auto caption = map_key(name);
    if (store.provider("maps/" + caption + ".ota").kind != ProviderKind::none) {
        const char* const wording = data::languages::translate(&words, caption.c_str());
        if (caption != wording)
            return wording;
    }
    // The installed words do not name a package's map. A pack's may.
    if (auto packed = packed_map_name(caption))
        return std::move(*packed);
    capitalise(caption);
    return caption;
}

bool network_map_present(
    const AssetStore& store, std::string_view name, const std::filesystem::path& downloads
) {
    return !network_package(store, name, downloads).empty() ||
           store.provider("maps/" + std::string(name) + ".ota").kind != ProviderKind::none;
}

namespace {

using formats::gui::Kind;
using formats::gui::Widget;
using present::surface::Frame;
constexpr int32_t enter_key = 13;
constexpr int32_t escape_key = 27;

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

    /// Tells the list whose rows the keys choose, wherever in it the last press was.
    [[nodiscard]] bool of_maps() const { return list && list->name.text == "MapList"; }
};

} // namespace

namespace {

/// Keep maps with short or unrecognised headers in the list.
bool header_within_played_side(
    std::span<const uint8_t> bytes, const oa::data::limits::MapSide* side
) {
    const auto header = formats::tnt::peek_header(bytes);
    if (!header)
        return true;
    const uint32_t limit = oa::data::limits::played_map_side(side);
    return header->width <= limit && header->height <= limit;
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

/// A network game lists packages by file name, which is the name its players
/// send. A local game lists them by the name of the map inside. In both, a
/// package whose file name starts with a space follows every other map.
std::vector<std::string> map_names(
    const AssetStore& store,
    bool local,
    const oa::data::limits::MapSide* map_side,
    const std::filesystem::path& downloads,
    const std::vector<PackMap>& packs
) {
    std::vector<std::string> result;
    for (const auto& entry : packs)
        result.push_back(entry.name);
    for (const auto& file : store.find("maps\\*.ota")) {
        auto name = file.name.substr(0, file.name.rfind('.'));
        if (local && store.provider("maps/" + name + ".tnt").kind == ProviderKind::none)
            continue;
        if (!map_within_played_side(store, name, map_side))
            continue;
        result.push_back(titled_map_name(name));
    }
    if (!local) {
        std::ranges::move(network_packages(store, downloads), std::back_inserter(result));
        sort_network_maps(result);
        return result;
    }
    constexpr std::string_view extension = ".ota";
    constexpr std::string_view folder = "kmap/";
    for (const auto& root : store.loose_roots()) {
        for (const auto& path : kingdoms_map_packages(root)) {
            const auto opened = open_hpi_file(path);
            if (!opened.ok())
                continue;
            const bool last = package_name(path).starts_with(' ');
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
                const bool listed = std::ranges::any_of(result, [&](const auto& other) {
                    return same_archive_file_name(shown_map_name(other), name);
                });
                if (!listed && !node.directory() &&
                    package_map_within_played_side(*opened.value, ground, node.size, map_side))
                    result.push_back(last ? " " + name : name);
            }
        }
    }
    // The space that puts a package last is no part of the map's name.
    sort_network_maps(result);
    for (auto& name : result)
        if (name.starts_with(' '))
            name.erase(0, 1);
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
    std::vector<PackMap> packs{};
    std::function<std::string(std::string_view)> select_pack{};
    std::string pack_problem{}; ///< why the selected pack's map cannot be played
    bool pack_refused{};        ///< the last click or key asked for that map

    /// @return the pack's map with this name, null for any other map
    const PackMap* pack_named(std::string_view name) const {
        const auto found = std::ranges::find_if(packs, [&](const auto& entry) {
            return same_archive_file_name(entry.name, name);
        });
        return found == packs.end() ? nullptr : &*found;
    }

    /// Keeps the room's map key separate from the title and dimensions shown.
    std::string caption(std::string_view name) const {
        const auto* pack = pack_named(name);
        return pack ? pack->caption : map_caption(store, words, name);
    }

    const oa::data::limits::MapSide* map_side{};
    std::filesystem::path downloads{};
    int32_t selected{};
    Preview preview{};
    std::vector<Widget*> sources{};
    /// The interface language's words, which the captions and the maps' names are shown in.
    data::languages::TranslationTable words{};

    ~State() { data::languages::translation_table_free(&words); }

    State(
        const AssetStore& files,
        Battle& current,
        PlayerProfiles& users,
        platform::Options& options,
        Wrap measure,
        const oa::data::limits::MapSide* side,
        std::filesystem::path sent
    )
        : store(files), match(current), live(options), wrap(std::move(measure)),
          dialogs(&files, users), map_side(side), downloads(std::move(sent)) {}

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
            auto* control = find_deep(child, "slider");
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
        const auto* pack = pack_named(maps[index]);
        const bool packed = pack && select_pack;
        pack_problem = packed ? select_pack(maps[index]) : std::string{};
        if (pack_problem.empty())
            preview.read(store, maps[index], map_side, downloads);
        else {
            preview = {};
            preview.description = pack_problem;
        }
        if (auto* list = find_deep(root(), "MapList"))
            list->selection = selected;
        if (auto* label = find_deep(root(), "MapDescription"))
            gui::panel::caption(*label, preview.description);
        if (page == Page::room) {
            match.map = maps[index];
            match.capacity = preview.capacity;
        }
        if (auto* label = find_deep(root(), "TextLine")) {
            auto text = packed ? pack->caption + "\n" + preview.description
                               : map_briefing(store, maps[index], downloads);
            if (wrap)
                wrap(*label, text);
            lines.clear();
            for (auto begin = text.find_first_not_of("\r\n"); begin != std::string::npos;) {
                const auto end = text.find_first_of("\r\n", begin);
                const auto line = text.substr(begin, end - begin);
                lines.emplace_back(language::wording(&words, line.c_str()));
                begin = text.find_first_not_of("\r\n", end);
            }
            find_deep(root(), "MapInfo")->first_row = 0;
        }
        if (packed)
            select_pack({});
        if (page == Page::choose_map)
            dialogs.select_map(maps[index]);
        if (page == Page::view_map)
            if (auto* label = find_deep(root(), "MapName"))
                gui::panel::caption(*label, caption(maps[index]));
    }

    /// Finds the caption that each row of a list repeats.
    Widget* row_label(Widget& list) const {
        return find_deep(
            list,
            list.name.text == "MapInfo"      ? "TextLine"
            : list.name.text == "PlayerList" ? "PlayerName"
            : page == Page::room             ? "MapNameTemplate"
                                             : "MapName"
        );
    }

    /// Keeps the list template off the desktop and draws only its visible rows.
    void rows(Widget& list) {
        const auto& names = list.name.text == "MapList"   ? maps
                            : list.name.text == "MapInfo" ? lines
                                                          : dialogs.players();
        const bool info = list.name.text == "MapInfo";
        auto* label = row_label(list);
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
            gui::panel::caption(line, &names == &maps ? caption(names[i]) : names[i]);
            if (const auto* pack = &names == &maps ? pack_named(names[i]) : nullptr;
                pack && pack->blocked)
                line.text_colour = {3, {128, 128, 128, 255}};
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
        // The pointer meets the list and not its rows, whose caption holds the help.
        if (const auto* label = source.kind == Kind::list_box ? row_label(source) : nullptr;
            label && control.help.text.text.empty())
            control.help = label->help;
        if (source.kind == Kind::single_edit)
            gui::panel::caption(control, source.edit_text.text);
        if (source.name.text == "HelpText") {
            constexpr int32_t wrapped = 0x10;
            if (page == Page::players)
                gui::panel::caption(control, dialogs.question(), wrapped);
            // The room's line opens empty, without the words of the screen file.
            if (page == Page::room)
                gui::panel::caption(control, "");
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

    /// Keeps the screen open over a pack's map that cannot be played.
    Outcome refuse_pack() {
        pack_refused = true;
        // The chooser ended with the press that took the map.
        if (page == Page::choose_map && !dialogs.open_map(dialog, false, maps[selected]))
            return Outcome::failed;
        refresh();
        return Outcome::refused;
    }

    Outcome dialog_result(DialogAction action) {
        switch (action) {
        case DialogAction::accept:
            return page == Page::choose_map && !pack_problem.empty() ? refuse_pack()
                                                                     : Outcome::accepted;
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
        const auto* anchor = find_deep(dialog, "PlaceHolderForOptionPages");
        if (!anchor)
            return false;
        place(tab, anchor->x - tab.x, anchor->y - tab.y);
        for (const auto& flag : flags)
            if (auto* w = find_deep(tab, flag.control))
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
        if (&w == find_deep(dialog, name) &&
            (name == "Interface" || name == "Music" || name == "Sound" || name == "Visual")) {
            if (!option_tab(name))
                return Outcome::failed;
        } else {
            for (const auto& flag : flags)
                if (&w == find_deep(tab, flag.control)) {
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
    const oa::data::limits::MapSide* map_side,
    std::filesystem::path downloads
)
    : state_(
          std::make_unique<State>(
              store, match, profiles, options, std::move(wrap), map_side, std::move(downloads)
          )
      ) {
}

Setup::~Setup() = default;

int Setup::assign_brain(int seat, std::string_view id) {
    if (!state_)
        return -1;
    return state_->room.assign_brain(seat, id);
}

void Setup::start_battle() {
    auto& s = *state_;
    if (const auto* list = find_deep(s.battle, "MapList"))
        s.match.played_row = list->first_row;
}

void Setup::set_pack_maps(
    std::vector<PackMap> entries, std::function<std::string(std::string_view)> select
) {
    state_->packs = std::move(entries);
    state_->select_pack = std::move(select);
}

bool Setup::open(Page page, std::string_view current) {
    auto& s = *state_;
    s.page = page;
    const bool worded =
        data::languages::load_translation_table(&s.words, s.store, ui::language::active_word());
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
        if (worded)
            gui::panel::word_captions(s.dialog, [&](const char* written) {
                return data::languages::translate(&s.words, written);
            });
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
        s.maps = map_names(s.store, page == Page::room, s.map_side, s.downloads, s.packs);
        if (s.maps.empty() || s.maps.size() > INT32_MAX)
            return false;
        auto selected = std::ranges::find_if(s.maps, [&](const auto& name) {
            return same_archive_file_name(name, current);
        });
        if (page == Page::view_map && !current.empty() && selected == s.maps.end())
            return false;
        // A map that cannot be played is never what a list opens on by itself.
        if (selected == s.maps.end())
            selected = std::ranges::find_if(s.maps, [&](const auto& name) {
                const auto* pack = s.pack_named(name);
                return !pack || !pack->blocked;
            });
        const auto index =
            selected == s.maps.end() ? 0 : static_cast<int32_t>(selected - s.maps.begin());
        if (page != Page::room &&
            !s.dialogs.open_map(s.dialog, page == Page::view_map, s.maps[index]))
            return false;
        if (auto* list = find_deep(s.root(), "MapList")) {
            list->first_row = page == Page::room ? s.match.played_row.value_or(index) : index;
            list->item_count = static_cast<int32_t>(s.maps.size());
        }
        s.select(index);
    }
    if (page == Page::room)
        s.match.played_row.reset();
    s.refresh();
    return true;
}

void Setup::update_viewed_map(std::string_view name) {
    auto& s = *state_;
    if (s.page != Page::view_map || s.maps.empty())
        return;
    s.clear_focus();
    s.maps[s.selected] = name;
    s.select(s.selected);
    s.refresh();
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
    if (s.page == Page::choose_map)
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
    s.pack_refused = false;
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
        if (scroll.list && find_deep(*scroll.list, w.name.text) == &w)
            return s.list_click(scroll, w, x, y, twice);
    }
    if (s.page != Page::room)
        return s.dialog_result(s.dialogs.click(w, twice));

    // A map that cannot be played was not read, so the room cannot judge its size.
    if (w.name.text == "Play" && !s.pack_problem.empty())
        return s.refuse_pack();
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
    return refusal().empty() ? Outcome::stay : Outcome::refused;
}

std::string_view Setup::refusal() const {
    return state_->pack_refused ? state_->pack_problem : state_->room.notice();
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
    if ((s.page != Page::room && s.page != Page::choose_map) || s.limit_focus ||
        (s.focused && !s.focused->of_maps()))
        return false;
    for (auto& scroll : s.scrolls) {
        if (!scroll.of_maps())
            continue;
        if (!navigate(scroll.box))
            return false;
        const auto next = scroll.box.selection;
        if (next < 0 || static_cast<size_t>(next) >= s.maps.size())
            return false;
        // Page Up and Page Down also move the list, to begin with the chosen map.
        const int32_t first = scroll.box.first_visible;
        s.select(next);
        auto& list = *scroll.list;
        const int32_t rows_below = list.last_row - list.first_row;
        list.first_row = std::clamp(first, std::max(next - rows_below, 0), next);
        s.refresh();
        return true;
    }
    return false;
}

bool Setup::scroll(
    int32_t x, int32_t y, const std::function<int32_t(int32_t first, int32_t last)>& turn
) {
    auto& s = *state_;
    for (auto& scroll : s.scrolls) {
        if (!scroll.list)
            continue;
        auto& list = *scroll.list;
        if (x < list.x || x >= list.x + list.width || y < list.y || y >= list.y + list.height)
            continue;
        // The scroll bar's length is the number of rows the list hides.
        const int32_t last = std::max(scroll.bar.units.maximum, 0);
        const int32_t first = std::clamp(turn(list.first_row, last), 0, last);
        if (first == list.first_row)
            return false;
        list.first_row = first;
        s.refresh();
        return true;
    }
    return false;
}

Outcome Setup::key(int32_t code, gui::LineModifiers held) {
    auto& s = *state_;
    s.pack_refused = false;
    constexpr auto keys = gui::toolkit_rules::keys();
    if (code == keys.tab)
        s.clear_focus();
    if (s.focused && !s.focused->of_maps() && s.focused->bar.key(code)) {
        s.focused->read();
        s.refresh();
        return Outcome::stay;
    }
    if (s.limit_focus && s.room.key(code)) {
        s.refresh();
        return Outcome::stay;
    }
    if (s.page == Page::players || s.page == Page::choose_map || s.page == Page::view_map)
        return s.dialog_result(s.dialogs.key(code, held));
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
    if (auto* box = find_deep(s.root(), s.page == Page::room ? "SelectedMapView" : "MapView"))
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
