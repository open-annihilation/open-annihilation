// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lobby screens: mission keys, option children, password and host forms,
// play and battle screens, the map choice, match-option pictures, and the
// campaign book pages.

#include "oa/kingdoms/ui/frontend.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace oa::kingdoms::ui::frontend {
namespace {

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

constexpr int k_child_count = 7;
constexpr int k_child_bytes[k_child_count] = {14, 12, 37, 28, 9, 10, 33};
constexpr int k_signal_on = 1;
constexpr int k_signal_off = 0;

constexpr int k_picture_off = 0;
constexpr int k_picture_hidden = 2;
constexpr int k_picture_on = 3;
constexpr int k_picture_alt = 4;
constexpr int k_double_click = 2;
constexpr int k_follow_page = 4;
constexpr int k_crusade_state = 4;
constexpr int k_joined_mode = 2;
constexpr int k_skirmish_mode = 0;
constexpr int k_too_many_crusaders = 1001;
constexpr int k_password_limit = 16;
constexpr uint8_t k_share_limit = 0xfe;
constexpr uint32_t k_text_minimum = 31;
constexpr int k_title_limit = 0x24;
constexpr int k_host_limit = 0x40;
constexpr int k_map_limit = 0x20;
constexpr int k_player_limit = 0x20;
constexpr int k_mission_limit = 0x40;
constexpr int k_source_bytes = 10;
constexpr int k_highlight_bytes = 8;
constexpr int k_favorite_bytes = 0x100;
constexpr int k_notice_bytes = 0x87;
constexpr int k_promo_bytes = 0x150;
constexpr int k_room_bytes = 0x1b4;
constexpr int k_follow_bytes = 0x191;
constexpr int k_player_bytes = 0x131;
constexpr int k_player_campaign_bytes = 0x1c1;
constexpr int k_main_menu_bytes = 0x99;
constexpr int k_mode_bytes = 0x219;
constexpr int k_title_copy = 37;
constexpr int k_default_limit = 2;
constexpr int k_default_units = 200;
constexpr int k_default_death = 2;
constexpr int k_default_sight = 1;
constexpr int k_default_revealed = 2;
constexpr int k_default_cheats = 1;
constexpr int k_default_team = 5;
constexpr int k_default_kingdom = 1;
constexpr int k_game_kind_six = 6;
constexpr int k_game_kind_seven = 7;
constexpr int k_race_count = 5;
constexpr int k_slider_base = 300;
constexpr int k_slider_span = 500;
constexpr int k_slider_inset = 20;
constexpr int k_tint_red = 190;
constexpr int k_tint_green = 175;
constexpr int k_tint_blue = 90;
constexpr int k_tint_alpha = 100;
constexpr int k_promo_x = 454;
constexpr int k_promo_y = 57;
constexpr int k_promo_z = 175;
constexpr int k_prepare_kind = 3;
constexpr int k_service_mark = 1;
constexpr uint32_t k_text_npos = 0xffffffffu;
constexpr uint32_t k_text_room = 2;
constexpr int k_cheat_primed = 1;
constexpr int k_seed_length = 6;
constexpr char k_seed_text[] = "xxxxxx";
constexpr char k_cheat_text[] = "wasabi";

constexpr char k_boneyards[] = "Boneyards";
constexpr char k_too_many_text[] =
    "You can not join this game. It already contains too many crusaders of your allegiance.";
constexpr char k_user_in_game[] = "User already in game";
constexpr char k_bad_area[] = "INTERNAL:  bad area id or user in incorrect area";
constexpr char k_gaem_dictionary[] =
    "INTERNAL:  failed to create the game info structure or add it to the gaem dictionary";
constexpr char k_bad_options[] =
    "INTERNAL:  some options specified by the user did not match the requested game type";
constexpr char k_wrong_password[] = "Wrong password for game";
constexpr char k_game_full[] = "Game is full";
constexpr char k_wrong_type[] =
    "INTERNAL:  the player is not the correct type to start/join the requested type of game in "
    "that battle area";
constexpr char k_terror_text[] =
    "You can not join this battle. Terror vs. Terror and Honor vs. Honor battles are not allowed.";
constexpr char k_unknown_failure[] = "INTERNAL:  Unknown failure";
constexpr char k_expansion_key[] = "NEED_EXPANSION_TO_PLAY";
constexpr char k_password_key[] = "PASSWORD_DOES_NOT_MATCH";
constexpr char k_need_name[] = "YOU_MUST_ENTER_A_NAME";
constexpr char k_need_game[] = "YOU_MUST_ENTER_A_GAME_NAME";
// The publisher's web address is written as bytes, in one literal.
// clang-format off
constexpr char k_directplay[] =
    "We recommend you update DirectPlay to version 6.1a to minimize in-game disconnections.  It "
    "is available at "
    "\x68\x74\x74\x70\x3a\x2f\x2f\x77\x77\x77\x2e\x63\x61\x76\x65\x64\x6f\x67\x2e\x63\x6f\x6d\x2f\x64\x70\x6c\x61\x79"
    " .";
// clang-format on
constexpr char k_promo[] =
    "Free internet play on the boneyards. Think you're pretty good? Prove it.";
constexpr char k_highlight_name[] = "BYHighlightBY";
// The publisher's name is written as bytes.
constexpr char k_highlight_path[] =
    "Software\\"
    "\x43\x61\x76\x65\x64\x6f\x67\x20\x45\x6e\x74\x65\x72\x74\x61\x69\x6e\x6d\x65\x6e\x74"
    "\\Kingdoms\\Boneyards";
constexpr char k_highlight_zero[] = "0";
constexpr char k_menu_file[] = "MainMenu1.gui";
constexpr char k_select_file[] = "SelectGame.gui";
constexpr char k_skirmish_options[] = "Skirmish GameOptions";
constexpr char k_net_options[] = "Netgame GameOptions";
constexpr char k_game_options[] = "GameOptions";
constexpr char k_favorite_user[] = "FavoriteUser";
constexpr char k_favorite_campaign[] = "FavoriteCampaign";
constexpr char k_player_label[] = {
    'B', 'O', 'D', '\0', 'D', 'E', 'L', 'E',  'T', 'E', '_', 'C', 'O', 'N', 'F',  'I',
    'R', 'M', 'A', 'T',  'I', 'O', 'N', '\0', 'D', 'e', 'l', 'e', 't', 'e', '\0', '\0',
};

uint8_t* bytes_of(const messages::OptionStore& store, oa_ref32 block) {
    return need(store.bytes, "store bytes")(store.context, block);
}

template <typename Record>
Record& record_of(const messages::OptionStore& store, oa_ref32 block) {
    return *reinterpret_cast<Record*>(bytes_of(store, block));
}

oa_ref32 allocate(const messages::OptionStore& store, uint32_t bytes) {
    return need(store.allocate, "store allocate")(store.context, bytes);
}

void release(const messages::OptionStore& store, oa_ref32 block) {
    need(store.release, "store release")(store.context, block);
}

// A string's characters follow its share count, one byte into the block.
oa_ref32 text_block(oa_ref32 characters) {
    return characters - 1;
}

char* text_of(const messages::OptionStore& store, oa_ref32 characters) {
    return reinterpret_cast<char*>(bytes_of(store, text_block(characters)) + 1);
}

// Copies at most `limit - 1` characters and a terminator; `limit` is at
// least 1.
void copy_limited(char* destination, const char* source, int limit) {
    if (source == nullptr)
        source = "";
    int index = 0;
    for (; index < limit - 1 && source[index] != '\0'; ++index)
        destination[index] = source[index];
    destination[index] = '\0';
}

// Copies `count` bytes: the characters, then zeros once the text ends.
void copy_counted(char* destination, const char* source, int count) {
    if (source == nullptr)
        source = "";
    int index = 0;
    for (; index < count && source[index] != '\0'; ++index)
        destination[index] = source[index];
    std::memset(destination + index, 0, static_cast<std::size_t>(count - index));
}

bool text_empty(const char* text) {
    return text == nullptr || text[0] == '\0';
}

// Drops one holder of a string's characters: a count of 0 or 0xff releases
// the block, any other count goes down by one.
void release_characters(const messages::OptionStore& store, oa_ref32 characters) {
    uint8_t* count = bytes_of(store, text_block(characters));
    if (*count == 0 || *count == 0xff)
        release(store, text_block(characters));
    else
        *count = static_cast<uint8_t>(*count - 1);
}

void release_line(KingdomsStringObject& line, const messages::OptionStore& store) {
    if (line.characters != 0)
        release_characters(store, line.characters);
    line.characters = 0;
    line.length = 0;
    line.capacity = 0;
}

// Destroys each entry, then releases the vector's block; a vector that was
// never given a block releases 0, which the store ignores. Returns the emptied
// vector: the list is taken and stored back by value because it sits at an
// unaligned place inside packed screen records.
template <typename List, typename Hooks>
[[nodiscard]] List release_pointer_list(List list, const Hooks& hooks) {
    const uint32_t count = (list.end - list.begin) / sizeof(oa_ref32);
    if (count != 0) {
        const uint8_t* slots = bytes_of(hooks.store, list.begin);
        for (uint32_t index = 0; index < count; ++index) {
            oa_ref32 item = 0;
            std::memcpy(&item, slots + index * sizeof(oa_ref32), sizeof item);
            need(hooks.release_item, "release item")(hooks.context, item);
        }
    }
    release(hooks.store, list.begin);
    list.lead = 0;
    list.begin = 0;
    list.end = 0;
    list.capacity = 0;
    return list;
}

void show_notice(
    const MissionKeyHooks& hooks, const char* text, int32_t mode, int32_t a, int32_t b, int32_t c
) {
    const oa_ref32 notice = allocate(hooks.store, static_cast<uint32_t>(k_notice_bytes));
    if (notice == 0)
        return;
    need(hooks.show_notice, "show notice")(hooks.context, notice, text, mode, a, b, c);
}

void show_play_notice(const PlayDialogHooks& hooks, const char* text) {
    const oa_ref32 notice = allocate(hooks.store, static_cast<uint32_t>(k_notice_bytes));
    if (notice == 0)
        return;
    need(hooks.show_notice, "show notice")(hooks.context, notice, text, 1, 0, 0, 0);
}

template <typename Hooks>
void show_message(const Hooks& hooks, const char* key) {
    const oa_ref32 box = allocate(hooks.store, sizeof(KingdomsMesgBox));
    if (box == 0)
        return;
    const char* text = need(hooks.lookup_line, "lookup line")(hooks.context, key);
    need(hooks.show_line, "show line")(
        hooks.context, box, record_of<KingdomsMesgBox>(hooks.store, box), text, 1, 0
    );
}

int32_t read_key(
    const MissionKeyHooks& hooks,
    oa_ref32 bag,
    const char* key,
    int32_t fallback,
    bool wide,
    bool force_clear
) {
    int32_t value = fallback;
    const auto reader = wide ? hooks.read_wide : hooks.read_number;
    const uint8_t found =
        need(reader, wide ? "read wide" : "read number")(hooks.context, bag, key, &value);
    if (force_clear && found == 0)
        return 0;
    return value;
}

const char* failure_text(int32_t failure, uint8_t house_flag) {
    if (failure == k_too_many_crusaders)
        return k_too_many_text;
    switch (failure) {
    case 1:
        return k_user_in_game;
    case 2:
        return k_bad_area;
    case 3:
        return k_gaem_dictionary;
    case 4:
        return k_bad_options;
    case 5:
        return k_wrong_password;
    case 6:
        return k_game_full;
    case 7:
        return house_flag == 0 ? k_wrong_type : k_terror_text;
    default:
        return k_unknown_failure;
    }
}

void skip_allowed_kingdom(FrontendMissionSetup& setup) {
    if (setup.race_ar == 1 && setup.kingdom == 1)
        setup.kingdom = 2;
    if (setup.race_ta == 1 && setup.kingdom == 2)
        setup.kingdom = 3;
    if (setup.race_ve == 1 && setup.kingdom == 3)
        setup.kingdom = 4;
    if (setup.race_zh == 1 && setup.kingdom == 4)
        setup.kingdom = 5;
    if (setup.race_cr == 1 && setup.kingdom == 5)
        setup.kingdom = 0;
    uint8_t* races[k_race_count] = {
        &setup.race_ar, &setup.race_ta, &setup.race_ve, &setup.race_zh, &setup.race_cr
    };
    for (int index = 0; index < k_race_count; ++index) {
        if (setup.kingdom == index + 1 && *races[index] != 0)
            setup.kingdom += 1;
    }
}

void apply_race_letters(FrontendMissionSetup& setup, const char* text) {
    setup.race_ar = 1;
    setup.race_ta = 1;
    setup.race_ve = 1;
    setup.race_zh = 1;
    setup.race_cr = 1;
    if (text != nullptr) {
        const char* cursor = text;
        while (*cursor != '\0') {
            const char* step = cursor;
            const char mark = setup.team == 1 ? 'H' : 'T';
            if (*cursor == mark) {
                if (cursor[1] == '\0')
                    break;
                step = cursor + 1;
                switch (cursor[1]) {
                case 'A':
                    setup.race_ar = 0;
                    break;
                case 'C':
                    setup.race_cr = 0;
                    break;
                case 'T':
                    setup.race_ta = 0;
                    break;
                case 'V':
                    setup.race_ve = 0;
                    break;
                case 'Z':
                    setup.race_zh = 0;
                    break;
                default:
                    break;
                }
            }
            cursor = step + 1;
        }
    }
    skip_allowed_kingdom(setup);
}

void copy_source_name(char* destination) {
    const char* source = k_boneyards;
    for (int index = 0; index < k_source_bytes; ++index)
        destination[index] = source[index];
}

int parse_decimal(const char* text) {
    if (text == nullptr)
        return 0;
    while (*text == ' ' || *text == '\t')
        ++text;
    int sign = 1;
    if (*text == '-') {
        sign = -1;
        ++text;
    } else if (*text == '+') {
        ++text;
    }
    int value = 0;
    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (*text - '0');
        ++text;
    }
    return sign * value;
}

KingdomsWindow& picture_of(const MatchOptionHooks& hooks, oa_ref32 ref) {
    return record_of<KingdomsWindow>(hooks.store, ref);
}

void paint(const MatchOptionHooks& hooks, oa_ref32 ref, int32_t state) {
    if (ref == 0)
        return;
    need(hooks.set_state, "set state")(hooks.context, picture_of(hooks, ref), state);
}

int32_t on_or_alt(uint8_t flag) {
    return flag != 0 ? k_picture_alt : k_picture_on;
}

// A line's block holds the share count, the characters and the terminator.
void grow_line(CheatLine& line, uint32_t bytes, const KeyHooks& hooks) {
    if (line.text.capacity >= bytes && line.text.characters != 0)
        return;
    const oa_ref32 block = allocate(hooks.store, bytes + 2);
    if (block == 0)
        return;
    uint8_t* storage = bytes_of(hooks.store, block);
    storage[0] = 0;
    if (line.text.characters != 0) {
        std::memcpy(storage + 1, text_of(hooks.store, line.text.characters), line.text.length);
        release(hooks.store, text_block(line.text.characters));
    }
    storage[1 + line.text.length] = '\0';
    line.text.characters = block + 1;
    line.text.capacity = bytes;
}

void assign_seed(CheatLine& line, const KeyHooks& hooks) {
    if (line.text.characters != 0) {
        release(hooks.store, text_block(line.text.characters));
        line.text.characters = 0;
        line.text.length = 0;
        line.text.capacity = 0;
    }
    grow_line(line, static_cast<uint32_t>(k_seed_length), hooks);
    if (line.text.characters == 0)
        return;
    char* text = text_of(hooks.store, line.text.characters);
    std::memcpy(text, k_seed_text, static_cast<std::size_t>(k_seed_length) + 1);
    line.text.length = static_cast<uint32_t>(k_seed_length);
}

bool same_text(const char* text, uint32_t length, const char* literal) {
    uint32_t literal_length = 0;
    while (literal[literal_length] != '\0')
        ++literal_length;
    if (length != literal_length)
        return false;
    if (text == nullptr)
        return literal_length == 0;
    return std::memcmp(text, literal, literal_length) == 0;
}

template <typename Hooks>
LobbyBookNode& open_book(const profiles::PageCursor& account, const Hooks& hooks) {
    return record_of<LobbyBookNode>(hooks.store, account.current);
}

template <typename Hooks>
const LobbyMissionNode& mission_page(const profiles::PageCursor& book, const Hooks& hooks) {
    return record_of<LobbyMissionNode>(hooks.store, book.current);
}

template <typename Hooks>
const char* edit_text(const Hooks& hooks, const KingdomsSingleEdit& edit) {
    if (edit.text.characters == 0)
        return "";
    return text_of(hooks.store, edit.text.characters);
}

const char* line_text(const HostFormHooks& hooks, oa_ref32 ref) {
    if (ref == 0)
        return "";
    return edit_text(hooks, record_of<KingdomsSingleEdit>(hooks.store, ref));
}

void signal_child(oa_ref32 child, int32_t flag, const SevenChildHooks& hooks) {
    if (child == 0)
        not_implemented("null option child");
    need(hooks.signal, "signal child")(hooks.context, child, flag, 0);
}

} // namespace

namespace lobby {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace lobby

void ui_read_frontend_mission_keys(
    FrontendSession& session,
    objects::GatheringScreen* desk,
    FrontendMissionSetup& setup,
    const char* area,
    const char* host,
    const char* game,
    const char* map,
    int32_t failure,
    oa_ref32 bag,
    const char* blank,
    const MissionKeyHooks& hooks
) {
    if (desk == nullptr)
        return;
    desk->join_mark = 0;
    if (failure != 0) {
        show_notice(hooks, failure_text(failure, desk->house_flag), 1, 0, 0, 0);
        return;
    }
    copy_counted(session.title, area, k_title_limit);
    session.title_stop = 0;
    session.joined = 1;
    int32_t fifth = 0;
    const uint8_t fifth_found =
        need(hooks.read_number, "read number")(hooks.context, bag, "5th_race", &fifth);
    if (fifth_found != 0 && fifth != 0 &&
        need(hooks.expansion_ready, "expansion ready")(hooks.context) == 0) {
        need(hooks.disconnect, "disconnect")(hooks.context);
        need(hooks.notify_session, "notify session")(hooks.context, session.list_id, area);
        session.joined = 0;
        const oa_ref32 notice = allocate(hooks.store, static_cast<uint32_t>(k_notice_bytes));
        if (notice == 0)
            return;
        const char* text = need(hooks.lookup_line, "lookup line")(hooks.context, k_expansion_key);
        need(hooks.show_notice, "show notice")(hooks.context, notice, text, 1, 0, 0, 0);
        return;
    }
    const int32_t creator = read_key(hooks, bag, "creator", 0, false, true);
    const int32_t player_limit = read_key(hooks, bag, "playerlimit", k_default_limit, false, false);
    const int32_t lock_options = read_key(hooks, bag, "lockOptions", 0, false, false);
    const int32_t max_units = read_key(hooks, bag, "max_units", k_default_units, true, false);
    const int32_t on_death =
        read_key(hooks, bag, creator == 0 ? "on_death" : "deathopt", k_default_death, false, false);
    const int32_t sight = read_key(hooks, bag, "los", k_default_sight, true, false);
    const int32_t revealed = read_key(hooks, bag, "map_revealed", k_default_revealed, false, false);
    const int32_t cheats = read_key(hooks, bag, "cheats", k_default_cheats, false, false);
    const int32_t location = read_key(hooks, bag, "location", 0, false, false);
    const int32_t watching_default = desk->house_flag == 0 ? 1 : 0;
    const int32_t watching = read_key(hooks, bag, "watching", watching_default, false, false);
    const int32_t tournament = read_key(hooks, bag, "tournament", 0, false, false);
    const int32_t team = read_key(hooks, bag, "team", k_default_team, false, false);
    const int32_t kingdom = read_key(hooks, bag, "kingdom", k_default_kingdom, false, false);
    const int32_t game_type = read_key(hooks, bag, "game_type", 0, false, false);
    const char* mission = nullptr;
    const uint8_t mission_found =
        need(hooks.read_text, "read text")(hooks.context, bag, "mission", &mission);

    setup.lock_options = lock_options;
    setup.player_limit = player_limit;
    setup.creator = creator != 0 ? 1 : 0;
    setup.line_of_sight = sight + 1;
    setup.max_units = max_units;
    setup.map_revealed = revealed + 1;
    setup.location = location + 1;
    setup.on_death = on_death;
    setup.watching = watching + 1;
    setup.team = team;
    setup.cheats = cheats;
    setup.from_service = k_service_mark;
    setup.ready = k_service_mark;
    setup.reserved_a = 0;
    setup.reserved_b = 0;
    setup.tournament = tournament;
    setup.kingdom = kingdom;
    setup.marked = k_service_mark;
    if (game_type == k_game_kind_six)
        setup.game_kind = 1;
    else if (game_type == k_game_kind_seven)
        setup.game_kind = 2;
    else
        setup.game_kind = 0;
    if (desk->house_flag != 0)
        setup.game_kind = 1;
    setup.race_ar = 0;
    setup.race_ta = 0;
    setup.race_ve = 0;
    setup.race_zh = 0;
    setup.race_cr = 0;
    if (desk->house_flag == 0) {
        if (fifth == 0)
            setup.race_cr = 1;
    } else {
        const char* races = nullptr;
        const uint8_t races_found =
            need(hooks.read_text, "read text")(hooks.context, bag, "map_races_allowed", &races);
        if (races_found != 0)
            apply_race_letters(setup, races);
    }
    copy_source_name(setup.source_name);
    copy_limited(setup.host_text, host, k_host_limit);
    copy_limited(setup.player_name, session.player, k_player_limit);
    if (mission_found == 0 || text_empty(mission))
        copy_limited(setup.mission_name, blank, k_mission_limit);
    else
        copy_limited(setup.mission_name, mission, k_mission_limit);
    copy_limited(setup.map_text, map, k_map_limit);
    copy_limited(setup.player_name, session.player, k_player_limit);
    copy_limited(setup.game_name, game, k_host_limit);
    desk->ready = 1;
    if (session.list_open == 0) {
        desk->window.close = 1;
        const oa_ref32 menu = allocate(hooks.store, static_cast<uint32_t>(k_main_menu_bytes));
        if (menu != 0) {
            need(hooks.open_menu_file, "open menu file")(hooks.context, menu, k_menu_file, 1);
            need(hooks.choose_skirmish, "choose skirmish")(hooks.context, menu);
        }
    } else {
        need(hooks.bind_list, "bind list")(hooks.context, session.list_open, session.token);
        need(hooks.bind_leave, "bind leave")(hooks.context, session.list_id);
    }
}

SevenChildren* ui_create_seven_children(SevenChildren& parent, const SevenChildHooks& hooks) {
    for (int index = 0; index < k_child_count; ++index) {
        const oa_ref32 child = allocate(hooks.store, static_cast<uint32_t>(k_child_bytes[index]));
        if (child != 0) {
            const uint32_t table = need(hooks.method_table, "method table")(hooks.context, index);
            std::memcpy(bytes_of(hooks.store, child), &table, sizeof table);
        }
        parent.child[index] = child;
    }
    ui_signal_seven_children(parent, hooks);
    return &parent;
}

void ui_free_seven_children(SevenChildren& parent, const SevenChildHooks& hooks) {
    ui_clear_seven_children(parent, hooks);
    for (int index = 0; index < k_child_count; ++index)
        release(hooks.store, parent.child[index]);
}

void ui_signal_seven_children(SevenChildren& parent, const SevenChildHooks& hooks) {
    for (int index = 0; index < k_child_count; ++index)
        signal_child(parent.child[index], k_signal_on, hooks);
}

void ui_clear_seven_children(SevenChildren& parent, const SevenChildHooks& hooks) {
    for (int index = 0; index < k_child_count; ++index)
        signal_child(parent.child[index], k_signal_off, hooks);
}

void enter_game_password_handle_password(
    PasswordDialog& dialog, const messages::ControlClick& event, const PasswordHooks& hooks
) {
    const KingdomsWindow& hit = record_of<KingdomsWindow>(hooks.store, event.source);
    if (need(hooks.named, "named")(hooks.context, hit, "Cancel") != 0) {
        dialog.window.close = 1;
        return;
    }
    if (need(hooks.named, "named")(hooks.context, hit, "Ok") == 0)
        return;
    char typed[k_password_limit];
    typed[0] = '\0';
    if (dialog.edit != 0) {
        const KingdomsStringObject& line =
            record_of<KingdomsSingleEdit>(hooks.store, dialog.edit).text;
        if (line.characters != 0 && line.length != 0) {
            // A share count below 0xfe is shared: the copy adds a holder and
            // drops it again, leaving the count as it was. A higher count is
            // copied into a block of its own, released after the read.
            const uint8_t share = bytes_of(hooks.store, text_block(line.characters))[0];
            if (share < k_share_limit) {
                copy_limited(typed, text_of(hooks.store, line.characters), k_password_limit);
            } else {
                const uint32_t room = (line.length | k_text_minimum) + 2;
                const oa_ref32 copy = allocate(hooks.store, room);
                if (copy == 0)
                    not_implemented("password text copy");
                uint8_t* bytes = bytes_of(hooks.store, copy);
                bytes[0] = 0;
                std::memcpy(bytes + 1, text_of(hooks.store, line.characters), line.length);
                bytes[1 + line.length] = '\0';
                copy_limited(typed, reinterpret_cast<char*>(bytes + 1), k_password_limit);
                release_characters(hooks.store, copy + 1);
            }
        }
    }
    const uint32_t code = need(hooks.password_code, "password code")(hooks.context, typed);
    const auto hashed = static_cast<int32_t>(static_cast<int16_t>(static_cast<uint16_t>(code)));
    // A stored code of 0x8000 or more is always refused.
    if (static_cast<uint32_t>(hashed) != static_cast<uint32_t>(dialog.stored_code)) {
        show_message(hooks, k_password_key);
        return;
    }
    KingdomsWindow* select =
        need(hooks.find_dialog, "find dialog")(hooks.context, "SelectGame", "Dialog");
    if (select != nullptr)
        need(hooks.join_game, "join game")(hooks.context, select);
    dialog.window.close = 1;
}

SelectGame* ui_fill_boneyards_play_dialog(
    SelectGame& screen,
    int32_t from_service,
    int32_t creator,
    const char* game_name,
    const char* blank,
    uint8_t directplay_warn,
    const PlayDialogHooks& hooks
) {
    need(hooks.open_file, "open file")(hooks.context, k_select_file, 0, 1, 1);
    screen.extra = 0;
    need(hooks.prepare, "prepare")(hooks.context, k_prepare_kind);
    screen.name_edit = need(hooks.find_widget, "find widget")(hooks.context, "Name", "SingleEdit");
    screen.game_list = need(hooks.find_widget, "find widget")(hooks.context, "GameList", "ListBox");
    const oa_ref32 box_ref =
        need(hooks.find_widget, "find widget")(hooks.context, "GameInfoTemplate", "GroupBox");
    KingdomsWindow* box = nullptr;
    if (box_ref != 0)
        box = &record_of<KingdomsWindow>(hooks.store, box_ref);
    need(hooks.read_template, "read template")(hooks.context, &screen, box);
    if (box != nullptr)
        box->close = 1;
    need(hooks.lay_out, "lay out")(hooks.context, box);
    need(hooks.mark_list, "mark list")(hooks.context, &screen, 1);
    need(hooks.tint_back, "tint back")(
        hooks.context, k_tint_red, k_tint_green, k_tint_blue, k_tint_alpha
    );
    need(hooks.tint_front, "tint front")(
        hooks.context, k_tint_red, k_tint_green, k_tint_blue, k_tint_alpha
    );
    if (from_service == k_service_mark) {
        need(hooks.apply_name, "apply name")(hooks.context, &screen, game_name);
        need(hooks.mark_list, "mark list")(hooks.context, &screen, 0);
        if (creator != 0) {
            need(hooks.arm_host, "arm host")(hooks.context);
            need(hooks.bind_host, "bind host")(hooks.context);
            need(hooks.publish_game, "publish game")(hooks.context, game_name);
            const oa_ref32 form = allocate(hooks.store, sizeof(HostForm));
            if (form != 0)
                need(hooks.open_host_form, "open host form")(hooks.context, form);
        } else {
            need(hooks.refresh_games, "refresh games")(hooks.context, &screen);
        }
    } else {
        need(hooks.apply_name, "apply name")(hooks.context, &screen, blank);
        need(hooks.refresh_games, "refresh games")(hooks.context, &screen);
    }
    if (directplay_warn != 0)
        show_play_notice(hooks, k_directplay);
    else if (need(hooks.directplay_current, "directplay current")(hooks.context) != 0)
        show_play_notice(hooks, k_directplay);
    char highlight[k_highlight_bytes];
    copy_limited(highlight, k_highlight_zero, k_highlight_bytes);
    need(hooks.read_highlight, "read highlight")(
        hooks.context, k_highlight_name, highlight, k_highlight_bytes
    );
    if (parse_decimal(highlight) == 0) {
        highlight[0] = '1';
        highlight[1] = '\0';
        need(hooks.write_highlight, "write highlight")(
            hooks.context, k_highlight_path, k_highlight_name, highlight
        );
        const oa_ref32 promo = allocate(hooks.store, static_cast<uint32_t>(k_promo_bytes));
        if (promo != 0) {
            need(hooks.show_promo, "show promo")(
                hooks.context, promo, k_promo, k_promo_x, k_promo_y, k_promo_z, 1, 0
            );
        }
    }
    return &screen;
}

void select_game_destroy(SelectGame& screen, const ScreenHooks& hooks) {
    if (screen.extra != 0)
        need(hooks.release_extra, "release extra")(hooks.context, screen.extra);
    need(hooks.close_dialog, "close dialog")(hooks.context, screen.window);
}

void ui_open_select_game(int32_t which, const ScreenHooks& hooks) {
    KingdomsWindow* dialog =
        need(hooks.find_dialog, "find dialog")(hooks.context, "SelectGame", "Dialog");
    if (which != k_follow_page)
        return;
    if (dialog != nullptr)
        dialog->close = 1;
    const oa_ref32 follow = allocate(hooks.store, static_cast<uint32_t>(k_follow_bytes));
    if (follow != 0)
        need(hooks.open_follow, "open follow")(hooks.context, follow, 0);
}

void host_game_handle_host_form(
    HostForm& form, const messages::ControlClick& event, const HostFormHooks& hooks
) {
    const KingdomsWindow& hit = record_of<KingdomsWindow>(hooks.store, event.source);
    if (need(hooks.named, "named")(hooks.context, hit, "Ok") == 0) {
        if (need(hooks.named, "named")(hooks.context, hit, "Cancel") != 0)
            form.window.close = 1;
        return;
    }
    const bool player_empty = text_empty(line_text(hooks, form.player_name));
    if (player_empty) {
        KingdomsWindow* player =
            need(hooks.find_widget, "find widget")(hooks.context, "PlayerName", nullptr);
        need(hooks.focus_widget, "focus widget")(hooks.context, player);
        show_message(hooks, k_need_name);
        return;
    }
    const bool game_empty = text_empty(line_text(hooks, form.game_name));
    if (game_empty) {
        KingdomsWindow* game =
            need(hooks.find_widget, "find widget")(hooks.context, "GameName", nullptr);
        need(hooks.focus_widget, "focus widget")(hooks.context, game);
        show_message(hooks, k_need_game);
        return;
    }
    ui_open_battle_menu(form, hooks);
    need(hooks.close_select, "close select")(hooks.context, 0);
    KingdomsWindow* select =
        need(hooks.find_dialog, "find dialog")(hooks.context, "SelectGame", "Dialog");
    if (select != nullptr)
        select->close = 1;
    need(hooks.leave_lobby, "leave lobby")(hooks.context);
}

void ui_open_battle_menu(HostForm& form, const HostFormHooks& hooks) {
    const uint8_t ready = need(hooks.expansion_ready, "expansion ready")(hooks.context);
    int32_t crusade = 0;
    if (ready != 0 && form.side != 0 &&
        record_of<KingdomsWindow>(hooks.store, form.side).state_index == k_crusade_state)
        crusade = 1;
    const char* third = line_text(hooks, form.third_line);
    const char* game = line_text(hooks, form.game_name);
    const char* player = line_text(hooks, form.player_name);
    need(hooks.register_player, "register player")(hooks.context, player, game, third, crusade);
    const oa_ref32 room = allocate(hooks.store, static_cast<uint32_t>(k_room_bytes));
    if (room == 0) {
        form.window.close = 1;
        return;
    }
    need(hooks.open_room, "open room")(hooks.context, room, 1, 0);
    form.window.close = 1;
}

void open_game_list(const BattleLeaveHooks& hooks) {
    const oa_ref32 play = allocate(hooks.play.store, sizeof(SelectGame));
    if (play != 0) {
        SelectGame& screen = record_of<SelectGame>(hooks.play.store, play);
        screen = SelectGame{};
        ui_fill_boneyards_play_dialog(
            screen,
            hooks.from_service,
            hooks.creator,
            hooks.game_name,
            hooks.blank,
            hooks.directplay_warn,
            hooks.play
        );
    }
}

void ui_destroy_battle_menu(
    FrontendSession& session, int32_t /*unused*/, const BattleLeaveHooks& hooks
) {
    need(hooks.lock_screen, "lock screen")(hooks.context);
    need(hooks.hide_layer, "hide layer")(hooks.context);
    KingdomsWindow* panel =
        need(hooks.find_dialog, "find dialog")(hooks.context, "BattleMenu", "Panel");
    if (panel != nullptr) {
        need(hooks.release_widget, "release widget")(hooks.context, panel);
        need(hooks.destroy_widget, "destroy widget")(hooks.context, panel, 1);
    }
    if (session.mode == k_joined_mode) {
        need(hooks.disconnect, "disconnect")(hooks.context);
        char title[k_title_copy];
        std::memcpy(title, session.title, static_cast<std::size_t>(k_title_copy));
        need(hooks.notify_session, "notify session")(hooks.context, session.list_id, title);
        session.joined = 0;
        const oa_ref32 mode = allocate(hooks.play.store, static_cast<uint32_t>(k_mode_bytes));
        if (mode != 0) {
            need(hooks.open_mode, "open mode")(hooks.context, mode, session.carried_flag, 1);
            need(hooks.lock_screen, "lock screen")(hooks.context);
            need(hooks.unlock_screen, "unlock screen")(hooks.context);
            return;
        }
    } else {
        open_game_list(hooks);
    }
    need(hooks.lock_screen, "lock screen")(hooks.context);
    need(hooks.unlock_screen, "unlock screen")(hooks.context);
}

void battle_menu_destroy(
    BattleMenuScreen& screen,
    FrontendSession& session,
    uint8_t& menu_mark,
    const BattleDestroyHooks& hooks
) {
    menu_mark = 0;
    if (screen.list_live != 0 && screen.list_quiet == 0 && session.list_open != 0)
        need(hooks.bind_list, "bind list")(hooks.context, session.list_open, session.token);
    if (screen.mode != k_joined_mode) {
        const char* section = screen.mode == k_skirmish_mode ? k_skirmish_options : k_net_options;
        need(hooks.write_options, "write options")(hooks.context, 0, section);
    }
    if (screen.block != 0) {
        need(hooks.release_block, "release block")(hooks.context, screen.block);
        release(hooks.store, screen.block);
    }
    need(hooks.release_menu, "release menu")(hooks.context);
    screen.pictures = release_pointer_list(screen.pictures, hooks);
    screen.sounds = release_pointer_list(screen.sounds, hooks);
    release_line(screen.subtitle, hooks.store);
    release_line(screen.title, hooks.store);
    need(hooks.release_panel, "release panel")(hooks.context, &screen);
}

void choose_map_menu_destroy(profiles::MapChooser& menu, const ScreenHooks& hooks) {
    release(hooks.store, menu.selected);
    menu.selected = 0;
    release(hooks.store, menu.original);
    menu.original = 0;
    menu.names = release_pointer_list(menu.names, hooks);
    menu.files = release_pointer_list(menu.files, hooks);
    need(hooks.close_dialog, "close dialog")(hooks.context, menu.dialog);
}

void choose_map_menu_handle_map_choice(
    profiles::MapChooser& menu, const messages::ControlClick& event, const MapChoiceHooks& hooks
) {
    const KingdomsWindow& hit = record_of<KingdomsWindow>(hooks.store, event.source);
    if (need(hooks.named, "named")(hooks.context, hit, "OK") != 0) {
        if (menu.view_only == 0) {
            need(hooks.take_map, "take map")(hooks.context, menu.selected);
            need(hooks.confirm_map, "confirm map")(hooks.context);
        }
    } else if (need(hooks.named, "named")(hooks.context, hit, "Cancel") != 0) {
        need(hooks.take_map, "take map")(hooks.context, menu.original);
        menu.dialog.close = 1;
        return;
    } else if (need(hooks.named, "named")(hooks.context, hit, "MapList") != 0) {
        need(hooks.refresh_maps, "refresh maps")(hooks.context, &menu);
        if (event.kind != static_cast<uint32_t>(k_double_click))
            return;
        need(hooks.take_map, "take map")(hooks.context, menu.selected);
        need(hooks.confirm_map, "confirm map")(hooks.context);
    } else {
        return;
    }
    menu.dialog.close = 1;
}

void ui_apply_match_option_widgets(
    MatchOptionRow& row,
    int32_t /*ignored*/,
    uint8_t force,
    const oa::kingdoms::KingdomsMatchSettings& settings,
    const oa::kingdoms::KingdomsPlayerInfo& info,
    const int32_t* mission_mark,
    int32_t locked,
    const MatchOptionHooks& hooks
) {
    if (row.live == 0 && force == 0 && locked == 0)
        return;
    if (row.picture[0] != 0 && picture_of(hooks, row.picture[0]).state_index != 0)
        paint(hooks, row.picture[0], settings.monarch_death != 0 ? k_picture_on : k_picture_alt);
    paint(hooks, row.picture[1], on_or_alt(settings.random_start_locations));
    paint(hooks, row.picture[2], settings.mapping_on != 0 ? k_picture_on : k_picture_alt);
    paint(hooks, row.picture[3], on_or_alt(settings.los_on));
    if (row.picture[4] != 0) {
        const uint8_t cheat =
            need(hooks.cheat_picture, "cheat picture")(hooks.context, &settings, mission_mark);
        paint(hooks, row.picture[4], on_or_alt(cheat));
    }
    paint(hooks, row.picture[5], on_or_alt(settings.option_low));
    const uint8_t host =
        (info.flags_hi & OA_KINGDOMS_INFO_HI_HOST) != 0 ? static_cast<uint8_t>(1) : 0;
    paint(hooks, row.picture[6], on_or_alt(host));
    if (row.picture[7] == 0) {
        if (row.held != 0)
            paint(hooks, row.picture[10], k_picture_hidden);
    } else if (settings.disable_map_script == 0) {
        paint(hooks, row.picture[7], k_picture_alt);
        paint(hooks, row.picture[0], k_picture_off);
        paint(hooks, row.picture[1], k_picture_off);
        paint(hooks, row.picture[2], k_picture_off);
        paint(hooks, row.picture[3], k_picture_off);
        paint(hooks, row.picture[10], k_picture_hidden);
    } else {
        paint(hooks, row.picture[7], k_picture_on);
        paint(hooks, row.picture[10], k_picture_hidden);
    }
    paint(hooks, row.picture[8], on_or_alt(settings.option_high));
    paint(hooks, row.picture[9], on_or_alt(settings.crusades_balance));
    if (row.picture[10] != 0) {
        const int32_t base = settings.option_high != 0 ? k_slider_base : 0;
        const int32_t cap =
            hooks.unit_ceiling > 0 ? room_unit_ceiling(hooks.unit_ceiling) : base + k_slider_span;
        const int32_t limit = std::min(settings.unit_modulus, cap);
        KingdomsWindow& slider = picture_of(hooks, row.picture[10]);
        need(hooks.set_range, "set range")(hooks.context, slider, cap - k_slider_inset);
        need(hooks.set_position, "set position")(hooks.context, slider, limit - k_slider_inset);
    }
    if (row.picture[11] != 0) {
        char caption[32];
        std::snprintf(caption, sizeof caption, "%d", settings.unit_modulus);
        need(hooks.set_caption, "set caption")(
            hooks.context, picture_of(hooks, row.picture[11]), caption, 0
        );
    }
}

uint8_t
main_menu_on_key(MenuScreen& menu, const messages::ControlClick& event, const KeyHooks& hooks) {
    return need(hooks.enter_or_escape, "enter or escape")(hooks.context, menu.window, &event);
}

void select_player_destroy(PlayerScreen& screen, const ScreenHooks& hooks) {
    KingdomsWindow* label =
        need(hooks.find_label, "find label")(hooks.context, k_player_label, nullptr);
    if (label != nullptr)
        need(hooks.focus_widget, "focus widget")(hooks.context, label);
    need(hooks.close_dialog, "close dialog")(hooks.context, screen.window);
}

void select_player_and_campaign_destroy(PlayerScreen& screen, const ScreenHooks& hooks) {
    KingdomsWindow* label =
        need(hooks.find_label, "find label")(hooks.context, k_player_label, nullptr);
    if (label != nullptr)
        need(hooks.focus_widget, "focus widget")(hooks.context, label);
    need(hooks.close_dialog, "close dialog")(hooks.context, screen.window);
}

void select_player_and_campaign_edit_player(PlayerScreen& screen, const PlayerEditHooks& hooks) {
    KingdomsWindow* edit =
        need(hooks.find_widget, "find widget")(hooks.context, &screen, "PlayerEditName", nullptr);
    edit = need(hooks.as_kind, "as kind")(hooks.context, edit, "SingleEdit");
    KingdomsWindow* button =
        need(hooks.find_widget, "find widget")(hooks.context, &screen, "OK", nullptr);
    button = need(hooks.as_kind, "as kind")(hooks.context, button, "Button");
    KingdomsWindow* list =
        need(hooks.find_widget, "find widget")(hooks.context, &screen, "PlayerList", nullptr);
    list = need(hooks.as_kind, "as kind")(hooks.context, list, "ListBox");
    if (edit == nullptr || button == nullptr || list == nullptr)
        return;
    // The edit and the list start with the window, so this pointer is that record.
    const auto* line = reinterpret_cast<const KingdomsSingleEdit*>(edit);
    const auto* rows = reinterpret_cast<const KingdomsListBox*>(list);
    const char first = edit_text(hooks, *line)[0];
    if (first == '\0' && rows->item_count == 0) {
        need(hooks.set_state, "set state")(hooks.context, *button, k_picture_off);
        return;
    }
    if (button->state_index == 0)
        need(hooks.set_state, "set state")(hooks.context, *button, k_picture_hidden);
}

void bod_main_destroy(BookScreen& screen, const ScreenHooks& hooks) {
    release_line(screen.subtitle, hooks.store);
    release_line(screen.title, hooks.store);
    need(hooks.release_panel, "release panel")(hooks.context, screen.window);
}

int32_t bod_main_refresh_page(
    BookScreen& screen,
    const profiles::PageCursor& account,
    const char* profile_name,
    int32_t profile_ready,
    const char* blank,
    const PageHooks& hooks
) {
    if (profile_name == nullptr)
        profile_name = "";
    if (blank == nullptr)
        blank = "";
    if (screen.pending != 0) {
        screen.pending = 0;
        if (screen.mode == 1 && profile_ready != 0) {
            if (need(hooks.several_books, "several books")(hooks.context) == 0) {
                need(hooks.apply_page, "apply page")(hooks.context, profile_name, nullptr);
            } else {
                const profiles::PageCursor& book = open_book(account, hooks).node.book;
                const char* title = "";
                if (book.name.characters != 0)
                    title = text_of(hooks.store, book.name.characters);
                const char* looked = need(hooks.lookup_line, "lookup line")(hooks.context, title);
                need(hooks.apply_page, "apply page")(hooks.context, profile_name, looked);
            }
        }
        if (screen.mode == 0 || profile_ready == 0) {
            if (need(hooks.several_books, "several books")(hooks.context) == 0) {
                const oa_ref32 player =
                    allocate(hooks.store, static_cast<uint32_t>(k_player_bytes));
                if (player != 0)
                    need(hooks.open_player, "open player")(hooks.context, player);
            } else {
                need(hooks.open_section, "open section")(hooks.context, 1, k_game_options);
                char user[k_favorite_bytes];
                char campaign[k_favorite_bytes];
                copy_limited(user, blank, k_favorite_bytes);
                copy_limited(campaign, blank, k_favorite_bytes);
                need(hooks.read_favorite, "read favorite")(
                    hooks.context, k_favorite_user, user, k_favorite_bytes, blank
                );
                need(hooks.read_favorite, "read favorite")(
                    hooks.context, k_favorite_campaign, campaign, k_favorite_bytes, blank
                );
                const oa_ref32 chooser =
                    allocate(hooks.store, static_cast<uint32_t>(k_player_campaign_bytes));
                if (chooser != 0) {
                    need(hooks.open_player_campaign, "open player campaign")(
                        hooks.context,
                        chooser,
                        user[0] != '\0' ? user : nullptr,
                        campaign[0] != '\0' ? campaign : nullptr
                    );
                }
                need(hooks.close_section, "close section")(hooks.context);
            }
        }
    }
    if (profile_ready == 0)
        return 0;
    KingdomsWindow* previous =
        need(hooks.find_widget, "find widget")(hooks.context, &screen, "PreviousPage", nullptr);
    if (previous != nullptr) {
        const profiles::PageCursor& book = open_book(account, hooks).node.book;
        const oa_ref32 first =
            record_of<profiles::MissionNode>(hooks.store, book.sentinel).links.next;
        if (previous->state_index != 0) {
            if (book.current == first)
                need(hooks.set_state, "set state")(hooks.context, *previous, k_picture_off);
        } else if (book.current != first) {
            need(hooks.set_state, "set state")(hooks.context, *previous, k_picture_hidden);
        }
    }
    KingdomsWindow* next =
        need(hooks.find_widget, "find widget")(hooks.context, &screen, "NextPage", nullptr);
    if (next == nullptr)
        return 0;
    const LobbyBookNode& open = open_book(account, hooks);
    const profiles::PageCursor& book = open.node.book;
    const LobbyMissionNode& mission = mission_page(book, hooks);
    const int32_t index = mission.mission_index;
    oa_ref32 node = book.current;
    if (node != book.sentinel)
        node = mission.node.links.next;
    if (next->state_index != 0) {
        if (node == book.sentinel || index >= open.mission_total)
            return need(hooks.set_state, "set state")(hooks.context, *next, k_picture_off);
        return 0;
    }
    if (node != book.sentinel && index < open.mission_total)
        return need(hooks.set_state, "set state")(hooks.context, *next, k_picture_hidden);
    return 0;
}

uint8_t bod_main_on_key(
    BookScreen& screen,
    const messages::ControlClick& event,
    CheatLine& line,
    const profiles::PageCursor& account,
    const KeyHooks& hooks
) {
    if (need(hooks.enter_or_escape, "enter or escape")(hooks.context, screen.window, &event) != 0)
        return 1;
    if ((line.primed & static_cast<uint8_t>(k_cheat_primed)) == 0) {
        line.primed = static_cast<uint8_t>(line.primed | static_cast<uint8_t>(k_cheat_primed));
        assign_seed(line, hooks);
        need(hooks.on_exit, "on exit")(hooks.context);
    }
    if (k_text_npos - line.text.length < k_text_room)
        need(hooks.text_too_long, "text too long")(hooks.context);
    const auto byte = static_cast<uint8_t>(event.source);
    if (line.text.length < 4096) {
        grow_line(line, line.text.length + 1, hooks);
        if (line.text.characters != 0 && line.text.capacity >= line.text.length + 1) {
            char* text = text_of(hooks.store, line.text.characters);
            text[line.text.length] = static_cast<char>(byte);
            line.text.length += 1;
            text[line.text.length] = '\0';
        }
    }
    const char* text = nullptr;
    if (line.text.characters != 0)
        text = text_of(hooks.store, line.text.characters);
    if (same_text(text, line.text.length, k_cheat_text)) {
        LobbyBookNode& open = open_book(account, hooks);
        open.mission_total = static_cast<int32_t>(open.node.book.count);
    }
    return 1;
}

} // namespace oa::kingdoms::ui::frontend
