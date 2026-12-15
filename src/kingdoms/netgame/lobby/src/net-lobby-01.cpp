// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Passwords, host settings, direct connections and game discovery.
#include "oa/kingdoms/netgame/lobby.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <locale>
#include <string>
#include <utility>

namespace oa::kingdoms::netgame::lobby {
namespace {

static_assert(colour_free_mark == OA_KINGDOMS_PLAYER_COUNT);

constexpr std::string_view k_pending[] = {
    "net_allocate_colour",
    "net_resolve_player_colour",
    "net_release_player_colour",
    "net_create_session",
    "net_create_or_join_lobby_game",
    "net_shutdown_multiplayer",
    "net_enumerate_sessions",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_pending;
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

namespace {

namespace front = ui::frontend;
namespace screens = front::screens;
namespace ops = ui::gui::toolkit_ops;

constexpr uint32_t accepted = 4;
constexpr int32_t start_without_waiting = 1;
constexpr uint32_t count_dialog = 1;
constexpr uint32_t place_dialog = 1;
constexpr uint32_t dismiss_dialog = 1;
constexpr unsigned lead_shift = 24;
constexpr int32_t disabled = 0;
constexpr int32_t unchecked = 3;
constexpr int32_t checked = 4;
constexpr uint32_t hosted_launch = 1;

template <class T>
T required(T service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

ui::gui::ToolkitAccess access_for(const BattleRoom& room) {
    return {room.desktop.store, room.desktop.hooks, room.desktop.desktop};
}

void build_form(screens::HelpDialog& dialog, const char* file, BattleRoom& room) {
    screens::build_dialog_from_file(
        dialog, file, count_dialog, place_dialog, dismiss_dialog, room.game, room.menu, room.screens
    );
}

// The two frontend click handlers keep the dialog's help and brush fields together.
template <class Form>
void build_frontend_form(Form& form, const char* file, BattleRoom& room) {
    screens::HelpDialog dialog{};
    static_assert(sizeof(dialog) <= sizeof(form.window) + sizeof(form.carried));
    std::memcpy(static_cast<void*>(&dialog), &form, sizeof dialog);
    build_form(dialog, file, room);
    std::memcpy(static_cast<void*>(&form), &dialog, sizeof dialog);
}

oa_ref32 control(BattleRoom& room, KingdomsWindow& window, const char* name, const char* kind) {
    return access_for(room).reference(ui::gui::window_named(room.desktop, window, name, kind));
}

void begin_password(PasswordPrompt& prompt, oa_ref32 target, BattleRoom& room) {
    build_form(prompt.dialog, "EnterGamePassword.gui", room);
    prompt.password.lead = static_cast<uint8_t>(target >> lead_shift);
    prompt.password.characters = 0;
    prompt.password.length = 0;
    prompt.password.capacity = 0;
    prompt.target = target;
}

void bind_password(PasswordPrompt& prompt, BattleRoom& room) {
    auto& window = prompt.dialog.help.window;
    prompt.cancel = control(room, window, "Cancel", "Button");
    prompt.accept = control(room, window, "Ok", "Button");
    prompt.edit = control(room, window, "Password", "SingleEdit");
}

constexpr platform::TextOptionSpec game_text(std::string_view key) {
    for (const auto& rule : platform::text_rules)
        if (rule.section == "GameOptions" && rule.name == key)
            return rule;
    not_implemented(key);
}

constexpr auto address_key = game_text("IPAddress");
constexpr auto player_key = game_text("PlayerName");
constexpr auto game_key = game_text("GameName");
constexpr auto password_key = game_text("GamePassword");

void display(BattleRoom& room, oa_ref32 control_ref, const char* text) {
    auto* edit = required(access_for(room).resolve<KingdomsSingleEdit>(control_ref), "single edit");
    required(room.hooks.set_edit, "set single edit text")(room.hooks.context, *edit, text);
}

std::string_view edit_text(BattleRoom& room, oa_ref32 control_ref) {
    const auto access = access_for(room);
    const auto& edit = *required(access.resolve<KingdomsSingleEdit>(control_ref), "single edit");
    if (!edit.text.characters)
        return {};
    const auto* bytes = required(access.resolve<char>(edit.text.characters), "edit text");
    const uint32_t length = edit.text.length;
    const std::string_view line(bytes, length);
    return line.substr(0, line.find('\0'));
}

void copy_address(BattleRoom& room, std::string_view value) {
    const auto count = value.copy(room.address, sizeof(room.address) - 1);
    room.address[count] = '\0';
}

front::messages::GameList* select_game(BattleRoom& room) {
    return required(room.hooks.find_list, "find game list")(
        room.hooks.context, "SelectGame", "Dialog"
    );
}

} // namespace

BattlePasswordPrompt& net_open_battle_password(
    BattlePasswordPrompt& form, oa_ref32 battle, oa_ref32 listing, oa_ref32 owner, BattleRoom& room
) {
    begin_password(form.prompt, battle, room);
    form.prompt.dialog.help.window.calls = room.tables.battle;
    form.prompt.owner = owner;
    form.listing = listing;
    bind_password(form.prompt, room);
    return form;
}

PasswordPrompt&
net_open_room_password(PasswordPrompt& form, oa_ref32 target, oa_ref32 owner, BattleRoom& room) {
    begin_password(form, target, room);
    form.dialog.help.window.calls = room.tables.room;
    bind_password(form, room);
    form.owner = owner;
    return form;
}

front::PasswordDialog&
net_open_tcp_password(front::PasswordDialog& form, uint16_t code, BattleRoom& room) {
    build_frontend_form(form, "EnterGamePassword.gui", room);
    form.window.calls = room.tables.password;
    form.stored_code = code;
    form.edit = control(room, form.window, "Password", "SingleEdit");
    return form;
}

AddressDialog& net_ask_tcpip_address(AddressDialog& form, BattleRoom& room) {
    build_form(form.dialog, "EnterTCPIPAddress.gui", room);
    auto& window = form.dialog.help.window;
    window.calls = room.tables.address;
    form.edit = control(room, window, "TCPIPAddress", "SingleEdit");
    net_store_game_address(form, true, room);
    return form;
}

void net_store_game_address(AddressDialog& form, bool load, BattleRoom& room) {
    if (load) {
        copy_address(room, platform::text_value(room.options, address_key, ""));
        display(room, form.edit, room.address);
    } else {
        copy_address(room, edit_text(room, form.edit));
        room.options.set_text(address_key.section, address_key.name, room.address);
    }
}

void net_store_tcpip_address(
    AddressDialog& form, const front::messages::ControlClick& click, BattleRoom& room
) {
    const auto access = access_for(room);
    const auto* source =
        required(access.resolve<KingdomsWindow>(click.source), "address click source");
    auto& window = form.dialog.help.window;
    if (ops::window_is_named(source, "Ok", access)) {
        // The click reads by name first. Saving reads the previously bound edit again.
        const auto edit = control(room, window, "TCPIPAddress", "SingleEdit");
        copy_address(room, edit_text(room, edit));
        net_store_game_address(form, false, room);
        net_open_select_game(room);
    } else if (!ops::window_is_named(source, "Cancel", access)) {
        return;
    }
    window.close = 1;
}

void net_open_select_game(BattleRoom& room) {
    const auto& screens = room.screens;
    const auto lock = required(screens.text_lock, "text lock");
    required(screens.text_acquire, "acquire text")(screens.context, lock(screens.context));
    if (auto* list = select_game(room)) {
        required(room.hooks.set_search_address, "set game search address")(
            room.hooks.context, list->screen, room.address
        );
        front::messages::ui_fill_game_summary(*list);
    }
    required(screens.text_release, "release text")(screens.context, lock(screens.context));
}

void net_confirm_select_game(uint32_t reply, BattleRoom& room) {
    if (reply == accepted)
        net_open_select_game(room);
}

void net_launch_zone_match(uint32_t reply, BattleRoom& room, const front::OptionsHooks& exit) {
    auto* list = select_game(room);
    if (reply == accepted && list) {
        required(room.hooks.start_program, "start match launcher")(
            room.hooks.context, start_without_waiting, "mplayer/mplaynow.exe", "mplaynow.exe"
        );
        front::ui_exit_front(room.game, exit);
    }
}

front::HostForm& net_build_host_form(front::HostForm& form, BattleRoom& room) {
    build_frontend_form(form, "HostGame.gui", room);
    auto& window = form.window;
    window.calls = room.tables.host;
    const auto view = required(room.screens.view_size, "view size")(room.screens.context);
    front::profiles::ui_center_in_view(window, view, room.screens.windows);
    form.player_name = control(room, window, "PlayerName", "SingleEdit");
    form.game_name = control(room, window, "GameName", "SingleEdit");
    form.third_line = control(room, window, "GamePassword", "SingleEdit");
    form.side = control(room, window, "AllowCreon", "CheckBox");
    net_read_hosted_options(form, true, room);
    return form;
}

void net_read_hosted_options(front::HostForm& form, bool load, BattleRoom& room) {
    auto& options = room.options;
    if (load) {
        const auto player = platform::text_value(options, player_key, "");
        const auto game = platform::text_value(options, game_key, "");
        const auto password = platform::text_value(options, password_key, "");
        const bool launch = room.launch.mode == hosted_launch;
        display(
            room,
            form.player_name,
            launch ? required(room.launch.player, "launch player") : player.c_str()
        );
        display(
            room, form.game_name, launch ? required(room.launch.game, "launch game") : game.c_str()
        );
        display(
            room,
            form.third_line,
            launch ? required(room.launch.password, "launch password") : password.c_str()
        );
    } else {
        const auto saved_text = [&](oa_ref32 edit, platform::TextOptionSpec rule) {
            return std::string(edit_text(room, edit).substr(0, rule.capacity - 1));
        };
        auto player = saved_text(form.player_name, player_key);
        auto game = saved_text(form.game_name, game_key);
        auto password = saved_text(form.third_line, password_key);
        options.set_text(player_key.section, player_key.name, std::move(player));
        options.set_text(game_key.section, game_key.name, std::move(game));
        options.set_text(password_key.section, password_key.name, std::move(password));
    }
    const auto access = access_for(room);
    auto* box = access.resolve<KingdomsCheckBox>(form.side);
    bool allow = !load && box && box->window.state_index == checked;
    const auto installed = required(room.hooks.has_iron_plague, "check Iron Plague");
    if (installed(room.hooks.context)) {
        if (load)
            allow = options.flag("GameOptions", "AllowCreon", platform::default_allow_creon != 0);
        else
            options.set_flag("GameOptions", "AllowCreon", allow);
    }
    if (load && box) {
        const auto state = installed(room.hooks.context) ? (allow ? checked : unchecked) : disabled;
        ops::window_set_state(&box->window, state, access);
    }
}

int32_t net_on_enumerate_sessions(
    KingdomsNetSession& session,
    std::span<ui::frontend::messages::ListedGame> rows,
    const oa::netgame::SessionDesc& description,
    std::string_view name,
    uint32_t flags
) {
    constexpr uint32_t end_of_list = 1;
    constexpr std::streamsize separator_limit = 100;
    if ((flags & end_of_list) != 0)
        return 0;
    if (session.name_count >= rows.size()) {
        std::fputs("Session name table full\n", stderr);
        std::abort();
    }

    auto& row = rows[session.name_count];
    name = name.substr(0, sizeof(row.session_name) - 1);
    name = name.substr(0, name.find('\0'));
    name.copy(row.session_name, name.size());
    row.session_name[name.size()] = '\0';

    std::istringstream fields(row.session_name);
    fields.imbue(std::locale::classic());
    int32_t length = static_cast<int32_t>(flags);
    const auto read_field = [&](std::span<char> field, std::span<char> following) {
        int32_t count{};
        if (fields >> count)
            length = count;
        fields.ignore(separator_limit, ' ');
        // Negative counts are invalid. Never let a bad name write before the field.
        const auto size = std::clamp(length, 0, static_cast<int32_t>(field.size()));
        fields.read(field.data(), size);
        if (static_cast<size_t>(size) < field.size())
            field[static_cast<size_t>(size)] = '\0';
        else
            following.front() = '\0';
    };
    // Full game and host names put the terminator in the next field.
    read_field(row.game, row.host);
    read_field(row.host, row.map);
    auto map = std::span(row.map);
    read_field(map.first(map.size() - 1), map.last(1));

    static_assert(sizeof(row.description) == sizeof(description.user));
    ui::frontend::messages::GameRules rules{};
    std::memcpy(static_cast<void*>(&rules), description.user, sizeof(rules));
    row.description = rules;
    KingdomsNetGuid instance{};
    std::memcpy(instance.words, description.instance_guid, sizeof(instance));
    row.instance = instance;
    row.current_players = description.max_players;
    ++session.name_count;
    return 1;
}

namespace {

constexpr uint32_t menu_string_bytes = 37;
constexpr uint32_t people_list_bytes = 173;
constexpr uint32_t menu_keep_cursor = 1;
constexpr ui::gui::ListColour people_selection{80, 100, 90, 100};
constexpr ui::gui::ListColour people_focus{190, 175, 90, 100};

void open_battle_lists(BattleLists& lists, const ui::gui::ToolkitStore& store) {
    const auto slot = required(store.reference_of, "battle list reference")(store.context, &lists);
    lists.lead = static_cast<uint8_t>(slot >> lead_shift);
    lists.key_lead = lists.lead;
    lists.compare = 0;
    auto node = [&](oa_ref32& reference) -> BattleListNode& {
        reference =
            required(store.allocate, "battle list storage")(store.context, sizeof(BattleListNode));
        if (reference == 0)
            not_implemented("battle list node");
        auto* bytes = required(store.bytes, "battle list bytes")(store.context, reference);
        return *reinterpret_cast<BattleListNode*>(required(bytes, "battle list node"));
    };
    oa_ref32 leaf{};
    auto& nil = node(leaf);
    nil.parent = 0;
    nil.black = 1;
    nil.leaf = 0;
    lists.nil = leaf;
    nil.leaf = 1;
    nil.left = 0;
    nil.right = 0;
    oa_ref32 end{};
    auto& head = node(end);
    head.parent = leaf;
    head.black = 0;
    head.leaf = 0;
    lists.head = end;
    head.left = end;
    head.right = end;
    lists.count = 0;
}

void bind_battle_chat(BattleRoomMenu& menu, const BattleMenuHooks& hooks) {
    const auto& desktop = hooks.desktop;
    const auto& store = desktop.store;
    auto& panel = menu.panel.window;
    const auto child = [&](const char* name, const char* kind) -> oa_ref32 {
        auto* widget = ui::gui::window_named(desktop, panel, name, kind);
        if (!widget)
            return 0;
        return required(store.reference_of, "chat control reference")(store.context, widget);
    };
    menu.gathering = 0;
    menu.chat = child("UserChat", "ListBox");
    menu.slider = child("slider", "Slider");
    menu.private_chat = child("PrivateChat", "CheckBox");
    auto* model = ui::gui::window_named(desktop, panel, "PeopleList", nullptr);
    const auto storage =
        required(store.allocate, "people list storage")(store.context, people_list_bytes);
    menu.people =
        storage == 0
            ? 0
            : required(hooks.init_people, "initialise people list")(hooks.context, storage, 0);
    if (menu.people == 0 || !model)
        not_implemented("people list");
    auto* bytes = required(store.bytes, "people list bytes")(store.context, menu.people);
    auto& people = *reinterpret_cast<KingdomsListBox*>(required(bytes, "people list"));
    ui::gui::load_window_from_control(people.window, *model, hooks.controls);
    ui::gui::util_set_active_child(desktop, people.window, &panel);
    const auto& brushes = hooks.brushes;
    required(brushes.set_highlight, "people selection")(brushes.context, people, people_selection);
    required(brushes.set_focused_highlight, "people focus")(brushes.context, people, people_focus);
    people.hide_selection = 1;
}

} // namespace

BattleRoomMenu& boneyards_open_battlemenumulti(
    BattleRoomMenu& menu,
    int32_t mode,
    uint32_t service,
    BattleMenuState& state,
    const BattleMenuHooks& hooks
) {
    ui::frontend::screens::build_empty_panel(menu.panel, hooks.screens);
    const auto lead = static_cast<uint8_t>(service >> lead_shift);
    menu.sounds.lead = lead;
    menu.sounds.begin = 0;
    menu.sounds.end = 0;
    menu.sounds.capacity = 0;
    menu.pictures.lead = lead;
    menu.pictures.begin = 0;
    menu.pictures.end = 0;
    menu.pictures.capacity = 0;
    for (std::size_t index = 0; index < sizeof(menu.options.picture) / sizeof(oa_ref32); ++index)
        menu.options.picture[index] = 0;
    menu.options.live = 0;
    menu.mode = mode;
    const auto& store = hooks.desktop.store;
    open_battle_lists(menu.lists, store);
    state.active_lists = &menu.lists;
    state.chat = std::stringstream{};
    menu.panel.window.calls = hooks.menu_calls;
    const bool online = static_cast<uint8_t>(service) != 0;
    const char* file = mode == 0 ? "BattleMenuSingle.gui"
                       : online  ? "BYBattleMenuMulti.gui"
                                 : "BattleMenuMulti.gui";
    ui::frontend::screens::ui_submit_help_line(
        menu.panel, file, menu_keep_cursor, state.screens, hooks.screens
    );
    state.current = &menu;
    const auto storage =
        required(store.allocate, "battle strings storage")(store.context, menu_string_bytes);
    menu.strings =
        storage == 0
            ? 0
            : required(hooks.init_strings, "initialise battle strings")(hooks.context, storage);
    menu.stopped = 0;
    menu.list_quiet = 0;
    menu.private_recipient = 0;
    menu.selected_player = 0;
    menu.list_live = online ? 1 : 0;
    if (online)
        bind_battle_chat(menu, hooks);
    required(hooks.fill_options, "fill battle options")(hooks.context, menu, state.chat);
    return menu;
}

} // namespace oa::kingdoms::netgame::lobby
