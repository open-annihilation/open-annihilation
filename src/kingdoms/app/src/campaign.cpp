// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "campaign.hpp"

#include "oa/data/campaign_file.hpp"
#include "oa/data/mission_table.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/language.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>

namespace oa::kingdoms::app {
namespace {
using formats::gui::Widget;
namespace languages = data::languages;
constexpr std::string_view darien = "book of darien.tdf";
constexpr std::string_view iron = "the iron plague.tdf";
constexpr std::string_view alternate = "ipalt.tdf";

/// Returns the file as a bounded text span.
std::string_view contents(const AssetData& data) {
    return {reinterpret_cast<const char*>(data.bytes.data()), data.bytes.size()};
}

/// Prefers a nonempty language-specific file beside the base mission asset.
std::string mission_asset(
    const AssetStore& store, const char* language, const std::string& stem, const char* suffix
) {
    if (*language) {
        const auto local = stem + "_" + language + suffix;
        if (store.file_size(local))
            return local;
    }
    return stem + suffix;
}

/// The table names the mission definition. The numbered paths hold the
/// campaign itself, its terrain, script, briefing, unit list and movies.
struct BookSource {
    static constexpr bool pad_strings = false;
    static constexpr size_t campaign_slot = 0;
    const AssetStore& store;
    const languages::TranslationTable& catalogue;
    mutable std::string mission_path{};
    mutable std::string failure{};

    static void initialize(CampaignFile& file) {
        auto& mission = file.record;
        mission.tree = {};
        mission.selection_flags = 0;
        mission.rules = mission.rule_count = 0;
        mission.units = mission.unit_count = 0;
        mission.features = mission.feature_count = 0;
        mission.archive = mission.briefing = 0;
        mission.mission_name[0] = mission.map_name[0] = '\0';
        mission.after_kingdom = 0;
    }

    void resolve(CampaignFile& file) const {
        const std::string name(file.record.campaign_name);
        oa::base::text::copy_terminated(
            file.paths[campaign_slot],
            mission_asset(
                store, catalogue.language, "camps/" + name.substr(0, name.find_last_of('.')), ".tdf"
            )
        );
    }

    bool read(formats::tdf::Document& doc, const char* resolved) const {
        const auto asset = store.read_if_present(resolved);
        return asset && asset->bytes.size() <= formats::tdf::max_input_bytes &&
               formats::tdf::parse_text(
                   &doc,
                   contents(*asset).data(),
                   static_cast<uint32_t>(asset->bytes.size()),
                   false,
                   nullptr
               );
    }

    void missing(const char* resolved) const {
        failure = std::string("Cannot open campaign ") + resolved;
    }

    void bind(CampaignFile& file, int32_t index) const {
        namespace table = oa::data::mission_table;
        namespace tdf = formats::tdf;
        auto& mission = file.record;
        mission.mission_index = index;
        mission.selection_flags = 0;
        const auto* block = table::mission_block(file.campaign.root, index);
        if (!block) {
            failure = "Missing campaign chapter.";
            return;
        }
        char chapter[256]{};
        table::mission_file(block, chapter, sizeof chapter);
        table::mission_title(
            block, catalogue.language, mission.mission_name, sizeof mission.mission_name
        );
        mission_path = std::string("missions/") + chapter;
        const auto source = store.read_if_present(mission_path);
        tdf::OwnedDocument definition;
        if (!source || !definition.parse(contents(*source))) {
            failure = "Cannot read " + mission_path;
            return;
        }
        const auto* header = tdf::find_child(definition.root(), "GlobalHeader");
        if (!header) {
            failure = "Missing mission header.";
            return;
        }
        const auto* description = tdf::find_value(header, "missiondescription");
        char key[sizeof mission.description]{};
        const char* original = description ? description : "No description available";
        oa::base::text::copy_terminated(key, original);
        for (char& c : key) {
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c + ('a' - 'A'));
        }
        const char* label = languages::translate(&catalogue, key);
        oa::base::text::copy_terminated(
            mission.description, tdf::compare_nocase(label, key) == 0 ? original : label
        );
        const std::string name(chapter);
        const auto stem = name.substr(0, name.find_last_of('.'));
        const auto assign = [&](size_t slot, const std::string& base, const char* suffix) {
            const auto resolved = mission_asset(store, catalogue.language, base, suffix);
            if (resolved.size() >= sizeof mission.strings[slot])
                failure = "Mission path too long.";
            else
                oa::base::text::copy_terminated(file.paths[slot], resolved);
        };
        const auto base = "missions/" + stem;
        assign(1, base, ".tnt");
        assign(2, base, ".cob");
        assign(4, base, ".txt");
        assign(5, base, ".tdf");
        assign(7, "movies/" + stem, ".bik");
        assign(8, "movies/post" + stem, ".bik");
        mission.document = static_cast<oa_ref32>(store.file_size(file.paths[1]));
        mission.mission_file_size = 0;
    }
};
} // namespace

bool set_computer_profile(
    CampaignFile::Mission& mission,
    const AssetStore& store,
    std::string_view name,
    const char* language
) {
    constexpr size_t profile_slot = 6;
    if (name.empty())
        name = "default";
    const auto stem = "ai\\" + std::string(name.substr(0, name.find_last_of('.')));
    const auto path = mission_asset(store, language, stem, ".txt");
    if (path.size() >= sizeof mission.strings[profile_slot])
        return false;
    oa::base::text::copy_terminated(mission.strings[profile_slot], path);
    return true;
}

CampaignFile::CampaignFile(Mission& selected, int32_t session, const AssetStore& store)
    : record(selected), campaign_name(selected.campaign_name), paths(selected.strings) {
    oa::data::campaign_file::construct(*this, session, BookSource{store, {}});
    selected.header.kind = kind;
    selected.document = static_cast<oa_ref32>(mission_file_size);
}

CampaignFile::~CampaignFile() {
    std::free(briefing_text);
    formats::tdf::document_free(&campaign);
}

void caption(oa::formats::gui::Widget& widget, const std::string& text) {
    if (widget.state < 0 || static_cast<size_t>(widget.state) >= widget.texts.size())
        return;
    auto& shown = widget.texts[static_cast<size_t>(widget.state)].text;
    shown.text = text;
    shown.length = static_cast<int32_t>(text.size());
}

std::string read_panel(const AssetStore& store, const char* name, Widget& panel) {
    const auto file = store.read_if_present(std::string("guis/") + name + ".gui");
    if (!file)
        return "The game folder has no " + std::string(name) + " menu.";
    auto screen = formats::gui::parse(contents(*file));
    if (!screen.ok())
        return "The " + std::string(name) + " menu could not be read.";
    if (screen.value->roots.empty())
        return "The " + std::string(name) + " menu is empty.";
    panel = std::move(screen.value->roots.front());
    return {};
}

const Campaign::Book& Campaign::book() const {
    const auto entry = std::find_if(books.begin(), books.end(), [&](const auto& item) {
        return same_name(item.file, journal.file());
    });
    if (entry == books.end())
        throw std::runtime_error("The selected book is missing.");
    return *entry;
}

std::string Campaign::open(
    const AssetStore& store,
    std::vector<std::string>& reports,
    const std::filesystem::path& folder,
    const ui::screens_campaign::BookOptions& options
) {
    journal.open(folder, options);
    if (!journal.problem.empty())
        return journal.problem;
    const auto& labels = journal.captions();
    chapter_label = languages::translate(&labels, "CHAPTER");
    const bool expansion = journal.expansion_available();
    for (const auto& path : store.list_effective_in_mount_order("camps", ".tdf")) {
        auto file = path.substr(path.find_last_of("/\\") + 1);
        if (same_name(file, alternate) || (!expansion && same_name(file, iron)))
            continue;
        const auto source = store.read(path);
        auto list = data::campaign::load_campaign(contents(source), labels.language);
        if (!list.ok)
            return path + ": " + list.error;
        if (!list.table.count)
            continue;
        auto& entry = books.emplace_back();
        entry.file = file;
        entry.title = languages::translate(&labels, file.c_str());
        entry.table = list.table;
        for (int32_t i = 0; i < list.table.count; ++i)
            entry.titles.emplace_back(languages::translate(&labels, list.table.missions[i].name));
    }
    if (books.empty())
        return "No campaigns found in camps.";
    std::stable_partition(books.begin(), books.end(), [](const Book& entry) {
        return same_name(entry.file, darien);
    });
    for (const auto& entry : books) {
        reports.push_back(entry.title + ": " + std::to_string(entry.table.count) + " chapters");
        for (int32_t i = 0; i < entry.table.count; ++i)
            reports.push_back(
                std::to_string(i + 1) + ". " + entry.titles[static_cast<size_t>(i)] + " (" +
                entry.table.missions[i].file + ")"
            );
    }
    return {};
}

void append_list_bar(
    const Widget& control, std::vector<Widget>& scrollbars, const KingdomsListBox* list
) {
    for (const auto& bar : control.children) {
        if (!same_name(bar.name.text, "slider"))
            continue;
        const int shift = control.x + control.width - bar.width - bar.x;
        auto& track = scrollbars.emplace_back(bar);
        track.x += shift;
        track.children.clear();
        track.kind = formats::gui::Kind::static_widget;
        for (const auto& button : bar.children) {
            auto& part = scrollbars.emplace_back(button);
            part.x += shift;
            part.kind = formats::gui::Kind::static_widget;
            if (list && same_name(part.name.text, "sbutton")) {
                const auto begin = bar.y + bar.track_start;
                const auto range = bar.height - bar.track_start - bar.track_end - part.height;
                const int32_t last = std::max(1, list->item_count - 1);
                part.y = begin + static_cast<int32_t>(int64_t{list->selection} * range / last);
            }
        }
    }
}

std::string append_list_rows(
    const Widget& control,
    std::string_view name,
    KingdomsListBox& list,
    std::vector<Widget>& rows,
    const std::function<const std::string&(size_t)>& title
) {
    for (const auto& group : control.children)
        for (const auto& label : group.children) {
            if (!same_name(label.name.text, name))
                continue;
            if (group.height <= 0)
                return "Invalid list row height.";
            list.window.left = control.x;
            list.window.top = control.y;
            list.window.width = group.width;
            list.window.height = control.height;
            const auto capacity = (control.height - 1) / group.height;
            if (capacity <= 0)
                return "The list is too small.";
            // Both visible bounds are row indices. Keep the current page while the
            // selection is on it and fill the final page even after End.
            const int32_t count = list.item_count;
            const int32_t selected = list.selection;
            const auto visible = std::min(capacity, count);
            if (visible > 0) {
                const auto first = std::clamp(int32_t{list.first_visible}, 0, count - visible);
                list.first_visible = std::clamp(first, selected - visible + 1, selected);
            }
            list.last_visible = list.first_visible + visible - 1;
            for (int32_t i = list.first_visible; i <= list.last_visible; ++i) {
                auto& row = rows.emplace_back(label);
                row.y += (i - list.first_visible) * group.height;
                for (auto& text : row.texts)
                    text.alignment = 1;
                caption(row, title(static_cast<size_t>(i)));
            }
        }
    return {};
}

void Campaign::restore_favorites(
    const Progress& accounts, std::string_view name, std::string_view title
) {
    const auto saved = std::find_if(accounts.begin(), accounts.end(), [&](const auto& entry) {
        return same_name(entry.first.first, name);
    });
    player = saved == accounts.end() ? "" : saved->first.first;
    const auto selected = std::find_if(books.begin(), books.end(), [&](const Book& entry) {
        return same_name(entry.file, title) || same_name(entry.title, title);
    });
    choices.selection =
        selected == books.end() ? 0 : static_cast<int32_t>(selected - books.begin());
}

std::string Campaign::choose(const AssetStore& store, Widget& panel) {
    choosing = true;
    notice.clear();
    if (chooser)
        panel = *chooser;
    else if (
        auto error = read_panel(
            store, books.size() > 1 ? "playercampaigndialogue" : "playerdialogue", panel
        );
        !error.empty()
    )
        return error;
    std::vector<Widget> rows;
    std::vector<Widget> scrollbars;
    for (auto& control : panel.children) {
        if (same_name(control.name.text, "PlayerEditName")) {
            control.edit_text.text = player;
            control.edit_text.length = static_cast<int32_t>(player.size());
        }
        if (same_name(control.name.text, "OK") && player.empty())
            control.state = 0;
        if (control.kind == formats::gui::Kind::list_box) {
            append_list_bar(control, scrollbars, nullptr);
        }
        if (!same_name(control.name.text, "CampaignList"))
            continue;
        if (auto error = append_list_rows(
                control,
                "CampaignName",
                choices,
                rows,
                [&](size_t index) -> const std::string& { return books.at(index).title; }
            );
            !error.empty())
            return error;
    }
    if (books.size() > 1 && rows.empty())
        return "Missing campaign list template.";
    panel.children.insert(panel.children.end(), rows.begin(), rows.end());
    // The lower end of the player bar lies behind the Delete button.
    const auto lists =
        std::find_if(panel.children.begin(), panel.children.end(), [](const auto& widget) {
            return widget.kind == formats::gui::Kind::list_box;
        });
    panel.children.insert(lists, scrollbars.begin(), scrollbars.end());
    return {};
}

void Campaign::select(uint32_t page) {
    active_book = choices.selection;
    active_player = player;
    choosing = false;
    notice.clear();
    cursor.count = static_cast<uint32_t>(book().table.count);
    unlocked = cursor.current = std::clamp(page, 1u, cursor.count);
    pages.resize(cursor.count + 1);
    for (uint32_t i = 0; i <= cursor.count; ++i)
        pages[i].links = {i == cursor.count ? 0 : i + 1, i ? i - 1 : cursor.count};
}

void Campaign::show_notice(const std::string& key) {
    notice = languages::translate(&journal.captions(), key.c_str());
}

std::optional<ChapterLocation> Campaign::find_chapter(
    const AssetStore& store, std::string_view file, std::string_view title
) const {
    for (size_t row = 0; row < books.size(); ++row) {
        const auto& entry = books[row];
        if (!same_name(file, entry.file))
            continue;
        for (int32_t index = 0; index < entry.table.count; ++index) {
            const auto& chapter = entry.table.missions[index];
            if (same_name(title, chapter.name) &&
                store.file_size(std::string("missions/") + chapter.file))
                return ChapterLocation{static_cast<int32_t>(row), static_cast<uint32_t>(index) + 1};
        }
    }
    return std::nullopt;
}

std::string Campaign::read_orders(const AssetStore& store) {
    namespace files = oa::data::campaign_file;
    constexpr size_t instructions = 4;
    mission = {};
    CampaignFile text(mission, 1, store);
    const BookSource source{store, journal.captions()};
    const auto& file = journal.launch_file();
    uint32_t page = journal.page();
    notice = journal.playable() ? "" : "Chapter preview only";
    if (!files::load_file(text, file.c_str(), source))
        return source.failure;
    if (same_name(file, alternate)) {
        // The alternate ending is started by its mission's name: the chapter
        // is the one in that book whose name matches, not the page shown.
        namespace table = oa::data::mission_table;
        page = 0;
        const auto count =
            table::count_missions(text.campaign.root, data::campaign::campaign_mission_capacity);
        for (int32_t index = 0; index < count && !page; ++index) {
            char name[sizeof mission.mission_name]{};
            table::mission_title(
                table::mission_block(text.campaign.root, index),
                source.catalogue.language,
                name,
                sizeof name
            );
            if (same_name(name, journal.launch_mission()))
                page = static_cast<uint32_t>(index) + 1;
        }
        if (!page)
            return "The alternate campaign has no mission " + journal.launch_mission() + ".";
    }
    if (page > 1) {
        source.failure.clear();
        source.bind(text, static_cast<int32_t>(page) - 1);
    }
    if (!source.failure.empty())
        return source.failure;
    mission_path = source.mission_path;
    if (!same_name(file, alternate) &&
        !same_name(mission_path, std::string("missions/") + chapter().file))
        return "The mission does not match the selected chapter.";

    struct Reader {
        const AssetStore* context;
        int32_t (*size)(const AssetStore*, const char*) = [](const AssetStore* assets,
                                                             const char* path) -> int32_t {
            const auto length = assets->file_size(path);
            return length <= formats::tdf::max_input_bytes ? static_cast<int32_t>(length) : 0;
        };
        int32_t (*read)(const AssetStore*, const char*, char*, uint32_t) =
            [](const AssetStore* assets, const char* path, char* out, uint32_t size) -> int32_t {
            return assets->read_chunk(path, 0, {reinterpret_cast<uint8_t*>(out), size})
                       ? static_cast<int32_t>(size)
                       : 0;
        };
    } reader{&store};

    const char* briefing_path = text.paths[instructions];
    const char* packed =
        briefing_path == nullptr ? nullptr : ui::language::file_text(briefing_path);
    const auto* message = files::load_briefing_text(
        text,
        &reader,
        instructions,
        files::BriefingRead::refresh,
        packed == nullptr ? std::string_view{} : std::string_view(packed)
    );
    mission.briefing = message ? 1 : 0;
    orders = message ? message : "";
    std::erase(orders, '\r');
    if (auto problem = read_panel(store, "briefing", briefing); !problem.empty())
        return problem;
    const auto left = (journal.book.width - briefing.width) / 2;
    const auto top = (journal.book.height - briefing.height) / 2;
    for (auto& field : briefing.children) {
        if (same_name(field.name.text, "Static0"))
            caption(field, "Briefing");
        if (same_name(field.name.text, "Line0"))
            caption(field, chapter_label + " " + std::to_string(page));
        if (same_name(field.name.text, "Line1"))
            caption(field, book().titles.at(page - 1));
        if (same_name(field.name.text, "Line2")) {
            constexpr int32_t wrap_left = 21;
            field.height = briefing.height - field.y;
            for (auto& line : field.texts)
                line.alignment = wrap_left;
            caption(field, orders.empty() ? "No briefing found." : orders);
        }
        field.x += left;
        field.y += top;
    }
    return {};
}
} // namespace oa::kingdoms::app
