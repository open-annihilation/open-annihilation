// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the War Room's gathering, locator and Quick Play dialogues hold and what
// their buttons do. The console under them keeps the chat and the gatherings;
// the shared locator and Quick Play models hold the rest. The multiplayer
// screens load the installed panels, draw them and take the player's input.
#include "oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp"

#include "locator_rows.hpp"

#include "oa/boneyards/kingdoms_ui_screens_by_battles.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/release.hpp"
#include "oa/boneyards/screens/chat.hpp"
#include "oa/boneyards/screens/quickplay.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/boneyards/utf8.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/preview.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_gatherings {
namespace {

namespace messages = oa::kingdoms::ui::frontend::messages;
namespace panel_parts = oa::kingdoms::ui::gui::panel;
namespace shown = oa::kingdoms::ui::screens_multiplayer;
namespace skirmish = oa::kingdoms::ui::screens_skirmish;

using formats::gui::Kind;
using formats::gui::Widget;
using screens::QuickPlaySide;
using screens::QuickPlaySkill;

/// Area of the gatherings players make.
constexpr uint32_t kCustomArea = 0x1001;

/// Most characters of a gathering's name or password, or of a search.
constexpr int32_t kNameCharacters = 63;
/// Most characters of a gathering's description that its row keeps.
constexpr int32_t kDescriptionCharacters = 255;

constexpr int32_t kPulsesPerSecond = 30;
constexpr uint32_t kMillisecondsPerSecond = 1000;
/// Milliseconds one picture of the searching crystal ball stays.
constexpr uint32_t kBallFrameMs = 100;

constexpr const char* kPageFile = "boneyards/Templates/gathering.htm";
constexpr const char* kPlainFace = "times new roman (100).gaf";
constexpr const char* kNameFont = "B_Times New Roman (100).gaf";
/// Where a line about what the locator found breaks, and how its further rows begin.
constexpr int32_t kFoundWidth = 0x94;
constexpr std::string_view kHangingSpaces = "  ";
constexpr const char* kBallPath = "anims/crystalballeffect.gaf";
constexpr const char* kBallPicture = "crystalballeffect.gaf";
constexpr const char* kBallSequence = "CrystalBallEffect";

/// The texts of the side and the map chosen on the Quick Play card.
constexpr const char* kSideText = "SideText";
constexpr const char* kMapText = "FavouriteMapText";
constexpr const char* kAnyMap = "Any map";

/// The lists and the picture of the map chooser.
constexpr const char* kMapList = "MapList";
constexpr const char* kMapInfo = "MapInfo";
constexpr const char* kMapView = "MapView";

/// Where the searching screen draws its crystal ball and the line beside it.
constexpr int32_t kBallX = 359;
constexpr int32_t kBallY = 316;
constexpr const char* kSearchWait = "SearchWait";
constexpr int32_t kSearchingX = 177;
constexpr int32_t kSearchingY = 324;
constexpr int32_t kSearchingWidth = 175;
constexpr int32_t kSearchingHeight = 55;

/// Faces of a button.
constexpr int32_t kDisabled = 0;
constexpr int32_t kRaised = 2;
constexpr int32_t kButtonFaces = 3;

/// Places of a text in its control.
constexpr int32_t kCentre = 0;
constexpr int32_t kLeft = 1;
constexpr int32_t kWrap = 16;

/// The dialogue showing, and its screen's name.
enum class Dialogue { none, create, view, password, locate, quick_play, searching, maps };
constexpr std::string_view kScreens[] = {
    {},
    "bygatheringcreatedialogue",
    "byviewgatheringdialogue",
    "oa_by_gathering_password",
    "bylocatordialogue",
    "oa_by_quickplay",
    "oa_by_quickplay_searching",
    "oa_by_quickplay_map",
};

/// A game type of Quick Play, in the Host Battle dialogue's order.
struct GameType {
    int32_t type{};
    const char* name{};
};

constexpr GameType kGameTypes[] = {
    {screens::kQuickPlayForFun, "For Fun"},
    {screens::kQuickPlayDuel, "Duel"},
    {screens::kQuickPlayWinnerTakesAll, "Winner Takes All"},
    {screens::kQuickPlayGalacticWar, "Clash of Nations"},
};

/// A side a Quick Play card can ask for, in the order the control steps.
struct Side {
    QuickPlaySide side{};
    const char* name{};
};

constexpr Side kSides[] = {
    {QuickPlaySide::either, "Any side"},
    {QuickPlaySide::aramon, "Aramon"},
    {QuickPlaySide::veruna, "Veruna"},
    {QuickPlaySide::taros, "Taros"},
    {QuickPlaySide::zhon, "Zhon"},
    {QuickPlaySide::creon, "Creon"},
};

/// A radio button of the Quick Play card and what it asks for.
template <class T>
struct Choice {
    std::string_view control{};
    T value{};
};

constexpr Choice<QuickPlaySkill> kSkills[] = {
    {"Novice", QuickPlaySkill::novice},
    {"Seasoned", QuickPlaySkill::seasoned},
    {"Expert", QuickPlaySkill::expert},
};

/// The numbers of players, as a battle's own request sends them: 1 is three or more.
constexpr Choice<int32_t> kPlayers[] = {{"Two", 2}, {"Three", 3}, {"Four", 4}, {"ThreePlus", 1}};

/// What a Monarch's death does, by its place among the host's codes.
constexpr Choice<int32_t> kDeaths[] = {{"Ends", 0}, {"Continues", 1}};

/// Returns the code a battle's request sends for one of kDeaths.
int32_t death_code(int32_t place) {
    return kingdoms_ui_screens_by_battles::host_rules().death_codes[place];
}

/// Returns the name of a gathering's type.
const char* type_name(int32_t type) {
    switch (type) {
    case screens::room_type::planetary_default:
        return "Persistent";
    case screens::room_type::battle_debriefing:
        return "Debriefing";
    case screens::room_type::user_created:
        return "User Created";
    default:
        return "Invalid";
    }
}

/// Returns a gathering's fields for its page. One left out keeps the page's own word.
kingdoms_ui_screens_by_profile::PageFields page_fields(const Gathering& room) {
    kingdoms_ui_screens_by_profile::PageFields fields{{"ROOMTYPE", worded(type_name(room.type))}};
    const auto add = [&](const char* key, const std::string& text) {
        if (!text.empty())
            fields[key] = text;
    };
    add("GATHERING_NAME", room.name);
    add("POPULATION", std::to_string(room.people));
    add("CREATOR", room.creator);
    add("PASSWORD", room.password ? worded("Required") : "");
    add("DESCRIPTION", room.description);
    return fields;
}

/// Makes an entry of the Host Battle dialogue a button that shows a choice.
///
/// @param[in,out] panel the dialogue's panel
/// @param entry the entry
/// @param name the button's name
/// @param words the name of the text over the button, which has no picture to carry it
/// @param text the choice
void make_choice(
    Widget& panel,
    std::string_view entry,
    const char* name,
    const char* words,
    const std::string& text
) {
    auto* w = panel_parts::find(panel, entry);
    if (w == nullptr)
        return;
    w->kind = Kind::button;
    w->name.text = name;
    w->state_count = kButtonFaces;
    w->state = kRaised;
    w->frames.clear();
    w->texts.clear();
    Widget shown;
    shown.kind = Kind::static_widget;
    shown.name.text = words;
    shown.x = w->x;
    shown.y = w->y;
    shown.width = w->width;
    shown.height = w->height;
    shown.state_count = 1;
    shown.font.name.text = w->font.name.text.empty() ? kPlainFace : w->font.name.text;
    panel_parts::caption(shown, text, kLeft);
    panel.children.push_back(std::move(shown));
}

void set_caption(Widget& panel, std::string_view control, const std::string& text) {
    if (auto* w = panel_parts::find(panel, control))
        panel_parts::caption(*w, text);
}

void set_help(Widget& panel, std::string_view control, const std::string& text) {
    if (auto* w = panel_parts::find(panel, control))
        w->help.text.text = text;
}

/// Returns the pictures of the crystal ball; 0 when it is not installed.
int32_t ball_frames(const AssetStore& files) {
    const auto file = files.read_if_present(kBallPath);
    if (!file)
        return 0;
    const auto archive = formats::gaf::parse(
        file->bytes, formats::gaf::PixelData::checked, UINT16_MAX, formats::gaf::Game::kingdoms
    );
    if (!archive.ok())
        return 0;
    const auto& sequences = archive.archive->sequences;
    return sequences.empty() ? 0 : static_cast<int32_t>(sequences.front().frames.size());
}

/// The rows of one list, and the number they came with.
struct Rows {
    std::vector<shown::DialogueRow> rows{};
    uint32_t revision{};
};

} // namespace

void set_gathering_rules(screens::ChatRules& rules) {
    rules.create_area = kCustomArea;
    rules.name_max = kNameCharacters;
    rules.password_max = kNameCharacters;
    rules.description_max = kDescriptionCharacters;
    rules.create_failed = "The gathering could not be created.";
}

/// The session's models and what the dialogues show of them.
struct Gatherings::State {
    /// Null with no session.
    BoneyardsService* service{};
    GatheringHost host{};
    screens::Locator& locator;
    screens::QuickPlay play{};

    Dialogue dialogue{Dialogue::none};
    bool locating{};
    std::string notice{};

    Gathering viewed{};
    kingdoms_ui_screens_by_profile::ProfilePage page{kPageFile};
    int32_t balls{};
    int32_t wait_phase{};

    /// The locator window's rows that name a person or a battle, with its picture.
    std::vector<std::pair<int32_t, shown::DialogueRow>> named{};
    /// The menus of the locator window's rows.
    std::vector<std::pair<int32_t, QuickAccess>> found{};
    /// The battle a found person is in is looked for.
    bool sought{};

    int32_t map{};    ///< the map chooser's row, 0 for any map
    bool map_stale{}; ///< the picture and the words are another map's
    std::vector<uint16_t> map_samples{};
    std::vector<shown::DialoguePicture> map_pictures{};

    Rows result_rows{};
    Rows type_rows{};
    Rows map_rows{};
    std::vector<std::string> listed_maps{}; ///< the file names of map_rows, after any map
    Rows info_rows{};
    std::vector<shown::DialogueList> lists{};

    std::optional<uint64_t> pulse{};
    uint32_t clock{};

    explicit State(screens::Locator& search) : locator(search) {}

    void say(const char* english) { notice = worded(english); }

    // The lists.

    /// Gives the lists their rows as they are now.
    void show_lists() {
        using shown::DialogueRows;
        const auto type = std::ranges::find(kGameTypes, play.selected, &GameType::type);
        shown::DialogueList types = kingdoms_ui_screens_by_battles::kTypeRows;
        types.rows = type_rows.rows;
        types.revision = type_rows.revision;
        types.selected = static_cast<int32_t>(type - std::begin(kGameTypes));
        types.translated = true;
        lists = {
            {.control = "List",
             .shape = DialogueRows::wrapped,
             .rows = result_rows.rows,
             .revision = result_rows.revision,
             .wrap = kFoundWidth,
             .hanging = kHangingSpaces,
             .translated = true,
             .menus = true},
            types,
            {.control = kMapList,
             .shape = DialogueRows::lines,
             .rows = map_rows.rows,
             .revision = map_rows.revision,
             .selected = map},
            {.control = kMapInfo,
             .shape = DialogueRows::wrapped,
             .rows = info_rows.rows,
             .revision = info_rows.revision},
        };
    }

    void show_results() {
        result_rows.rows.clear();
        for (int32_t i = 0; i < screens::locator_result_count(&locator); ++i)
            result_rows.rows.emplace_back().text = screens::locator_result(&locator, i)->detail;
        for (const auto& [row, name] : named)
            if (static_cast<std::size_t>(row) < result_rows.rows.size())
                result_rows.rows[static_cast<std::size_t>(row)] = name;
        if (result_rows.rows.empty())
            result_rows.rows.push_back(
                {worded(
                     "Press locator button located directly below to search for users or games."
                 ),
                 {}}
            );
        ++result_rows.revision;
        show_lists();
    }

    // What the player does.

    void create(Widget& panel) {
        screens::chat_create_room(
            host.chat,
            panel_parts::typed(panel, "Name").c_str(),
            panel_parts::typed(panel, "GatheringDesc").c_str(),
            panel_parts::typed(panel, "Password").c_str()
        );
    }

    /// Forgets the rows' menus with the rows they are for.
    void forget_found() {
        named.clear();
        found.clear();
        sought = false;
    }

    /// Keeps the menu of the row the answer's name was given, if it has one.
    void offer(int32_t row, QuickAccess menu) {
        if (row < screens::locator_result_count(&locator) && !menu.lines.empty())
            found.emplace_back(row, std::move(menu));
    }

    /// Keeps the picture of the battle whose name a row is.
    void picture(int32_t row, const GameLocateReport& report) {
        if (report.game_id[0] == '\0')
            return;
        kingdoms_ui_screens_by_battles::BattleEntry battle{};
        utf8::copy(battle.name, sizeof battle.name, report.name, 0);
        battle.forming = report.forming ? 1 : 0;
        named.emplace_back(row, kingdoms_ui_screens_by_battles::battle_row(battle, {}));
    }

    static void on_person(screens::Locator* locator, const LocateReport* report) {
        auto& s = *static_cast<State*>(locator->user);
        // Another answer took the place of the last one's rows.
        s.forget_found();
        const int32_t row = screens::locator_result_count(locator);
        add_player_rows(locator, report);
        if (static_cast<LocateStatus>(report->status) != LocateStatus::logged_out) {
            const auto ranks = kingdoms_ui_screens_by_battles::rank_pictures(false);
            shown::DialogueRow name;
            name.text = report->user_name;
            name.font = kNameFont;
            name.before = {ranks.file, ranks.name, report->user_icon};
            s.named.emplace_back(row, std::move(name));
        }
        s.offer(row, {person_lines(*report), *report, {}});
    }

    static void on_battle(screens::Locator* locator, const GameLocateReport* report) {
        const int32_t row = screens::locator_result_count(locator);
        add_battle_rows(locator, report);
        auto& s = *static_cast<State*>(locator->user);
        s.picture(row, *report);
        s.offer(row, {battle_lines(*report), {}, *report});
    }

    /// Takes an answer to find_named(). The locator outlives the session, whose
    /// end leaves it without a user.
    static void on_named(void* context, const GameLocateReport* report) {
        auto& locator = *static_cast<screens::Locator*>(context);
        auto* s = static_cast<State*>(locator.user);
        if (s == nullptr || !s->sought)
            return;
        s->sought = !report->last;
        const int32_t row = screens::locator_result_count(&locator);
        add_found_battle_row(&locator, report);
        s->picture(row, *report);
        s->offer(row, {battle_lines(*report), {}, *report});
        s->show_results();
    }

    void search(const std::string& query) {
        forget_found();
        screens::locator_set_kind(&locator, locator.kind);
        screens::locator_set_query(&locator, query.c_str());
        locating = true;
        screens::locator_search(&locator);
    }

    void find_battle() {
        QuickPlayQuery wanted{};
        screens::quickplay_query(&play, 0, false, &wanted);
        screens::quickplay_find(&play);
        dialogue = Dialogue::searching;
        if (service->quickplay_join == nullptr ||
            !accepted(service->quickplay_join(service->user, &wanted))) {
            screens::quickplay_cancel(&play);
            dialogue = Dialogue::quick_play;
            say(screens::quickplay_unavailable_text());
        }
    }

    /// Goes to the gathering the dialogues are about.
    ///
    /// @param password what the player typed; null asks for it when it is needed
    void enter(const char* password) {
        dialogue = Dialogue::none;
        host.enter(host.user, viewed, password);
    }

    static bool accepted(ServiceResult result) {
        return result == ServiceResult::ok || result == ServiceResult::pending;
    }

    void stop_searching() {
        if (!play.searching)
            return;
        if (service->quickplay_cancel != nullptr)
            service->quickplay_cancel(service->user);
        screens::quickplay_cancel(&play);
    }

    void step_side() {
        const auto* at = std::find_if(std::begin(kSides), std::end(kSides), [&](const Side& s) {
            return s.side == play.side;
        });
        ++at;
        play.side = at == std::end(kSides) ? kSides[0].side : at->side;
    }

    /// Returns the name of the side the card asks for.
    std::string side_name() const {
        return worded(std::ranges::find(kSides, play.side, &Side::side)->name);
    }

    /// Returns the name of the map the card asks for.
    std::string map_name() const {
        return play.prefer_favorite ? shown_name(play.favorite) : worded(kAnyMap);
    }

    /// Returns a map's name in the list: a pack's word for it, or its file's name.
    static std::string shown_name(const std::string& map) {
        return skirmish::packed_map_name(map).value_or(map);
    }

    /// Returns the file name of the chooser's map, which follows the row of any map.
    [[nodiscard]] const std::string& chosen_map() const {
        return listed_maps[static_cast<std::size_t>(map) - 1];
    }

    /// Lists the installed maps on the chooser, with the card's own selected.
    void open_maps(Widget& panel, const AssetStore& files) {
        // Its words are the file's own.
        panel_parts::hide(panel, "MapName");
        map_rows.rows = {{worded(kAnyMap), {}}};
        listed_maps.clear();
        map = 0;
        for (auto& name : skirmish::map_names(files, true)) {
            if (play.prefer_favorite && name == play.favorite)
                map = static_cast<int32_t>(map_rows.rows.size());
            map_rows.rows.push_back({shown_name(name), {}});
            listed_maps.push_back(std::move(name));
        }
        ++map_rows.revision;
        map_stale = true;
    }

    /// Shows the chosen map's description and picture; any map has none.
    ///
    /// @return true when they were another map's
    bool show_map(Widget& panel, const AssetStore& files) {
        if (!std::exchange(map_stale, false))
            return false;
        skirmish::Preview preview;
        if (map > 0)
            preview.read(files, chosen_map(), nullptr);
        info_rows.rows = {{preview.description, {}}};
        ++info_rows.revision;
        map_pictures.clear();
        const auto* view = panel_parts::find(panel, kMapView);
        if (view != nullptr && preview.image.width != 0) {
            Widget box;
            box.width = view->width;
            box.height = view->height;
            oa::kingdoms::present::surface::Frame frame(box.width, box.height);
            preview.draw(frame, box);
            map_samples.assign(frame.pixels(), frame.pixels() + frame.pixel_count());
            map_pictures.push_back(
                {.control = kMapView,
                 .width = box.width,
                 .height = box.height,
                 .samples = map_samples}
            );
        }
        show_lists();
        return true;
    }

    /// Takes the chooser's map for the card.
    void keep_map() {
        play.prefer_favorite = map > 0;
        if (map > 0)
            screens::quickplay_set_favorite(&play, chosen_map().c_str());
        dialogue = Dialogue::quick_play;
    }

    /// Shows an unknown wait because a queue status gives no estimate in minutes.
    [[nodiscard]] std::string wait_caption() const {
        return worded(messages::matchmaking_wait_caption(wait_phase, 0));
    }

    /// Shows the card on the Host Battle dialogue's panel.
    void fill_card(Widget& panel) const {
        kingdoms_ui_screens_by_battles::prepare_type_list(panel);
        set_caption(panel, "Static0", worded("Side"));
        set_caption(panel, "Static1", worded("Favourite map"));
        make_choice(panel, "GameName", "Side", kSideText, side_name());
        make_choice(panel, "GamePassword", "FavouriteMap", kMapText, map_name());
        for (const auto& [control, skill] : kSkills)
            if (skill == play.skill)
                panel_parts::choose_radio(panel, control);
        for (const auto& [control, players] : kPlayers)
            if (players == play.players)
                panel_parts::choose_radio(panel, control);
        for (const auto& [control, place] : kDeaths)
            if (death_code(place) == play.on_death)
                panel_parts::choose_radio(panel, control);
        set_help(panel, "Okay", worded("Find Battle"));
        if (dialogue != Dialogue::searching)
            return;
        panel_parts::set_face(panel, "Okay", kDisabled);
        set_help(panel, "Cancel", worded("Stop searching"));
        Widget line;
        line.kind = Kind::static_widget;
        line.name.text = kSearchWait;
        line.x = kSearchingX;
        line.y = kSearchingY;
        line.width = kSearchingWidth;
        line.height = kSearchingHeight;
        line.state_count = 1;
        line.font.name.text = kPlainFace;
        panel_parts::caption(line, wait_caption(), kLeft | kWrap);
        panel.children.push_back(std::move(line));
        if (balls == 0)
            return;
        Widget picture;
        picture.kind = Kind::static_widget;
        picture.name.text = kBallSequence;
        picture.x = kBallX;
        picture.y = kBallY;
        picture.state_count = 1;
        picture.frames.resize(1);
        picture.frames[0].gaf.text = kBallPicture;
        picture.frames[0].sequence.text = kBallSequence;
        panel.children.push_back(std::move(picture));
    }

    /// Turns the crystal ball with the time spent searching.
    ///
    /// @return true when it shows another picture
    bool turn_ball(Widget& panel) const {
        auto* picture = panel_parts::find(panel, kBallSequence);
        if (picture == nullptr)
            return false;
        const auto turn = static_cast<uint32_t>(play.elapsed_ms) / kBallFrameMs;
        const auto frame = static_cast<int32_t>(turn % static_cast<uint32_t>(balls));
        return std::exchange(picture->frames[0].frame, frame) != frame;
    }

    /// Enables the button that accepts once something is typed and nothing is awaited.
    static bool
    gate(Widget& panel, std::string_view button, std::string_view entry, bool waiting = false) {
        return panel_parts::set_face(
            panel, button, waiting || panel_parts::typed(panel, entry).empty() ? kDisabled : kRaised
        );
    }

    // What the session sends.

    /// Ends the locator dialogue once its search is answered.
    void searched() {
        show_results();
        const bool battle = locator.kind == screens::locator_kind::battle;
        if (!locating || (battle ? screens::locator_listening_battles(&locator)
                                 : screens::locator_result_count(&locator) == 0))
            return;
        locating = false;
        if (dialogue == Dialogue::locate)
            dialogue = Dialogue::none;
    }

    void quick_play_click(Widget& panel, std::string_view control) {
        if (control == "Side") {
            step_side();
            set_caption(panel, kSideText, side_name());
        } else if (control == "FavouriteMap")
            dialogue = Dialogue::maps;
        else if (control == "Okay")
            find_battle();
        for (const auto& [name, skill] : kSkills)
            if (name == control)
                play.skill = skill;
        for (const auto& [name, players] : kPlayers)
            if (name == control)
                play.players = players;
        for (const auto& [name, place] : kDeaths)
            if (name == control)
                play.on_death = death_code(place);
    }

    void take_quick_play() {
        QuickPlayNotice answer{};
        while (service->quickplay_take != nullptr &&
               service->quickplay_take(service->user, &answer)) {
            screens::QuickPlayEffect effect{};
            if (answer.kind == QuickPlayNoticeKind::status) {
                effect = screens::quickplay_apply_status(&play, &answer.status);
            } else if (answer.kind == QuickPlayNoticeKind::found) {
                // Starting the battle is not implemented, so the offer is declined.
                // None is then open to be withdrawn.
                if (screens::quickplay_apply_found(&play, &answer.found).show_offer) {
                    if (service->quickplay_answer != nullptr)
                        service->quickplay_answer(service->user, play.offer_id, 0);
                    effect = screens::quickplay_decide(&play, 0);
                }
            }
            if (effect.leave_search && dialogue == Dialogue::searching)
                dialogue = Dialogue::quick_play;
            const char* reason =
                effect.show_box ? screens::quickplay_result_text(effect.box_result) : nullptr;
            if (reason != nullptr)
                say(reason);
        }
    }
};

Gatherings::Gatherings()
    : locator_(std::make_unique<screens::Locator>()), state_(std::make_unique<State>(*locator_)) {
}

Gatherings::~Gatherings() = default;

void Gatherings::set_font_folder(std::string folder) {
    font_folder_ = std::move(folder);
}

void Gatherings::begin(BoneyardsService& service, const GatheringHost& host) {
    end();
    State& s = *state_;
    s.service = &service;
    s.host = host;

    screens::locator_init(&s.locator, &service);
    s.locator.user = &s;
    s.locator.changed = [](void* user) { static_cast<State*>(user)->searched(); };
    s.locator.player_rows = State::on_person;
    s.locator.battle_rows = State::on_battle;

    screens::quickplay_init(&s.play);
    s.play.skill = QuickPlaySkill::novice;
    s.play.prefer_favorite = false;
    s.play.players = 2;
    s.play.on_death = death_code(1);
    for (bool& allowed : s.play.allowed)
        allowed = false;
    for (const auto& type : kGameTypes)
        s.play.allowed[type.type] = true;
    s.play.selected = kGameTypes[0].type;

    s.page.set_font_folder(font_folder_);
    for (const auto& type : kGameTypes)
        s.type_rows.rows.push_back({type.name, {}});
    s.show_results();
}

void Gatherings::end() {
    if (!open())
        return;
    state_->stop_searching();
    screens::locator_init(locator_.get(), nullptr);
    state_ = std::make_unique<State>(*locator_);
}

bool Gatherings::open() const {
    return state_->service != nullptr;
}

void Gatherings::create() {
    state_->dialogue = Dialogue::create;
}

void Gatherings::created() {
    if (state_->dialogue == Dialogue::create)
        state_->dialogue = Dialogue::none;
}

void Gatherings::view(const Gathering& gathering) {
    state_->viewed = gathering;
    state_->dialogue = Dialogue::view;
}

void Gatherings::ask_password(const Gathering& gathering) {
    state_->viewed = gathering;
    state_->dialogue = Dialogue::password;
}

void Gatherings::locate() {
    state_->locating = false;
    state_->forget_found();
    screens::locator_set_kind(&state_->locator, screens::locator_kind::player);
    state_->dialogue = Dialogue::locate;
}

void Gatherings::quick_play() {
    state_->dialogue = Dialogue::quick_play;
}

std::optional<QuickAccess> Gatherings::quick_access(int32_t row) const {
    for (const auto& [place, menu] : state_->found)
        if (place == row)
            return menu;
    return std::nullopt;
}

void Gatherings::find_named(const char* name) {
    State& s = *state_;
    screens::locator_set_query(&s.locator, name);
    if (s.service->locate_game == nullptr)
        return;
    // The answer can come before the request returns.
    s.sought = true;
    if (!State::accepted(
            s.service->locate_game(s.service->user, s.locator.query, State::on_named, &s.locator)
        ))
        s.sought = false;
}

bool Gatherings::tell(const char* text) {
    if (screen().empty())
        return false;
    state_->say(text);
    return true;
}

void Gatherings::pump(uint32_t clock_ms) {
    if (!open())
        return;
    State& s = *state_;
    const uint32_t passed = s.pulse ? clock_ms - s.clock : 0;
    s.clock = clock_ms;
    const uint64_t pulse = uint64_t{clock_ms} * kPulsesPerSecond / kMillisecondsPerSecond;
    const uint64_t due = s.pulse ? pulse - *s.pulse : 0;
    s.pulse = pulse;
    for (uint64_t i = 0; i < std::min<uint64_t>(due, screens::kLocatorAnswerWaitPulses); ++i)
        screens::locator_pump(&s.locator);
    s.take_quick_play();
    if (s.play.searching)
        screens::quickplay_advance(&s.play, static_cast<int32_t>(passed));
}

std::string_view Gatherings::screen() const {
    return kScreens[static_cast<std::size_t>(state_->dialogue)];
}

bool Gatherings::holds(std::string_view screen) const {
    const auto at = std::ranges::find(kScreens, screen);
    if (at == std::end(kScreens))
        return true;
    const auto dialogue = static_cast<Dialogue>(at - std::begin(kScreens));
    // The search and the map chooser stand on the card they were opened from.
    return dialogue == state_->dialogue ||
           (dialogue == Dialogue::quick_play &&
            (state_->dialogue == Dialogue::searching || state_->dialogue == Dialogue::maps));
}

std::span<const shown::DialogueList> Gatherings::lists() const {
    return state_->lists;
}

void Gatherings::opened(Widget& panel, const AssetStore& files) {
    State& s = *state_;
    switch (s.dialogue) {
    case Dialogue::create:
        // The installed description has no font.
        if (auto* entry = panel_parts::find(panel, "GatheringDesc"))
            entry->font.name.text = kPlainFace;
        break;
    case Dialogue::view:
        if (auto* title = panel_parts::find(panel, "GatheringName"))
            panel_parts::caption(*title, s.viewed.name, kCentre);
        s.page.load(files, page_fields(s.viewed));
        break;
    case Dialogue::locate:
        panel_parts::choose_radio(
            panel, s.locator.kind == screens::locator_kind::battle ? "Game" : "Player"
        );
        break;
    case Dialogue::none:
    case Dialogue::password:
        break;
    case Dialogue::searching:
        s.wait_phase = 0;
        s.balls = ball_frames(files);
        [[fallthrough]];
    case Dialogue::quick_play:
        s.fill_card(panel);
        break;
    case Dialogue::maps:
        s.open_maps(panel, files);
        break;
    }
}

bool Gatherings::refresh(Widget& panel, const AssetStore& files) {
    State& s = *state_;
    switch (s.dialogue) {
    case Dialogue::create:
        return s.gate(panel, "Okay", "Name", s.host.chat->create_dialog.submitting);
    case Dialogue::locate:
        return s.gate(panel, "Ok", "Name", s.locating);
    case Dialogue::password:
        return s.gate(panel, "Ok", "Password");
    case Dialogue::searching: {
        const bool turned = s.turn_ball(panel);
        const auto ticks = int64_t{s.play.elapsed_ms} * kPulsesPerSecond / kMillisecondsPerSecond;
        const auto phase = static_cast<int32_t>(
            ticks / messages::matchmaking_ticks_per_dot % messages::matchmaking_dot_phases
        );
        if (std::exchange(s.wait_phase, phase) == phase)
            return turned;
        return panel_parts::recaption(panel, kSearchWait, s.wait_caption()) || turned;
    }
    case Dialogue::quick_play:
        return panel_parts::recaption(panel, kMapText, s.map_name());
    case Dialogue::maps:
        return s.show_map(panel, files);
    default:
        return false;
    }
}

void Gatherings::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    if (control == "Cancel") {
        dismiss();
        return;
    }
    const bool accept = control == "Okay" || control == "Ok" || control == "OK";
    switch (s.dialogue) {
    case Dialogue::create:
        if (accept)
            s.create(panel);
        break;
    case Dialogue::view:
        if (accept)
            s.enter(nullptr);
        break;
    case Dialogue::locate:
        if (accept)
            s.search(panel_parts::typed(panel, "Name"));
        else
            s.locator.kind =
                control == "Game" ? screens::locator_kind::battle : screens::locator_kind::player;
        break;
    case Dialogue::password:
        if (accept)
            s.enter(panel_parts::typed(panel, "Password").c_str());
        break;
    case Dialogue::quick_play:
        s.quick_play_click(panel, control);
        break;
    case Dialogue::maps:
        if (accept)
            s.keep_map();
        break;
    default:
        break;
    }
}

void Gatherings::choose(Widget&, std::string_view list, int32_t row) {
    State& s = *state_;
    if (s.dialogue == Dialogue::maps && list == kMapList) {
        s.map_stale = s.map_stale || s.map != row;
        s.map = row;
    } else if (s.dialogue == Dialogue::quick_play)
        screens::quickplay_select_type(&s.play, kGameTypes[row].type);
    else
        return;
    s.show_lists();
}

void Gatherings::dismiss() {
    State& s = *state_;
    const bool on_card = s.dialogue == Dialogue::searching || s.dialogue == Dialogue::maps;
    s.stop_searching();
    s.dialogue = on_card ? Dialogue::quick_play : Dialogue::none;
}

shown::DialogueNotice Gatherings::take_notice() {
    return {std::exchange(state_->notice, {}), false};
}

void Gatherings::agree() {
}

std::size_t Gatherings::text_limit(std::string_view control) const {
    return static_cast<std::size_t>(
        control == "GatheringDesc" ? kDescriptionCharacters : kNameCharacters
    );
}

bool Gatherings::masked(std::string_view control) const {
    return control == "Password";
}

std::span<const shown::DialoguePicture> Gatherings::pictures() const {
    if (state_->dialogue == Dialogue::maps)
        return state_->map_pictures;
    if (state_->dialogue != Dialogue::view)
        return {};
    return state_->page.pictures();
}

shown::DialogueScroll Gatherings::scroll() const {
    if (state_->dialogue != Dialogue::view)
        return {};
    return {"HTMLSlider", state_->page.last(), state_->page.position()};
}

void Gatherings::scroll_to(int32_t position) {
    state_->page.scroll_to(position);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_gatherings
