// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the War Room's gathering, locator and Quick Play dialogues hold and what
// their buttons do. The console under them keeps the chat and the gatherings;
// the shared locator and Quick Play models hold the rest. The multiplayer
// screens load the installed panels, draw them and take the player's input.
#include "oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp"

#include "locator_rows.hpp"

#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/release.hpp"
#include "oa/boneyards/screens/chat.hpp"
#include "oa/boneyards/screens/quickplay.hpp"
#include "oa/boneyards/utf8.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_gatherings {
namespace {

namespace panel_parts = oa::kingdoms::ui::gui::panel;
namespace shown = oa::kingdoms::ui::screens_multiplayer;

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
constexpr const char* kBallPath = "anims/crystalballeffect.gaf";
constexpr const char* kBallPicture = "crystalballeffect.gaf";
constexpr const char* kBallSequence = "CrystalBallEffect";

/// The text of the side chosen on the Quick Play card.
constexpr const char* kSideText = "SideText";

/// Where the searching screen draws its crystal ball and the line beside it.
constexpr int32_t kBallX = 359;
constexpr int32_t kBallY = 316;
constexpr int32_t kSearchingX = 398;
constexpr int32_t kSearchingY = 326;
constexpr int32_t kSearchingWidth = 120;
constexpr int32_t kSearchingHeight = 34;

/// Faces of a button.
constexpr int32_t kDisabled = 0;
constexpr int32_t kPressed = 1;
constexpr int32_t kRaised = 2;
constexpr int32_t kButtonFaces = 3;

/// Places of a text in its control.
constexpr int32_t kLeft = 1;
constexpr int32_t kWrap = 16;

/// The dialogue showing, and its screen's name.
enum class Dialogue { none, create, view, password, locate, quick_play, searching };
constexpr std::string_view kScreens[] = {
    {},
    "bygatheringcreatedialogue",
    "byviewgatheringdialogue",
    "oa_by_gathering_password",
    "bylocatordialogue",
    "oa_by_quickplay",
    "oa_by_quickplay_searching",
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
    kingdoms_ui_screens_by_profile::PageFields fields{{"ROOMTYPE", type_name(room.type)}};
    const auto add = [&](const char* key, const std::string& text) {
        if (!text.empty())
            fields[key] = text;
    };
    add("GATHERING_NAME", room.name);
    add("POPULATION", room.people > 0 ? std::to_string(room.people) : "");
    add("CREATOR", room.creator);
    add("PASSWORD", room.password ? "Required" : "");
    add("DESCRIPTION", room.description);
    return fields;
}

/// Gives a control a face.
///
/// @return true when it had another one
bool set_face(Widget& panel, std::string_view control, int32_t face) {
    auto* w = panel_parts::find(panel, control);
    return w != nullptr && std::exchange(w->state, face) != face;
}

/// Presses the radio button that is on and raises another.
void set_choice(Widget& panel, std::string_view control, bool on) {
    set_face(panel, control, on ? kPressed : kRaised);
}

/// Makes an entry of the Host Battle dialogue a button that shows a choice.
///
/// @param[in,out] panel the dialogue's panel
/// @param entry the entry
/// @param name the button's name
/// @param words the name of the text over the button, which has no picture to carry it
/// @param text the choice
void make_choice(
    Widget& panel, std::string_view entry, const char* name, const char* words, const char* text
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

void set_help(Widget& panel, std::string_view control, const char* text) {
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
    int32_t players{};
    bool battle_ends{};
    int32_t balls{};

    Rows result_rows{};
    Rows type_rows{};
    std::vector<shown::DialogueList> lists{};

    std::optional<uint64_t> pulse{};
    uint32_t clock{};

    explicit State(screens::Locator& search) : locator(search) {}

    void say(const char* english) { notice = english; }

    // The lists.

    /// Gives the lists their rows as they are now.
    void show_lists() {
        using shown::DialogueRows;
        const auto type = std::ranges::find(kGameTypes, play.selected, &GameType::type);
        lists = {
            {.control = "List",
             .shape = DialogueRows::wrapped,
             .rows = result_rows.rows,
             .revision = result_rows.revision,
             .translated = true},
            {.control = "GameType",
             .shape = DialogueRows::lines,
             .rows = type_rows.rows,
             .revision = type_rows.revision,
             .selected = static_cast<int32_t>(type - std::begin(kGameTypes)),
             .translated = true},
        };
    }

    void show_results() {
        result_rows.rows.clear();
        for (int32_t i = 0; i < screens::locator_result_count(&locator); ++i)
            result_rows.rows.push_back({screens::locator_result(&locator, i)->detail, {}, i == 0});
        if (result_rows.rows.empty())
            result_rows.rows.push_back(
                {"Press locator button located directly below to search for users or games.", {}}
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

    void search(const std::string& query) {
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
        host.enter(host.user, viewed.area, viewed.id, password);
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
    const char* side_name() const {
        return std::ranges::find(kSides, play.side, &Side::side)->name;
    }

    /// Shows the card on the Host Battle dialogue's panel.
    void fill_card(Widget& panel) const {
        set_caption(panel, "Static0", "Side");
        set_caption(panel, "Static1", "Favourite map");
        make_choice(panel, "GameName", "Side", kSideText, side_name());
        make_choice(panel, "GamePassword", "FavouriteMap", "FavouriteMapText", "Any map");
        set_choice(panel, "Novice", play.skill == QuickPlaySkill::novice);
        set_choice(panel, "Seasoned", play.skill == QuickPlaySkill::seasoned);
        set_choice(panel, "Expert", play.skill == QuickPlaySkill::expert);
        constexpr const char* counts[] = {"Two", "Three", "Four", "ThreePlus"};
        for (int32_t i = 0; i < static_cast<int32_t>(std::size(counts)); ++i)
            set_choice(panel, counts[i], i == players);
        set_choice(panel, "Continues", !battle_ends);
        set_choice(panel, "Ends", battle_ends);
        set_help(panel, "Okay", "Find Battle");
        if (dialogue != Dialogue::searching)
            return;
        set_face(panel, "Okay", kDisabled);
        set_help(panel, "Cancel", "Stop searching");
        Widget line;
        line.kind = Kind::static_widget;
        line.x = kSearchingX;
        line.y = kSearchingY;
        line.width = kSearchingWidth;
        line.height = kSearchingHeight;
        line.state_count = 1;
        line.font.name.text = kPlainFace;
        panel_parts::caption(line, "Searching for a battle...", kLeft | kWrap);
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
        return set_face(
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
            say("Choosing a map is not implemented.");
        else if (control == "Novice")
            play.skill = QuickPlaySkill::novice;
        else if (control == "Seasoned")
            play.skill = QuickPlaySkill::seasoned;
        else if (control == "Expert")
            play.skill = QuickPlaySkill::expert;
        else if (control == "Two")
            players = 0;
        else if (control == "Three")
            players = 1;
        else if (control == "Four")
            players = 2;
        else if (control == "ThreePlus")
            players = 3;
        else if (control == "Continues" || control == "Ends")
            battle_ends = control == "Ends";
        else if (control == "Okay")
            find_battle();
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
    s.locator.player_rows = add_player_rows;
    s.locator.battle_rows = add_battle_rows;

    screens::quickplay_init(&s.play);
    s.play.skill = QuickPlaySkill::novice;
    s.play.prefer_favorite = false;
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
    screens::locator_set_kind(&state_->locator, screens::locator_kind::player);
    state_->dialogue = Dialogue::locate;
}

void Gatherings::quick_play() {
    state_->dialogue = Dialogue::quick_play;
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
    // The search stands on the card it was started from.
    return dialogue == state_->dialogue ||
           (dialogue == Dialogue::quick_play && state_->dialogue == Dialogue::searching);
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
        set_caption(panel, "GatheringName", s.viewed.name);
        s.page.load(files, page_fields(s.viewed));
        break;
    case Dialogue::locate:
        set_choice(panel, "Player", s.locator.kind != screens::locator_kind::battle);
        set_choice(panel, "Game", s.locator.kind == screens::locator_kind::battle);
        break;
    case Dialogue::none:
    case Dialogue::password:
        break;
    case Dialogue::searching:
        s.balls = ball_frames(files);
        [[fallthrough]];
    case Dialogue::quick_play:
        s.fill_card(panel);
        break;
    }
}

bool Gatherings::refresh(Widget& panel, const AssetStore&) {
    State& s = *state_;
    switch (s.dialogue) {
    case Dialogue::create:
        return s.gate(panel, "Okay", "Name", s.host.chat->create_dialog.submitting);
    case Dialogue::locate:
        return s.gate(panel, "Ok", "Name", s.locating);
    case Dialogue::password:
        return s.gate(panel, "Ok", "Password");
    case Dialogue::searching:
        return s.turn_ball(panel);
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
    const bool accept = control == "Okay" || control == "Ok";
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
    default:
        break;
    }
}

void Gatherings::choose(Widget&, std::string_view, int32_t row) {
    // The Quick Play card has the one list to choose from.
    State& s = *state_;
    if (s.dialogue != Dialogue::quick_play)
        return;
    screens::quickplay_select_type(&s.play, kGameTypes[row].type);
    s.show_lists();
}

void Gatherings::dismiss() {
    State& s = *state_;
    const bool searching = s.dialogue == Dialogue::searching;
    s.stop_searching();
    s.dialogue = searching ? Dialogue::quick_play : Dialogue::none;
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
