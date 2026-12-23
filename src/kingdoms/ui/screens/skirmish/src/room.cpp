// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include "oa/kingdoms/ui/screens_skirmish.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"
#include "slider.hpp"
#include "window_store.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace oa::kingdoms::ui::screens_skirmish {
namespace {
using gui::panel::find_deep;

namespace lobby = netgame::lobby;
namespace lang = data::languages;
namespace tdf = formats::tdf;
using formats::gui::Kind;
using formats::gui::Widget;
using sim::core::phases::info_alliance_mark;
using multiplayer::no_team;

constexpr uint8_t human = 1;
constexpr uint8_t computer = 2;
constexpr uint8_t remote = 3;
constexpr uint8_t no_colour = 255;
constexpr uint8_t ready = 0x20;
constexpr int32_t stage_base = 2;
constexpr int32_t unchecked = 3;
constexpr int32_t checked = 4;
constexpr int32_t regular_limit = 200;
constexpr int32_t initial_limit = 150;
constexpr int32_t initial_opponent = 1;
constexpr uint32_t skirmish = 2;
constexpr int32_t timeout_seconds = 60;
/// How a seat names the original computer player.
constexpr std::string_view builtin_brain = "builtin";
constexpr std::string_view option_names[] = {
    "MonarchDeath",
    "StartLocations",
    "Mapping",
    "LineOfSight",
    "CheatCodes",
    "Watching",
    "GameStatus",
    "MapScript",
    "SlowGame",
    "CrusadesBalance",
    "MaxUnits",
    "NumberOfUnits"
};

/// Retains the alignment of each available face.
void set_caption(Widget& child, const char* text) {
    for (auto& caption : child.texts) {
        caption.text.text = text;
        caption.text.length = static_cast<int32_t>(caption.text.text.size());
    }
}

/// The installed panel can name translation entries in place of captions.
void translate(const ComputerNames& names, Widget& panel) {
    for (auto& face : panel.texts) {
        const auto* text = names.label(face.text.text.c_str());
        if (text != face.text.text.c_str())
            face.text = {static_cast<int32_t>(std::strlen(text)), text};
    }
    for (auto& child : panel.children)
        translate(names, child);
}

/// Opens the panel stream over the mounted file. Cursor and text belong to
/// the enclosing menu on the same thread, so no separate hold is needed.
struct Panel {
    Widget* root{};
    std::string_view file{};
    std::string_view stream{};
    std::string keys[2]{};
    KingdomsWindow help{};
    bool loaded{};

    static Panel& get(void* p) { return *static_cast<Panel*>(p); }

    frontend::screens::ScreenHooks hooks() {
        frontend::screens::ScreenHooks h{};
        h.context = this;
        h.construct_panel = [](void*, KingdomsWindow& w) { w = {}; };
        h.file_size = [](void* p, const char* path) -> uint32_t {
            if (std::string_view(path) != "guis\\BattleMenuSingle.gui")
                return 0;
            return static_cast<uint32_t>(get(p).file.size());
        };
        h.take_bytes = [](void* p, uint32_t size) -> oa_ref32 {
            return size == get(p).file.size() ? 1 : 0;
        };
        h.read_file = [](void* p, const char*, oa_ref32, uint32_t pos, uint32_t size) {
            auto& panel = get(p);
            panel.stream = panel.file.substr(pos, size);
        };
        h.make_stream = [](void*, uint32_t) -> oa_ref32 { return 1; };
        h.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
        h.prepare_load = [](void*, oa_ref32, int32_t*) {};
        h.load_panel = [](void* p, KingdomsWindow& w, oa_ref32) {
            auto& panel = get(p);
            auto result = formats::gui::parse(panel.stream);
            if (!result.ok() || result.value->roots.size() != 1)
                return;
            auto& root = *panel.root;
            root = std::move(result.value->roots.front());
            w.left = root.x;
            w.top = root.y;
            w.width = root.width;
            w.height = root.height;
            w.state_index = root.state;
            w.state_count = root.state_count;
            panel.loaded = true;
        };
        h.find_child =
            [](void* p, KingdomsWindow*, const char* name, const char*) -> KingdomsWindow* {
            auto& panel = get(p);
            if (!panel.loaded || !find_deep(*panel.root, name))
                return nullptr;
            return &panel.help;
        };
        // Hover help is composed by the app over the installed static.
        h.make_static = [](void*, uint32_t) -> KingdomsWindow* { return nullptr; };
        h.set_active = [](void*, KingdomsWindow& w, oa_ref32 id) { w.active = id != 0; };
        h.finish_stream = [](void* p, oa_ref32) { get(p).stream = {}; };
        h.destroy_stream = [](void*, oa_ref32, int32_t) {};
        h.release_bytes = [](void* p, oa_ref32) { get(p).file = {}; };
        h.text_lock = [](void*) -> oa_ref32 { return 0; };
        h.text_acquire = [](void*, oa_ref32) {};
        h.text_release = [](void*, oa_ref32) {};
        h.help_caption = [](void* p, oa_ref32, oa_ref32, int32_t*) {
            const auto& text = get(p).root->help.text.text;
            return text.size() < sizeof(frontend::screens::ScreenMenuState::help_scratch)
                       ? text.c_str()
                       : "";
        };
        h.release_caption = [](void*, const char*) {};
        h.reserve_text = [](void* p, KingdomsStringObject& word, uint32_t size, int32_t) {
            if (!size)
                return false;
            auto& panel = get(p);
            word.characters = panel.keys[0].empty() ? 1 : 2;
            panel.keys[word.characters - 1].resize(size);
            word.capacity = size;
            return true;
        };
        h.text_of = [](void* p, const KingdomsStringObject& word) {
            return get(p).keys[word.characters - 1].data();
        };
        h.clear_caption = [](void*, KingdomsWindow& w, int32_t) { w.help_text = -1; };
        return h;
    }
};

} // namespace

struct Room::State {
    Battle& battle;
    KingdomsGame& game;
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT>& info;
    KingdomsMatchSettings& rules;
    lobby::BattleMenuState live{};
    Panel panel{};
    ComputerNames names{};
    std::string warning{};
    bool bound{};
    bool expansion{};

    explicit State(Battle& match)
        : battle(match), game(match.game), info(match.info), rules(match.rules) {}

    // All room references are one-based byte positions in this owner. Its
    // two list heads and the menu's counted strings live until the room closes.
    lobby::BattleRoomMenu menu{};
    std::array<KingdomsWindow, std::size(option_names)> pictures{};
    Slider slider{};
    static constexpr size_t string_bytes = 37;
    std::array<uint8_t, 2 * sizeof(lobby::BattleListNode) + string_bytes> storage{};
    uint32_t used{};

    gui::ToolkitStore store() {
        auto owner = window_store(*this);
        owner.allocate = [](void* p, uint32_t size) -> oa_ref32 {
            auto& s = get(p);
            if (size > s.storage.size() - s.used)
                return 0;
            const auto slot = window_reference(s, s.storage.data() + s.used);
            s.used += size;
            return slot;
        };
        return owner;
    }

    Widget* row(size_t index) {
        for (auto& group : panel.root->children)
            if (group.kind == Kind::group_box && group.name.text.size() == 1 &&
                group.name.text[0] == '0' + static_cast<int>(index) &&
                find_deep(group, "PlayerName"))
                return &group;
        return nullptr;
    }

    Widget& widget(KingdomsWindow& window) {
        const auto ref = window_reference(*this, &window);
        for (size_t i = 0; i < std::size(option_names); ++i)
            if (menu.options.picture[i] == ref)
                return *find_deep(*panel.root, option_names[i]);
        lobby::not_implemented("battle option window");
    }

    static State& get(void* p) { return *static_cast<State*>(p); }

    lobby::BattleMenuHooks hooks() {
        lobby::BattleMenuHooks h{};
        h.context = this;
        h.screens = panel.hooks();
        h.desktop.store = store();
        h.init_strings = [](void*, oa_ref32 id) { return id; };
        h.fill_options = [](void* p, lobby::BattleRoomMenu&, std::iostream&) {
            auto& s = get(p);
            s.bound = s.panel.loaded && s.bind();
        };
        return h;
    }

    static KingdomsPlayerInfo* player_info(void* context, oa_ref32 ref) {
        return &get(context).info.at(ref - 1);
    }

    /// Resolves a seat through the roster even when the player has moved.
    KingdomsPlayerInfo& seat_info(size_t slot) {
        return *player_info(this, game.players[slot].player_info);
    }

    void set_team(KingdomsPlayerInfo& player, uint8_t team) {
        info_alliance_mark(player).mark = team;
        sim::core::remote::AlliedHooks allies{};
        allies.context = this;
        allies.next_allied_seat = [](void* context, int32_t slot, int32_t start) {
            return sim::core::remote::sim_next_allied_seat(
                get(context).game, slot, start, {context, player_info}
            );
        };
        sim::core::remote::sim_rebuild_alliance_rows(game, allies);
    }

    /// Team membership includes watchers. Remote seats count according to the
    /// controller announced by their owner.
    bool one_team() {
        std::array<size_t, no_team> teams{};
        size_t controllers = 0;
        for (size_t i = 0; i < std::size(game.players); ++i) {
            const auto& seat = game.players[i];
            if (!seat.occupied)
                continue;
            auto& record = *player_info(this, seat.player_info);
            const auto role = seat.status == remote
                                  ? std::bit_cast<KingdomsNetPlayerSetup>(record).role
                                  : seat.status;
            if (i < OA_KINGDOMS_PLAYER_COUNT && (role == human || role == computer))
                ++controllers;
            const auto mark = info_alliance_mark(record).mark;
            if (lobby::assigned_seat(seat) && mark < no_team)
                ++teams[mark];
        }
        return std::find(teams.begin(), teams.end(), controllers) != teams.end();
    }

    lobby::RosterHooks roster() {
        lobby::RosterHooks h{};
        h.context = this;
        h.info_for = player_info;
        h.set_status = lobby::set_status<player_info>;
        h.mission_kind = [](void*, oa_ref32) { return skirmish; };
        h.lookup = [](void* p, const char* key) { return get(p).names.label(key); };
        h.clear_chat = [](void* p, KingdomsGame&) { get(p).live.chat.str(""); };
        return h;
    }

    void add_seat(uint8_t slot, int8_t side) {
        const auto* name = names.next();
        lobby::net_init_named_seat(
            game, slot, slot ? computer : human, side, name, nullptr, roster()
        );
        seat_info(slot).colour = next_colour(game, info, slot);
    }

    /// Updates only the row's stage faces and labels, retaining their layout.
    void paint_row(size_t index) {
        auto& group = *row(index);
        const auto& seat = game.players[index];
        auto& player = seat_info(index);
        auto& side = *find_deep(group, "PlayerSide");
        auto& team = *find_deep(group, "PlayerTeam");
        auto& colour = *find_deep(group, "PlayerColor");
        set_caption(
            *find_deep(group, "PlayerName"), seat.occupied ? seat.name : names.label("Empty")
        );
        if (auto* ping = find_deep(group, "PlayerPing")) {
            ping->enabled = seat.occupied != 0;
            set_caption(*ping, "0");
        }
        if (auto* button = find_deep(group, "PlayerReady")) {
            button->enabled = seat.occupied != 0;
            button->state = seat.status == human ? checked : unchecked;
        }
        side.enabled = team.enabled = colour.enabled = seat.occupied != 0;
        if (!seat.occupied)
            return;
        const auto& faction = game.sides[player.side];
        std::string label = faction.name;
        for (size_t i = 1; i < label.size(); ++i)
            if (label[i] >= 'A' && label[i] <= 'Z')
                label[i] = static_cast<char>(label[i] + ('a' - 'A'));
        set_caption(side, label.c_str());
        team.state = multiplayer::team_stage_base + info_alliance_mark(player).mark;
        colour.state = stage_base + player.colour;
        colour.frames.resize(stage_base + OA_KINGDOMS_PLAYER_COUNT);
        auto& frame = colour.frames[static_cast<size_t>(colour.state)];
        frame.gaf.text = "teamlogos.gaf";
        frame.sequence.text = std::string(faction.nameprefix) + "team";
        // Each state shows the logo of its own number. The first two are no player's.
        frame.frame = colour.state;
    }

    enum Rule : size_t {
        monarch,
        starts,
        mapping,
        sight,
        power,
        watching,
        status,
        script,
        slow,
        balance,
        limit,
        amount
    };

    void paint_rules() {
        frontend::MatchOptionHooks h{};
        h.context = this;
        h.store.context = this;
        h.store.bytes = store().bytes;
        h.set_state = [](void* p, KingdomsWindow& w, int32_t state) {
            w.state_index = state;
            get(p).widget(w).state = state;
        };
        h.cheat_picture = [](void*, const KingdomsMatchSettings* settings, const int32_t*) {
            return settings->allow_cheating;
        };
        h.unit_ceiling = battle.unit_ceiling;
        h.set_range = [](void* p, KingdomsWindow&, int32_t maximum) {
            get(p).slider.range(maximum);
        };
        h.set_position = [](void* p, KingdomsWindow&, int32_t value) {
            get(p).slider.position(value);
        };
        h.set_caption = [](void* p, KingdomsWindow& w, const char* text, int32_t alignment) {
            auto& label = get(p).widget(w);
            set_caption(label, text);
            for (auto& face : label.texts)
                face.alignment = alignment;
        };
        frontend::ui_apply_match_option_widgets(
            menu.options, 0, 1, rules, seat_info(0), nullptr, 0, h
        );
    }

    /// Both room panels start with the same sides and match settings.
    bool prepare(const AssetStore& assets, Widget& root) {
        const bool reopen = battle.rules.favorite_units > 0;
        const auto sides = assets.read_if_present("gamedata/sidedata.tdf");
        if (!sides || sides->bytes.size() > tdf::max_input_bytes)
            return false;
        auto table = std::make_unique<data::defs_sides::SideTable>();
        if (!data::defs_sides::load_text(
                reinterpret_cast<const char*>(sides->bytes.data()),
                static_cast<uint32_t>(sides->bytes.size()),
                table.get(),
                nullptr
            ) ||
            table->count <= initial_opponent || !table->sides[0].commander[0] ||
            !table->sides[initial_opponent].commander[0])
            return false;

        data::defs_sides::store(&game, table.get());
        expansion = data::campaign_runtime::progress::iron_plague_installed(
            assets, battle.expansion, battle.suppress_expansion
        );
        names.load(assets, battle.seed);
        auto& settings = rules;
        if (reopen) {
            if (settings.side < 0 || settings.side >= table->count ||
                !table->sides[settings.side].commander[0])
                settings.side = 0;
            if (settings.enemy_side < 0 || settings.enemy_side >= table->count ||
                !table->sides[settings.enemy_side].commander[0])
                settings.enemy_side = initial_opponent;
            settings.option_high = 0;
            settings.unit_modulus =
                frontend::room_units(settings.favorite_units, battle.unit_ceiling);
        } else {
            settings.monarch_death = OA_KINGDOMS_MONARCH_DEATH_ON;
            settings.unit_modulus = frontend::room_units(initial_limit, battle.unit_ceiling);
            settings.favorite_units = settings.unit_modulus;
            settings.los_on = 1;
            settings.mapping_on = 1;
            settings.random_start_locations = 1;
            settings.can_drop_player = 1;
            settings.disable_map_script = 1;
            settings.option_low = 1;
            settings.enemy_side = initial_opponent;
            settings.multi_timeout_secs = timeout_seconds;
        }
        panel.root = &root;
        return true;
    }

    /// The map caller has one local seat, plus the host when viewing as a guest.
    bool bind(const std::string* local = nullptr, bool viewer = false) {
        auto& root = *panel.root;
        translate(names, root);
        if (!row(0) || !row(1))
            return false;
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            auto* group = row(i);
            if (group && (!find_deep(*group, "PlayerSide") || !find_deep(*group, "PlayerTeam") ||
                          !find_deep(*group, "PlayerColor")))
                return false;
        }
        for (size_t i = 0; i < std::size(option_names); ++i) {
            if (i == watching || i == status || (i == script && !local))
                continue;
            auto* w = find_deep(root, option_names[i]);
            if (!w || (i == limit && !slider.bind(*w)))
                return false;
            auto& window = i == limit ? slider.units.window : pictures[i];
            menu.options.picture[i] = window_reference(*this, &window);
            if (viewer && i == monarch)
                w->state = gui::toolkit_ops::face::disabled;
            window.state_index = w->state;
            window.state_count = w->state_count;
        }
        for (size_t i = 0; i < info.size(); ++i)
            game.players[i].player_info = static_cast<oa_ref32>(i + 1);
        lobby::net_reset_player_roster(game, 0, roster());
        if (local) {
            if (viewer) {
                lobby::net_init_named_seat(game, 0, remote, 0, nullptr, nullptr, roster());
                seat_info(0).colour = next_colour(game, info, 0);
                game.local_seat = 1;
            }
            const auto slot = static_cast<uint8_t>(game.local_seat);
            lobby::net_init_named_seat(
                game, slot, human, static_cast<int8_t>(rules.side), nullptr, nullptr, roster()
            );
            seat_info(slot).colour = next_colour(game, info, slot);
        } else {
            add_seat(0, static_cast<int8_t>(rules.side));
            add_seat(1, static_cast<int8_t>(rules.enemy_side));
        }
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i)
            if (row(i))
                paint_row(i);
        if (local && !local->empty())
            set_caption(*find_deep(*row(game.local_seat), "PlayerName"), local->c_str());
        if (auto* load = find_deep(root, "LoadSkirmish"))
            load->enabled = 1;
        paint_rules();
        return true;
    }

    /// The human cannot be removed. An empty name adds the next computer.
    Action ui_clear_player_row(uint8_t index, const std::string& name) {
        auto& seat = game.players[index];
        auto& player = seat_info(index);
        if (name == "PlayerName") {
            const auto click = click_name(seat);
            if (click == NameClick::none) {
                set_ready(false);
                return Action::none;
            }
            // The next computer player of the row starts without this one's brain.
            name_brain(battle, index, {});
            if (click == NameClick::clear) {
                set_team(player, no_team);
                std::memcpy(seat.name, "Empty", sizeof("Empty"));
                seat.occupied = 0;
                lobby::set_status<player_info>(this, seat, 0);
                player.colour = no_colour;
            } else {
                add_seat(index, -1);
            }
        } else if (!seat.occupied) {
            return Action::none;
        } else if (name == "PlayerSide") {
            do {
                ++player.side;
                if (player.side == game.side_count)
                    player.side = 0;
            } while (!game.sides[player.side].commander[0]);
            constexpr uint8_t base_sides = 4;
            if (!expansion && player.side >= base_sides)
                player.side = 0;
        } else if (name == "PlayerColor") {
            player.colour = next_colour(game, info, index);
        } else if (name == "PlayerTeam") {
            if (seat.status != human && seat.status != computer)
                return Action::none;
            const auto team = info_alliance_mark(player).mark;
            set_team(player, multiplayer::next_team(team));
        } else {
            return Action::none;
        }
        set_ready(false);
        paint_row(index);
        return Action::changed;
    }

    /// Updates the rule whose box or slider changed. Map revelation and
    /// monarch expendability both reverse the sense of the stored setting.
    Action boneyards_singleplay_byunits(size_t index, int32_t value) {
        const bool on = value == checked;
        switch (index) {
        case monarch:
            rules.monarch_death = !on;
            break;
        case starts:
            rules.random_start_locations = on;
            break;
        case mapping:
            rules.mapping_on = !on;
            break;
        case sight:
            rules.los_on = on;
            break;
        case power:
            rules.allow_cheating = on;
            break;
        case slow:
            rules.option_high = on;
            if (!on && rules.unit_modulus > regular_limit)
                rules.unit_modulus = regular_limit;
            break;
        case balance:
            rules.crusades_balance = on;
            if (on)
                seat_info(0).flags_hi |= OA_KINGDOMS_INFO_HI_CRUSADES;
            else
                seat_info(0).flags_hi &= static_cast<uint8_t>(~OA_KINGDOMS_INFO_HI_CRUSADES);
            break;
        case limit:
            rules.unit_modulus =
                frontend::room_units(value + OA_KINGDOMS_UNIT_MODULUS_MIN, battle.unit_ceiling);
            break;
        default:
            return Action::none;
        }
        paint_rules();
        return Action::changed;
    }

    void set_ready(bool value) {
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            const auto& seat = game.players[i];
            if (!seat.occupied || (seat.status != human && seat.status != computer))
                continue;
            if (value)
                seat_info(i).session_flags |= ready;
            else
                seat_info(i).session_flags &= static_cast<uint8_t>(~ready);
        }
    }

    void save_choices() {
        rules.side = seat_info(0).side;
        if (game.players[1].occupied)
            rules.enemy_side = seat_info(1).side;
        rules.favorite_units = rules.unit_modulus;
    }

    /// Refreshes the displayed settings and commits the local choices for startup.
    Action refresh_battle() {
        paint_rules();
        for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i)
            if (row(i))
                paint_row(i);
        if ((seat_info(0).session_flags & ready) == 0)
            return Action::changed;
        save_choices();
        return Action::play;
    }

    /// Checks map capacity before the human, opponent and team requirements.
    Action ui_battle_room_reject_reason() {
        const auto services = roster();
        const auto count = lobby::net_count_battle_players(game, services);
        if (!battle.map.empty() && count > battle.capacity) {
            warning = names.label("TOO_MANY_PLAYERS");
            if (const auto at = warning.find("%d"); at != std::string::npos)
                warning.replace(at, 2, std::to_string(battle.capacity));
            set_ready(false);
        } else if (!game.players[0].occupied || game.players[0].status != human) {
            warning = names.label("NO_HUMAN_PLAYER_IN_BATTLEROOM");
            set_ready(false);
        } else if (count < 2) {
            warning = names.label("NO_OPPONENT_IN_BATTLEROOM");
        } else if (one_team()) {
            warning = names.label("EVERYONE_ON_SAME_TEAM");
        } else {
            set_ready(true);
            return refresh_battle();
        }
        return Action::changed;
    }

    /// Routes the battle menu's single-player controls.
    Action boneyards_people_menu(Widget& control, int32_t x) {
        if (!bound || menu.panel.window.close || menu.stopped || !control.enabled)
            return Action::none;
        warning.clear();
        const std::string& name = control.name.text;
        if (name == "Previous") {
            menu.panel.window.close = 1;
            save_choices();
            return Action::previous;
        }
        if (name == "Options")
            return Action::options;
        if (name == "LoadSkirmish")
            return Action::load;
        if (name == "Play")
            return ui_battle_room_reject_reason();
        for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i)
            if (auto* group = row(i); group && find_deep(*group, name) == &control)
                return ui_clear_player_row(i, name);
        for (size_t i = 0; i < std::size(option_names); ++i)
            if (menu.options.picture[i] && option_names[i] == name &&
                control.kind == Kind::check_box)
                return boneyards_singleplay_byunits(
                    i, control.state == checked ? unchecked : checked
                );
        if (slider.press(control, control.x + x)) {
            (void)slider.release();
            return boneyards_singleplay_byunits(limit, slider.units.value);
        }
        return Action::none;
    }
};

void name_brain(Battle& battle, std::size_t seat, std::string_view spec) {
    battle.brains[seat] = std::string(spec);
    auto& choice = battle.brain_choices[seat];
    const std::string_view brain = spec == builtin_brain ? std::string_view{} : spec;
    if (choice.brain != brain || spec.empty())
        choice = {.brain = std::string(brain)};
}

bool computer_seat(const Battle& battle, int32_t slot) {
    return slot >= 0 && slot < OA_KINGDOMS_PLAYER_COUNT &&
           battle.game.players[slot].status == computer;
}

void choose_brain(
    Battle& battle, int32_t slot, const oa::ui::brain_picker::Choice& choice, bool every_seat
) {
    for (int32_t seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        if ((!every_seat && seat != slot) || !computer_seat(battle, seat))
            continue;
        const auto at = static_cast<std::size_t>(seat);
        battle.brains[at] = choice.brain.empty() ? std::string(builtin_brain) : choice.brain;
        battle.brain_choices[at] = choice;
    }
}

Room::Room() = default;

Room::~Room() = default;

bool Room::open(const AssetStore& store, Widget& root, Battle& battle) {
    const auto file = store.read_if_present("guis/BattleMenuSingle.gui");
    if (!file || file->bytes.size() <= sizeof(oa_ref32) ||
        file->bytes.size() > formats::gui::limit::input_bytes)
        return false;
    auto next = std::make_unique<State>(battle);
    if (!next->prepare(store, root))
        return false;
    next->panel.file = {reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()};
    lobby::boneyards_open_battlemenumulti(next->menu, 0, 0, next->live, next->hooks());
    state_ = std::move(next);
    if (state_->bound) {
        for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
            const std::string id = battle.brains[static_cast<std::size_t>(seat)];
            if (!id.empty())
                (void)assign_brain(seat, id);
        }
    }
    return state_->bound;
}

int Room::assign_brain(int seat, std::string_view id) {
    if (!state_ || seat < 0 || seat >= OA_KINGDOMS_PLAYER_COUNT)
        return -1;
    name_brain(state_->battle, static_cast<std::size_t>(seat), id);
    const KingdomsPlayer player = state_->game.players[seat];
    const uint8_t status = player.status;
    return static_cast<int>(status);
}

bool Room::paint_map_caller(
    const AssetStore& store, Widget& root, const std::string& player, bool viewer
) {
    auto battle = std::make_unique<Battle>();
    auto caller = std::make_unique<State>(*battle);
    if (!caller->prepare(store, root) || !caller->bind(&player, viewer))
        return false;
    if (auto* list = find_deep(root, "UserChat")) {
        auto* bar = find_deep(*list, "slider");
        Slider chat;
        if (!bar || !chat.bind(*bar))
            return false;
        chat.range(0);
    }
    // Slow Game and the unit limit occupy the same row.
    for (auto& child : root.children)
        if (child.kind == Kind::group_box && find_deep(child, "SlowGame"))
            child.enabled = false;
    return true;
}

Action Room::click(Widget& control, int32_t x, int32_t) {
    return state_ ? state_->boneyards_people_menu(control, x) : Action::none;
}

std::string_view Room::notice() const {
    return state_ ? std::string_view(state_->warning) : std::string_view{};
}

bool Room::press(Widget& control, int32_t x) {
    auto& s = *state_;
    if (!s.slider.press(control, x))
        return false;
    s.boneyards_singleplay_byunits(State::limit, s.slider.units.value);
    return true;
}

bool Room::move(int32_t x) {
    auto& s = *state_;
    if (!s.slider.move(x))
        return false;
    s.boneyards_singleplay_byunits(State::limit, s.slider.units.value);
    return true;
}

bool Room::key(int32_t code) {
    auto& s = *state_;
    if (!s.slider.key(code))
        return false;
    s.boneyards_singleplay_byunits(State::limit, s.slider.units.value);
    return true;
}

bool Room::release() {
    return state_->slider.release();
}

} // namespace oa::kingdoms::ui::screens_skirmish
