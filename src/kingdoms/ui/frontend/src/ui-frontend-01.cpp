// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message boxes, the main menu, the game list, and the matchmaking wait.

#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/kingdoms/ui/frontend/version.hpp"

#include "oa/base/text.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <istream>
#include <new>
#include <string>
#include <utility>

namespace oa::kingdoms::ui::frontend {
namespace messages {
namespace {

/// Reports the first missing service when a screen needs it.
template <class F>
F required(F fn, const char* name) {
    if (!fn)
        not_implemented(name);
    return fn;
}

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

void ui_wrap_message_lines(char* text) {
    constexpr std::size_t line_limit = 50;
    constexpr std::size_t last_column = 49;
    while (std::strlen(text) > line_limit) {
        char* cut = text + last_column;
        while (*cut != ' ' && cut != text) {
            --cut;
        }
        if (cut == text) {
            cut = text + last_column;
        }
        *cut = '\n';
        text = cut + 1;
    }
}

void ui_expand_message_breaks(char* text) {
    oa::base::text::convert_escaped_newlines(text);
}

void ui_open_message_box(
    MessageDialog& box,
    const KingdomsGame& game,
    const char* message,
    uint8_t buttons,
    oa_ref32 accepted,
    oa_ref32 declined,
    const MessageBoxHooks& hooks
) {
    constexpr uint8_t ok = 1;
    constexpr uint8_t ok_cancel = 2;
    constexpr uint8_t yes_no = 4;
    constexpr int32_t message_flags = 0x10;
    constexpr int32_t play_phase = 3;
    void* context = hooks.context;
    box.accepted = accepted;
    box.declined = declined;
    if (accepted != 0) {
        required(hooks.answer, "message answer")(context, accepted) = 0;
    }
    if (box.declined != 0) {
        required(hooks.answer, "message answer")(context, box.declined) = 0;
    }

    MessageBoxFile file{};
    required(hooks.begin_file, "begin screen file")(context, file);
    const char* name = "";
    if ((buttons & ok) != 0) {
        name = "Ok.gui";
    }
    if ((buttons & ok_cancel) != 0) {
        name = "OkCancel.gui";
    }
    if ((buttons & yes_no) != 0) {
        name = "YesNo.gui";
    }
    std::istream* input = required(hooks.read_file, "read screen file")(context, file, name);
    KingdomsDialog& window = box.window;
    if (file.bytes == 0) {
        if (box.accepted != 0) {
            required(hooks.answer, "message answer")(context, box.accepted) = 1;
        }
        window.close = 1;
        required(hooks.close_file, "close screen file")(context, file);
        return;
    }
    int32_t kind{};
    *input >> kind;
    required(hooks.load_dialog, "load dialog")(context, window, *input);
    auto find = required(hooks.find, "find child");
    if (KingdomsStatic* help = find(context, window, "HelpText", "Static")) {
        std::unique_ptr<KingdomsStatic> line(new (std::nothrow) KingdomsStatic{});
        if (line) {
            required(hooks.replace_help, "replace help line")(context, std::move(line), *help);
        }
    }
    required(hooks.set_help, "set dialog help")(context, window, nullptr);
    KingdomsStatic* label = find(context, window, "Message", "Static");
    {
        std::string caption(required(hooks.lookup, "lookup message")(context, message));
        ui_expand_message_breaks(caption.data());
        required(hooks.set_text, "set message text")(
            context, *label, caption.c_str(), message_flags
        );
    }
    required(hooks.set_name, "set dialog name")(context, window, "BYMessageBox");
    required(hooks.set_parent, "set dialog parent")(context, window, nullptr);
    window.enabled = 1;
    if (game.match_phase == play_phase) {
        required(hooks.center_inset, "center in play area")(context, window, 1);
    } else {
        required(hooks.center, "center on screen")(context, window, 1);
    }
    required(hooks.close_file, "close screen file")(context, file);
}

namespace {

/// Resolves the child of an open search that receives a click or caption.
KingdomsWindow& wait_control(const MatchmakingHooks& hooks, oa_ref32 ref) {
    return required(hooks.control, "resolve search control")(hooks.context, ref);
}

/// Loads the main menu for a return from another screen.
void reopen_main_menu(FrontendBootState& state, const FrontendBootHooks& hooks) {
    state.main_menu.reset(new (std::nothrow) MainMenu);
    if (state.main_menu) {
        required(hooks.construct_menu, "construct the menu")(
            hooks.context, state.main_menu.get(), "MainMenu1.gui", 1
        );
        state.main_menu->methods = &main_menu_methods();
        required(hooks.choose_skirmish, "choose the skirmish")(
            hooks.context, state.main_menu.get()
        );
    }
}

} // namespace

BYQuickPlay& ui_open_ok_cancel(BYQuickPlay& dialog, Matchmaking& search, oa_ref32 owner) {
    constexpr int32_t ticks_per_dot = 50;
    constexpr int32_t message_right = 110;
    constexpr int32_t message_down = 10;
    const auto& hooks = search.hooks;
    required(hooks.open, "open search dialog")(hooks.context, dialog, "Okcancel.gui", 1, 1, 1);
    dialog.window.calls = search.methods;
    search.active = &dialog;
    dialog.owner = owner;
    dialog.average_minutes = 0;
    dialog.counter = 0;
    dialog.stride = ticks_per_dot;

    const auto find = required(hooks.find, "find search control");
    dialog.message = find(hooks.context, dialog, "Message", "Static");
    auto& message = wait_control(hooks, dialog.message);
    message.left += message_right;
    message.top += message_down;
    ui_show_matchmaking_wait(dialog, search);
    dialog.cancel = find(hooks.context, dialog, "Cancel", "Button");
    dialog.ok = find(hooks.context, dialog, "Ok", "Button");
    wait_control(hooks, dialog.ok).enabled = 0;
    return dialog;
}

void BYQuickPlay::destroy(Matchmaking& search) {
    window.calls = search.methods;
    search.active = nullptr;
    required(search.hooks.release, "release search dialog")(search.hooks.context, *this);
}

void ui_advance_matchmaking_wait(BYQuickPlay& dialog, const Matchmaking& search) {
    constexpr int32_t dot_phases = 3;
    const auto& hooks = search.hooks;
    if (required(hooks.shown, "search dialog visibility")(hooks.context, dialog.window) != 0) {
        ++dialog.counter;
        if (dialog.counter >= dialog.stride * dot_phases)
            dialog.counter = 0;
        if (dialog.counter % dialog.stride == 0)
            ui_show_matchmaking_wait(dialog, search);
    }
}

void ui_handle_matchmaking_click(
    BYQuickPlay& dialog, const Matchmaking& search, const ControlClick& click
) {
    if (click.source == dialog.cancel && wait_control(search.hooks, dialog.cancel).state_index != 0)
        dialog.window.close = 1;
}

void ui_show_matchmaking_wait(const BYQuickPlay& dialog, const Matchmaking& search) {
    const int32_t phase = dialog.counter / dialog.stride;
    std::string line = "Searching for game";
    line += phase == 0 ? "." : phase == 1 ? ".." : "...";
    line += "\n\nAverage wait: ";
    if (dialog.average_minutes < 1)
        line += "Unknown";
    else
        line += std::to_string(dialog.average_minutes) + " minutes.";

    auto& message = wait_control(search.hooks, search.active->message);
    constexpr int32_t left_wrapped = 0x11;
    required(search.hooks.set_caption, "set search caption")(
        search.hooks.context, message, line.c_str(), left_wrapped
    );
}

void ui_show_main_menu(
    OnlineMenu* current, int32_t result, FrontendBootState& state, const FrontendBootHooks& hooks
) {
    if (current && result == 0 && current->return_to_menu != 0) {
        current->window.close = 1;
        reopen_main_menu(state, hooks);
    }
}

namespace {

/// Makes one settings block and stores its operation table. A failed
/// allocation ends the program, naming the group.
template <class Group>
oa_ref32 copy_settings_group(oa_ref32 operations, const OptionStore& store, const char* name) {
    const oa_ref32 block =
        required(store.allocate, "allocate settings")(store.context, sizeof(Group));
    if (block == 0)
        not_implemented(name);
    uint8_t* target = required(store.bytes, "settings bytes")(store.context, block);
    std::memcpy(target, &operations, sizeof operations);
    return block;
}

/// Copies every byte of a group after its operation table.
template <class Group>
void copy_settings_bytes(oa_ref32 target, oa_ref32 original, const OptionStore& store) {
    const auto bytes = required(store.bytes, "settings bytes");
    constexpr std::size_t table = sizeof(oa_ref32);
    std::memcpy(
        bytes(store.context, target) + table,
        bytes(store.context, original) + table,
        sizeof(Group) - table
    );
}

} // namespace

SavedOptionBlocks& ui_copy_saved_options(
    SavedOptionBlocks& destination,
    const SavedOptionBlocks& source,
    const OptionTables& tables,
    const OptionStore& store
) {
    if (&destination == &source)
        return destination;

    const auto release = required(store.release, "release settings");
    release(store.context, destination.console);
    release(store.context, destination.extra_game);
    release(store.context, destination.match);
    release(store.context, destination.interface_options);
    release(store.context, destination.music);
    release(store.context, destination.sound);
    release(store.context, destination.visual);

    destination.console =
        copy_settings_group<ConsoleSettings>(tables.console, store, "console settings");
    destination.extra_game =
        copy_settings_group<ExtraGameSettings>(tables.extra_game, store, "extra game settings");
    destination.match =
        copy_settings_group<KingdomsMatchSettings>(tables.match, store, "match settings");
    destination.interface_options = copy_settings_group<InterfaceSettings>(
        tables.interface_options, store, "interface settings"
    );
    destination.music = copy_settings_group<MusicSettings>(tables.music, store, "music settings");
    destination.sound = copy_settings_group<SoundSettings>(tables.sound, store, "sound settings");
    destination.visual =
        copy_settings_group<VisualSettings>(tables.visual, store, "visual settings");

    copy_settings_bytes<ConsoleSettings>(destination.console, source.console, store);
    copy_settings_bytes<ExtraGameSettings>(destination.extra_game, source.extra_game, store);
    copy_settings_bytes<KingdomsMatchSettings>(destination.match, source.match, store);
    copy_settings_bytes<InterfaceSettings>(
        destination.interface_options, source.interface_options, store
    );
    copy_settings_bytes<MusicSettings>(destination.music, source.music, store);
    copy_settings_bytes<SoundSettings>(destination.sound, source.sound, store);
    copy_settings_bytes<VisualSettings>(destination.visual, source.visual, store);
    return destination;
}

void ui_read_player_options(
    platform::Options& options,
    const PlayerNameHooks& edit_name,
    std::string_view override_name,
    uint8_t read
) {
    constexpr const auto& player_name = *std::ranges::find(
        platform::text_rules, std::string_view{"PlayerName"}, &platform::TextOptionSpec::name
    );
    constexpr auto name_limit = player_name.capacity - 1;
    if (read == 0) {
        const std::string_view text =
            required(edit_name.text, "single_edit_text")(edit_name.context);
        options.set_text(
            player_name.section, player_name.name, std::string(text.substr(0, name_limit))
        );
        return;
    }
    std::string name = platform::text_value(options, player_name, "");
    if (!override_name.empty() && override_name.front() != '\0')
        name = override_name.substr(0, name_limit);
    required(edit_name.set_text, "single_edit_set_text")(edit_name.context, name.c_str());
}

namespace {

// The byte after the unit modulus in the player information: the player
// count in its low four bits, an online session and a game in progress.
constexpr uint8_t player_count_mask = 0x0f;
constexpr uint8_t online_session = 0x10;
constexpr uint8_t game_in_progress = 0x80;
// Bits of flags_hi the core has not named: a password asked, Creon allowed.
// Bit 0 (the core's OA_KINGDOMS_INFO_HI_OPEN) is set for a watcher here, and
// bit 1 (OA_KINGDOMS_INFO_HI_HOST) shows the game as closed.
constexpr uint8_t info_hi_password = 0x04;
constexpr uint8_t info_hi_creon = 0x08;
constexpr int32_t label_style = 1;
constexpr int32_t notice_ok = 1;
constexpr int32_t notice_question = 4;

/// Returns the byte after the unit modulus: player count and session bits.
uint8_t published_players(const KingdomsPlayerInfo& info) {
    return info.session_flags;
}

/// Returns the password word that follows the version text.
uint16_t published_password(const KingdomsPlayerInfo& info) {
    uint16_t word{};
    std::memcpy(&word, info.block_after_stored_text, sizeof word);
    return word;
}

/// Returns the version text, which runs on to its terminator.
const char* published_text(const KingdomsPlayerInfo& info) {
    return reinterpret_cast<const char*>(&info) + offsetof(KingdomsPlayerInfo, stored_text);
}

/// Resolves a named control relative to its owning panel.
KingdomsWindow* child(GameList& list, KingdomsWindow& parent, const char* name, const char* kind) {
    return required(list.hooks.find, "find child")(list.hooks.context, parent, name, kind);
}

/// Returns the screen's list box.
KingdomsListBox& game_rows(const GameList& list) {
    return required(list.hooks.list_box, "resolve game list")(list.hooks.context, list.screen.rows);
}

/// Returns the screen's description block.
GameDescriptions& game_table(const GameList& list) {
    return required(list.hooks.descriptions, "resolve game descriptions")(
        list.hooks.context, list.screen.descriptions
    );
}

/// Returns the currently selected game, using the compacted list order.
const ListedGame& selected_game(const GameList& list) {
    return game_table(list)[game_rows(list).selection];
}

/// Returns the localised caption for a display key.
const char* local_text(const GameList& list, const char* key) {
    return required(list.hooks.lookup, "lookup game text")(list.hooks.context, key);
}

/// Replaces the indicated control's current caption.
void set_caption(GameList& list, KingdomsWindow& control, const char* text, int32_t style) {
    required(list.hooks.caption, "set caption")(list.hooks.context, control, text, style);
}

/// Saves the name currently in the edit box.
void save_name(GameList& list) {
    ui_read_player_options(list.options, list.name, {}, 0);
}

/// Presents the answer choices with the appropriate follow-up action.
void notify_player(
    GameList& list,
    const char* key,
    int32_t kind = notice_ok,
    GameListReply reply = GameListReply::none
) {
    const char* text = local_text(list, key);
    required(list.hooks.notice, "open notice")(list.hooks.context, text, kind, reply);
}

/// Places the local and the listed game's versions in the language text as
/// a C formatted print places a string, an int, a string and an int, for
/// the conversions the game's texts use. Any other conversion is shown as
/// written.
void version_notice(GameList& list, const KingdomsPlayerInfo& info) {
    std::string_view format = local_text(list, "NOT_A_COMPATIBLE_VERSION");
    const std::string fields[] = {
        std::string(version_number),
        std::to_string(oa::netgame::create_player_data_bytes),
        published_text(info),
        std::to_string(info.stored_mark)
    };
    std::size_t next = 0;
    std::string text;
    while (!format.empty()) {
        const auto pos = format.find('%');
        text += format.substr(0, pos);
        if (pos == std::string_view::npos)
            break;
        format.remove_prefix(pos + 1);
        if (!format.empty() && format.front() == '%') {
            text += '%';
            format.remove_prefix(1);
        } else if (
            next < std::size(fields) && !format.empty() &&
            (format.front() == 's' || format.front() == 'd' || format.front() == 'i' ||
             format.front() == 'u')
        ) {
            text += fields[next++];
            format.remove_prefix(1);
        } else {
            text += '%';
        }
    }
    required(list.hooks.notice, "open notice")(
        list.hooks.context, text.c_str(), notice_ok, GameListReply::none
    );
}

} // namespace

void ui_copy_game_rules(KingdomsPlayerInfo& info, const ListedGame& game) {
    std::memcpy(
        reinterpret_cast<uint8_t*>(&info) + game_rules_start, &game.description, sizeof(GameRules)
    );
}

bool ui_can_join_game(const KingdomsPlayerInfo& info, const GameListHooks& hooks) {
    if (info.stored_mark != oa::netgame::create_player_data_bytes)
        return false;
    const uint8_t mode = (published_players(info) & online_session) / online_session;
    return mode == required(hooks.online, "online launch mode")(hooks.context);
}

void ui_fill_game_summary(GameList& list) {
    if (list.screen.rows == 0)
        return;
    const auto& hooks = list.hooks;
    auto* context = hooks.context;
    required(hooks.search, "show LAN search")(context, list.screen.address);
    if (list.screen.descriptions != 0)
        required(hooks.release_descriptions, "free game descriptions")(
            context, list.screen.descriptions
        );
    list.screen.descriptions =
        required(hooks.allocate_descriptions, "allocate game descriptions")(context);
    auto& games = game_table(list);
    const int32_t count =
        required(hooks.enumerate, "enumerate sessions")(context, list.game, games, 0);
    if (count > static_cast<int32_t>(games.size())) {
        std::fputs("game descriptions full\n", stderr);
        std::abort();
    }
    auto& rows = game_rows(list);
    required(hooks.clear, "clear game list")(context, rows);
    int32_t kept = 0;
    for (int32_t remaining = count; remaining > 0; --remaining) {
        auto& entry = games[kept];
        if (entry.description.version != list.wire.join_version_word ||
            entry.description.stored_mark != oa::netgame::create_player_data_bytes) {
            // Each rejection shifts the entire tail after the accepted prefix.
            const auto tail = count - kept - 1;
            if (tail > 0)
                std::memmove(&entry, &entry + 1, sizeof(entry) * tail);
            continue;
        }
        auto row = required(hooks.load_row, "load game row")(context);
        const auto name = "Line" + std::to_string(kept);
        required(hooks.name_row, "name game row")(context, *row, name.c_str());
        const auto fill = [&](const char* control, const char* value) {
            constexpr int32_t row_state = 1;
            auto* label = child(list, *row, control, "Static");
            required(hooks.state_text, "set state text")(
                context, *label, row_state, value, label_style
            );
        };
        fill("GameName", entry.game);
        fill("HostName", entry.host);
        required(hooks.append, "append game row")(context, rows, std::move(row));
        ++kept;
    }
    if (kept > 0) {
        required(hooks.select, "select game row")(context, rows, 0);
        ui_describe_game_rules(list);
        if (auto* join = child(list, list.screen.window, "Join", "Button")) {
            constexpr int32_t ready = 2;
            required(hooks.set_state, "enable join")(context, *join, ready);
        }
        return;
    }
    if (auto* join = child(list, list.screen.window, "Join", nullptr))
        required(hooks.set_state, "disable join")(context, *join, 0);
    for (const char* name :
         {"Game",
          "Host",
          "MapName",
          "MonarchDeath",
          "LOS",
          "Mapping",
          "NumPlayers",
          "GameStatus",
          "ScriptedStatus",
          "CreonAllowed"}) {
        if (auto* label = child(list, list.screen.window, name, "Static"))
            set_caption(list, *label, "", 0);
    }
}

void ui_describe_game_rules(GameList& list) {
    if (game_rows(list).item_count == 0)
        return;
    const auto& entry = selected_game(list);
    KingdomsPlayerInfo info{};
    ui_copy_game_rules(info, entry);
    const auto label = [&](const char* name) {
        return child(list, list.screen.window, name, "Static");
    };
    const auto show = [&](const char* name, const char* key) {
        auto* control = label(name);
        set_caption(list, *control, local_text(list, key), label_style);
    };
    set_caption(list, *label("Game"), entry.game, label_style);
    set_caption(list, *label("Host"), entry.host, label_style);
    set_caption(list, *label("MapName"), entry.map, label_style);
    show(
        "MonarchDeath", info.flags & OA_KINGDOMS_INFO_MONARCH_DEATH ? "Game Ends" : "Game Continues"
    );
    show("LOS", info.flags & OA_KINGDOMS_INFO_LINE_OF_SIGHT ? "On" : "Off");
    show("Mapping", info.flags & OA_KINGDOMS_INFO_MAPPING ? "On" : "Off");
    const auto players = std::to_string(published_players(info) & player_count_mask);
    set_caption(list, *label("NumPlayers"), players.c_str(), label_style);
    auto* status = label("GameStatus");
    const char* availability = published_text(info);
    if (published_players(info) & online_session)
        availability = local_text(list, "Boneyards");
    else if (ui_can_join_game(info, list.hooks))
        availability =
            local_text(list, info.flags_hi & OA_KINGDOMS_INFO_HI_HOST ? "Closed" : "Open");
    set_caption(list, *status, availability, label_style);
    show("ScriptedStatus", info.flags & OA_KINGDOMS_INFO_NO_MAP_SCRIPT ? "No" : "Yes");
    if (auto* control = label("CreonAllowed")) {
        const char* key = info.flags_hi & info_hi_creon ? "Allowed" : "Not Allowed";
        set_caption(list, *control, local_text(list, key), label_style);
    }
}

void ui_show_join_error(GameList& list) {
    const auto& entry = selected_game(list);
    KingdomsPlayerInfo info{};
    ui_copy_game_rules(info, entry);
    const auto& menus = list.menus;
    const auto joined = required(menus.explain_join, "join session")(
        menus.context,
        entry.instance.words[0],
        entry.instance.words[1],
        entry.instance.words[2],
        entry.instance.words[3],
        list.game.local_seat,
        (info.flags_hi & info_hi_creon) != 0
    );
    if (!joined) {
        notify_player(list, "ERROR_JOINING_GAME", notice_ok, GameListReply::refresh);
        return;
    }
    auto& battle = list.frontend.battle_menu;
    battle.reset(new (std::nothrow) BattleMenu);
    if (battle)
        required(menus.open_battle, "open battle room")(menus.context, battle.get(), 1, 0);
    save_name(list);
    list.screen.window.close = 1;
}

void ui_handle_game_list_clicks(GameList& list, const ControlClick& click) {
    const auto& hooks = list.hooks;
    auto* context = hooks.context;
    auto& window = list.screen.window;
    const auto named = [&](const char* name) {
        return required(hooks.named, "match control name")(context, click.source, name);
    };
    if (named("Update")) {
        ui_fill_game_summary(list);
    } else if (named("EnterTCPIPAddress")) {
        required(hooks.ask_address, "ask for address")(context);
    } else if (named("Join")) {
        const auto* input = required(list.name.text, "single_edit_text")(list.name.context);
        auto& name = list.frontend.player_name;
        const auto length = std::min(std::strlen(input), sizeof(name) - 1);
        std::memcpy(name, input, length);
        name[length] = '\0';
        if (!name[0]) {
            auto* edit = child(list, window, "Name", nullptr);
            required(hooks.focus, "focus name")(context, edit);
            notify_player(list, "YOU_MUST_ENTER_YOUR_NAME");
            return;
        }
        const bool watch = named("Watch");
        const auto ref = list.game.players[list.game.local_seat].player_info;
        auto& player = required(hooks.player, "resolve player info")(context, ref);
        // Bit 0 of flags_hi marks the local player as a watcher.
        if (watch)
            player.flags_hi |= OA_KINGDOMS_INFO_HI_OPEN;
        else
            player.flags_hi &= ~OA_KINGDOMS_INFO_HI_OPEN;
        KingdomsPlayerInfo info{};
        ui_copy_game_rules(info, selected_game(list));
        if (!ui_can_join_game(info, hooks))
            version_notice(list, info);
        else if (
            (info.flags_hi & OA_KINGDOMS_INFO_HI_HOST) ||
            (published_players(info) & game_in_progress)
        )
            notify_player(list, "GAME_LOCKED_OR_IN_PROGRESS");
        else if (
            (info.flags_hi & info_hi_creon) &&
            !required(hooks.expansion, "check expansion")(context)
        )
            notify_player(list, "NEED_EXPANSION_TO_PLAY");
        else if (info.flags_hi & info_hi_password)
            required(hooks.ask_password, "ask for game password")(
                context, published_password(info)
            );
        else
            ui_show_join_error(list);
    } else if (named("MainMenu")) {
        required(hooks.clear_launch, "clear launch settings")(context);
        reopen_main_menu(list.frontend, list.menus);
        save_name(list);
        window.close = 1;
    } else if (named("HostGame")) {
        if (required(hooks.check_media, "check media setting")(context) &&
            !required(hooks.base_disc, "find base disc")(context))
            required(hooks.expansion_disc, "find expansion disc")(context);
        save_name(list);
        required(hooks.host, "open host form")(context);
    } else if (named("GameList")) {
        constexpr uint32_t single = 1;
        constexpr uint32_t twice = 2;
        if (click.kind == single || click.kind == twice) {
            ui_describe_game_rules(list);
            if (click.kind == twice) {
                if (auto* join = child(list, window, "Join", nullptr)) {
                    constexpr uint32_t down = 1;
                    constexpr uint32_t up = 200;
                    auto press = required(hooks.press, "press join");
                    const auto x = join->left;
                    const auto y = join->top;
                    press(context, *join, down, x, y);
                    press(context, *join, up, x, y);
                }
            }
        }
    } else if (named("Boneyards")) {
        if (required(hooks.connected, "check connection")(context)) {
            required(hooks.connect, "open online screen")(context, 0);
            window.close = 1;
        } else {
            notify_player(
                list, "NOT_CONNECTED_TO_INTERNET", notice_question, GameListReply::connect
            );
        }
    } else if (named("Mplayer")) {
        notify_player(list, "LAUNCH_MPLAYER", notice_question, GameListReply::launch);
    }
}

} // namespace messages

void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::ui::frontend
