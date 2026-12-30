// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the battles window and its dialogues show, what their buttons send and
// what the player is told. The window stands on the War Room console. The
// shared battle list decides which dialogue is open: a battle that starts, or
// goes away, changes it under the player.

#include "oa/boneyards/kingdoms_ui_screens_by_battles.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_battles {
namespace {

namespace by_profile = oa::boneyards::kingdoms_ui_screens_by_profile;
namespace shown = oa::kingdoms::ui::screens_multiplayer;
namespace panels = oa::kingdoms::ui::gui::panel;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;
using screens::BattleControl;
using screens::BattlePanel;
using screens::GameSetupPanel;
using screens::RadioGroup;

constexpr std::string_view kHostScreen = "bybattlehostdialogue";
constexpr std::string_view kMetaHostScreen = "bymetabattlehostdialogue";
constexpr std::string_view kFormingScreen = "bybattleformingdialogue";
constexpr std::string_view kPasswordScreen = "oa_by_battle_password";
constexpr std::string_view kProgressScreen = "bybattleinprogressdialogue";

constexpr std::string_view kBattleList = "BattleList";
constexpr std::string_view kNameEntry = "GameName";
constexpr std::string_view kHostPassword = "GamePassword";
constexpr std::string_view kJoinPassword = "Password";
constexpr std::string_view kCreonBox = "Creon_CB";
constexpr std::string_view kSlider = "HTMLSlider";

constexpr std::string_view kFormingPage = "Boneyards/Templates/gameform.htm";
constexpr std::string_view kMetaFormingPage = "Boneyards/Templates/MGgameform.htm";
constexpr const char* kNoName = "You must enter a game name";

/// A button's faces: greyed and refusing a press, and ready for one.
constexpr int32_t kDisabled = 0;
constexpr int32_t kReady = 2;
constexpr int32_t kChecked = 4;

/// Red, green, blue and opacity of each list's selected row.
constexpr int32_t kBattleSelection[] = {50, 50, 50, 150};
constexpr int32_t kTypeSelection[] = {190, 175, 90, 100};

/// Writes the caption of a control the panel may have.
void write(Widget& panel, std::string_view name, const std::string& text) {
    if (Widget* control = panels::find(panel, name))
        panels::caption(*control, text);
}

/// Greys a button until its entry holds something.
/// @return true when its face changed
bool follow_entry(Widget& panel, std::string_view button, std::string_view text) {
    Widget* control = panels::find(panel, button);
    if (control == nullptr)
        return false;
    const bool empty = panels::typed(panel, text).empty();
    if (empty == (control->state == kDisabled))
        return false;
    control->state = empty ? kDisabled : kReady;
    return true;
}

/// Gives a list the colour of its selected row.
/// @return true when it had another
bool select_colour(Widget& panel, std::string_view list, std::span<const int32_t, 4> colour) {
    Widget* box = panels::find(panel, list);
    if (box == nullptr || std::ranges::equal(colour, box->selected_colour.component))
        return false;
    box->selected_colour.kind = 3;
    std::ranges::copy(colour, box->selected_colour.component);
    return true;
}

/// Runs `act(radio, member)` over the radio buttons of a group box and the
/// members of its group: the member of the same name, or of the same place.
template <class Act>
void each_radio(Widget& panel, std::string_view box, RadioGroup& group, Act act) {
    auto control = std::ranges::find_if(panel.children, [&](const Widget& w) {
        return w.kind == Kind::group_box && w.name.text == box;
    });
    if (control == panel.children.end())
        return;
    const std::span members(group.members, static_cast<std::size_t>(group.count));
    std::size_t place = 0;
    for (++control; control != panel.children.end() && control->kind != Kind::group_box;
         ++control) {
        if (control->kind != Kind::radio_button)
            continue;
        const auto named = std::ranges::find_if(members, [&](const screens::RadioMember& m) {
            return control->name.text == m.name;
        });
        const auto member =
            named != members.end() ? static_cast<std::size_t>(named - members.begin()) : place;
        ++place;
        if (member < members.size())
            act(*control, static_cast<int32_t>(member));
    }
}

/// The host dialogue's group boxes and the groups they show.
template <class Act>
void each_host_radio(Widget& panel, GameSetupPanel& setup, Act act) {
    const auto group = [&](std::string_view box, RadioGroup& choices) {
        each_radio(panel, box, choices, [&](Widget& radio, int32_t member) {
            act(radio, choices, member);
        });
    };
    group("PlayerSkillBox", setup.skill);
    group("NumPlayersBox", setup.players);
    group("MonarchDeathBox", setup.commander_death);
}

void copy_text(std::span<char> out, const std::string& text) {
    std::snprintf(out.data(), out.size(), "%s", text.c_str());
}

/// A place on a panel, from its top left corner.
struct Place {
    int32_t left{}, top{};
};

/// Where each host dialogue has its Creon box.
constexpr Place kHostCreon{0x118, 0xf3};
constexpr Place kMetaHostCreon{0x4b, 0xca};

/// Adds the check box that lets the battle's players choose Creon.
void add_creon_box(Widget& panel, Place place) {
    constexpr int32_t width = 150, height = 30;
    constexpr int32_t gap = 6, side = 13, faces = 5, centred_left = 1;
    const auto panel_left = panel.x, panel_top = panel.y;
    Widget box;
    box.kind = Kind::check_box;
    box.name.text = kCreonBox;
    box.x = panel_left + place.left;
    box.y = panel_top + place.top + (height - side) / 2;
    box.width = width;
    box.height = side;
    box.state = kChecked;
    box.state_count = faces;
    for (int32_t face = 0; face < faces; ++face) {
        auto& frame = box.frames.emplace_back();
        frame.gaf.text = "scrollbars.gaf";
        frame.sequence.text = "CheckBox";
        frame.frame = face;
    }
    Widget label;
    label.kind = Kind::static_widget;
    label.name.text = "Creon_Label";
    label.x = box.x + side + gap;
    label.y = panel_top + place.top;
    label.width = width - side - gap;
    label.height = height;
    label.state_count = 1;
    label.font.name.text = "Lombardic (CD).GAF";
    auto& text = label.texts.emplace_back();
    text.alignment = centred_left;
    text.text.text = worded("Creon Game");
    panel.children.push_back(std::move(box));
    panel.children.push_back(std::move(label));
}

} // namespace

void prepare_type_list(Widget& panel) {
    // The panel makes the list a little too low for its four rows.
    constexpr int32_t more = 5;
    (void)select_colour(panel, kTypeRows.control, kTypeSelection);
    if (Widget* list = panels::find(panel, kTypeRows.control))
        list->height += more;
}

struct BattleDialogues::State {
    BoneyardsService service{};
    screens::BattleList list{};
    bool open{};
    BattlesOptions options{};
    std::vector<shown::DialogueNotice> notices{};

    /// The rows of the battles window, each with its battle's id.
    std::vector<shown::DialogueRow> rows{};
    std::vector<std::string> row_ids{};
    std::string selected{}; ///< id of the battle selected
    std::array<shown::DialogueList, 2> lists{
        {{.control = kBattleList,
          .shape = shown::DialogueRows::pictured,
          .words_from = kBattleNameColumn,
          .picture_from = kBattlePictureRow},
         kTypeRows}
    };

    GameSetupPanel setup{};
    std::vector<shown::DialogueRow> types{};

    bool asks_password{};
    /// The password was asked for without the forming battle's dialogue.
    bool joins_directly{};
    JoinAllowed join_allowed{};
    void* join_context{};
    by_profile::PageFields fields{};
    by_profile::ProfilePage page{kFormingPage};

    ProgressView progress{};
    /// Players whose rank was asked for since the panel opened.
    std::vector<uint32_t> asked{};
    bool awaits_profile{};
    std::array<std::string, kProgressRows> rank_controls{};
    std::array<std::vector<uint16_t>, kProgressRows> rank_samples{};
    std::vector<shown::DialoguePicture> ranks{};

    static State& self(void* context) { return *static_cast<State*>(context); }

    ~State() { screens::battle_list_release(&list); }

    shown::DialogueList& battles() { return lists[0]; }

    shown::DialogueList& game_types() { return lists[1]; }

    [[nodiscard]] const BattleEntry* battle() const {
        return screens::battle_list_entry(
            &list, list.join_visible ? list.join_battle : list.scoreboard_battle
        );
    }

    /// Shows the list's battles in its order, and keeps the battle selected.
    /// @return true when a row or the selection changed
    bool list_battles() {
        screens::battle_list_rebuild_rows(&list);
        std::vector<shown::DialogueRow> now;
        row_ids.clear();
        for (const screens::BattleRow& row : std::span(list.rows, list.row_count)) {
            const BattleEntry* entry = screens::battle_list_entry(&list, row.battle);
            if (entry == nullptr)
                continue;
            now.push_back(battle_row(*entry, options));
            row_ids.emplace_back(entry->game_id);
        }
        const auto at = std::ranges::find(row_ids, selected);
        const auto place = at == row_ids.end() ? 0 : static_cast<int32_t>(at - row_ids.begin());
        auto& shows = battles();
        if (now == rows && place == shows.selected)
            return false;
        rows = std::move(now);
        shows.rows = rows;
        shows.selected = place;
        ++shows.revision;
        return true;
    }

    /// Whether the host dialogue open is the Darien Crusades' own.
    [[nodiscard]] bool meta_host() const { return setup.rules == &meta_host_rules(); }

    /// Starts the host dialogue as it opens: a battle for fun between two
    /// seasoned players, over when a monarch dies, or in the Darien Crusades
    /// a battle of theirs between two players.
    void start_setup() {
        screens::game_setup_init(&setup, &service, nullptr, nullptr);
        screens::game_setup_use_rules(
            &setup, options.crusades ? &meta_host_rules() : &host_rules()
        );
        screens::radio_select_by_name(&setup.skill, "Seasoned");
        screens::radio_select_by_name(&setup.commander_death, "Ends");
        screens::game_setup_select_type(&setup, 0);
        types.clear();
        for (const screens::GameModeEntry& type : std::span(setup.types, setup.type_count))
            types.emplace_back().text = worded(type.name);
        auto& shows = game_types();
        shows.rows = types;
        shows.selected = setup.selected_type;
        ++shows.revision;
    }

    /// Puts the choices' faces on the host dialogue.
    void show_choices(Widget& panel) {
        each_host_radio(panel, setup, [](Widget& radio, RadioGroup& group, int32_t member) {
            radio.state = group.members[member].value;
        });
    }

    void host_battle(Widget& panel) {
        const std::string name = panels::typed(panel, kNameEntry);
        if (name.empty()) {
            notices.push_back({worded(kNoName)});
            return;
        }
        // The gathering can be confirmed while the player fills in this dialogue.
        // Keep the choices open for another press if the answer is still due.
        if (list.area_id == 0)
            return;
        setup.area_id = list.area_id;
        copy_text(setup.game_name, name);
        copy_text(setup.password, panels::typed(panel, kHostPassword));
        const Widget* creon = panels::find(panel, kCreonBox);
        setup.fifth_race = creon != nullptr && creon->state == kChecked;
        screens::game_setup_start(&setup);
        screens::battle_list_close_panel(&list, BattlePanel::host);
    }

    void send_join(const BattleToJoin& wanted) {
        service.join_game(
            service.user,
            wanted.area,
            wanted.id.c_str(),
            wanted.password.empty() ? nullptr : wanted.password.c_str()
        );
    }

    /// Asks to join the forming battle and closes its dialogue.
    void join(const std::string& password) {
        if (const BattleEntry* entry = battle()) {
            const BattleToJoin wanted{entry->area_id, entry->game_id, password};
            if (join_allowed == nullptr || join_allowed(join_context, wanted))
                send_join(wanted);
        }
        screens::battle_list_close_panel(&list, BattlePanel::join);
    }

    /// Joins the forming battle, or asks for its password first.
    void join_or_ask() {
        const BattleEntry* entry = battle();
        if (entry != nullptr && entry->has_password != 0)
            asks_password = true;
        else
            join({});
    }

    /// Gives the forming battle's page its fields. The name and the type are
    /// the list's. Death, the host and the players wait for the service: until
    /// then those fields are empty, so the page's own words do not show. A
    /// password the list already knows is kept. A field left out after the
    /// answer keeps the page's own words.
    [[nodiscard]] by_profile::PageFields page_fields(const BattleEntry& entry) const {
        const FormingView view = forming_view(entry);
        const bool answered = entry.host_user_id != 0;
        by_profile::PageFields named{
            {"GAME_FORMING_NAME", view.name},
            {"GAMETYPE", view.type},
        };
        named["DEATHOPTION"] = answered ? view.on_death : "";
        named["HOST_NAME"] = answered ? view.host : "";
        if (!view.password.empty())
            named["PASSWORD"] = view.password;
        else if (!answered)
            named["PASSWORD"] = "";
        if (!view.players.empty())
            named["NUM_PLAYERS"] = view.players;
        else if (entry.player_count > 0)
            named["NUM_PLAYERS"] = std::to_string(entry.player_count);
        else if (!answered)
            named["NUM_PLAYERS"] = "";
        // The page draws sample players in the first rows. Empty seats replace
        // them; a player the service has named is written over that seat.
        constexpr int32_t kPagePlayers = 8;
        for (int32_t seat = 1; seat <= kPagePlayers; ++seat) {
            const std::string key = "PLAYER" + std::to_string(seat);
            named[key] = "";
            named[key + "_RANK"] = "";
        }
        if (answered) {
            int32_t place = 0;
            for (const FormingPlayer& player : view.in_game) {
                const std::string key = "PLAYER" + std::to_string(++place);
                named[key] = player.name;
                named[key + "_RANK"] = std::to_string(player.rank);
            }
        }
        return named;
    }

    bool show_forming(Widget& panel, const oa::AssetStore& files, bool anew) {
        const BattleEntry* entry = battle();
        if (entry == nullptr)
            return false;
        auto now = page_fields(*entry);
        if (!anew && now == fields)
            return false;
        fields = std::move(now);
        write(panel, kNameEntry, entry->name);
        page.load(files, fields);
        return true;
    }

    /// Asks for the rank of the next player, one at a time as the service answers.
    void ask_rank(const BattleEntry& entry) {
        if (awaits_profile)
            return;
        for (const screens::BattlePlayer& player : entry.scores) {
            if (player.user_id == 0 || std::ranges::find(asked, player.user_id) != asked.end())
                continue;
            asked.push_back(player.user_id);
            const ServiceResult sent = service.request_profile(
                service.user,
                player.user_id,
                [](void* context, bool, const screens::ProfileFields* reply) {
                    State& s = self(context);
                    s.awaits_profile = false;
                    if (s.list.scoreboard_visible)
                        progress_show_rank(s.progress, *reply);
                },
                nullptr,
                this
            );
            awaits_profile = sent == ServiceResult::pending || sent == ServiceResult::ok;
            return;
        }
    }

    bool show_progress(Widget& panel, const oa::AssetStore& files, bool anew) {
        const BattleEntry* entry = battle();
        if (entry == nullptr)
            return false;
        const ProgressView before = std::exchange(progress, progress_view(*entry));
        for (ProgressRowView& row : progress.rows) {
            const auto known = std::ranges::find(before.rows, row.name, &ProgressRowView::name);
            if (!row.name.empty() && known != before.rows.end())
                row.rank_frame = known->rank_frame;
        }
        ask_rank(*entry);
        if (!anew && progress == drawn)
            return false;
        drawn = progress;
        write(panel, kNameEntry, progress.name);
        write(panel, "TimeElapsed", progress.time);
        ranks.clear();
        const PictureSet pictures = rank_pictures(options.crusades);
        for (std::size_t i = 0; i < progress.rows.size(); ++i) {
            const ProgressRowView& row = progress.rows[i];
            const std::string number = std::to_string(i + 1);
            write(panel, "PlayerName" + number, row.name);
            write(panel, "Kills" + number, row.kills);
            write(panel, "Losses" + number, row.losses);
            rank_controls[i] = "Playercolor" + number;
            const Widget* place = panels::find(panel, rank_controls[i]);
            if (row.rank_frame < 0 || place == nullptr || place->width <= 0 || place->height <= 0)
                continue;
            rank_samples[i].resize(
                static_cast<std::size_t>(place->width) * static_cast<std::size_t>(place->height)
            );
            by_profile::draw_listed_picture(
                files,
                pictures.file,
                pictures.name,
                row.rank_frame,
                rank_samples[i].data(),
                place->width,
                place->height
            );
            ranks.push_back({rank_controls[i], place->width, place->height, rank_samples[i]});
        }
        return true;
    }

    /// What the battle in progress panel last drew.
    ProgressView drawn{};
};

BattleDialogues::BattleDialogues() : state_(std::make_unique<State>()) {
}

BattleDialogues::~BattleDialogues() = default;

void BattleDialogues::set_font_folder(std::string folder) {
    state_->page.set_font_folder(std::move(folder));
}

void BattleDialogues::open(const BoneyardsService& service, uint32_t gathering) {
    close();
    State& s = *state_;
    s.service = service;
    screens::BattleUi ui{};
    ui.user = &s;
    ui.open_host = [](void* user) { State::self(user).start_setup(); };
    ui.panels_changed = [](void* user) { State::self(user).asks_password = false; };
    ui.battle_gone = [](void* user, const char* name) {
        State::self(user).notices.push_back({worded(
            "The game formerly known as '{game}' went away",
            {{"{game}", name != nullptr ? name : ""}}
        )});
    };
    screens::battle_list_init(&s.list, &s.service, ui, battle_list_rules());
    s.open = true;
    if (gathering != 0)
        screens::battle_list_open(&s.list, gathering);
}

void BattleDialogues::enter_gathering(uint32_t gathering) {
    State& s = *state_;
    if (!s.open || s.list.area_id == gathering)
        return;
    leave_gathering();
    screens::battle_list_open(&s.list, gathering);
}

void BattleDialogues::leave_gathering() {
    State& s = *state_;
    if (!s.open || s.list.area_id == 0)
        return;
    screens::battle_list_close(&s.list, s.list.area_id);
    const BoneyardsService service = s.service;
    open(service, 0);
}

void BattleDialogues::view(const GameLocateReport& battle, bool joins) {
    State& s = *state_;
    if (!s.open || screens::battle_list_show(&s.list, battle) == screens::kNoBattle)
        return;
    s.asks_password = false;
    s.joins_directly = joins && s.list.join_visible;
    if (s.joins_directly)
        s.join_or_ask();
}

void BattleDialogues::set_join_allowed(JoinAllowed allowed, void* context) {
    state_->join_allowed = allowed;
    state_->join_context = context;
}

void BattleDialogues::join(const BattleToJoin& battle) {
    if (state_->open)
        state_->send_join(battle);
}

std::size_t BattleDialogues::listed() const {
    screens::battle_list_rebuild_rows(&state_->list);
    return state_->list.row_count;
}

void BattleDialogues::close() {
    State& s = *state_;
    screens::battle_list_release(&s.list);
    s.list = {};
    s.open = s.asks_password = s.awaits_profile = false;
    s.notices.clear();
    s.selected.clear();
}

void BattleDialogues::set_crusades(bool crusades) {
    state_->options.crusades = crusades;
    state_->page.set_file(crusades ? kMetaFormingPage : kFormingPage);
}

void BattleDialogues::on_done() {
    if (state_->open)
        screens::battle_list_on_done(&state_->list);
}

void BattleDialogues::on_listed(const BattleListing& battle) {
    // A battle listed late belongs to a gathering the player has left.
    if (state_->open && state_->list.area_id != 0)
        screens::battle_list_on_battle_listed(&state_->list, state_->list.area_id, &battle);
}

void BattleDialogues::on_intel(const BattleIntel& intel) {
    if (state_->open)
        screens::battle_list_on_battle_intel(&state_->list, &intel);
}

void BattleDialogues::on_report(const BattleReport& report) {
    if (state_->open)
        screens::battle_list_on_battle_report(&state_->list, &report);
}

void BattleDialogues::on_launch(const LaunchReport& launch) {
    if (!state_->open)
        return;
    if (const char* refusal = launch_refusal_text(launch.result, state_->options.crusades))
        state_->notices.push_back({.text = worded(refusal), .keep_bright = true});
}

void BattleDialogues::tell(std::string text) {
    if (state_->open)
        state_->notices.push_back({std::move(text)});
}

std::string_view BattleDialogues::screen() const {
    const State& s = *state_;
    if (s.list.host_visible)
        return s.meta_host() ? kMetaHostScreen : kHostScreen;
    if (s.list.join_visible)
        return s.asks_password ? kPasswordScreen : kFormingScreen;
    return s.list.scoreboard_visible ? kProgressScreen : std::string_view{};
}

bool BattleDialogues::holds(std::string_view screen) const {
    const State& s = *state_;
    if (screen == kHostScreen || screen == kMetaHostScreen)
        return s.list.host_visible && s.meta_host() == (screen == kMetaHostScreen);
    if (screen == kFormingScreen)
        return s.list.join_visible;
    if (screen == kPasswordScreen)
        return s.list.join_visible && s.asks_password;
    return screen != kProgressScreen || s.list.scoreboard_visible;
}

void BattleDialogues::set_installed(const oa::AssetStore& files) {
    state_->options.iron_plague =
        oa::kingdoms::ui::screens_campaign::expansion_installed(files, false);
}

bool BattleDialogues::iron_plague() const noexcept {
    return state_->options.iron_plague;
}

bool BattleDialogues::show_window(Widget& panel) {
    State& s = *state_;
    if (!s.open)
        return false;
    const bool listed = s.list_battles();
    return select_colour(panel, kBattleList, kBattleSelection) || listed;
}

void BattleDialogues::opened(Widget& panel, const oa::AssetStore& files) {
    State& s = *state_;
    const std::string_view now = screen();
    if (s.list.host_visible) {
        if (s.meta_host()) {
            panels::hide(panel, "PersistantUnits");
            panels::hide(panel, "StaticX");
        } else {
            prepare_type_list(panel);
            panels::hide(panel, "ThreePlus");
            panels::hide(panel, "StaticThreePlus");
        }
        if (s.options.iron_plague)
            add_creon_box(panel, s.meta_host() ? kMetaHostCreon : kHostCreon);
        s.show_choices(panel);
        follow_entry(panel, "Okay", kNameEntry);
    } else if (now == kFormingScreen) {
        s.show_forming(panel, files, true);
    } else if (now == kPasswordScreen) {
        follow_entry(panel, "Ok", kJoinPassword);
    } else if (now == kProgressScreen) {
        // Only Okay closes this board. Escape also uses it when Cancel is absent.
        std::erase_if(panel.children, [](const Widget& w) { return w.name.text == "Cancel"; });
        s.asked.clear();
        s.progress = {};
        s.show_progress(panel, files, true);
    }
}

bool BattleDialogues::refresh(Widget& panel, const oa::AssetStore& files) {
    State& s = *state_;
    const bool listed = s.list_battles();
    const std::string_view now = screen();
    if (s.list.host_visible)
        return follow_entry(panel, "Okay", kNameEntry) || listed;
    if (now == kPasswordScreen)
        return follow_entry(panel, "Ok", kJoinPassword) || listed;
    if (now == kFormingScreen)
        return s.show_forming(panel, files, false) || listed;
    if (now == kProgressScreen)
        return s.show_progress(panel, files, false) || listed;
    return listed;
}

void BattleDialogues::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    const std::string_view now = screen();
    if (now.empty()) {
        if (s.open && control == "BattleAction")
            screens::battle_list_on_control(&s.list, BattleControl::host_button, 0);
        return;
    }
    if (control == "Cancel") {
        dismiss();
    } else if (s.list.host_visible && control != "Okay") {
        each_host_radio(
            panel, s.setup, [&](const Widget& radio, RadioGroup& group, int32_t member) {
                if (radio.name.text == control)
                    screens::radio_select_by_name(&group, group.members[member].name);
            }
        );
    } else if (s.list.host_visible) {
        s.host_battle(panel);
    } else if (now == kFormingScreen && control == "Okay") {
        s.joins_directly = false;
        s.join_or_ask();
    } else if (now == kPasswordScreen && control == "Ok") {
        s.join(panels::typed(panel, kJoinPassword));
    } else if (now == kProgressScreen && control == "Okay") {
        dismiss();
    }
}

void BattleDialogues::dismiss() {
    State& s = *state_;
    const std::string_view now = screen();
    if (now == kPasswordScreen && !s.joins_directly) {
        s.asks_password = false;
    } else if (!now.empty()) {
        screens::battle_list_close_panels(&s.list);
    }
}

shown::DialogueNotice BattleDialogues::take_notice() {
    State& s = *state_;
    if (s.notices.empty())
        return {};
    auto notice = std::move(s.notices.front());
    s.notices.erase(s.notices.begin());
    return notice;
}

void BattleDialogues::agree() {
}

std::size_t BattleDialogues::text_limit(std::string_view) const {
    return screens::kGameSetupTextCharacters;
}

bool BattleDialogues::masked(std::string_view control) const {
    return control == kHostPassword || control == kJoinPassword;
}

std::span<const shown::DialoguePicture> BattleDialogues::pictures() const {
    const State& s = *state_;
    if (s.list.join_visible)
        return s.page.pictures();
    if (s.list.scoreboard_visible)
        return s.ranks;
    return {};
}

shown::DialogueScroll BattleDialogues::scroll() const {
    if (screen() != kFormingScreen)
        return {};
    return {kSlider, state_->page.last(), state_->page.position()};
}

void BattleDialogues::scroll_to(int32_t position) {
    state_->page.scroll_to(position);
}

std::span<const shown::DialogueList> BattleDialogues::lists() const {
    const State& s = *state_;
    if (!s.open)
        return {};
    return std::span(s.lists).first(s.list.host_visible && !s.meta_host() ? 2 : 1);
}

void BattleDialogues::press_row(
    Widget& panel, std::string_view list, const shown::DialogueRowPress& pressed
) {
    State& s = *state_;
    if (pressed.secondary)
        return;
    choose(panel, list, pressed.row);
    if (list != kBattleList || !pressed.twice || !s.open)
        return;
    screens::battle_list_rebuild_rows(&s.list);
    screens::battle_list_on_control(
        &s.list, BattleControl::battle_list, static_cast<std::size_t>(s.battles().selected)
    );
    s.asks_password = false;
}

void BattleDialogues::choose(Widget& panel, std::string_view list, int32_t row) {
    State& s = *state_;
    if (list == kBattleList && row >= 0 && static_cast<std::size_t>(row) < s.row_ids.size()) {
        s.selected = s.row_ids[static_cast<std::size_t>(row)];
        s.battles().selected = row;
    } else if (list == kTypeRows.control) {
        screens::game_setup_select_type(&s.setup, row);
        s.game_types().selected = s.setup.selected_type;
        s.show_choices(panel);
    }
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_battles
