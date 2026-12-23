// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The adventure journal, player changes and the transition into a chapter.
#include "oa/kingdoms/ui/screens_campaign.hpp"

#include "controls.hpp"
#include "oa/data/campaign_file.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/ota.hpp"
#include "oa/kingdoms/data/campaign.hpp"
#include "oa/kingdoms/data/campaign_runtime.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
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

namespace oa::kingdoms::ui::screens_campaign {
namespace {

namespace profiles = frontend::profiles;
namespace reader = profiles::reader;
namespace progress = data::campaign_runtime::progress;
namespace language = data::languages;
namespace bank = oa::data::save_bank;
namespace bink = oa::formats::bink;
namespace campaign = data::campaign;
namespace files = oa::data::campaign_file;
using Kind = oa::formats::gui::Kind;
constexpr int32_t first_expansion_picture = 50;
constexpr int32_t other_book_picture = 49;
constexpr auto darien = "book of darien.tdf";
constexpr auto plague = "the iron plague.tdf";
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

/// Determines whether the installed campaign directory offers more than one book.
bool multiple_books(const AssetStore& store, bool suppressed) {
    struct Catalogue {
        const AssetStore* context{};
        int32_t (*count)(const AssetStore*, const char*){};
    } catalogue{&store, [](const AssetStore* assets, const char*) {
                    return static_cast<int32_t>(assets->list_effective("camps", ".tdf").size());
                }};

    return static_cast<uint32_t>(files::count_files(&catalogue, "camps/*.tdf", suppressed)) > 1;
}

} // namespace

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
    std::filesystem::path folder{};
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
    sim::core::units::MissionHeader mission{};
    std::vector<std::string> films{}; ///< movies still to show, the next one last
    std::string film{};
    std::optional<AssetData> movie{};
    bink::Reader reader{};
    bink::Frame frame{};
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
};

Adventure::Adventure(const AssetStore& store, KingdomsGame& game)
    : state_(std::make_unique<State>(store, game)) {
}

Adventure::~Adventure() {
    dismiss_briefing(state_->game, state_->held);
}

void Adventure::open(const std::filesystem::path& folder, const BookOptions& options) {
    auto& s = *state_;
    s.folder = folder;
    s.progress = options.progress;
    problem.clear();
    s.balance = options.crusades_balance;
    if (!language::load_translation_table(&s.words, s.store, options.language.c_str())) {
        problem = "Cannot read campaign captions";
        return;
    }
    book = panel(s.store, "guis/bod.gui", problem);
    if (!problem.empty())
        return;
    s.multiple = multiple_books(s.store, options.suppress_expansion);
    s.available = installed(s.store, options.suppress_expansion);
    const auto help = s.multiple ? s.word("CHANGE_USER_CAMPAIGN_BUTTON_HELP") : "";
    if (!s.available && s.file == plague) {
        s.player.clear();
        s.profile = {};
        s.shelf = {};
    }
    ui_open_book_of_darien(s.panel, book, !s.player.empty(), pictures(s.store, book), help);
    choice.profiles.clear();
    std::error_code error;
    for (std::filesystem::directory_iterator entry(folder / "SavedGames", error), end;
         !error && entry != end;
         entry.increment(error)) {
        if (entry->is_directory(error))
            choice.profiles.push_back(oa::platform::path_to_utf8(entry->path().filename()));
    }
    std::sort(choice.profiles.begin(), choice.profiles.end());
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
        p.owner.choice.player = player;
        p.owner.choice.iron = title && p.state.file == plague;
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
        const bool found = user && std::find(names.begin(), names.end(), user) != names.end();
        const bool expansion = title && (oa::same_archive_file_name(title, plague) ||
                                         oa::same_archive_file_name(title, "The Iron Plague") ||
                                         oa::same_archive_file_name(title, p.state.word(plague)));
        p.owner.choose(found ? user : "", expansion);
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

void Adventure::choose(std::string_view player, bool expansion) {
    auto& s = *state_;
    lists = {};
    const char* combined = "guis/playercampaigndialogue.gui";
    root = panel(
        s.store,
        (s.multiple && s.store.file_size(combined)) || !s.store.file_size("guis/playerdialogue.gui")
            ? combined
            : "guis/playerdialogue.gui",
        problem
    );
    if (!problem.empty())
        return;
    choice.open(root, s.available, player, expansion, &s.words);
    screen = Screen::choice;
}

const std::string& Adventure::player() const {
    return state_->player;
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

const language::TranslationTable& Adventure::captions() const {
    return state_->words;
}

bool Adventure::playable() const {
    return page() && static_cast<int32_t>(page() - 1) <= state_->shelf.mission_total;
}

void Adventure::resume_page(std::string_view file, uint32_t chapter) {
    auto& s = *state_;
    if (!oa::same_archive_file_name(s.file, file)) {
        choice.player = s.player;
        choice.iron = oa::same_archive_file_name(file, plague);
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
    if (auto* play = find_control(book, "Play"))
        play->state = playable() ? 2 : 0;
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
            if (!choice.iron || state_->available)
                dispatch(state_->multiple ? "PlayerCampaignDialogue" : "PlayerDialogue");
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
            button && button->kind == Kind::button && button->enabled && button->state != 0)
            dispatch(name);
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
        std::filesystem::path directory{};
        std::string save{};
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
                                            : j.owner.choice.player.c_str();
        if (slot == campaign_slot)
            return j.sender == "PlayerCampaignDialogue" ? (j.owner.choice.iron ? plague : darien)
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
        j.owner.choose(j.state.player, false);
    };
    hooks.choose_campaign = [](void* context, const char* player, const char* file) {
        auto& j = Journal::get(context);
        j.owner.choose(player, oa::same_archive_file_name(file, plague));
    };
    hooks.choice = [](void*, oa_ref32) {
        return profiles::PlayerCampaign{player_slot, campaign_slot};
    };
    hooks.saved_games = [](void* context, int32_t) {
        auto& owner = Journal::get(context).owner;
        owner.root = panel(owner.state_->store, "guis/loadgame.gui", owner.problem);
        owner.screen = Screen::saves;
    };
    load_hooks.prepare_session = [](void* context, reader::SessionMarker*) {
        auto& state = Journal::get(context).state;
        state.mission = {};
        state.body.clear();
        state.frame = {};
        // The reader borrows the chapter movie's bytes.
        state.reader = {};
        state.movie.reset();
    };
    load_hooks.arm_session = [](void* context, reader::SessionMarker*, int32_t mode) {
        Journal::get(context).state.mission.kind = mode;
    };
    load_hooks.release_session = [](void* context, reader::SessionMarker*) {
        Journal::get(context).summary.reset();
    };
    load_hooks.make_directories = [](void* context, const char* path) {
        // Merely browsing an installed account never creates a save on disk.
        auto& j = Journal::get(context);
        std::string relative(path);
        std::replace(relative.begin(), relative.end(), '\\', '/');
        j.directory = j.state.folder / oa::platform::path_from_utf8(relative);
    };
    load_hooks.load_book_files = [](void* context, const char* player, const char* detail) {
        auto& j = Journal::get(context);
        auto& state = j.state;
        const char* book_file = detail ? detail : darien;
        j.volume.name = book_file;
        const std::string resource = std::string("camps/") + book_file;
        auto file = state.store.read_if_present(resource);
        if (!file) {
            j.owner.problem = "Missing campaign: " + resource;
            return;
        }
        const auto loaded = campaign::load_campaign(
            {reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()}
        );
        if (!loaded.ok || !loaded.table.count) {
            j.owner.problem = "No chapters in " + resource;
            return;
        }
        auto& cursor = state.shelf.node.book;
        if (state.player != player || state.file != book_file || !cursor.current ||
            cursor.current > static_cast<uint32_t>(loaded.table.count)) {
            cursor.current = 1;
            state.shelf.mission_total = 0;
            state.line = {};
        }
        if (state.progress) {
            const auto mark = state.progress->find({player, book_file});
            if (mark != state.progress->end()) {
                const auto earned =
                    std::clamp(mark->second, 1u, static_cast<uint32_t>(loaded.table.count));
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
        std::string relative(path);
        std::replace(relative.begin(), relative.end(), '\\', '/');
        const auto save = j.state.folder / oa::platform::path_from_utf8(relative);
        if (save.parent_path() != j.directory)
            return 0;
        std::error_code error;
        const auto length = std::filesystem::file_size(save, error);
        if (error || length > bank::bank_image_byte_limit)
            return 0;
        j.save = oa::platform::path_to_utf8(save);
        return static_cast<int32_t>(length);
    };
    load_hooks.read_save_header = [](void* context, const char*) -> reader::SaveHeader* {
        auto& j = Journal::get(context);
        j.summary =
            ingame_menus::ui_read_saved_game_header(j.save.c_str(), bank::stdio_file_source());
        if (!j.summary) {
            j.owner.problem = "Cannot read campaign progress";
            return nullptr;
        }
        const char* saved = bank::bank_get_text(j.summary.get(), "Mission", "");
        for (int32_t i = 0; i < j.state.table.count; ++i)
            if (oa::same_archive_file_name(saved, j.state.table.missions[i].name)) {
                j.volume.mission_count = i;
                if (i > j.state.shelf.mission_total)
                    j.state.shelf.mission_total = i;
                break;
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
        j.owner.play();
        return j.owner.problem.empty();
    };
    hooks.phase = [](void* context, int32_t phase) {
        Journal::get(context).state.game.match_phase = phase;
    };
    if (name == "PlayerDialogue" || name == "PlayerCampaignDialogue") {
        if (choice.player.empty() || choice.player == "." || choice.player == ".." ||
            choice.player.find_first_of("/\\:") != std::string::npos)
            return;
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

void Adventure::play() {
    auto& s = *state_;
    s.films = {"Movies/" + s.selected + ".bik"};
    if (auto side = side_film ? side_film(s.selected) : std::string{}; !side.empty())
        s.films.push_back(std::move(side));
    next_film();
}

void Adventure::next_film() {
    auto& s = *state_;
    while (!s.films.empty()) {
        s.film = std::move(s.films.back());
        s.films.pop_back();
        // The reader borrows the movie's bytes, so it goes first.
        s.reader = {};
        s.movie = s.store.read_if_present(s.film, LoosePolicy::prefer_loose);
        if (s.movie && bink::Reader::open(s.movie->bytes, s.reader) == bink::Error::none &&
            s.reader.decode(0, s.frame) == bink::Error::none) {
            screen = Screen::movie;
            return;
        }
    }
    load();
}

void Adventure::load() {
    auto& s = *state_;
    // The chapter's movies have ended or been skipped, and a skip leaves out the
    // ones not shown yet. The reader borrows the movie's bytes, so it goes
    // first. Its last picture stays.
    s.films.clear();
    s.reader = {};
    s.movie.reset();
    root = panel(s.store, "guis/loadscreen.gui", problem);
    if (!problem.empty())
        return;
    const auto path = "missions/" + s.selected;
    const auto map = s.store.read_if_present(path + ".ota");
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
    fill_loading(root, s.word(s.selected.c_str()), s.game, stages, session);
    screen = Screen::loading;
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
    case Screen::movie:
        load();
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
        choice.key(root, key, shift);
    else if (screen == Screen::book) {
        auto& s = *state_;
        constexpr int32_t left = 0x40000050, right = 0x4000004f;
        if (key == left || key == right) {
            dispatch(key == left ? "PreviousPage" : "NextPage");
            return;
        }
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

void Adventure::advance(uint64_t elapsed) {
    auto& s = *state_;
    if (screen != Screen::movie)
        return;
    const auto& movie = s.reader.movie();
    constexpr uint64_t milliseconds = 1000;
    const auto index = elapsed * movie.fps_numerator / (milliseconds * movie.fps_denominator);
    if (index >= movie.frame_count ||
        s.reader.decode(static_cast<uint32_t>(index), s.frame) != bink::Error::none)
        next_film();
}

const bink::Frame& Adventure::picture() const {
    return state_->frame;
}

const std::string& Adventure::film() const {
    return state_->film;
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
    const auto* control = group ? find_control(*group, name) : nullptr;
    if (!control)
        return;
    Selection selection{*this, s, *control};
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
    auto page =
        panel(s.store, information ? "guis/gameinfobriefing.gui" : "guis/briefing.gui", problem);
    if (!problem.empty())
        return;
    if (!find_control(page, information ? "BriefingText" : "Line2")) {
        problem = "Missing briefing line";
        return;
    }
    const auto orders = s.body.empty() ? std::string_view{} : std::string_view{s.body};
    if (information) {
        auto parent = panel(s.store, "guis/gameinformation.gui", problem);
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
