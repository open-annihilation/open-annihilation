// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message boxes, the watch prompt, game information, option clicks, the load
// screen, and opening a saved game.

#include "oa/kingdoms/ui/frontend.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <new>

namespace oa::kingdoms::ui::frontend {
namespace {

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

constexpr int k_dialogue_count = 3;
constexpr int k_player_rows = 8;
constexpr int k_speed_origin = 10;
constexpr int32_t k_no_button = 0x10;
constexpr int k_yes_code = 4;
constexpr int k_cancel_code = 2;
constexpr int k_ok_code = 1;
constexpr int k_no_code = 8;
constexpr int k_watch_question = 4;
constexpr int k_watch_mode = 1;
constexpr int k_reject_code = 6;
constexpr int k_phase_one = 1;
constexpr int k_phase_two = 2;
constexpr int k_phase_three = 3;
constexpr int k_kind_campaign = 1;
constexpr int k_kind_skirmish = 2;
constexpr int k_kind_multiplayer = 3;
constexpr int k_seat_ready = 3;
constexpr int k_main_limit = 100;
constexpr int k_row_limit = 0x65;
constexpr int k_bar_left = 0xd;
constexpr int k_bar_top = 0xe;
constexpr int k_bar_wide = 0xf0;
constexpr int k_bar_high = 0x4b;
constexpr int k_status_bytes = 64;
constexpr int k_wait_bytes = 64;
constexpr int k_percent_bytes = 19;
constexpr int k_map_bytes = 128;
// Allow the longest prefix and the full signed decimal representation of a row.
constexpr int k_row_name_bytes = sizeof("PlayerProgress") + 11;
constexpr int k_number_bytes = 16;
constexpr uint16_t k_pause_clear = 0xfffe;
constexpr uint16_t k_link_bit = 0x0001;
constexpr uint16_t k_link_clear = 0xfffe;
constexpr uint8_t k_share_locked = 0xff;
constexpr float k_percent_step = 0.01f;

const char* k_dialogue_files[k_dialogue_count] = {
    "BOD.gui",
    "PlayerDialogue.gui",
    "PlayerCampaignDialogue.gui",
};

uint8_t flipped(uint8_t value) {
    if (value == 0)
        return 1;
    return 0;
}

int32_t upper_word(int32_t word) {
    if (word >= static_cast<int32_t>('a') && word <= static_cast<int32_t>('z'))
        return word - 0x20;
    return word;
}

bool same_book(const char* left, const char* right) {
    while (upper_word(*left) == upper_word(*right)) {
        if (*left == '\0')
            return true;
        ++left;
        ++right;
    }
    return false;
}

bool missing_text(const char* text) {
    return text == nullptr || text[0] == '\0';
}

bool phase_cursor(const oa::kingdoms::KingdomsGame& game) {
    return game.match_phase == k_phase_one || game.match_phase == k_phase_two;
}

/// Takes a block for a record from the owner store and builds the record in
/// it. A store with no block left gives 0 and no record.
template <class Record>
Record* make_block(const DialogHooks& hooks, oa_ref32& reference) {
    const auto& store = hooks.strings;
    reference = need(store.allocate, "store allocate")(store.context, sizeof(Record));
    if (reference == 0)
        return nullptr;
    return new (need(store.bytes, "store block")(store.context, reference)) Record{};
}

KingdomsWindow& event_window(const DialogHooks& hooks, const messages::ControlClick& event) {
    return need(hooks.control, "control")(hooks.context, event.source);
}

bool widget_is(const DialogHooks& hooks, KingdomsWindow& widget, const char* name) {
    return need(hooks.widget_named, "widget name")(hooks.context, &widget, name) != 0;
}

KingdomsWindow*
find_widget(const DialogHooks& hooks, void* root, const char* name, const char* kind) {
    return need(hooks.find_widget, "find widget")(hooks.context, root, name, kind);
}

void set_caption(const DialogHooks& hooks, KingdomsWindow* widget, const char* text, int32_t flag) {
    need(hooks.set_caption, "set caption")(hooks.context, widget, text, flag);
}

void write_number(char* dest, int room, int32_t value) {
    std::snprintf(dest, static_cast<size_t>(room), "%d", value);
}

void caption_number(const DialogHooks& hooks, KingdomsWindow* widget, int32_t value, int32_t flag) {
    char text[k_number_bytes];
    write_number(text, k_number_bytes, value);
    set_caption(hooks, widget, text, flag);
}

template <size_t Size, class... Args>
void fill_format(char (&dest)[Size], const char* format, Args... args) {
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif
    std::snprintf(dest, Size, format, args...);
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
}

void row_name(char* dest, const char* prefix, int32_t row) {
    std::snprintf(dest, k_row_name_bytes, "%s%d", prefix, row);
}

TextLock* text_begin(const DialogHooks& hooks) {
    return need(hooks.text_object, "text object")(hooks.context);
}

TextLock* text_bind(const DialogHooks& hooks, TextLock* lock) {
    return need(hooks.bind_text, "bind text")(hooks.context, lock);
}

void text_pop(const DialogHooks& hooks, TextLock* lock) {
    need(hooks.pop_text, "pop text")(hooks.context, lock);
}

void text_end(const DialogHooks& hooks) {
    text_pop(hooks, text_begin(hooks));
}

void restore_interface(const DialogHooks& hooks, messages::InterfaceSettings& settings) {
    need(hooks.restore_interface, "interface restore")(hooks.context, &settings);
}

void refresh_interface(const DialogHooks& hooks, InterfaceMenu& menu) {
    need(hooks.refresh_interface, "interface refresh")(hooks.context, &menu);
}

void restore_music(const DialogHooks& hooks, messages::MusicSettings& settings) {
    need(hooks.restore_music, "music restore")(hooks.context, &settings);
}

void refresh_music(const DialogHooks& hooks, MusicMenu& menu) {
    need(hooks.refresh_music, "music refresh")(hooks.context, &menu);
}

void restore_sound(const DialogHooks& hooks, messages::SoundSettings& settings) {
    need(hooks.restore_sound, "sound restore")(hooks.context, &settings);
}

void refresh_sound(const DialogHooks& hooks, SoundMenu& menu) {
    need(hooks.refresh_sound, "sound refresh")(hooks.context, &menu);
}

int32_t scaled_volume(int32_t index, float divisor, float scale) {
    return static_cast<int32_t>(static_cast<double>(index) / divisor * scale);
}

messages::InterfaceSettings& interface_settings(const DialogHooks& hooks, oa_ref32 ref) {
    return need(hooks.interface_of, "interface settings")(hooks.context, ref);
}

messages::MusicSettings& music_settings(const DialogHooks& hooks, oa_ref32 ref) {
    return need(hooks.music_of, "music settings")(hooks.context, ref);
}

messages::SoundSettings& sound_settings(const DialogHooks& hooks, oa_ref32 ref) {
    return need(hooks.sound_of, "sound settings")(hooks.context, ref);
}

KingdomsWindow& resolved(const DialogHooks& hooks, oa_ref32 ref) {
    return need(hooks.control, "control")(hooks.context, ref);
}

// A slider and a progress bar begin with the window, so a control reference is
// that first member.
template <class Record>
Record& record_of(KingdomsWindow& window) {
    return *reinterpret_cast<Record*>(&window);
}

KingdomsSlider& slider_of(const DialogHooks& hooks, oa_ref32 ref) {
    return record_of<KingdomsSlider>(resolved(hooks, ref));
}

KingdomsProgress& progress_of(KingdomsWindow& window) {
    return record_of<KingdomsProgress>(window);
}

void release_line(const DialogHooks& hooks, KingdomsStringObject& line) {
    if (line.characters != 0) {
        const auto& store = hooks.strings;
        const oa_ref32 block = line.characters - 1;
        uint8_t& share = *need(store.bytes, "string block")(store.context, block);
        if (share == 0 || share == k_share_locked)
            need(store.release, "release string")(store.context, block);
        else
            --share;
    }
    line.characters = 0;
    line.length = 0;
    line.capacity = 0;
}

void place(const DialogHooks& hooks, KingdomsWindow* widget) {
    need(hooks.place_bar, "place bar")(
        hooks.context, widget, k_bar_left, k_bar_top, k_bar_wide, k_bar_high
    );
}

const char* local_name(const oa::kingdoms::KingdomsGame& game) {
    const std::span seats{game.players};
    return game.local_seat < seats.size() ? seats[game.local_seat].name : "";
}

int32_t mission_kind(const DialogHooks& hooks, const oa::kingdoms::KingdomsGame& game) {
    return need(hooks.mission_kind, "mission kind")(hooks.context, game.mission);
}

void hide_named(
    const DialogHooks& hooks, LoadScreen& screen, const char* prefix, const char* kind, int32_t row
) {
    char name[k_row_name_bytes];
    row_name(name, prefix, row);
    KingdomsWindow* widget = find_widget(hooks, &screen, name, kind);
    if (widget == nullptr)
        return;
    widget->enabled = 0;
}

int32_t finish_saved(
    oa::kingdoms::KingdomsGame& game,
    SavedGameOutput& output,
    const DialogHooks& hooks,
    bool corrupt
) {
    if (corrupt) {
        need(hooks.abandon_load, "abandon load")(hooks.context);
        need(hooks.report_load, "report load")(hooks.context, 0);
        oa_ref32 menu_block = 0;
        auto* menu = make_block<FrontMenu>(hooks, menu_block);
        if (menu != nullptr) {
            need(hooks.open_screen, "open screen")(hooks.context, menu, "MainMenu1.gui", 1);
            menu->window.calls = hooks.front_calls;
            need(hooks.choose_skirmish, "choose skirmish")(hooks.context, menu);
            output.menu = menu_block;
        }
    }
    oa_ref32 notice_block = 0;
    auto* notice = make_block<KingdomsMesgBox>(hooks, notice_block);
    if (notice != nullptr) {
        const char* key = "NEED_EXPANSION_TO_PLAY";
        if (corrupt)
            key = "SAVED_GAME_CURRUPT";
        const char* text = need(hooks.lookup, "lookup")(hooks.context, key);
        ui_construct_message_box(*notice, text, k_ok_code, nullptr, hooks);
        output.notice = notice_block;
    }
    if (game.mission_script != 0)
        need(hooks.release_script, "release script")(hooks.context, game.mission_script);
    game.mission_script = 0;
    game.link_flags = static_cast<uint16_t>(game.link_flags & k_link_clear);
    text_end(hooks);
    return 0;
}

/// Closes the current page, then builds the selected page in storage of its own.
template <class Page>
oa_ref32 open_page(
    const DialogHooks& hooks,
    GameInformation& info,
    oa_ref32 (*open)(void*, Page*, GameInformation*),
    const char* name
) {
    resolved(hooks, info.page).close = 1;
    oa_ref32 block = 0;
    auto* created = make_block<Page>(hooks, block);
    if (created == nullptr)
        return 0;
    return need(open, name)(hooks.context, created, &info);
}

} // namespace

KingdomsMesgBox* ui_construct_message_box(
    KingdomsMesgBox& box,
    const char* text,
    int32_t kind,
    void (*on_result)(int32_t),
    const DialogHooks& hooks
) {
    need(hooks.prepare_box, "prepare box")(hooks.context, &box, 1, 1, 1);
    box.window.calls = hooks.message_calls;
    box.plain = 0;
    box.owned = 0;
    need(hooks.fill_box, "fill box")(hooks.context, &box, text, kind, on_result);
    return &box;
}

void ui_close_message_box(
    KingdomsMesgBox& box, oa::kingdoms::KingdomsGame& game, const DialogHooks& hooks
) {
    box.window.calls = hooks.message_calls;
    TextLock* lock = text_begin(hooks);
    TextLock* bound = text_bind(hooks, lock);
    if (box.keep_draw == 0)
        need(hooks.clear_draw, "clear draw")(hooks.context, bound);
    else
        need(hooks.set_draw, "set draw")(hooks.context, bound);
    if (box.owned != 0)
        need(hooks.release_owned, "release owned")(hooks.context, box.owned);
    if (phase_cursor(game)) {
        lock = text_begin(hooks);
        text_bind(hooks, lock);
        KingdomsWindow* ok_cancel =
            need(hooks.find_window, "find window")(hooks.context, "OKCancel", nullptr);
        KingdomsWindow* yes_no =
            need(hooks.find_window, "find window")(hooks.context, "YesNo", nullptr);
        if (ok_cancel == nullptr && yes_no == nullptr)
            need(hooks.hide_cursor, "hide cursor")(hooks.context);
        text_end(hooks);
    }
    text_end(hooks);
    need(hooks.tear_down, "tear down")(hooks.context, &box);
}

int32_t ui_message_box_result(
    KingdomsMesgBox& box, const messages::ControlClick& event, const DialogHooks& hooks
) {
    // The named-child handler reads only the help lines and the Enter switch.
    HelpDialog dialog{};
    dialog.help.enter = box.enter;
    dialog.help.escape = box.escape;
    dialog.kept = box.hold;
    EnterKeyEvent key{};
    key.code = static_cast<int32_t>(event.source);

    struct KeyTarget {
        KingdomsMesgBox& box;
        const messages::ControlClick& event;
        const DialogHooks& hooks;
    } target{box, event, hooks};

    EnterKeyHooks keys{};
    keys.context = &target;
    keys.characters = [](void* context, oa_ref32 ref) -> const char* {
        const auto& owner = static_cast<KeyTarget*>(context)->hooks;
        const auto& store = owner.strings;
        return reinterpret_cast<const char*>(
            need(store.bytes, "string block")(store.context, ref - 1) + 1
        );
    };
    keys.find_child = [](void* context, HelpDialog*, const char* name, int32_t) -> void* {
        auto& owner = *static_cast<KeyTarget*>(context);
        return find_widget(owner.hooks, &owner.box, name, nullptr);
    };
    keys.press_child = [](void* context, void* child) {
        const auto& owner = static_cast<KeyTarget*>(context)->hooks;
        need(owner.press_child, "press child")(owner.context, static_cast<KingdomsWindow*>(child));
    };
    keys.forward_key = [](void* context, HelpDialog*, const EnterKeyEvent*) {
        auto& owner = *static_cast<KeyTarget*>(context);
        return need(owner.hooks.forward_key, "forward key")(
            owner.hooks.context, &owner.box, &owner.event
        );
    };
    if (ui_activate_named_child_on_enter(dialog, &key, keys) != 0)
        return 1;
    KingdomsWindow* ok = find_widget(hooks, &box, "Ok", "Button");
    KingdomsWindow* cancel = find_widget(hooks, &box, "Cancel", "Button");
    KingdomsWindow* yes = find_widget(hooks, &box, "Yes", "Button");
    KingdomsWindow* no = find_widget(hooks, &box, "No", "Button");
    int32_t code = k_no_button;
    const int32_t word = upper_word(static_cast<int32_t>(event.source));
    const auto letter = static_cast<uint8_t>(word);
    auto initial = [&](const char* name) {
        return static_cast<uint8_t>(*need(hooks.lookup, "lookup")(hooks.context, name));
    };
    const auto ok_label = initial("MESG_BOX_OK");
    const auto cancel_label = initial("MESG_BOX_CANCEL");
    const auto yes_label = initial("MESG_BOX_YES");
    const auto no_label = initial("MESG_BOX_NO");
    if (letter == yes_label && yes != nullptr)
        code = k_yes_code;
    if (letter == cancel_label && cancel != nullptr)
        code = k_cancel_code;
    if (letter == ok_label && ok != nullptr)
        code = k_ok_code;
    if (letter == no_label && no != nullptr)
        code = k_no_code;
    if (code != k_no_button) {
        if (box.answer != 0)
            need(hooks.invoke_answer, "answer")(hooks.context, box.answer, code);
        box.window.close = 1;
    }
    return 1;
}

void ui_open_player_or_campaign_dialogue(uint8_t open_flag, const DialogHooks& hooks) {
    if (open_flag == 0)
        return;
    for (int index = 0; index < k_dialogue_count; ++index) {
        Dialogue* screen = nullptr;
        oa_ref32 block = 0;
        auto* storage = make_block<Dialogue>(hooks, block);
        if (storage != nullptr) {
            screen = need(hooks.open_dialogue, "open dialogue")(
                hooks.context, storage, k_dialogue_files[index], 1, 1, 1
            );
        }
        need(hooks.destroy_node, "destroy node")(hooks.context, screen);
        if (screen != nullptr)
            need(hooks.discard_dialogue, "discard dialogue")(hooks.context, screen, 1);
    }
}

void ui_show_placeholder_messages(PlaceholderBoxes& made, const DialogHooks& hooks) {
    constexpr int line_bytes = 1024;
    char version[line_bytes];
    char map_line[line_bytes];
    const char* version_key =
        need(hooks.lookup, "lookup")(hooks.context, "NOT_A_COMPATIBLE_VERSION");
    fill_format(version, version_key, "1.0", 4, "2.0", 7);
    oa_ref32 first_block = 0;
    auto* first = make_block<KingdomsMesgBox>(hooks, first_block);
    if (first != nullptr) {
        ui_construct_message_box(*first, version, k_ok_code, nullptr, hooks);
        made.boxes[made.count++] = first_block;
    }
    const char* map_key = need(hooks.lookup, "lookup")(hooks.context, "YOU_DO_NOT_HAVE_THIS_MAP");
    fill_format(map_line, map_key, "Fortress of the King");
    oa_ref32 second_block = 0;
    auto* second = make_block<KingdomsMesgBox>(hooks, second_block);
    if (second != nullptr) {
        ui_construct_message_box(*second, map_line, k_ok_code, nullptr, hooks);
        made.boxes[made.count++] = second_block;
    }
    oa_ref32 third_block = 0;
    auto* third = make_block<KingdomsMesgBox>(hooks, third_block);
    if (third != nullptr) {
        ui_construct_message_box(
            *third,
            "Line 1 of stuff\nLine 2 of stuff\n Line 3\nLine 4\nA new line\nAnother line for tiny "
            "fonts.",
            k_ok_code,
            nullptr,
            hooks
        );
        made.boxes[made.count++] = third_block;
    }
    oa_ref32 fourth_block = 0;
    auto* fourth = make_block<KingdomsMesgBox>(hooks, fourth_block);
    if (fourth != nullptr) {
        const char* fantasy = need(hooks.lookup, "lookup")(hooks.context, "INGRIDS_FANTASY_STRING");
        ui_construct_message_box(*fourth, fantasy, k_ok_code, nullptr, hooks);
        made.boxes[made.count++] = fourth_block;
    }
}

void ui_close_game_information(
    GameInformation& info,
    oa::kingdoms::KingdomsGame& game,
    uint8_t& open_flag,
    const DialogHooks& hooks
) {
    info.window.calls = hooks.info_calls;
    if (info.clear_pause != 0)
        game.pause_bit = static_cast<uint16_t>(game.pause_bit & k_pause_clear);
    if (info.query != 0)
        need(hooks.release_query, "release query")(hooks.context, info.query);
    open_flag = 0;
    need(hooks.tear_down, "tear down")(hooks.context, &info);
}

void ui_switch_game_information_page(
    GameInformation& info, const messages::ControlClick& event, const DialogHooks& hooks
) {
    KingdomsWindow& widget = event_window(hooks, event);
    if (widget_is(hooks, widget, "Briefing")) {
        if (need(hooks.widget_class, "widget class")(hooks.context, &widget, "RadioButton") != 0) {
            info.page = open_page(hooks, info, hooks.open_briefing, "open briefing");
            return;
        }
    }
    if (widget_is(hooks, widget, "GameSettings")) {
        info.page = open_page(hooks, info, hooks.open_settings, "open settings");
        return;
    }
    if (widget_is(hooks, widget, "KeyBindings")) {
        info.page = open_page(hooks, info, hooks.open_keys, "open keys");
        return;
    }
    if (widget_is(hooks, widget, "Ok")) {
        resolved(hooks, info.page).close = 1;
        info.window.close = 1;
    }
}

void ui_close_multiplayer_control(
    MultiplayerControl& control, uint8_t& open_flag, const DialogHooks& hooks
) {
    control.window.calls = hooks.multiplayer_calls;
    open_flag = 0;
    need(hooks.tear_down, "tear down")(hooks.context, &control);
}

WatchPrompt* ui_construct_watch_game(
    WatchPrompt& prompt, uint8_t mode, uint8_t& open_flag, const DialogHooks& hooks
) {
    need(hooks.prepare_box, "prepare box")(hooks.context, &prompt.box, 1, 1, 1);
    prompt.box.plain = 0;
    prompt.box.window.calls = hooks.watch_calls;
    const char* key = "WATCH_MODE";
    int32_t kind = k_watch_mode;
    if (mode == 0) {
        key = "DO_YOU_WANT_TO_WATCH_GAME";
        kind = k_watch_question;
    }
    auto answer = need(hooks.watch_answer, "watch answer");
    const char* text = need(hooks.lookup, "lookup")(hooks.context, key);
    need(hooks.fill_box, "fill box")(hooks.context, &prompt.box, text, kind, answer);
    open_flag = 1;
    return &prompt;
}

void ui_close_watch_game(
    WatchPrompt& prompt,
    oa::kingdoms::KingdomsGame& game,
    uint8_t& open_flag,
    const DialogHooks& hooks
) {
    prompt.box.window.calls = hooks.watch_calls;
    open_flag = 0;
    ui_close_message_box(prompt.box, game, hooks);
}

void ui_close_reject_player(
    RejectPlayer& reject, oa::kingdoms::KingdomsGame& game, const DialogHooks& hooks
) {
    reject.window.calls = hooks.reject_calls;
    if (phase_cursor(game))
        need(hooks.hide_cursor, "hide cursor")(hooks.context);
    if (reject.owned != 0)
        need(hooks.release_owned, "release owned")(hooks.context, reject.owned);
    need(hooks.tear_down, "tear down")(hooks.context, &reject);
}

void ui_send_reject(
    RejectPlayer& reject, const messages::ControlClick& event, const DialogHooks& hooks
) {
    if (!widget_is(hooks, event_window(hooks, event), "Reject"))
        return;
    need(hooks.send_reject, "send reject")(hooks.context, reject.selected, k_reject_code);
    reject.window.close = 1;
}

void ui_apply_interface_options(
    InterfaceMenu& menu, const messages::ControlClick& event, const DialogHooks& hooks
) {
    KingdomsWindow& widget = event_window(hooks, event);
    if (widget_is(hooks, widget, "SetDefaults")) {
        restore_interface(hooks, interface_settings(hooks, menu.options));
        refresh_interface(hooks, menu);
        return;
    }
    if (widget_is(hooks, widget, "GameSpeed")) {
        messages::InterfaceSettings& settings = interface_settings(hooks, menu.options);
        int32_t index = slider_of(hooks, menu.game_speed).value;
        need(hooks.send_speed, "send speed")(hooks.context, &settings, index, 0);
        caption_number(
            hooks, &resolved(hooks, menu.game_speed_value), settings.game_speed - k_speed_origin, 0
        );
        return;
    }
    if (widget_is(hooks, widget, "ScrollSpeed")) {
        messages::InterfaceSettings& settings = interface_settings(hooks, menu.options);
        int32_t index = slider_of(hooks, menu.scroll_speed).value + 1;
        ui_set_scroll_speed(settings, index);
        caption_number(hooks, &resolved(hooks, menu.scroll_speed_value), settings.scroll_speed, 0);
        return;
    }
    if (widget_is(hooks, widget, "TextDelay")) {
        messages::InterfaceSettings& settings = interface_settings(hooks, menu.options);
        settings.text_scroll_time = slider_of(hooks, menu.text_delay).value;
        caption_number(
            hooks, &resolved(hooks, menu.text_delay_value), settings.text_scroll_time, 0
        );
        return;
    }
    if (widget_is(hooks, widget, "TextLines")) {
        messages::InterfaceSettings& settings = interface_settings(hooks, menu.options);
        settings.max_text_lines = slider_of(hooks, menu.text_lines).value;
        if (settings.max_text_lines == 0) {
            const char* off = need(hooks.lookup, "lookup")(hooks.context, "IN-GAME_CHAT_OFF");
            set_caption(hooks, &resolved(hooks, menu.text_lines_value), off, 0);
            return;
        }
        caption_number(hooks, &resolved(hooks, menu.text_lines_value), settings.max_text_lines, 0);
        return;
    }
    if (widget_is(hooks, widget, "ShowChat")) {
        messages::InterfaceSettings& settings = interface_settings(hooks, menu.options);
        settings.chat_level = flipped(settings.chat_level);
        return;
    }
    if (widget_is(hooks, widget, "Interface")) {
        messages::InterfaceSettings& settings = interface_settings(hooks, menu.options);
        settings.use_left_click = flipped(settings.use_left_click);
    }
}

void ui_apply_music_options(
    MusicMenu& menu, const messages::ControlClick& event, const DialogHooks& hooks
) {
    KingdomsWindow& widget = event_window(hooks, event);
    if (widget_is(hooks, widget, "SetDefaults")) {
        restore_music(hooks, music_settings(hooks, menu.options));
        refresh_music(hooks, menu);
        return;
    }
    if (widget_is(hooks, widget, "MusicOn")) {
        messages::MusicSettings& settings = music_settings(hooks, menu.options);
        int32_t enabled = 0;
        if (settings.enabled == 0)
            enabled = 1;
        need(hooks.send_music_enabled, "music enabled")(hooks.context, &settings, enabled);
        refresh_music(hooks, menu);
        return;
    }
    if (widget_is(hooks, widget, "MusicVolume")) {
        messages::MusicSettings& settings = music_settings(hooks, menu.options);
        int32_t index = record_of<KingdomsSlider>(widget).value;
        int32_t scaled = scaled_volume(index, menu.divisor, menu.scale);
        need(hooks.send_music_volume, "music volume")(hooks.context, &settings, scaled);
        caption_number(
            hooks,
            &resolved(hooks, menu.caption),
            record_of<KingdomsSlider>(event_window(hooks, event)).value,
            0
        );
    }
}

void ui_apply_sound_options(
    SoundMenu& menu, const messages::ControlClick& event, const DialogHooks& hooks
) {
    KingdomsWindow& widget = event_window(hooks, event);
    if (widget_is(hooks, widget, "SetDefaults")) {
        restore_sound(hooks, sound_settings(hooks, menu.options));
        refresh_sound(hooks, menu);
        return;
    }
    if (widget_is(hooks, widget, "SoundOn")) {
        messages::SoundSettings& settings = sound_settings(hooks, menu.options);
        settings.sound_mode = flipped(settings.sound_mode);
        refresh_sound(hooks, menu);
        return;
    }
    if (widget_is(hooks, widget, "UnitSounds")) {
        messages::SoundSettings& settings = sound_settings(hooks, menu.options);
        settings.speech_fx = flipped(settings.speech_fx);
        return;
    }
    if (widget_is(hooks, widget, "SoundVolume")) {
        messages::SoundSettings& settings = sound_settings(hooks, menu.options);
        int32_t index = slider_of(hooks, menu.volume).value;
        int32_t scaled = scaled_volume(index, menu.loudness_span, menu.loudness);
        need(hooks.send_sound_volume, "sound volume")(hooks.context, &settings, scaled);
        caption_number(
            hooks, &resolved(hooks, menu.volume_value), slider_of(hooks, menu.volume).value, 0
        );
    }
}

void ui_fill_player_progress(
    LoadScreen& screen, oa::kingdoms::KingdomsGame& game, const DialogHooks& hooks
) {
    if (mission_kind(hooks, game) != k_kind_multiplayer)
        return;
    int shown = 0;
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_COUNT; ++seat) {
        if (shown >= k_player_rows)
            break;
        const oa::kingdoms::KingdomsPlayer& player = game.players[seat];
        if (player.occupied == 0 || player.status != k_seat_ready ||
            need(hooks.load_mark, "player load mark")(hooks.context, player.player_info) != 1)
            continue;
        char name[k_row_name_bytes];
        row_name(name, "PlayerName", shown);
        KingdomsWindow* name_widget = find_widget(hooks, &screen, name, nullptr);
        if (name_widget != nullptr) {
            set_caption(hooks, name_widget, player.name, 1);
            name_widget->enabled = 1;
        }
        row_name(name, "PlayerPercent", shown);
        KingdomsWindow* percent = find_widget(hooks, &screen, name, "Static");
        if (percent != nullptr) {
            char text[k_percent_bytes];
            std::snprintf(text, sizeof text, "%d%%", player.load_state);
            set_caption(hooks, percent, text, 2);
            percent->enabled = 1;
        }
        row_name(name, "PlayerProgress", shown);
        KingdomsWindow* bar = find_widget(hooks, &screen, name, "Progress");
        if (bar != nullptr) {
            progress_of(*bar).range = k_row_limit;
            need(hooks.set_progress, "set progress")(hooks.context, bar, player.load_state);
            place(hooks, bar);
            bar->enabled = 1;
        }
        ++shown;
    }
}

void ui_set_load_status(
    LoadScreen& screen,
    oa::kingdoms::KingdomsGame& game,
    const LoadStageMarks& stages,
    const DialogHooks& hooks
) {
    KingdomsWindow* load_text = find_widget(hooks, &screen, "LoadText", nullptr);
    bool unit_list = false;
    if (load_text != nullptr) {
        const char* key = nullptr;
        int percent = 0;
        if (stages.move_info != 0) {
            key = "LOAD_MOVEINFO";
            percent = stages.move_info;
        } else if (stages.features != 0) {
            key = "LOAD_FEATURES";
            percent = stages.features;
        } else if (stages.units != 0) {
            key = "LOAD_UNITS";
            percent = stages.units;
        } else if (stages.map_data != 0) {
            key = "LOAD_MAPDATA";
            percent = stages.map_data;
        } else if (stages.terrain != 0) {
            key = "LOAD_TERRAIN";
            percent = stages.terrain;
        } else if (stages.map != 0) {
            key = "LOAD_MAP";
            percent = stages.map;
        } else if (game.load_percent != 0) {
            key = "LOAD_POCKY";
            percent = game.load_percent;
        } else if (stages.textures != 0) {
            key = "LOAD_TEXTURES";
            percent = stages.textures;
        } else if (game.start_percent != 0) {
            key = "DOWNLOAD_MAP";
            percent = game.start_percent;
        }
        char status[k_status_bytes];
        if (key == nullptr) {
            const char* label = need(hooks.lookup, "lookup")(hooks.context, "LOAD_UNITLIST");
            std::snprintf(status, sizeof status, "%s", label);
            unit_list = true;
        } else {
            const char* label = need(hooks.lookup, "lookup")(hooks.context, key);
            std::snprintf(status, sizeof status, "%s:  %i%%", label, percent);
        }
        set_caption(hooks, load_text, status, 1);
    }
    int32_t percent = need(hooks.load_percent, "load percent")(hooks.context);
    KingdomsWindow* percent_widget = find_widget(hooks, &screen, "Percent", nullptr);
    if (percent_widget != nullptr) {
        char text[k_percent_bytes];
        std::snprintf(text, sizeof text, "%i%%", percent);
        set_caption(hooks, percent_widget, text, 2);
    }
    KingdomsWindow* main_bar = find_widget(hooks, &screen, "MainProgress", "Progress");
    if (main_bar != nullptr)
        need(hooks.set_progress, "set progress")(hooks.context, main_bar, percent);
    KingdomsWindow* multi = find_widget(hooks, &screen, "Multiplayer", nullptr);
    if (multi != nullptr) {
        if (mission_kind(hooks, game) == k_kind_multiplayer) {
            if (!unit_list) {
                set_caption(hooks, multi, local_name(game), 0);
                ui_fill_player_progress(screen, game, hooks);
                return;
            }
            const char* waiting = need(hooks.waiting_name, "waiting name")(hooks.context);
            if (waiting != nullptr) {
                const char* label = need(hooks.lookup, "lookup")(hooks.context, "UNIT_LIST_WAIT");
                char line[k_wait_bytes];
                std::snprintf(line, sizeof line, "%s %s", label, waiting);
                set_caption(hooks, multi, line, 0);
                ui_fill_player_progress(screen, game, hooks);
                return;
            }
        }
        set_caption(hooks, multi, "", 0);
    }
    ui_fill_player_progress(screen, game, hooks);
}

LoadScreen* ui_build_load_screen(LoadScreen& screen, const DialogHooks& hooks) {
    need(hooks.open_screen, "open screen")(hooks.context, &screen, "LoadScreen.gui", 1);
    screen.movie_frames = 0;
    need(hooks.reset_movie, "reset movie")(hooks.context, &screen.movie);
    screen.window.calls = hooks.load_calls;
    TextLock* lock = text_begin(hooks);
    TextLock* bound = text_bind(hooks, lock);
    need(hooks.seal_text, "seal text")(hooks.context, bound);
    KingdomsWindow* main_bar = find_widget(hooks, &screen, "MainProgress", "Progress");
    if (main_bar != nullptr) {
        progress_of(*main_bar).range = k_main_limit;
        need(hooks.set_progress, "set progress")(hooks.context, main_bar, 0);
        place(hooks, main_bar);
    }
    for (int row = 0; row < k_player_rows; ++row) {
        hide_named(hooks, screen, "PlayerName", nullptr, row);
        hide_named(hooks, screen, "PlayerPercent", nullptr, row);
        hide_named(hooks, screen, "PlayerProgress", "Progress", row);
    }
    KingdomsWindow* load_map = find_widget(hooks, &screen, "LoadMap", nullptr);
    if (load_map != nullptr) {
        const char* key = need(hooks.map_key, "map key")(hooks.context);
        const char* label = need(hooks.lookup, "lookup")(hooks.context, key);
        char text[k_map_bytes];
        std::snprintf(text, sizeof text, "%s", label);
        set_caption(hooks, load_map, text, 2);
    }
    KingdomsWindow* load_text = find_widget(hooks, &screen, "LoadText", nullptr);
    if (load_text != nullptr)
        set_caption(hooks, load_text, "", 0);
    KingdomsWindow* percent = find_widget(hooks, &screen, "Percent", nullptr);
    if (percent != nullptr)
        set_caption(hooks, percent, "0%", 0);
    KingdomsWindow* multi = find_widget(hooks, &screen, "Multiplayer", nullptr);
    if (multi != nullptr)
        set_caption(hooks, multi, "", 0);
    KingdomsWindow* animated = find_widget(hooks, &screen, "AnimatedControl", nullptr);
    if (animated != nullptr) {
        const int32_t opened = need(hooks.open_movie, "open movie")(
            hooks.context,
            &screen.movie,
            "Movies\\Gui\\Loadscreen.bik",
            animated->left,
            animated->top
        );
        if (opened != 0)
            screen.movie_frames =
                need(hooks.movie_length, "movie length")(hooks.context, &screen.movie);
        else
            screen.movie_frames = 0;
    } else {
        screen.movie_frames = 0;
    }
    need(hooks.hide_cursor, "hide cursor")(hooks.context);
    need(hooks.finish_load_setup, "finish load setup")(hooks.context, 0);
    text_end(hooks);
    return &screen;
}

void ui_close_load_screen(LoadScreen& screen, const DialogHooks& hooks) {
    screen.window.calls = hooks.load_calls;
    need(hooks.show_cursor, "show cursor")(hooks.context);
    need(hooks.close_movie, "close movie")(hooks.context, &screen.movie);
    release_line(hooks, screen.upper);
    release_line(hooks, screen.lower);
    need(hooks.release_buttons, "release buttons")(hooks.context, &screen);
}

int32_t ui_present_load_movie_frame(LoadScreen& screen, const DialogHooks& hooks) {
    need(hooks.step_screen, "step screen")(hooks.context, &screen);
    need(hooks.step_movie, "step movie")(hooks.context, &screen.movie);
    if (screen.movie_frames != 0) {
        int32_t percent = need(hooks.load_percent, "load percent")(hooks.context);
        // The factors stay wider than float until the frame is cut to a whole number.
        const double span = static_cast<double>(percent) * static_cast<double>(k_percent_step);
        const int32_t length = screen.movie_frames;
        const int32_t requested = static_cast<int32_t>(span * static_cast<double>(length));
        const int32_t frame = std::max(int32_t{1}, std::min(length, requested));
        need(hooks.show_frame, "show frame")(hooks.context, &screen.movie, frame);
    }
    return 1;
}

int32_t ui_open_main_menu(
    oa::kingdoms::KingdomsGame& game,
    const SavedGameInput& input,
    char (&saved_path)[k_saved_path_bytes],
    MatchOptions& options,
    const char* profile_name,
    SavedGameOutput& output,
    const DialogHooks& hooks
) {
    TextLock* lock = text_begin(hooks);
    text_bind(hooks, lock);
    const char* read_name =
        need(hooks.read_saved_name, "read saved name")(hooks.context, input.name_source);
    const char* composed = need(hooks.compose_saved_name, "compose saved name")(
        hooks.context, input.name_slot, read_name
    );
    std::snprintf(saved_path, k_saved_path_bytes, "%s\\%s", input.folder, composed);
    game.link_flags = static_cast<uint16_t>(game.link_flags | k_link_bit);
    uint32_t script = need(hooks.load_script, "load script")(hooks.context, saved_path);
    game.mission_script = script;
    if (script == 0) {
        if (game.match_phase == k_phase_three)
            need(hooks.note_skirmish, "note skirmish")(hooks.context);
        return finish_saved(game, output, hooks, true);
    }
    need(hooks.open_section, "open section")(hooks.context, script, "summary");
    int32_t kind = mission_kind(hooks, game);
    if (kind == k_kind_campaign) {
        const char* campaign =
            need(hooks.read_text, "read text")(hooks.context, script, "Campaign", 0);
        if (missing_text(campaign)) {
            if (game.match_phase == k_phase_three)
                need(hooks.note_skirmish, "note skirmish")(hooks.context);
            return finish_saved(game, output, hooks, true);
        }
        bool iron_name = std::strcmp(campaign, "the iron plague.tdf") == 0 ||
                         std::strcmp(campaign, "IPalt.tdf") == 0;
        if (!iron_name) {
            need(hooks.prepare_campaign, "prepare campaign")(hooks.context);
        } else if (need(hooks.has_iron_plague, "iron plague")(hooks.context) != 0) {
            need(hooks.prepare_campaign, "prepare campaign")(hooks.context);
        } else {
            return finish_saved(game, output, hooks, false);
        }
        if (game.match_phase == k_phase_three)
            need(hooks.note_skirmish, "note skirmish")(hooks.context);
        options.side = need(hooks.read_number, "read number")(hooks.context, script, "Side", 0);
        need(hooks.set_campaign, "set campaign")(hooks.context, game.mission, campaign);
        if (need(hooks.mission_ready, "mission ready")(hooks.context, game.mission) == 0)
            return finish_saved(game, output, hooks, true);
        if (need(hooks.count_campaign_files, "count campaign files")(hooks.context) != 0) {
            BookRef* book = need(hooks.current_book, "current book")(hooks.context);
            const char* book_name = "";
            if (book->name != nullptr)
                book_name = book->name;
            if (!same_book(campaign, book_name)) {
                const char* label = need(hooks.lookup, "lookup")(hooks.context, campaign);
                const char* profile = "";
                if (profile_name != nullptr)
                    profile = profile_name;
                need(hooks.select_book, "select book")(hooks.context, profile, label);
            }
        }
    }
    kind = mission_kind(hooks, game);
    if (kind == k_kind_skirmish) {
        if (need(hooks.has_iron_plague, "iron plague")(hooks.context) == 0) {
            int32_t opened =
                need(hooks.open_section, "open section")(hooks.context, script, "CreonUnits");
            if (opened != 0 &&
                need(hooks.has_key, "has key")(hooks.context, script, "CreonUnits") != 0)
                return finish_saved(game, output, hooks, false);
            need(hooks.open_section, "open section")(hooks.context, script, "summary");
        }
        if (game.match_phase == k_phase_three)
            need(hooks.note_skirmish, "note skirmish")(hooks.context);
        options.side = need(hooks.read_number, "read number")(hooks.context, script, "Side", 0);
    }
    const char* mission = need(hooks.read_text, "read text")(hooks.context, script, "Mission", 0);
    if (missing_text(mission))
        return finish_saved(game, output, hooks, true);
    if (need(hooks.mission_exists, "mission exists")(hooks.context, game.mission, mission) == 0)
        return finish_saved(game, output, hooks, true);
    if (mission_kind(hooks, game) == k_kind_skirmish) {
        need(hooks.open_section, "open section")(hooks.context, script, "summary");
        game.player_count = static_cast<uint16_t>(
            need(hooks.read_number, "read number")(hooks.context, script, "Players", 0)
        );
        options.monarch_death =
            need(hooks.read_number, "read number")(hooks.context, script, "CommanderDeath", 1);
        options.random_start_locations = static_cast<uint8_t>(
            need(hooks.read_number, "read number")(hooks.context, script, "Location", 1) == 1
        );
        options.mapping_on = static_cast<uint8_t>(
            need(hooks.read_number, "read number")(hooks.context, script, "Mapping", 1) == 1
        );
        options.los_on = static_cast<uint8_t>(
            need(hooks.read_number, "read number")(hooks.context, script, "LineOfSight", 1) == 1
        );
    }
    need(hooks.open_section, "open section")(hooks.context, script, "Summary");
    if (need(hooks.has_key, "has key")(hooks.context, script, "maxunits") != 0) {
        int32_t units =
            need(hooks.read_number, "read number")(hooks.context, script, "maxunits", 0);
        need(hooks.apply_max_units, "apply max units")(hooks.context, units);
    }
    KingdomsWindow* battle =
        need(hooks.find_window, "find window")(hooks.context, "BattleMenu", "Panel");
    if (battle != nullptr) {
        need(hooks.destroy_node, "destroy node")(hooks.context, battle);
        need(hooks.discard_window, "discard window")(hooks.context, battle, 1);
    }
    KingdomsWindow* bod = need(hooks.find_window, "find window")(hooks.context, "BOD", "Panel");
    if (bod != nullptr) {
        need(hooks.destroy_node, "destroy node")(hooks.context, bod);
        need(hooks.discard_window, "discard window")(hooks.context, bod, 1);
    }
    need(hooks.close_battle_window, "close battle window")(hooks.context);
    need(hooks.report_load, "report load")(hooks.context, 1);
    text_end(hooks);
    return 1;
}

namespace dialogs {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace dialogs

} // namespace oa::kingdoms::ui::frontend
