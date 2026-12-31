// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The adventure journal, player changes and the transition into a chapter.
#include "oa/kingdoms/ui/screens_campaign.hpp"

#include "controls.hpp"
#include "oa/base/text.hpp"
#include "oa/data/campaign_file.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/campaign.hpp"
#include "oa/kingdoms/data/campaign_runtime.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/frontend/player_folders.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"
#include "oa/kingdoms/ui/screens_campaign/briefing.hpp"
#include "oa/kingdoms/ui/screens_campaign/loading.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <optional>
#include <stdexcept>

namespace oa::kingdoms::ui::screens_campaign {
namespace {

namespace profiles = frontend::profiles;
namespace players = frontend::players;
namespace reader = profiles::reader;
namespace progress = data::campaign_runtime::progress;
namespace language = data::languages;
namespace bank = oa::data::save_bank;
namespace campaign = data::campaign;
namespace files = oa::data::campaign_file;
namespace face = gui::toolkit_ops::face;
using Kind = oa::formats::gui::Kind;
constexpr int32_t first_expansion_picture = 50;
constexpr int32_t other_book_picture = 49;
constexpr auto darien = "book of darien.tdf";
constexpr auto plague = "the iron plague.tdf";
constexpr std::string_view saved_games = "SavedGames";
constexpr oa_ref32 player_slot = 1, first_mission_slot = 3;
// Page references run from the sentinel through the last installed mission.
constexpr oa_ref32 book_slot = campaign::campaign_mission_capacity + 1;
constexpr oa_ref32 campaign_slot = first_mission_slot + campaign::campaign_mission_capacity;
constexpr profiles::ViewSize display{640, 480};

/// Opens one installed panel, refusing incomplete documents.
Widget panel(const AssetStore& store, const char* file, std::string& problem) {
    const auto data = store.read_if_present(file);
    if (data) {
        auto parsed = oa::formats::gui::parse(
            {reinterpret_cast<const char*>(data->bytes.data()), data->bytes.size()}
        );
        if (parsed.ok() && parsed.value->roots.size() == 1)
            return std::move(parsed.value->roots.front());
    }
    problem = std::string("Cannot open ") + file;
    return Widget{};
}

/// Counts the pictures in the named sequence, independently of the GUI's initial states.
int32_t pictures(const AssetStore& store, Widget& root) {
    namespace gaf = oa::formats::gaf;
    auto* image = find_control(root, "ChapterImage");
    if (!image || static_cast<size_t>(image->state) >= image->frames.size())
        return 0;
    const auto& frame = image->frames[static_cast<size_t>(image->state)];
    if (auto archive = store.read_if_present("anims/" + frame.gaf.text)) {
        auto parsed =
            gaf::parse(archive->bytes, gaf::PixelData::checked, UINT16_MAX, gaf::Game::kingdoms);
        if (parsed.ok())
            for (const auto& sequence : parsed.archive->sequences)
                if (oa::same_archive_file_name(sequence.name, frame.sequence.text))
                    return static_cast<int32_t>(sequence.frames.size());
    }
    return 0;
}

/// Checks the two expansion tables and the first playable map.
bool installed(const AssetStore& store, bool suppressed) {
    struct Probe {
        const AssetStore& store;
        bool suppressed;
        std::optional<AssetData> table{};
    } probe{store, suppressed};

    progress::ExpansionHooks hooks{};
    hooks.context = &probe;
    hooks.pretend_no_expansion = [](void* p) -> uint8_t {
        return static_cast<Probe*>(p)->suppressed;
    };
    hooks.build_path = [](void*,
                          const char*,
                          std::span<char> out,
                          const char* dir,
                          const char* stem,
                          const char* ext) {
        std::snprintf(out.data(), out.size(), "%s/%s.%s", dir, stem, ext);
    };
    hooks.open = [](void* context, const char* path) -> oa_ref32 {
        auto& p = *static_cast<Probe*>(context);
        p.table = p.store.read_if_present(path);
        return p.table.has_value();
    };
    hooks.close = [](void* p, oa_ref32) { static_cast<Probe*>(p)->table.reset(); };
    progress::ExpansionCache cache{};
    return progress::campaign_has_iron_plague(cache, hooks) &&
           store.file_size("missions/takx01_dh.ota") != 0;
}

/// Says why a campaign table cannot be read, in the original's words. The original
/// ends after showing them; here the chooser stays, so another book can be opened.
///
/// @param text the table
/// @param book name of the table's file, with its extension
/// @return the message, or nothing when the table can be read
std::string table_fault(std::string_view text, std::string_view book) {
    namespace tdf = oa::formats::tdf;
    tdf::OwnedDocument document;
    tdf::ParseError error;
    if (document.parse(text, &error))
        return {};
    const char* fault = nullptr;
    switch (error.status) {
    case tdf::ParseStatus::sub_record_close_missing:
        fault = "Sub-record - closing ']' not found";
        break;
    case tdf::ParseStatus::sub_record_open_missing:
        fault = "Sub-record - opening '{' not found";
        break;
    case tdf::ParseStatus::equals_missing:
        fault = "Data field - '=' not found";
        break;
    case tdf::ParseStatus::semicolon_missing:
        fault = "Data field - ';' not found";
        break;
    case tdf::ParseStatus::unexpected_end:
        fault = "End of file - nextblock not zero";
        break;
    default:
        // The engine's own limits have no words in the original.
        fault = tdf::parse_status_message(error.status);
        break;
    }
    const std::string block = error.block_name[0] ? error.block_name : "root";
    return std::string("Parse error in .TDF File! ") + fault + " - name = '" + block +
           "' from file camps\\" + std::string(book.substr(0, book.find_last_of('.'))) + ".TDF";
}

/// What a progress file says about one book.
struct Mark {
    int32_t mission{-1}; ///< Place of the last chapter fought, or -1 when the book lacks it.
    bool won{};
};

/// Reads the last chapter fought and its outcome.
std::optional<Mark>
read_mark(const ingame_menus::SavedBank& summary, const campaign::CampaignTable& table) {
    if (!summary)
        return std::nullopt;
    Mark mark;
    mark.won = bank::bank_get_int(summary.get(), "Victory", 1) != 0;
    const char* saved = bank::bank_get_text(summary.get(), "Mission", "");
    for (int32_t i = 0; i < table.count && mark.mission < 0; ++i)
        if (oa::same_archive_file_name(saved, table.missions[i].name))
            mark.mission = i;
    return mark;
}

/// Sorts the displayed words, keeping the file with each label. The alternate ending
/// belongs to The Iron Plague and is never a separate choice.
/// @return whether the dialog must supply the chosen filename
bool tdf_load_campaign_list(
    Choice& choice,
    const AssetStore& store,
    const language::TranslationTable& words,
    bool expansion,
    const BookOptions& options
) {
    const bool suppressed = options.suppress_expansion;
    auto& books = choice.campaigns;
    books.clear();
    for (const auto& path : store.list_effective_in_mount_order("camps", ".tdf")) {
        auto file = path.substr(path.find_last_of("/\\") + 1);
        if ((suppressed && file != darien) || file == "ipalt.tdf" || (!expansion && file == plague))
            continue;
        std::string title = language::translate(&words, file.c_str());
        // The demo's word list does not name its book.
        if (file == darien && title == file)
            title = "Book of Darien";
        if (options.title)
            if (std::string own = options.title(file); !own.empty())
                title = std::move(own);
        books.push_back({file, std::move(title), {}});
    }
    std::stable_sort(books.begin(), books.end(), [](const auto& left, const auto& right) {
        return oa::formats::tdf::compare_nocase(left.title.c_str(), right.title.c_str()) < 0;
    });
    for (size_t i = 0; i < books.size(); ++i) {
        auto& book = books[i];
        book.control = book.file == darien   ? "BookOfDarien"
                       : book.file == plague ? "IronPlague"
                                             : "CampaignName" + std::to_string(i);
    }

    // Count the installed choices before adding the disabled expansion label.
    struct Catalogue {
        const Choice* context{};
        int32_t (*count)(const Choice*, const char*){};
    } catalogue{&choice, [](const Choice* list, const char*) {
                    return static_cast<int32_t>(list->campaigns.size());
                }};

    const auto count = files::count_files(&catalogue, "camps/*.tdf", suppressed);
    if (!expansion && books.size() == 1 && books.front().file == darien)
        books.push_back({plague, {}, "IronPlague"});
    // The name-only dialog assumes Darien, so even a lone custom book needs its filename.
    return count > 1 || (count == 1 && books.front().file != darien);
}

} // namespace

std::optional<AssetData> read_campaign(const AssetStore& store, std::string_view path) {
    try {
        if (auto file = store.read_if_present(path))
            return file;
        // A keyed installation can list an added loose book without opening it by default.
        return store.read_if_present(path, LoosePolicy::prefer_loose);
    } catch (const std::runtime_error&) {
        return std::nullopt;
    }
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

/// Uses the shared campaign reader with the mission's briefing path.
std::string read_briefing(const AssetStore& store, const std::string& path) {
    namespace files = oa::data::campaign_file;

    struct Source {
        const char* paths[1]{};
        char* briefing_text{};

        ~Source() { std::free(briefing_text); }
    } source{{path.c_str()}};

    struct Services {
        const AssetStore* context{};
        int32_t (*size)(const AssetStore*, const char*){};
        int32_t (*read)(const AssetStore*, const char*, char*, uint32_t){};
    } services{&store};

    services.size = [](const AssetStore* assets, const char* name) {
        const auto length = assets->file_size(name);
        return length > oa::formats::tdf::max_input_bytes ? 0 : static_cast<int32_t>(length);
    };
    services.read = [](const AssetStore* assets, const char* name, char* text, uint32_t length) {
        return assets->read_chunk(name, 0, {reinterpret_cast<uint8_t*>(text), length})
                   ? static_cast<int32_t>(length)
                   : 0;
    };
    const char* packed = oa::kingdoms::ui::language::file_text(path);
    const char* text = files::load_briefing_text(
        source,
        &services,
        0,
        files::BriefingRead::refresh,
        packed == nullptr ? std::string_view{} : std::string_view(packed)
    );
    return text ? text : "";
}

bool expansion_installed(const AssetStore& store, bool suppressed) {
    return installed(store, suppressed);
}

void ui_open_book_of_darien(
    frontend::BookScreen& screen, Widget& root, int32_t mode, int32_t frames, std::string_view help
) {
    screen.pending = 1;
    screen.mode = mode;
    if (auto* image = find_control(root, "ChapterImage");
        image && image->kind == Kind::static_widget &&
        static_cast<size_t>(image->state) < image->frames.size()) {
        const auto frame = image->frames[static_cast<size_t>(image->state)];
        if (!frame.gaf.text.empty() && !frame.sequence.text.empty()) {
            image->state_count = frames;
            image->frames.assign(1, frame);
            image->frames.front().frame = 0;
            image->state = 0;
        }
    }
    if (!help.empty()) {
        if (auto* button = find_control(root, "ChangeUser"); button && button->kind == Kind::button)
            button->help.text = {static_cast<int32_t>(help.size()), std::string(help)};
    }
}

int32_t chapter_picture(std::string_view file, int32_t index, int32_t frames) {
    const uint32_t page = static_cast<uint32_t>(index);
    int32_t picture = other_book_picture;
    if (oa::same_archive_file_name(file, plague) || oa::same_archive_file_name(file, "IPalt.tdf"))
        picture = static_cast<int32_t>(page + first_expansion_picture);
    else if (oa::same_archive_file_name(file, darien))
        picture = static_cast<int32_t>(page + 1);
    return picture < frames ? picture : 0;
}

void tdf_load_campaign_chapter(
    Widget& root,
    std::string_view file,
    int32_t index,
    std::string_view title,
    std::string_view balance
) {
    const auto number = static_cast<uint32_t>(index) + 1;
    if (auto* label = find_control(root, "ChapterNumber"))
        gui::panel::caption_existing(*label, std::to_string(number), 0);
    if (auto* image = find_control(root, "ChapterImage"); image && !image->frames.empty()) {
        image->frames.front().frame = chapter_picture(file, index, image->state_count);
    }
    std::string line(title);
    if (!balance.empty())
        line.append(" (").append(balance).append(")");
    constexpr int32_t title_style = 21;
    if (auto* label = find_control(root, "ChapterText"))
        gui::panel::caption_existing(*label, line, title_style);
}

struct Adventure::State {
    const AssetStore& store;
    KingdomsGame& game;
    frontend::BookScreen panel{};
    profiles::PlayerProfile profile{};
    frontend::LobbyBookNode shelf{};
    // The book compares the last six typed characters. Its string has a share byte
    // before the characters and a terminator after them.
    frontend::CheatLine line{};
    std::array<uint8_t, 8> typed{};
    // The campaign reader bounds the table. Slot zero links the first and last chapters.
    std::array<profiles::MissionNode, campaign::campaign_mission_capacity + 1> pages{};
    campaign::CampaignTable table{};
    language::TranslationTable words{};
    players::Folders folders{};
    bool deleted{}; ///< The player of the book was deleted since it was opened.
    std::string player{};
    std::string file{};
    std::string selected{};
    std::string launch{};
    Progress* progress{};
    std::string body{};
    uint8_t held{};
    bool available{};
    bool multiple{};
    bool balance{};
    std::function<std::string(std::string_view)> show{}; ///< BookOptions::show
    sim::core::units::MissionHeader mission{};
    Widget covered{};
    Widget loading{};
    frontend::GameInformation information{};
    frontend::screens::HelpPrefix page{};
    WrapOrders wrap{};
    void* drawing{};
    Screen previous{Screen::loading};

    /// Keeps mounted data and game records with their owners.
    State(const AssetStore& assets, KingdomsGame& match) : store(assets), game(match) {}

    /// Releases every entry of the interface catalogue.
    ~State() { language::translation_table_free(&words); }

    /// Returns the current language's wording, or the key itself.
    const char* word(const char* key) const { return language::translate(&words, key); }

    /// Opens an installed panel with its captions in the current language.
    Widget open(const char* path, std::string& problem) const {
        auto opened = screens_campaign::panel(store, path, problem);
        gui::panel::word_captions(opened, [this](const char* id) { return word(id); });
        return opened;
    }
};

Adventure::Adventure(const AssetStore& store, KingdomsGame& game)
    : state_(std::make_unique<State>(store, game)) {
}

Adventure::~Adventure() {
    dismiss_briefing(state_->game, state_->held);
}

void Adventure::open(const std::filesystem::path& folder, const BookOptions& options) {
    auto& s = *state_;
    s.folders = {options.saves, {}};
    if (options.saves.empty())
        s.folders.own = folder / saved_games;
    else
        s.folders.installed = players::folder_of(folder, saved_games);
    s.progress = options.progress;
    problem.clear();
    s.balance = options.crusades_balance;
    if (!language::load_translation_table(&s.words, s.store, options.language.c_str())) {
        problem = "Cannot read campaign captions";
        return;
    }
    book = s.open("guis/bod.gui", problem);
    if (!problem.empty())
        return;
    s.available = installed(s.store, options.suppress_expansion);
    s.show = options.show;
    s.multiple = tdf_load_campaign_list(choice, s.store, s.words, s.available, options);
    const auto help = s.multiple ? s.word("CHANGE_USER_CAMPAIGN_BUTTON_HELP") : "";
    if (!s.player.empty() &&
        ((!s.available && s.file == plague) || choice.campaign_index(s.file) < 0)) {
        s.player.clear();
        s.profile = {};
        s.shelf = {};
    }
    ui_open_book_of_darien(s.panel, book, !s.player.empty(), pictures(s.store, book), help);
    choice.profiles = players::names(s.folders);
    choice.text_width = options.name_width;
    update_pages(options);
}

void Adventure::update_pages(const BookOptions& options) {
    auto& s = *state_;

    struct Page {
        Adventure& owner;
        State& state;
        const BookOptions& options;
        bool reading{};
        KingdomsWindow previous{}, next{};
        frontend::LobbyMissionNode current{};
        std::string title{};

        static Page& get(void* p) { return *static_cast<Page*>(p); }
    } page{*this, s, options};

    frontend::PageHooks hooks{};
    hooks.context = hooks.store.context = &page;
    // Both chooser layouts use the dialog owned by this adventure.
    hooks.store.allocate = [](void*, uint32_t) -> oa_ref32 { return player_slot; };
    hooks.store.bytes = [](void* context, oa_ref32 block) -> uint8_t* {
        auto& p = Page::get(context);
        auto& state = p.state;
        if (block == book_slot)
            return reinterpret_cast<uint8_t*>(&state.shelf);
        if (block == campaign_slot - 1) {
            p.title.assign(1, '\0');
            p.title += state.file;
            return reinterpret_cast<uint8_t*>(p.title.data());
        }
        if (block == state.shelf.node.book.sentinel)
            return reinterpret_cast<uint8_t*>(&state.pages[block]);
        p.current.node = state.pages.at(block);
        p.current.mission_index = static_cast<int32_t>(block) - 1;
        return reinterpret_cast<uint8_t*>(&p.current);
    };
    hooks.several_books = [](void* context) -> uint8_t {
        return Page::get(context).state.multiple;
    };
    hooks.lookup_line = [](void* context, const char* key) {
        return Page::get(context).state.word(key);
    };
    hooks.apply_page = [](void* context, const char* player, const char* title) {
        auto& p = Page::get(context);
        p.owner.choice.accepted = player;
        p.owner.choice.file = p.state.file;
        p.owner.dispatch(title ? "PlayerCampaignDialogue" : "PlayerDialogue");
    };
    hooks.open_player = [](void* context, oa_ref32) { Page::get(context).owner.choose(); };
    hooks.open_section = [](void* context, int32_t mode, const char* section) {
        Page::get(context).reading = mode == 1 && std::string_view(section) == "GameOptions";
    };
    hooks.read_favorite =
        [](void* context, const char* key, char* out, int32_t size, const char* blank) {
            const auto& p = Page::get(context);
            const auto name = std::string_view(key);
            const char* value = blank;
            if (p.reading) {
                if (name == "FavoriteUser")
                    value = p.options.favorite_user.c_str();
                else if (name == "FavoriteCampaign")
                    value = p.options.favorite_campaign.c_str();
            }
            std::snprintf(out, static_cast<size_t>(size), "%s", value);
        };
    hooks.close_section = [](void* context) { Page::get(context).reading = false; };
    hooks.open_player_campaign = [](void* context, oa_ref32, const char* user, const char* title) {
        auto& p = Page::get(context);
        const auto& names = p.owner.choice.profiles;
        // The field shows the remembered name as the list does.
        const auto found = std::find_if(names.begin(), names.end(), [&](const auto& name) {
            return user && oa::base::text::iequals(name.c_str(), user);
        });
        p.owner.choose(
            found != names.end() ? std::string(*found) : std::string{}, title ? title : ""
        );
    };
    hooks.find_widget =
        [](void* context, frontend::BookScreen*, const char* name, const char*) -> KingdomsWindow* {
        auto& p = Page::get(context);
        auto* button = find_control(p.owner.book, name);
        if (!button || button->kind != Kind::button)
            return nullptr;
        auto& window = button->name.text == "PreviousPage" ? p.previous : p.next;
        window.state_index = button->state;
        return &window;
    };
    hooks.set_state = [](void* context, KingdomsWindow& button, int32_t state) {
        auto& p = Page::get(context);
        button.state_index = state;
        auto* item =
            find_control(p.owner.book, &button == &p.previous ? "PreviousPage" : "NextPage");
        item->state = state;
        return state;
    };
    auto account = s.profile;
    account.current = book_slot;
    frontend::bod_main_refresh_page(
        s.panel, account, s.player.c_str(), !s.player.empty(), "", hooks
    );
    if (screen == Screen::book)
        root = book;
}

void Adventure::choose(std::string_view player, std::string_view title) {
    auto& s = *state_;
    lists = {};
    const char* combined = "guis/playercampaigndialogue.gui";
    root = s.open(
        (s.multiple && s.store.file_size(combined)) || !s.store.file_size("guis/playerdialogue.gui")
            ? combined
            : "guis/playerdialogue.gui",
        problem
    );
    if (!problem.empty())
        return;
    choice.open(root, s.available, player, choice.campaign_index(title), &s.words);
    screen = Screen::choice;
}

const std::string& Adventure::player() const {
    return state_->player;
}

std::filesystem::path Adventure::installed_folder() const {
    return players::installed_folder_of(state_->folders, state_->player);
}

const std::string& Adventure::file() const {
    return state_->file;
}

const std::string& Adventure::launch_file() const {
    return state_->launch;
}

const std::string& Adventure::launch_mission() const {
    return state_->selected;
}

uint32_t Adventure::page() const {
    return state_->shelf.node.book.current;
}

int32_t Adventure::mark() const {
    return state_->shelf.mission_total;
}

bool Adventure::expansion_available() const {
    return state_->available;
}

bool Adventure::chooses_campaign() const {
    return state_->multiple;
}

const language::TranslationTable& Adventure::captions() const {
    return state_->words;
}

bool Adventure::playable() const {
    return page() && static_cast<int32_t>(page() - 1) <= state_->shelf.mission_total;
}

void Adventure::resume_page(std::string_view file, uint32_t chapter) {
    auto& s = *state_;
    if (!oa::same_archive_file_name(s.file, file)) {
        choice.accepted = s.player;
        const auto index = choice.campaign_index(file);
        if (index < 0 || (!s.available && oa::same_archive_file_name(file, plague))) {
            problem = "The saved chapter is not installed.";
            return;
        }
        choice.file = choice.campaigns[static_cast<size_t>(index)].file;
        choice.iron = choice.file == plague;
        dispatch(s.multiple ? "PlayerCampaignDialogue" : "PlayerDialogue");
        if (!problem.empty())
            return;
    }
    auto& cursor = s.shelf.node.book;
    if (!oa::same_archive_file_name(s.file, file) || !chapter || chapter > cursor.count) {
        problem = "The saved chapter is not installed.";
        return;
    }
    cursor.current = chapter;
    refresh();
}

void Adventure::finish(bool won) {
    auto& s = *state_;
    if (won) {
        auto& cursor = s.shelf.node.book;
        profiles::ui_next_campaign_page(cursor, s.pages);
        const auto earned = static_cast<int32_t>(cursor.current - 1);
        if (earned > s.shelf.mission_total)
            s.shelf.mission_total = earned;
        if (s.progress) {
            auto& mark = (*s.progress)[{s.player, s.file}];
            mark = std::max(mark, page());
        }
    }
    s.panel.window.close = 0;
    refresh();
}

std::string_view Adventure::mission() const {
    const auto& s = *state_;
    const auto current = s.shelf.node.book.current;
    return current ? s.table.missions[current - 1].name : "";
}

void Adventure::refresh() {
    auto& s = *state_;
    s.selected = mission();
    s.launch = s.file;
    if (auto* play = find_control(book, "Play")) {
        play->enabled = 1;
        play->state = playable() ? 2 : 0;
    }
    tdf_load_campaign_chapter(
        book,
        s.file,
        static_cast<int32_t>(s.shelf.node.book.current) - 1,
        s.word(s.selected.c_str()),
        s.balance ? s.word("Crusades Balance") : ""
    );
    screen = Screen::book;
    update_pages();
}

void Adventure::click(std::string_view name, bool twice) {
    switch (screen) {
    case Screen::choice:
        switch (choice.click(root, name, twice)) {
        case ChoiceResult::accept:
            dispatch(chooses_campaign() ? "PlayerCampaignDialogue" : "PlayerDialogue");
            break;
        case ChoiceResult::cancel:
            screen = choice.to_menu || state_->player.empty() ? Screen::menu : Screen::book;
            root = book;
            break;
        case ChoiceResult::stay:
            break;
        }
        return;
    case Screen::saves:
        if (name == "Cancel" || name == "Previous") {
            root = book;
            screen = Screen::book;
        }
        return;
    case Screen::information:
        if (name == "Ok" || name == "Briefing")
            information_click(name);
        else if (auto* list = info_list(root)) {
            if (name == "incbutton")
                scroll_game_info(root, list->first_row - 1, rows);
            if (name == "decbutton")
                scroll_game_info(root, list->first_row + 1, rows);
        }
        return;
    case Screen::book:
        if (auto* button = find_control(root, name);
            button && button->kind == Kind::button && button->enabled && button->state != 0) {
            // The installed book opens with Change User pressed in. It stands up as it is let
            // go, so only its later presses are heard.
            if (auto* own = find_control(book, name); own && own->state == face::pressed)
                own->state = face::unpressed;
            dispatch(name);
        }
        return;
    default:
        return;
    }
}

void Adventure::dispatch(std::string_view name) {
    auto& s = *state_;

    struct Journal {
        Adventure& owner;
        State& state;
        std::string_view sender;
        KingdomsWindow button{};
        reader::CampaignBook volume{};
        reader::MissionPlace place{};
        std::string directory{};
        std::optional<Mark> mark{};
        ingame_menus::SavedBank summary{nullptr, nullptr};
        std::string campaign_name{};
        std::string mission_name{};

        /// Resolves the active book's services during this notification.
        static Journal& get(void* context) { return *static_cast<Journal*>(context); }
    } journal{*this, s, name};

    profiles::BookHooks hooks{};
    auto& load_hooks = hooks.load;
    hooks.context = hooks.windows.context = load_hooks.context = &journal;
    hooks.windows.window = [](void* context, oa_ref32) -> KingdomsWindow& {
        return Journal::get(context).button;
    };
    hooks.windows.named = [](void* context, const KingdomsWindow&, const char* key) {
        return Journal::get(context).sender == key;
    };
    hooks.windows.main_menu = [](void* context, const char*, int32_t) {
        auto& j = Journal::get(context);
        j.state.player.clear();
        j.state.profile = {};
        j.state.shelf = {};
        j.owner.screen = Screen::menu;
    };
    hooks.windows.characters = [](void* context, oa_ref32 slot) -> const char* {
        auto& j = Journal::get(context);
        if (slot == player_slot)
            return j.sender == "ChangeUser" ? j.state.player.c_str()
                                            : j.owner.choice.accepted.c_str();
        if (slot == campaign_slot)
            return j.sender == "PlayerCampaignDialogue" ? j.owner.choice.file.c_str()
                                                        : j.state.file.c_str();
        return j.state.table.missions[slot - first_mission_slot].name;
    };
    hooks.writable_characters = [](void* context, KingdomsStringObject&) {
        return Journal::get(context).state.player.data();
    };
    hooks.multiple = [](void* context, const profiles::PlayerProfile&) {
        return Journal::get(context).state.multiple;
    };
    hooks.choose_player = [](void* context) {
        auto& j = Journal::get(context);
        j.owner.choose(j.state.player);
    };
    hooks.choose_campaign = [](void* context, const char* player, const char* file) {
        auto& j = Journal::get(context);
        j.owner.choose(player, file);
    };
    hooks.choice = [](void*, oa_ref32) {
        return profiles::PlayerCampaign{player_slot, campaign_slot};
    };
    hooks.saved_games = [](void* context, int32_t) {
        auto& owner = Journal::get(context).owner;
        owner.root = owner.state_->open("guis/loadgame.gui", owner.problem);
        owner.screen = Screen::saves;
    };
    load_hooks.prepare_session = [](void* context, reader::SessionMarker*) {
        auto& state = Journal::get(context).state;
        state.mission = {};
        state.body.clear();
    };
    load_hooks.arm_session = [](void* context, reader::SessionMarker*, int32_t mode) {
        Journal::get(context).state.mission.kind = mode;
    };
    load_hooks.release_session = [](void* context, reader::SessionMarker*) {
        Journal::get(context).summary.reset();
    };
    load_hooks.make_directories = [](void* context, const char* path) {
        // Opening a book makes the player's own folder, so a new name is there next time.
        // Without one the book still opens, and only its progress cannot be written.
        auto& j = Journal::get(context);
        j.directory = std::string(path) + '\\';
        const auto name = j.directory.find('\\') + 1;
        (void)players::make_folder(
            j.state.folders.own,
            std::string_view(j.directory).substr(name, j.directory.size() - name - 1)
        );
    };
    load_hooks.load_book_files = [](void* context, const char* player, const char* detail) {
        auto& j = Journal::get(context);
        auto& state = j.state;
        const char* book_file = detail ? detail : darien;
        j.volume.name = book_file;
        if (state.show)
            j.owner.problem = state.show(book_file);
        if (!j.owner.problem.empty())
            return;
        const std::string resource = std::string("camps/") + book_file;
        auto file = read_campaign(state.store, resource);
        if (!file) {
            j.owner.problem = "Missing campaign: " + resource;
            return;
        }
        const std::string_view text{
            reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()
        };
        j.owner.problem = table_fault(text, book_file);
        if (!j.owner.problem.empty())
            return;
        const auto loaded = campaign::load_campaign(text, state.words.language);
        if (!loaded.ok || !loaded.table.count) {
            j.owner.problem = "No chapters in " + resource;
            return;
        }
        auto& cursor = state.shelf.node.book;
        // The list shows a name with a capital, however it was typed.
        const auto same_player = [player](const std::string& other) {
            return oa::base::text::iequals(other.c_str(), player);
        };
        if (state.deleted || !same_player(state.player) || state.file != book_file ||
            !cursor.current || cursor.current > static_cast<uint32_t>(loaded.table.count)) {
            cursor.current = 1;
            state.shelf.mission_total = 0;
            state.line = {};
            state.deleted = false;
        }
        for (const auto& [owned, mark] : state.progress ? *state.progress : Progress{}) {
            if (same_player(owned.first) && owned.second == book_file) {
                const auto earned = std::clamp(mark, 1u, static_cast<uint32_t>(loaded.table.count));
                if (static_cast<int32_t>(earned - 1) > state.shelf.mission_total) {
                    state.shelf.mission_total = static_cast<int32_t>(earned - 1);
                    cursor.current = earned;
                }
            }
        }
        state.player = player;
        state.file = book_file;
        state.profile.name.length = static_cast<uint32_t>(state.player.size());
        state.table = loaded.table;
        cursor.name.characters = campaign_slot;
        cursor.count = static_cast<uint32_t>(state.table.count);
        state.pages[0].links = {1, cursor.count};
        for (uint32_t index = 1; index <= cursor.count; ++index) {
            auto& page = state.pages[index];
            page.links = {index == cursor.count ? 0 : index + 1, index - 1};
            page.name.characters = first_mission_slot + index - 1;
        }
        j.place.index = static_cast<int32_t>(cursor.current) - 1;
    };
    load_hooks.refresh_window = [](void* context, reader::BookWindow*) {
        auto& owner = Journal::get(context).owner;
        if (owner.problem.empty())
            owner.update_pages();
    };
    load_hooks.find_static =
        [](void* context, reader::BookWindow*, const char* key, const char*) -> void* {
        auto* label = find_control(Journal::get(context).owner.book, key);
        return label && label->kind == Kind::static_widget ? label : nullptr;
    };
    load_hooks.set_caption = [](void*, void* label, const char* text, int32_t style) {
        if (label)
            gui::panel::caption_existing(*static_cast<Widget*>(label), text, style);
    };
    load_hooks.current_book = [](void* context) -> const reader::CampaignBook* {
        return &Journal::get(context).volume;
    };
    load_hooks.current_mission = [](void* context) -> const reader::MissionPlace* {
        return &Journal::get(context).place;
    };
    load_hooks.advance_mission = [](void* context, const reader::CampaignBook*) {
        auto& j = Journal::get(context);
        auto& state = j.state;
        profiles::ui_next_campaign_page(state.shelf.node.book, state.pages);
        j.place.index = static_cast<int32_t>(state.shelf.node.book.current) - 1;
    };
    load_hooks.loose_file_size = [](void* context, const char* path) -> int32_t {
        auto& j = Journal::get(context);
        if (!j.owner.problem.empty())
            return 0;
        const std::string_view file(path);
        if (!file.starts_with(j.directory) ||
            file.find_first_of("/\\", j.directory.size()) != std::string_view::npos)
            return 0;
        // The engine and the original may both have this player. The file that is further on
        // counts, and at the same chapter the one that won it.
        int32_t chosen = 0;
        j.mark.reset();
        for (const auto& save :
             players::files_of(j.state.folders, j.state.player, file.substr(j.directory.size()))) {
            std::error_code error;
            const auto length = std::filesystem::file_size(save, error);
            if (error || !length || length > bank::bank_image_byte_limit)
                continue;
            auto summary = ingame_menus::ui_read_saved_game_header(
                oa::platform::path_to_utf8(save).c_str(), bank::stdio_file_source()
            );
            const auto mark = read_mark(summary, j.state.table);
            const bool further =
                mark && (!j.mark || mark->mission > j.mark->mission ||
                         (mark->mission == j.mark->mission && mark->won && !j.mark->won));
            if (chosen && !further)
                continue;
            j.mark = mark;
            j.summary = std::move(summary);
            chosen = static_cast<int32_t>(length);
        }
        return chosen;
    };
    load_hooks.read_save_header = [](void* context, const char*) -> reader::SaveHeader* {
        auto& j = Journal::get(context);
        if (!j.summary) {
            j.owner.problem = "Cannot read campaign progress";
            return nullptr;
        }
        if (j.mark && j.mark->mission >= 0) {
            j.volume.mission_count = j.mark->mission;
            // A copy: the packed shelf gives no aligned number to refer to.
            const int32_t known = j.state.shelf.mission_total;
            j.state.shelf.mission_total = std::max(known, j.mark->mission);
        }
        return new reader::SaveHeader{};
    };
    load_hooks.save_key_present =
        [](void* context, reader::SaveHeader*, const char* key) -> int32_t {
        return bank::bank_has_field(Journal::get(context).summary.get(), key);
    };
    load_hooks.save_key_value =
        [](void* context, reader::SaveHeader*, const char* key, int32_t fallback) {
            return bank::bank_get_int(Journal::get(context).summary.get(), key, fallback);
        };
    load_hooks.release_save_header = [](void* context, reader::SaveHeader*) {
        Journal::get(context).summary.reset();
    };
    load_hooks.show_chapter = [](void* context, reader::BookWindow*) {
        auto& owner = Journal::get(context).owner;
        if (owner.problem.empty())
            owner.refresh();
    };
    hooks.key_down = [](void* context, int32_t) { return Journal::get(context).owner.shift; };
    hooks.restore_display = [](void* context) { Journal::get(context).owner.refresh(); };
    hooks.set_campaign = [](void* context, reader::SessionMarker*, const char* file) {
        Journal::get(context).campaign_name = file;
    };
    hooks.set_mission = [](void* context, reader::SessionMarker*, const char* mission_name) {
        Journal::get(context).mission_name = mission_name;
    };
    hooks.setup = [](void* context, reader::SessionMarker*, int32_t) {
        auto& j = Journal::get(context);
        j.state.game.mission = j.state.shelf.node.book.current;
        j.state.selected = j.mission_name;
        j.state.launch = j.campaign_name;
    };
    hooks.start = [](void* context, reader::SessionMarker*) -> uint8_t {
        auto& j = Journal::get(context);
        if (j.campaign_name.empty() || j.mission_name.empty() || !j.owner.playable())
            return 0;
        j.owner.load();
        return j.owner.problem.empty();
    };
    hooks.phase = [](void* context, int32_t phase) {
        Journal::get(context).state.game.match_phase = phase;
    };
    if (name == "PlayerDialogue" || name == "PlayerCampaignDialogue") {
        if (!players::valid_name(choice.accepted))
            return;
        // The progress reader builds this path in a fixed-size buffer.
        constexpr auto overhead =
            saved_games.size() + 2 + std::string_view("highwaterEXP.tak").size();
        if (choice.accepted.size() + choice.file.size() + overhead >=
            campaign::campaign_text_capacity) {
            problem = "Campaign progress path too long.";
            return;
        }
        s.profile.name.characters = player_slot;
    }
    profiles::reader::BookWindow window{};
    profiles::ui_handle_campaign_book_clicks(
        s.panel.window,
        window,
        s.profile,
        s.game,
        {{1, player_slot}, player_slot},
        {{&s.shelf.node, 1}, s.pages},
        hooks
    );
}

void Adventure::load() {
    auto& s = *state_;
    auto loading = s.open("guis/loadscreen.gui", problem);
    if (!problem.empty())
        return;
    // A campaign can give a chapter a name different from its map's stem.
    const auto& chapter = s.table.missions[page() - 1];
    const auto asset =
        "missions/" +
        (s.launch == s.file && chapter.file[0] ? std::string(chapter.file) : s.selected + ".ota");
    const auto path = asset.substr(0, asset.find_last_of('.'));
    const auto map = s.store.read_if_present(asset);
    if (!map || !oa::formats::ota::parse({reinterpret_cast<const char*>(map->bytes.data()),
                                          map->bytes.size()})
                     .ok()) {
        problem = "Cannot read map for " + s.selected;
        return;
    }
    s.body = read_briefing(s.store, path + ".txt");
    frontend::LoadStageMarks stages{};
    constexpr uint8_t complete = 100;
    stages.map = complete;
    frontend::DialogHooks session{};
    session.context = &s;
    session.lookup = [](void* context, const char* key) {
        return static_cast<State*>(context)->word(key);
    };
    session.mission_kind = [](void* context, uint32_t mission_slot) {
        auto& state = *static_cast<State*>(context);
        return mission_slot == state.shelf.node.book.current ? state.mission.kind : 0;
    };
    root = std::move(loading);
    fill_loading(root, s.word(s.selected.c_str()), s.game, stages, session);
    screen = Screen::loading;
}

void Adventure::answer_delete(bool remove) {
    auto& s = *state_;
    const auto name = choice.selected();
    const bool gone = remove && !name.empty() && players::remove_player(s.folders, name);
    if (gone) {
        const auto same = [&](std::string_view other) {
            return oa::base::text::iequals(other, std::string_view(name));
        };
        s.deleted = s.deleted || same(s.player);
        if (s.progress)
            std::erase_if(*s.progress, [&](const auto& entry) { return same(entry.first.first); });
    }
    choice.answer(root, gone);
}

void Adventure::back() {
    auto& s = *state_;
    switch (screen) {
    case Screen::book:
        click("Previous");
        break;
    case Screen::choice:
    case Screen::saves:
        click("Cancel");
        break;
    case Screen::information:
        root = std::move(s.covered);
        screen = s.previous;
        if (screen == Screen::loading)
            dismiss_briefing(s.game, s.held);
        break;
    case Screen::briefing:
        dismiss_briefing(s.game, s.held);
        root = std::move(s.loading);
        screen = Screen::loading;
        break;
    case Screen::loading:
        finish(false);
        break;
    case Screen::menu:
        break;
    }
}

void Adventure::key(int32_t key) {
    if (screen == Screen::choice)
        choice.key(root, key, {shift, control});
    else if (screen == Screen::book) {
        auto& s = *state_;
        frontend::KeyHooks hooks{};
        hooks.context = this;
        hooks.store.context = &s;
        hooks.store.bytes = [](void* context, oa_ref32 slot) -> uint8_t* {
            auto& owner = *static_cast<State*>(context);
            return slot == book_slot ? reinterpret_cast<uint8_t*>(&owner.shelf)
                                     : owner.typed.data();
        };
        hooks.enter_or_escape = [](void* context,
                                   KingdomsWindow&,
                                   const frontend::messages::ControlClick* event) -> uint8_t {
            auto& owner = *static_cast<Adventure*>(context);
            if (event->source == 13)
                owner.click("Play");
            else if (event->source == 27)
                owner.back();
            else
                return 0;
            return 1;
        };
        // Keep room for the incoming byte in the book's rolling text.
        auto& text = s.line.text;
        if (!s.line.primed) {
            s.line.primed = 1;
            text.characters = player_slot + 1;
            text.capacity = static_cast<uint32_t>(s.typed.size() - 2);
        }
        if (text.length == text.capacity && key != 13 && key != 27) {
            std::memmove(s.typed.data() + 1, s.typed.data() + 2, text.length);
            --text.length;
        }
        auto account = s.profile;
        account.current = book_slot;
        frontend::bod_main_on_key(s.panel, {0, static_cast<oa_ref32>(key)}, s.line, account, hooks);
        if (screen == Screen::book) {
            if (auto* play = find_control(book, "Play"))
                play->state = playable() ? 2 : 0;
            update_pages();
        }
    } else if (screen == Screen::information) {
        constexpr int32_t up = 0x40000052, down = 0x40000051;
        if (key == up || key == down)
            click(key == up ? "incbutton" : "decbutton");
    }
}

void Adventure::information_click(std::string_view name) {
    auto& s = *state_;

    struct Selection {
        Adventure& owner;
        State& state;
        const Widget& item;
        KingdomsWindow source{};
    };

    auto* group = name == "Briefing" ? find_control(root, "GroupBox0") : &root;
    const auto* pressed = group ? find_control(*group, name) : nullptr;
    if (!pressed)
        return;
    Selection selection{*this, s, *pressed};
    // The parent keeps one page. Its storage can be used again once the old page closes.
    constexpr oa_ref32 sender = 2;
    frontend::DialogHooks hooks{};
    hooks.context = &selection;
    hooks.control = [](void* object, oa_ref32 ref) -> KingdomsWindow& {
        auto& e = *static_cast<Selection*>(object);
        return ref == sender ? e.source : e.state.page.window;
    };
    hooks.widget_named = [](void* object, KingdomsWindow*, const char* key) -> uint8_t {
        return static_cast<Selection*>(object)->item.name.text == key;
    };
    hooks.widget_class = [](void* object, KingdomsWindow*, const char* key) -> uint8_t {
        return static_cast<Selection*>(object)->item.kind == Kind::radio_button &&
               std::string_view(key) == "RadioButton";
    };
    hooks.strings.context = &s.page;
    hooks.strings.allocate = [](void*, uint32_t) -> oa_ref32 { return 1; };
    hooks.strings.bytes = [](void* object, oa_ref32) { return static_cast<uint8_t*>(object); };
    hooks.open_briefing =
        [](void* object, frontend::screens::HelpPrefix*, frontend::GameInformation*) -> oa_ref32 {
        auto& e = *static_cast<Selection*>(object);
        e.owner.brief(true, e.state.wrap, e.state.drawing);
        return e.owner.problem.empty() ? 1 : 0;
    };
    frontend::ui_switch_game_information_page(s.information, {0, sender}, hooks);
    if (s.information.window.close)
        back();
}

void Adventure::brief(
    bool information, void (*wrap)(void*, const Widget&, std::string&), void* context
) {
    auto& s = *state_;
    auto page = s.open(information ? "guis/gameinfobriefing.gui" : "guis/briefing.gui", problem);
    if (!problem.empty())
        return;
    if (!find_control(page, information ? "BriefingText" : "Line2")) {
        problem = "Missing briefing line";
        return;
    }
    const auto orders = s.body.empty() ? std::string_view{} : std::string_view{s.body};
    if (information) {
        auto parent = s.open("guis/gameinformation.gui", problem);
        if (!problem.empty())
            return;
        if (!fill_game_info(parent, std::move(page), rows, orders, display, wrap, context)) {
            problem = "Missing briefing guide";
            return;
        }
        s.wrap = wrap;
        s.drawing = context;
        if (screen != Screen::information) {
            s.information = {};
            s.information.page = 1;
            s.page = {};
            s.covered = std::move(root);
            s.previous = screen;
            if (screen == Screen::loading)
                pause_briefing(s.game, s.held);
        }
        root = std::move(parent);
        lists = {};
        screen = Screen::information;
    } else {
        if (screen == Screen::loading)
            s.loading = std::move(root);
        root = std::move(page);
        fill_briefing(
            root,
            s.game,
            s.held,
            s.mission.kind,
            static_cast<int32_t>(s.game.mission) - 1,
            s.word("CHAPTER"),
            s.word(s.selected.c_str()),
            orders,
            display,
            wrap,
            context
        );
        screen = Screen::briefing;
    }
}

} // namespace oa::kingdoms::ui::screens_campaign
