// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map chooser, player profiles, and the campaign book.

#include "oa/kingdoms/ui/frontend.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <locale>

namespace oa::kingdoms::ui::frontend::profiles {
namespace {

constexpr uint32_t double_click = 2;
constexpr int32_t disabled = 0;
constexpr int32_t enabled = 2;
constexpr int32_t ordinary_text = 1;
constexpr int32_t yes_no = 4;
constexpr int32_t shift_key = 408;
constexpr int32_t campaign_mode = 1;
constexpr int32_t playing = 1;
constexpr int32_t end_of_mission = 3;
constexpr int32_t menu_mode = 4;
constexpr int32_t side_bar = 128;
constexpr int32_t bottom_bar = 48;
constexpr int high_byte_shift = 24;

/// Reports a missing service at the first call that needs it.
template <class Function>
Function need(Function function, const char* name) {
    if (!function)
        not_implemented(name);
    return function;
}

/// Notification words preserve a null pointer, including a missing campaign.
const char* choice_text(const WindowHooks& h, oa_ref32 slot) {
    return slot ? need(h.characters, "characters")(h.context, slot) : nullptr;
}

/// Reads the string currently held by a control or a campaign.
const char* text(const WindowHooks& h, oa_ref32 slot) {
    const char* value = choice_text(h, slot);
    return value ? value : "";
}

/// Tests the name on the sender, independently of where it sits in the dialog.
bool named(const WindowHooks& h, const KingdomsWindow& sender, const char* name) {
    return need(h.named, "named")(h.context, sender, name);
}

/// Finds a child by name and optional class in the given subtree.
KingdomsWindow*
find(const WindowHooks& h, KingdomsWindow& parent, const char* name, const char* kind = nullptr) {
    return need(h.find, "find")(h.context, parent, name, kind);
}

/// Checks a widget's class before accessing the record starting with its window.
template <class T>
T* control(const WindowHooks& h, KingdomsWindow* window, int32_t type) {
    if (!window || !need(h.is_type, "is_type")(h.context, *window, type))
        return nullptr;
    return reinterpret_cast<T*>(window);
}

/// Finds a list on the dialog.
KingdomsListBox* list(const WindowHooks& h, KingdomsWindow& dialog, const char* name) {
    return control<KingdomsListBox>(h, find(h, dialog, name), OA_KINGDOMS_WIDGET_LIST_BOX);
}

/// Finds the single-line name field.
KingdomsSingleEdit* edit_box(const WindowHooks& h, KingdomsWindow& dialog) {
    return control<KingdomsSingleEdit>(
        h, find(h, dialog, "PlayerEditName"), OA_KINGDOMS_WIDGET_SINGLE_EDIT
    );
}

/// Finds the row selected in a list.
KingdomsWindow* selected(const PlayerHooks& h, KingdomsListBox& box) {
    return need(h.item, "item")(h.context, box, box.selection);
}

/// Finds the named label in the current row, if the row exists.
KingdomsWindow* selected_label(const PlayerHooks& h, KingdomsListBox& box, const char* name) {
    auto* row = selected(h, box);
    return row ? find(h.windows, *row, name) : nullptr;
}

/// Holds the interface while a name is used, including nested campaign selection.
struct InterfaceLock {
    const InterfaceHooks& hooks;
    KingdomsUi& ui;

    /// Acquires the interface for the calling thread.
    explicit InterfaceLock(const InterfaceHooks& h)
        : hooks(h), ui(need(h.acquire, "acquire_interface")(h.context)) {}

    /// Drops exactly one acquisition.
    ~InterfaceLock() { need(hooks.release, "release_interface")(hooks.context); }
};

/// Reads the ordinary state even if a different state is displayed.
std::string
label_text(const PlayerHooks& h, const InterfaceLock& lock, const KingdomsWindow& label) {
    return need(h.label, "label")(h.context, lock.ui, label.text_begin, ordinary_text);
}

/// Returns the book panel, which may already have closed.
KingdomsWindow* panel(const WindowHooks& h) {
    return need(h.panel, "panel")(h.context, "BOD", nullptr);
}

/// Loads the first page of the main menu.
void main_menu(const WindowHooks& h) {
    need(h.main_menu, "main_menu")(h.context, "MainMenu1.gui", 1);
}

/// Leaves the current book in place unless the account is still empty.
void cancel(KingdomsWindow& dialog, const PlayerProfile& profile, const PlayerHooks& h) {
    dialog.close = 1;
    if (profile.name.length)
        return;
    if (auto* book = panel(h.windows)) {
        need(h.detach, "detach")(h.context, *book);
        need(h.destroy, "destroy")(h.context, *book, 1);
    }
    main_menu(h.windows);
}

/// Submits both names, leaving a rejected choice open.
void submit(
    KingdomsWindow& dialog, const char* player, const char* campaign, const PlayerHooks& h
) {
    if (need(h.submit, "submit")(h.context, dialog, player, campaign))
        dialog.close = 1;
}

/// Uses the edited name when present, otherwise obtains both rows before reading either label.
void accept(KingdomsWindow& dialog, bool combined, const PlayerHooks& h) {
    const auto& windows = h.windows;
    auto* edit = edit_box(windows, dialog);
    if (edit && edit->text.length) {
        if (!combined) {
            ui_notify_player_choice(dialog, text(windows, edit->text.characters), h);
            dialog.close = 1;
            return;
        }
        auto* campaigns = list(windows, dialog, "CampaignList");
        if (!campaigns || !campaigns->item_count)
            return;
        auto* label = selected_label(h, *campaigns, "CampaignName");
        if (!label)
            return;
        InterfaceLock lock(h.interface);
        auto campaign = label_text(h, lock, *label);
        submit(dialog, text(windows, edit->text.characters), campaign.c_str(), h);
        return;
    }
    auto* players = list(windows, dialog, "PlayerList");
    auto* campaigns = combined ? list(windows, dialog, "CampaignList") : nullptr;
    if (!players || !players->item_count || (combined && (!campaigns || !campaigns->item_count)))
        return;
    auto* player_row = selected(h, *players);
    auto* campaign_row = combined ? selected(h, *campaigns) : nullptr;
    if (!player_row || (combined && !campaign_row))
        return;
    auto* player_label = find(windows, *player_row, "PlayerName");
    auto* campaign_label = combined ? find(windows, *campaign_row, "CampaignName") : nullptr;
    if (!player_label || (combined && !campaign_label))
        return;
    InterfaceLock lock(h.interface);
    auto player = label_text(h, lock, *player_label);
    if (combined) {
        InterfaceLock nested(h.interface);
        auto campaign = label_text(h, nested, *campaign_label);
        submit(dialog, player.c_str(), campaign.c_str(), h);
    } else {
        ui_notify_player_choice(dialog, player.c_str(), h);
        dialog.close = 1;
    }
}

/// Copies the clicked row into the edit before acting on a double click.
void select_player(
    KingdomsWindow& dialog,
    KingdomsWindow& sender,
    uint32_t kind,
    bool combined,
    const PlayerHooks& h
) {
    auto* players = control<KingdomsListBox>(h.windows, &sender, OA_KINGDOMS_WIDGET_LIST_BOX);
    if (!players)
        return;
    auto* label = selected_label(h, *players, "PlayerName");
    if (!label)
        return;
    InterfaceLock lock(h.interface);
    auto player = label_text(h, lock, *label);
    if (auto* edit = edit_box(h.windows, dialog))
        need(h.set_text, "set_text")(h.context, *edit, player.c_str());
    if (kind != double_click)
        return;
    if (!combined) {
        ui_notify_player_choice(dialog, player.c_str(), h);
        dialog.close = 1;
        return;
    }
    auto* campaigns = list(h.windows, dialog, "CampaignList");
    if (!campaigns)
        return;
    auto* campaign_label = selected_label(h, *campaigns, "CampaignName");
    if (!campaign_label)
        return;
    InterfaceLock nested(h.interface);
    auto campaign = label_text(h, nested, *campaign_label);
    submit(dialog, player.c_str(), campaign.c_str(), h);
}

/// Only literal percent signs and a single string conversion are safe with one name.
bool player_format(const char* pattern) {
    bool used = false;
    while (const char* mark = std::strchr(pattern, '%')) {
        pattern = mark + 1;
        if (*pattern == '%') {
            ++pattern;
            continue;
        }
        if (used)
            return false;
        used = true;
        if (*pattern == '-')
            ++pattern;
        constexpr const char* digits = "0123456789";
        pattern += std::strspn(pattern, digits);
        if (*pattern == '.') {
            ++pattern;
            pattern += std::strspn(pattern, digits);
        }
        if (*pattern != 's')
            return false;
        ++pattern;
    }
    return true;
}

/// The 256-byte question includes the terminator. Longer translations are truncated to 255 bytes.
std::string deletion_prompt(const char* pattern, const std::string& name) {
    constexpr std::size_t question_bytes = 256;
    char question[question_bytes]{};
    if (player_format(pattern))
        std::snprintf(question, sizeof question, pattern, name.c_str());
    else
        std::snprintf(question, sizeof question, "%s", pattern);
    return question;
}

/// Handles the two player dialogs in their common control order.
void handle_player(
    KingdomsWindow& dialog,
    const Click& click,
    const PlayerProfile& profile,
    DeleteAction action,
    const PlayerHooks& h
) {
    const bool combined = action == DeleteAction::player_campaign;
    const auto& windows = h.windows;
    auto& sender = need(windows.window, "window")(windows.context, click.control.source);
    if (named(windows, sender, "OK") || (combined && named(windows, sender, "CampaignList") &&
                                         click.control.kind == double_click)) {
        accept(dialog, combined, h);
    } else if (named(windows, sender, "Cancel")) {
        cancel(dialog, profile, h);
    } else if (named(windows, sender, "PlayerList")) {
        select_player(dialog, sender, click.control.kind, combined, h);
    } else if (named(windows, sender, "Delete")) {
        auto* players = list(windows, dialog, "PlayerList");
        if (!players || !players->item_count)
            return;
        auto* label = selected_label(h, *players, "PlayerName");
        if (!label)
            return;
        InterfaceLock lock(h.interface);
        auto player = label_text(h, lock, *label);
        auto prompt =
            deletion_prompt(need(h.message, "message")(h.context, "DELETE_CONFIRMATION"), player);
        need(h.confirm, "confirm")(h.context, prompt.c_str(), yes_no, action);
    }
}

/// Resolves the book selected by this player.
PageCursor& open_book(const PlayerProfile& profile, ProfileNodes nodes) {
    return nodes.books[profile.current].book;
}

/// Resolves the name on the selected page of the open book.
const char* mission(const PlayerProfile& profile, ProfileNodes nodes, const WindowHooks& windows) {
    const auto& book = open_book(profile, nodes);
    return text(windows, nodes.missions[book.current].name.characters);
}

/// Tests the alternate mission name with English case folding.
bool alternate(std::string_view name) {
    constexpr std::string_view target = "takx25_dh";
    return std::equal(name.begin(), name.end(), target.begin(), target.end(), [](char a, char b) {
        return std::tolower(a, std::locale::classic()) == b;
    });
}

/// Opens a session for the current chapter, releasing it on success or failure.
void play(
    KingdomsWindow& screen,
    const KingdomsGame& game,
    const PlayerProfile& profile,
    ProfileNodes nodes,
    const BookHooks& h
) {
    const bool special = need(h.key_down, "key_down")(h.context, shift_key) &&
                         alternate(mission(profile, nodes, h.windows));
    if (game.match_phase == end_of_mission)
        need(h.restore_display, "restore_display")(h.context);
    const auto& load = h.load;
    reader::SessionMarker session{};
    need(load.prepare_session, "prepare_session")(load.context, &session);
    need(load.arm_session, "arm_session")(load.context, &session, campaign_mode);
    const char* campaign =
        special ? "IPalt.tdf" : text(h.windows, open_book(profile, nodes).name.characters);
    need(h.set_campaign, "set_campaign")(h.context, &session, campaign);
    need(h.set_mission, "set_mission")(
        h.context, &session, special ? "takx26_dh" : mission(profile, nodes, h.windows)
    );
    need(h.setup, "setup")(h.context, &session, 0);
    if (need(h.start, "start")(h.context, &session)) {
        need(h.phase, "phase")(h.context, playing);
        screen.close = 1;
    }
    need(load.release_session, "release_session")(load.context, &session);
}

/// Calculates the centre with wrapping pixel differences and signed division.
int32_t center(int32_t start, int32_t end, int32_t size) {
    auto gap = static_cast<int32_t>(uint32_t(end) - uint32_t(size) - uint32_t(start));
    return static_cast<int32_t>(uint32_t(start) + uint32_t(gap / 2));
}

/// Starts an empty map list without altering the padding.
void reset(MapList& list, uint8_t lead) {
    list.lead = lead;
    list.begin = 0;
    list.end = 0;
    list.capacity = 0;
}

/// The map screen cannot be shown without its list and row template.
[[noreturn]] void missing_control(const char* name) {
    std::fprintf(stderr, "missing map control: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

} // namespace

MapChooser& ui_open_map_chooser(
    MapChooser& chooser,
    MapStorage& storage,
    std::string_view map_name,
    uint32_t mode,
    const WindowHooks& windows,
    const MapHooks& h
) {
    need(h.construct, "construct")(h.context, chooser, 1, 1, 1);
    storage.lines = std::stringstream{};
    chooser.view_only = static_cast<uint8_t>(mode);
    const auto lead = static_cast<uint8_t>(mode >> high_byte_shift);
    reset(chooser.names, lead);
    reset(chooser.files, lead);
    auto& dialog = chooser.dialog;
    need(h.load, "load")(h.context, chooser, chooser.view_only ? "ViewMap.gui" : "ChooseMap.gui");
    chooser.selected = storage.selected_slot;
    storage.selected = map_name;
    chooser.original = storage.initial_map_slot;
    storage.original = map_name;
    auto* view = find(windows, dialog, "MapView", "Static");
    if (control<KingdomsStatic>(windows, view, OA_KINGDOMS_WIDGET_STATIC))
        need(h.wrap, "wrap")(h.context, *view);
    auto* info = find(windows, dialog, "MapInfo", "ListBox");
    if (!info)
        missing_control("MapInfo");
    auto& box = *reinterpret_cast<KingdomsListBox*>(info);
    box.hide_selection = 1;
    auto* line = find(windows, dialog, "LineTemplate", "GroupBox");
    if (!line)
        missing_control("LineTemplate");
    need(h.write_template, "write_template")(h.context, storage.lines, *line);
    line->close = 1;
    need(h.clear, "clear")(h.context, box);
    need(h.fill, "fill")(h.context, chooser, storage);
    return chooser;
}

bool ui_next_campaign_page(PageCursor& cursor, std::span<const MissionNode> pages) {
    if (!cursor.count)
        return false;
    cursor.current = pages[cursor.current].links.next;
    if (cursor.current == cursor.sentinel) {
        cursor.current = pages[cursor.sentinel].links.previous;
        return false;
    }
    return true;
}

bool ui_previous_campaign_page(PageCursor& cursor, std::span<const MissionNode> pages) {
    if (!cursor.count || pages[cursor.sentinel].links.next == cursor.current)
        return false;
    cursor.current = pages[cursor.current].links.previous;
    return true;
}

void ui_notify_player_choice(KingdomsWindow& dialog, const char* name, const PlayerHooks& h) {
    if (auto* book = panel(h.windows))
        need(h.notify, "notify")(h.context, *book, dialog, name);
}

void ui_confirm_delete_profile(
    KingdomsWindow& dialog, const Click& click, const PlayerProfile& profile, const PlayerHooks& h
) {
    handle_player(dialog, click, profile, DeleteAction::player, h);
}

void ui_rename_player(KingdomsWindow& dialog, const PlayerHooks& h) {
    auto* edit = edit_box(h.windows, dialog);
    auto* ok = control<KingdomsButton>(
        h.windows, find(h.windows, dialog, "OK"), OA_KINGDOMS_WIDGET_BUTTON
    );
    auto* players = list(h.windows, dialog, "PlayerList");
    if (!edit || !ok || !players)
        return;
    if (!*text(h.windows, edit->text.characters) && !players->item_count)
        need(h.set_state, "set_state")(h.context, *ok, disabled);
    else if (ok->state_index == disabled)
        need(h.set_state, "set_state")(h.context, *ok, enabled);
}

void ui_handle_player_profile_clicks(
    KingdomsWindow& dialog, const Click& click, const PlayerProfile& profile, const PlayerHooks& h
) {
    handle_player(dialog, click, profile, DeleteAction::player_campaign, h);
}

void ui_handle_campaign_book_clicks(
    KingdomsWindow& screen,
    reader::BookWindow& window,
    PlayerProfile& profile,
    const KingdomsGame& game,
    const Click& click,
    ProfileNodes nodes,
    const BookHooks& h
) {
    const auto& windows = h.windows;
    auto& sender = need(windows.window, "window")(windows.context, click.control.source);
    auto clicked = [&](const char* name) { return named(windows, sender, name); };
    if (clicked("Previous")) {
        screen.close = 1;
        auto& account = profile.name;
        if (account.length) {
            auto* characters =
                need(h.writable_characters, "writable_characters")(h.context, account);
            account.length = 0;
            *characters = '\0';
        }
        main_menu(windows);
    } else if (clicked("ChangeUser")) {
        if (need(h.multiple, "multiple")(h.context, profile)) {
            auto& cursor = open_book(profile, nodes);
            need(h.choose_campaign, "choose_campaign")(
                h.context,
                text(windows, profile.name.characters),
                text(windows, cursor.name.characters)
            );
        } else {
            need(h.choose_player, "choose_player")(h.context);
        }
    } else if (clicked("LoadGame")) {
        need(h.saved_games, "saved_games")(h.context, campaign_mode);
    } else if (clicked("PlayerDialogue")) {
        reader::load_campaign_book(
            window,
            choice_text(windows, click.choice),
            nullptr,
            text(windows, profile.name.characters),
            h.load
        );
    } else if (clicked("PlayerCampaignDialogue")) {
        const auto pair = need(h.choice, "choice")(h.context, click.choice);
        reader::load_campaign_book(
            window,
            choice_text(windows, pair.player),
            choice_text(windows, pair.campaign),
            text(windows, profile.name.characters),
            h.load
        );
    } else {
        const bool previous = clicked("PreviousPage");
        if (previous || clicked("NextPage")) {
            auto& cursor = open_book(profile, nodes);
            const bool moved = previous ? ui_previous_campaign_page(cursor, nodes.missions)
                                        : ui_next_campaign_page(cursor, nodes.missions);
            if (moved)
                need(h.load.show_chapter, "show_chapter")(h.load.context, &window);
            need(h.load.refresh_window, "refresh_window")(h.load.context, &window);
        } else if (clicked("Play")) {
            play(screen, game, profile, nodes, h);
        }
    }
}

void ui_center_widget(
    KingdomsWindow& widget,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    const WindowHooks& h
) {
    need(h.move, "move")(
        h.context, widget, center(left, right, widget.width), center(top, bottom, widget.height)
    );
}

void ui_center_in_view(KingdomsWindow& widget, ViewSize view, const WindowHooks& h) {
    ui_center_widget(widget, 0, 0, view.width, view.height, h);
}

void ui_center_in_play_area(KingdomsWindow& widget, ViewSize display, const WindowHooks& h) {
    ui_center_widget(
        widget,
        0,
        0,
        static_cast<int32_t>(uint32_t(display.width) - side_bar),
        static_cast<int32_t>(uint32_t(display.height) - bottom_bar),
        h
    );
}

int32_t& ui_hold_cursor(
    int32_t& cursor, std::span<const oa_ref32> cursors, uint32_t index, const CursorHooks& h
) {
    InterfaceLock lock(h.interface);
    auto& draw = need(h.acquire, "acquire_draw")(h.context);
    const bool active = need(h.drawing, "drawing")(h.context, draw) != 0;
    if (!active) {
        need(h.begin, "begin")(h.context, draw);
        need(h.push, "push")(h.context, draw);
        need(h.mode, "mode")(h.context, draw, menu_mode);
    }
    cursor = need(h.cursor, "cursor")(h.context, lock.ui);
    need(h.select, "select_cursor")(h.context, cursors[index]);
    if (!active) {
        need(h.snapshot, "snapshot")(h.context);
        need(h.paint, "paint")(h.context, lock.ui);
        need(h.pop, "pop")(h.context, draw);
        need(h.end, "end")(h.context, draw);
    }
    need(h.release, "release_draw")(h.context);
    return cursor;
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::frontend::profiles
