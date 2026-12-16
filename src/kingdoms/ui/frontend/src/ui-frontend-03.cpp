// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Screen files, help text, key bindings, leaving a battle, and the interface
// and sound options.

#include "oa/kingdoms/ui/frontend.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace oa::kingdoms::ui::frontend::screens {
namespace {

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

/// The program stops when a screen file, a control or a caption is absent.
[[noreturn]] void missing(const char* what) {
    std::fprintf(stderr, "missing %s\n", what);
    std::fflush(stderr);
    std::abort();
}

/// Folds A-Z to a-z. Other bytes stay as they are.
unsigned char fold_ascii(unsigned char value) {
    unsigned char folded = static_cast<unsigned char>(value - 0x41);
    unsigned char bias = static_cast<unsigned char>(-(folded < 0x1a));
    bias = static_cast<unsigned char>(bias & 0x20);
    folded = static_cast<unsigned char>(folded + bias);
    return static_cast<unsigned char>(folded + 0x41);
}

bool folded_equal(const char* left, const char* right) {
    for (;;) {
        const unsigned char a = fold_ascii(static_cast<unsigned char>(*left));
        const unsigned char b = fold_ascii(static_cast<unsigned char>(*right));
        if (a != b)
            return false;
        if (a == 0)
            return true;
        ++left;
        ++right;
    }
}

/// Copies at most `count - 1` bytes and writes a terminator when `count` is positive.
void copy_limited(char* dest, const char* source, int count) {
    if (count < 1)
        return;
    int index = 0;
    const int last = count - 1;
    while (index != last) {
        if (source[index] == 0)
            break;
        dest[index] = source[index];
        ++index;
    }
    dest[index] = 0;
}

void append_limited(char* dest, uint32_t capacity, const char* source) {
    uint32_t used = 0;
    while (dest[used] != 0)
        ++used;
    if (used >= capacity)
        return;
    copy_limited(dest + used, source, static_cast<int>(capacity - used));
}

void store_token(
    KingdomsStringObject& line,
    char* scratch,
    const char* keyword,
    const char* caption,
    const ScreenHooks& hooks
) {
    if (caption == nullptr)
        missing("help text");
    char* token = help_keyword_token(scratch, keyword, caption);
    if (token == nullptr)
        missing("help text");
    uint32_t length = 0;
    while (token[length] != 0)
        ++length;
    if (!need(hooks.reserve_text, "reserve text")(hooks.context, line, length, 1))
        return;
    char* dest = need(hooks.text_of, "text of")(hooks.context, line);
    if (dest == nullptr)
        missing("help text");
    std::memcpy(dest, token, length);
    dest[length] = 0;
    line.length = length;
}

void clear_help_words(HelpPrefix& panel) {
    panel.enter.characters = 0;
    panel.enter.length = 0;
    panel.enter.capacity = 0;
    panel.escape.characters = 0;
    panel.escape.length = 0;
    panel.escape.capacity = 0;
}

void mark_help_lines(HelpPrefix& panel, uint32_t flag) {
    const auto lead = static_cast<uint8_t>(flag >> 24);
    panel.enter.lead = lead;
    panel.escape.lead = lead;
    clear_help_words(panel);
}

void screen_path(char* dest, const char* name) {
    if (name == nullptr)
        missing("screen file name");
    // The name is formatted into 256 bytes. The program writes past that bound.
    // This stops after 255 characters and writes a terminator.
    std::snprintf(dest, 256, "guis\\%s", name);
}

void copy_help_lines(HelpPrefix& panel, ScreenMenuState& menu, const ScreenHooks& hooks) {
    const oa_ref32 lock = need(hooks.text_lock, "text lock")(hooks.context);
    need(hooks.text_acquire, "text acquire")(hooks.context, lock);
    int32_t scratch = 0;
    const char* caption = need(hooks.help_caption, "help caption")(
        hooks.context, lock, static_cast<oa_ref32>(panel.window.help_text), &scratch
    );
    store_token(panel.enter, menu.help_scratch, "enter", caption, hooks);
    store_token(panel.escape, menu.help_scratch, "esc", caption, hooks);
    need(hooks.release_caption, "release caption")(hooks.context, caption);
    need(hooks.clear_caption, "clear caption")(hooks.context, panel.window, 0);
    const oa_ref32 again = need(hooks.text_lock, "text lock")(hooks.context);
    need(hooks.text_release, "text release")(hooks.context, again);
}

KingdomsWindow* replace_help(HelpPrefix& panel, ScreenMenuState& menu, const ScreenHooks& hooks) {
    KingdomsWindow* found =
        need(hooks.find_child, "find child")(hooks.context, &panel.window, "HelpText", "Static");
    if (found == nullptr)
        return nullptr;
    KingdomsWindow* created = need(hooks.make_static, "make static")(hooks.context, 0x79);
    if (created == nullptr)
        return nullptr;
    build_help_static(*created, *found, menu, hooks);
    return created;
}

void open_help_file(
    HelpPrefix& panel,
    const char* name,
    bool dialog,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    ScreenFile file{};
    open_named_screen_file(file, name, hooks);
    int32_t scratch = 0;
    need(hooks.prepare_load, "prepare load")(hooks.context, file.stream, &scratch);
    if (dialog)
        need(hooks.load_dialog, "load dialog")(hooks.context, panel.window, file.stream);
    else
        need(hooks.load_panel, "load panel")(hooks.context, panel.window, file.stream);
    replace_help(panel, menu, hooks);
    need(hooks.set_active, "set active")(hooks.context, panel.window, 0);
    close_screen_file(file, hooks);
}

void hold_slot(int32_t& slot, uint32_t code, const ScreenHooks& hooks) {
    const auto table = need(hooks.cursors, "cursors")(hooks.context);
    profiles::ui_hold_cursor(slot, table, code, hooks.cursor);
}

void hold_on_stack(const ScreenHooks& hooks, int32_t code) {
    if (hooks.hold_frame_cursor) {
        hooks.hold_frame_cursor(hooks.context, static_cast<uint32_t>(code));
        return;
    }
    int32_t saved = 0;
    hold_slot(saved, static_cast<uint32_t>(code), hooks);
}

void hold_heap(oa_ref32 block, uint32_t code, const ScreenHooks& hooks) {
    char* raw = need(hooks.bytes_of, "bytes of")(hooks.context, block);
    int32_t slot = 0;
    std::memcpy(&slot, raw, sizeof slot);
    hold_slot(slot, code, hooks);
    std::memcpy(raw, &slot, sizeof slot);
}

void apply_stack(const ScreenHooks& hooks) {
    need(hooks.apply_cursor, "apply cursor")(hooks.context, 0);
}

void show_placed(KingdomsWindow& window, const KingdomsGame& game, const ScreenHooks& hooks) {
    // The program passes 1. The view size sits in an unnamed block, so the caller supplies it.
    const profiles::ViewSize view = need(hooks.view_size, "view size")(hooks.context);
    if (game.match_phase == 3)
        profiles::ui_center_in_play_area(window, view, hooks.windows);
    else
        profiles::ui_center_in_view(window, view, hooks.windows);
}

void place_on_guide(KingdomsWindow& page, KingdomsWindow* guide, const ScreenHooks& hooks) {
    const oa_ref32 child =
        guide == nullptr ? 0 : need(hooks.identify, "identify")(hooks.context, guide);
    need(hooks.set_active, "set active")(hooks.context, page, child);
    if (guide == nullptr)
        missing("placement guide");
    need(hooks.place, "place")(hooks.context, page, guide->left, guide->top);
}

uint32_t shield_word(uint32_t flags) {
    return (flags >> 1) & 0xffffff01u;
}

void release_held(oa_ref32 held, const ScreenHooks& hooks) {
    if (held == 0)
        return;
    need(hooks.release_desktop, "release desktop")(hooks.context, held);
    need(hooks.free_object, "free object")(hooks.context, held);
}

SessionView& online_session(const ScreenMenuState& menu, const ScreenHooks& hooks) {
    if (menu.service == 0)
        missing("online session");
    return need(hooks.session, "session")(hooks.context, menu.service);
}

void build_main_menu(ScreenMenuState& menu, const ScreenHooks& hooks) {
    if (hooks.restore_menu) {
        hooks.restore_menu(hooks.context);
        return;
    }
    HelpPrefix* menu_page = need(hooks.make_menu, "make menu")(hooks.context, 0x99);
    if (menu_page == nullptr)
        return;
    build_panel_from_file(*menu_page, "MainMenu1.gui", 1, menu, hooks);
    menu_page->window.calls = hooks.menu_calls;
    need(hooks.choose_skirmish, "choose skirmish")(hooks.context, *menu_page);
}

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

ScreenFile& clear_screen_file(ScreenFile& file) {
    file.bytes = 0;
    file.stream = 0;
    return file;
}

void read_screen_file(ScreenFile& file, const char* name, const ScreenHooks& hooks) {
    char path[256];
    screen_path(path, name);
    const uint32_t size = need(hooks.file_size, "file size")(hooks.context, path);
    if (size == 0)
        missing("screen file");
    const oa_ref32 bytes = need(hooks.take_bytes, "take bytes")(hooks.context, size);
    file.bytes = bytes;
    need(hooks.read_file, "read file")(hooks.context, path, bytes, 0, size);
    const oa_ref32 stream = need(hooks.make_stream, "make stream")(hooks.context, 0x90);
    if (stream == 0) {
        file.stream = 0;
        return;
    }
    need(hooks.open_stream, "open stream")(hooks.context, stream, bytes, size, 3, 0);
    file.stream = stream;
}

ScreenFile& open_named_screen_file(ScreenFile& file, const char* name, const ScreenHooks& hooks) {
    clear_screen_file(file);
    read_screen_file(file, name, hooks);
    return file;
}

void close_screen_file(ScreenFile& file, const ScreenHooks& hooks) {
    need(hooks.finish_stream, "finish stream")(hooks.context, file.stream);
    if (file.stream != 0)
        need(hooks.destroy_stream, "destroy stream")(hooks.context, file.stream, 1);
    need(hooks.release_bytes, "release bytes")(hooks.context, file.bytes);
}

char* help_keyword_token(char* scratch, const char* keyword, const char* text) {
    for (int index = 0; index != k_help_chars; ++index) {
        const char byte = text[index];
        scratch[index] = byte;
        if (byte == 0) {
            for (int pad = index + 1; pad < k_help_chars; ++pad)
                scratch[pad] = 0;
            break;
        }
    }
    auto next_token = [](char*& cursor) -> char* {
        while (*cursor == '#')
            ++cursor;
        if (*cursor == 0)
            return nullptr;
        char* start = cursor;
        while (*cursor != 0 && *cursor != '#')
            ++cursor;
        if (*cursor == '#') {
            *cursor = 0;
            ++cursor;
        }
        return start;
    };
    char* cursor = scratch;
    char* token = next_token(cursor);
    while (token != nullptr) {
        char* next = next_token(cursor);
        if (folded_equal(token, keyword))
            return next;
        token = next;
    }
    scratch[0] = 0;
    return scratch;
}

void click_control(KingdomsWindow* control, const ScreenHooks& hooks) {
    if (control == nullptr)
        return;
    need(hooks.deliver_click, "deliver click")(
        hooks.context, *control, 0x201, control->left, control->top
    );
    need(hooks.deliver_click, "deliver click")(
        hooks.context, *control, 0x202, control->left, control->top
    );
}

HelpPrefix& build_empty_panel(HelpPrefix& panel, const ScreenHooks& hooks) {
    need(hooks.construct_panel, "construct panel")(hooks.context, panel.window);
    // The program stores the uninitialised top byte of this. The engine stores 0.
    panel.enter.lead = 0;
    panel.escape.lead = 0;
    clear_help_words(panel);
    panel.window.calls = hooks.panel_calls;
    return panel;
}

HelpPrefix& ui_submit_help_line(
    HelpPrefix& panel,
    const char* name,
    uint32_t flag,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    oa_ref32 held = 0;
    if (static_cast<uint8_t>(flag) != 0) {
        held = need(hooks.take_bytes, "take bytes")(hooks.context, 4);
        if (held != 0)
            hold_heap(held, 0x14, hooks);
        else
            held = 0;
    }
    open_help_file(panel, name, false, menu, hooks);
    panel.window.enabled = 1;
    copy_help_lines(panel, menu, hooks);
    if (held != 0) {
        need(hooks.apply_cursor, "apply cursor")(hooks.context, held);
        need(hooks.free_object, "free object")(hooks.context, held);
    }
    return panel;
}

HelpPrefix& build_panel_from_file(
    HelpPrefix& panel,
    const char* name,
    uint32_t flag,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    need(hooks.construct_panel, "construct panel")(hooks.context, panel.window);
    mark_help_lines(panel, flag);
    panel.window.calls = hooks.panel_calls;
    ui_submit_help_line(panel, name, flag, menu, hooks);
    return panel;
}

int32_t activate_help_key(
    HelpPrefix& panel, const KeyPress* press, ScreenMenuState&, const ScreenHooks& hooks
) {
    if (press == nullptr)
        return 0;
    if (press->key == 0x0d && panel.enter.length != 0) {
        const char* name = need(hooks.text_of, "text of")(hooks.context, panel.enter);
        if (name == nullptr)
            name = "";
        KingdomsWindow* found =
            need(hooks.find_child, "find child")(hooks.context, &panel.window, name, nullptr);
        click_control(found, hooks);
    } else if (press->key == 0x1b && panel.escape.length != 0) {
        const char* name = need(hooks.text_of, "text of")(hooks.context, panel.escape);
        if (name == nullptr)
            name = "";
        KingdomsWindow* found =
            need(hooks.find_child, "find child")(hooks.context, &panel.window, name, nullptr);
        click_control(found, hooks);
    }
    return need(hooks.handle_command, "handle command")(hooks.context, panel.window, *press);
}

HelpDialog& build_empty_dialog(
    HelpDialog& dialog, uint32_t first, uint32_t second, uint32_t third, const ScreenHooks& hooks
) {
    need(hooks.construct_dialog, "construct dialog")(hooks.context, dialog.help.window);
    mark_help_lines(dialog.help, first);
    dialog.count_when_open = static_cast<uint8_t>(first);
    dialog.place_when_open = static_cast<uint8_t>(second);
    dialog.kept = 1;
    dialog.dismiss_on_close = static_cast<uint8_t>(third);
    dialog.help.window.calls = hooks.dialog_calls;
    dialog.brush = need(hooks.create_brush, "create brush")(hooks.context, 0, 0, 0, 0x80);
    return dialog;
}

HelpDialog& ui_commit_help_text(
    HelpDialog& dialog,
    const char* name,
    KingdomsGame& game,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    ++menu.open_dialogs;
    if (dialog.count_when_open != 0)
        ++menu.counted_dialogs;
    hold_on_stack(hooks, 0x14);
    ScreenFile file{};
    open_named_screen_file(file, name, hooks);
    int32_t scratch = 0;
    need(hooks.prepare_load, "prepare load")(hooks.context, file.stream, &scratch);
    need(hooks.load_dialog, "load dialog")(hooks.context, dialog.help.window, file.stream);
    replace_help(dialog.help, menu, hooks);
    need(hooks.set_active, "set active")(hooks.context, dialog.help.window, 0);
    if (dialog.place_when_open != 0)
        show_placed(dialog.help.window, game, hooks);
    count_opening_dialog(dialog, menu, hooks);
    copy_help_lines(dialog.help, menu, hooks);
    close_screen_file(file, hooks);
    apply_stack(hooks);
    return dialog;
}

HelpDialog& build_dialog_from_file(
    HelpDialog& dialog,
    const char* name,
    uint32_t first,
    uint32_t second,
    uint32_t third,
    KingdomsGame& game,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    need(hooks.construct_dialog, "construct dialog")(hooks.context, dialog.help.window);
    mark_help_lines(dialog.help, first);
    dialog.count_when_open = static_cast<uint8_t>(first);
    dialog.place_when_open = static_cast<uint8_t>(second);
    dialog.dismiss_on_close = static_cast<uint8_t>(third);
    dialog.kept = 1;
    dialog.help.window.calls = hooks.dialog_calls;
    ui_commit_help_text(dialog, name, game, menu, hooks);
    dialog.brush = need(hooks.create_brush, "create brush")(hooks.context, 0, 0, 0, 0x80);
    return dialog;
}

void close_dialog(HelpDialog& dialog, ScreenMenuState& menu, const ScreenHooks& hooks) {
    dialog.help.window.calls = hooks.dialog_calls;
    const uint8_t showing =
        need(hooks.parent_enabled, "parent enabled")(hooks.context, dialog.help.window);
    if (showing != 0)
        --menu.open_dialogs;
    if (dialog.count_when_open != 0) {
        const uint8_t showing_again =
            need(hooks.parent_enabled, "parent enabled")(hooks.context, dialog.help.window);
        if (showing_again != 0)
            --menu.counted_dialogs;
    }
    need(hooks.release_brush, "release brush")(hooks.context, dialog.brush);
    if (dialog.dismiss_on_close != 0) {
        const oa_ref32 lock = need(hooks.text_lock, "text lock")(hooks.context);
        need(hooks.text_acquire, "text acquire")(hooks.context, lock);
        WindowStack* stack = need(hooks.window_stack, "window stack")(hooks.context);
        if (stack == nullptr)
            missing("window stack");
        oa_ref32 focus = 0;
        if (stack->begin != stack->end) {
            const oa_ref32 owner = need(hooks.focus_owner, "focus owner")(hooks.context, *stack);
            focus = need(hooks.ask_focus, "ask focus")(hooks.context, owner, dialog.help.window, 0);
        }
        need(hooks.swap_focus, "swap focus")(hooks.context, *stack, focus);
        const oa_ref32 again = need(hooks.text_lock, "text lock")(hooks.context);
        need(hooks.text_release, "text release")(hooks.context, again);
    }
    need(hooks.release_text, "release text")(hooks.context, dialog.help.escape);
    need(hooks.release_text, "release text")(hooks.context, dialog.help.enter);
    need(hooks.release_dialog, "release dialog")(hooks.context, dialog.help.window);
}

void count_opening_dialog(HelpDialog& dialog, ScreenMenuState& menu, const ScreenHooks& hooks) {
    const uint8_t showing =
        need(hooks.parent_enabled, "parent enabled")(hooks.context, dialog.help.window);
    if (showing == 0)
        ++menu.open_dialogs;
    if (dialog.count_when_open != 0) {
        const uint8_t showing_again =
            need(hooks.parent_enabled, "parent enabled")(hooks.context, dialog.help.window);
        if (showing_again == 0)
            ++menu.counted_dialogs;
    }
    dialog.help.window.enabled = 1;
}

oa_ref32& open_widget_file(oa_ref32& widget, const char* name, const ScreenHooks& hooks) {
    widget = 0;
    ScreenFile file{};
    open_named_screen_file(file, name, hooks);
    need(hooks.build_widget, "build widget")(hooks.context, file.stream, widget);
    close_screen_file(file, hooks);
    return widget;
}

KingdomsWindow& build_group_box(KingdomsWindow& group, const char* name, const ScreenHooks& hooks) {
    need(hooks.construct_group, "construct group")(hooks.context, group);
    group.calls = hooks.group_calls;
    ScreenFile file{};
    open_named_screen_file(file, name, hooks);
    int32_t scratch = 0;
    need(hooks.prepare_load, "prepare load")(hooks.context, file.stream, &scratch);
    need(hooks.load_group, "load group")(hooks.context, group, file.stream);
    need(hooks.set_active, "set active")(hooks.context, group, 0);
    group.enabled = 1;
    close_screen_file(file, hooks);
    return group;
}

void ui_open_confirm_box(
    ConfirmDialog& dialog,
    KingdomsGame& game,
    const char* text_id,
    uint32_t flags,
    oa_ref32 on_choice,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    dialog.on_choice = on_choice;
    const auto buttons = static_cast<uint8_t>(flags);
    const char* file_name = nullptr;
    if ((buttons & 1) != 0)
        file_name = "Ok.gui";
    else if ((buttons & 2) != 0)
        file_name = "OkCancel.gui";
    else if ((buttons & 4) != 0)
        file_name = "YesNo.gui";
    if (file_name != nullptr)
        ui_commit_help_text(dialog.dialog, file_name, game, menu, hooks);
    KingdomsWindow* message = need(hooks.find_child, "find child")(
        hooks.context, &dialog.dialog.help.window, "Message", "Static"
    );
    if (message == nullptr)
        missing("confirm message");
    const char* looked = need(hooks.lookup, "lookup")(hooks.context, text_id);
    if (looked == nullptr)
        missing("confirm text");
    uint32_t length = 0;
    while (looked[length] != 0)
        ++length;
    const uint32_t bytes = length + 1;
    const oa_ref32 block = need(hooks.take_bytes, "take bytes")(hooks.context, bytes);
    if (block == 0)
        missing("confirm text");
    char* copy = need(hooks.bytes_of, "bytes of")(hooks.context, block);
    std::memcpy(copy, looked, bytes);
    expand_help_newlines(copy);
    need(hooks.set_caption, "set caption")(hooks.context, *message, copy, 0x10);
    need(hooks.release_bytes, "release bytes")(hooks.context, block);
    need(hooks.set_active, "set active")(hooks.context, dialog.dialog.help.window, 0);
    count_opening_dialog(dialog.dialog, menu, hooks);
    show_placed(dialog.dialog.help.window, game, hooks);
    const oa_ref32 cursor_bytes = need(hooks.take_bytes, "take bytes")(hooks.context, 4);
    if (cursor_bytes != 0) {
        hold_heap(cursor_bytes, 0x13, hooks);
        dialog.cursor_mark = cursor_bytes;
    } else {
        dialog.cursor_mark = 0;
    }
    const oa_ref32 lock = need(hooks.text_lock, "text lock")(hooks.context);
    need(hooks.text_acquire, "text acquire")(hooks.context, lock);
    need(hooks.show_cursor, "show cursor")(hooks.context);
    const oa_ref32 again = need(hooks.text_lock, "text lock")(hooks.context);
    need(hooks.text_release, "text release")(hooks.context, again);
}

void expand_help_newlines(char* text) {
    while (*text != 0) {
        if (text[0] == '\\' && text[1] == 'n') {
            text[0] = '\r';
            text[1] = '\n';
        }
        ++text;
    }
}

void build_help_static(
    KingdomsWindow& created,
    KingdomsWindow& replaced,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    need(hooks.construct_static, "construct static")(hooks.context, created);
    created.calls = hooks.help_calls;
    const oa_ref32 stream = need(hooks.begin_help_stream, "begin help stream")(hooks.context);
    int32_t scratch = 0;
    need(hooks.prepare_load, "prepare load")(hooks.context, stream, &scratch);
    need(hooks.load_static, "load static")(hooks.context, created, stream);
    need(hooks.set_active, "set active")(hooks.context, created, replaced.parent);
    need(hooks.set_control_name, "set control name")(hooks.context, created, "");
    need(hooks.destroy_node, "destroy node")(hooks.context, replaced);
    need(hooks.destroy_control, "destroy control")(hooks.context, replaced, 1);
    ++menu.help_statics;
    need(hooks.close_help_stream, "close help stream")(hooks.context, stream);
}

void collapse_key_label(char* text) {
    if (text == nullptr)
        missing("key phrase");
    std::string collapsed;
    bool spaced = false;
    if (text[0] != 0) {
        const char* cursor = text;
        for (;;) {
            const char byte = *cursor;
            if (byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n') {
                if (!spaced) {
                    collapsed.push_back(' ');
                    spaced = true;
                }
            } else {
                collapsed.push_back(byte);
                spaced = false;
            }
            const char ahead = cursor[1];
            ++cursor;
            if (ahead == 0)
                break;
        }
    }
    if (!collapsed.empty() && collapsed.back() == ',')
        collapsed.pop_back();
    std::memcpy(text, collapsed.c_str(), collapsed.size() + 1);
}

char* expand_key_phrase(const char* text, ScreenMenuState&, const ScreenHooks& hooks) {
    if (text == nullptr)
        missing("key phrase");
    uint32_t length = 0;
    while (text[length] != 0)
        ++length;
    const uint32_t capacity = length * 3;
    char* output = need(hooks.reserve_phrase, "reserve phrase")(hooks.context, capacity);
    if (output == nullptr)
        missing("key phrase");
    // One past the terminator stays 0, which is what ends the scan.
    std::string temporary(static_cast<std::size_t>(length) + 1, '\0');
    if (length != 0)
        std::memcpy(temporary.data(), text, length);
    collapse_key_label(temporary.data());
    if (temporary[0] == 0)
        return output;
    char* local = temporary.data();
    char* word = local;
    char byte = 0;
    do {
        byte = *local;
        if (byte == ' ' || byte == ',' || byte == 0) {
            *local = 0;
            const char* label = need(hooks.lookup, "lookup")(hooks.context, word);
            if (label == nullptr)
                missing("key phrase");
            append_limited(output, capacity, label);
            if (byte == ' ')
                append_limited(output, capacity, " ");
            else if (byte == ',')
                append_limited(output, capacity, ", ");
            local = local + 1;
            word = local;
        }
        byte = *local;
        local = local + 1;
    } while (byte != 0);
    return output;
}

void ui_fill_key_binding_row(
    KeyBindingsPage& page, const char* key, const char* function_text, const ScreenHooks& hooks
) {
    if ((page.stream_status & 6) == 0)
        need(hooks.prepare_key_row, "prepare key row")(hooks.context, page);
    KingdomsWindow* row = need(hooks.make_key_row, "make key row")(hooks.context, page);
    if (row == nullptr)
        missing("key row");
    KingdomsWindow* key_label =
        need(hooks.find_child, "find child")(hooks.context, row, "Key", "Static");
    KingdomsWindow* function_label =
        need(hooks.find_child, "find child")(hooks.context, row, "Function", "Static");
    if (key_label == nullptr || function_label == nullptr)
        missing("key row");
    need(hooks.set_caption, "set caption")(hooks.context, *key_label, key, 1);
    need(hooks.set_caption, "set caption")(hooks.context, *function_label, function_text, 1);
    KingdomsWindow* list = need(hooks.find_child, "find child")(
        hooks.context, &page.help.window, "KeyMapList", "ListBox"
    );
    if (list == nullptr)
        missing("key map list");
    KingdomsListBox& box = need(hooks.list_box, "list box")(
        hooks.context, need(hooks.identify, "identify")(hooks.context, list)
    );
    need(hooks.place_row, "place row")(hooks.context, box, *row);
}

KeyBindingsPage& build_key_bindings(
    KeyBindingsPage& page, KingdomsWindow& parent, ScreenMenuState& menu, const ScreenHooks& hooks
) {
    build_panel_from_file(page.help, "KeyBindings.gui", 1, menu, hooks);
    page.stream_status = need(hooks.install_key_stream, "install key stream")(hooks.context, page);
    page.help.window.calls = hooks.keys_calls;
    KingdomsWindow* guide = need(hooks.find_child, "find child")(
        hooks.context, &parent, "PanelPlacementGuide", "GroupBox"
    );
    place_on_guide(page.help.window, guide, hooks);
    KingdomsWindow* templ = need(hooks.find_child, "find child")(
        hooks.context, &page.help.window, "KeyMapTemplate", "GroupBox"
    );
    need(hooks.write_template, "write template")(hooks.context, page, templ);
    if (templ == nullptr)
        missing("key map template");
    KingdomsWindow* function_label =
        need(hooks.find_child, "find child")(hooks.context, templ, "Function", "Static");
    if (function_label == nullptr)
        missing("function label");
    const int32_t style = function_label->font_id;
    const int32_t width = function_label->width;
    templ->close = 1;
    KingdomsWindow* list = need(hooks.find_child, "find child")(
        hooks.context, &page.help.window, "KeyMapList", "ListBox"
    );
    if (list == nullptr)
        missing("key map list");
    KingdomsListBox& box = need(hooks.list_box, "list box")(
        hooks.context, need(hooks.identify, "identify")(hooks.context, list)
    );
    need(hooks.prepare_list, "prepare list")(hooks.context, box);
    box.hide_selection = 1;
    const int32_t count = need(hooks.key_count, "key count")(hooks.context, 0);
    for (int32_t index = 0; index < count; ++index) {
        const char* phrase = need(hooks.key_phrase, "key phrase")(hooks.context, index);
        uint32_t phrase_length = 0;
        if (phrase != nullptr) {
            while (phrase[phrase_length] != 0)
                ++phrase_length;
        }
        if (phrase_length == 0)
            continue;
        const char* label = need(hooks.key_label, "key label")(hooks.context, index);
        char* expanded = expand_key_phrase(phrase, menu, hooks);
        const oa_ref32 lock = need(hooks.text_lock, "text lock")(hooks.context);
        need(hooks.text_acquire, "text acquire")(hooks.context, lock);
        need(hooks.measure_phrase, "measure phrase")(hooks.context, lock, width, expanded, style);
        bool first = true;
        char* scan = expanded;
        while (scan != nullptr) {
            while (*scan == '\n')
                ++scan;
            if (*scan == 0)
                break;
            char* end = scan;
            while (*end != 0 && *end != '\n')
                ++end;
            char* next = nullptr;
            if (*end == '\n') {
                *end = 0;
                next = end + 1;
            }
            ui_fill_key_binding_row(page, first ? label : nullptr, scan, hooks);
            first = false;
            scan = next;
        }
        need(hooks.release_phrase, "release phrase")(hooks.context, expanded);
        const oa_ref32 again = need(hooks.text_lock, "text lock")(hooks.context);
        need(hooks.text_release, "text release")(hooks.context, again);
    }
    need(hooks.select_list, "select list")(hooks.context, box, 0);
    return page;
}

void ui_handle_leave_match_clicks(
    LeaveDialog& dialog,
    const messages::ControlClick& hit,
    KingdomsGame& game,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    auto named = [&](const char* name) {
        return need(hooks.widget_named, "widget named")(hooks.context, hit.source, name) != 0;
    };
    if (named("ExitToWindows")) {
        hold_on_stack(hooks, 0x14);
        game.link_flags = static_cast<uint16_t>(game.link_flags | 2u);
        if (dialog.held != 0) {
            release_held(dialog.held, hooks);
            dialog.held = 0;
        }
        dialog.dialog.help.window.close = 1;
        need(hooks.leave_windows, "leave windows")(hooks.context);
        apply_stack(hooks);
        return;
    }
    if (named("ExitToMainMenu")) {
        hold_on_stack(hooks, 0x14);
        game.link_flags = static_cast<uint16_t>(game.link_flags | 2u);
        if (dialog.held != 0) {
            release_held(dialog.held, hooks);
            dialog.held = 0;
        }
        dialog.dialog.help.window.close = 1;
        need(hooks.restore_display, "restore display")(hooks.context);
        if (menu.lobbied == 1) {
            if (need(hooks.launched_online, "launched online")(hooks.context) != 0) {
                need(hooks.prepare_online_exit, "prepare online exit")(hooks.context);
                SessionView& online = online_session(menu, hooks);
                uint8_t identity[sizeof(online.identity)];
                std::memcpy(identity, online.identity, sizeof identity);
                need(hooks.post_identity, "post identity")(hooks.context, online.token, identity);
                online.active = 0;
            }
            SessionView& session = online_session(menu, hooks);
            if (session.kind == 2) {
                if ((menu.service_flags & 1u) != 0) {
                    const oa_ref32 shields =
                        need(hooks.take_bytes, "take bytes")(hooks.context, 0x120);
                    if (shields != 0)
                        need(hooks.show_shields, "show shields")(
                            hooks.context, shields, shield_word(menu.service_flags)
                        );
                    dialog.dialog.help.window.close = 1;
                    apply_stack(hooks);
                    return;
                }
                const oa_ref32 console = need(hooks.take_bytes, "take bytes")(hooks.context, 0x219);
                if (console != 0) {
                    need(hooks.war_console, "war console")(
                        hooks.context, console, session.side, 0, 1
                    );
                    apply_stack(hooks);
                    return;
                }
                apply_stack(hooks);
                return;
            }
            need(hooks.logout, "logout")(hooks.context);
            need(hooks.open_update_console, "open update console")(hooks.context);
            apply_stack(hooks);
            return;
        }
        build_main_menu(menu, hooks);
        apply_stack(hooks);
        return;
    }
    if (named("Restart")) {
        hold_on_stack(hooks, 0x14);
        dialog.dialog.help.window.close = 1;
        game.restart = 1;
        apply_stack(hooks);
        return;
    }
    if (named("Cancel"))
        dialog.dialog.help.window.close = 1;
}

void ui_confirm_surrender(
    ConfirmDialog& dialog,
    KingdomsGame& game,
    int32_t choice,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    build_empty_dialog(dialog.dialog, 1, 1, 1, hooks);
    dialog.after_dialog = 0;
    dialog.desktop_query = 0;
    dialog.cursor_hold = 0;
    dialog.dialog.help.window.calls = hooks.surrender_calls;
    menu.surrender_open = 1;
    menu.surrender_choice = choice;
    const char* key = nullptr;
    if (choice == 0)
        key = "SURRENDER_BATTLE_TO_WINDOWS";
    else if (choice == 1)
        key = (menu.lobby_battle & 1) == 0 ? "SURRENDER_TO_MAIN_MENU"
                                           : "EXIT_BATTLE_FROM_LOBBIED_GAME";
    if (key != nullptr) {
        const char* text = need(hooks.lookup, "lookup")(hooks.context, key);
        ui_open_confirm_box(dialog, game, text, 4, hooks.on_choice, menu, hooks);
    }
    if (game.match_phase == 3) {
        const oa_ref32 block = need(hooks.take_bytes, "take bytes")(hooks.context, 8);
        if (block != 0)
            dialog.desktop_query =
                need(hooks.query_desktop, "query desktop")(hooks.context, block, 0, 1, 1, 1);
        else
            dialog.desktop_query = 0;
    }
    if (game.match_phase == 1 || game.match_phase == 2) {
        need(hooks.show_cursor, "show cursor")(hooks.context);
        const oa_ref32 block = need(hooks.take_bytes, "take bytes")(hooks.context, 4);
        if (block != 0) {
            hold_heap(block, 0x13, hooks);
            dialog.cursor_hold = block;
        } else {
            dialog.cursor_hold = 0;
        }
    }
}

void open_surrender_once(
    KingdomsGame& game, int32_t choice, ScreenMenuState& menu, const ScreenHooks& hooks
) {
    if (menu.surrender_open != 0)
        return;
    ConfirmDialog* dialog = need(hooks.make_surrender, "make surrender")(hooks.context, 0xb8);
    if (dialog == nullptr)
        return;
    ui_confirm_surrender(*dialog, game, choice, menu, hooks);
}

void close_surrender_dialog(
    ConfirmDialog& dialog, KingdomsGame& game, ScreenMenuState& menu, const ScreenHooks& hooks
) {
    dialog.dialog.help.window.calls = hooks.surrender_calls;
    menu.surrender_open = 0;
    if (dialog.desktop_query != 0)
        release_held(dialog.desktop_query, hooks);
    if (game.match_phase == 1 || game.match_phase == 2)
        need(hooks.hide_cursor, "hide cursor")(hooks.context);
    if (dialog.cursor_hold != 0) {
        need(hooks.apply_cursor, "apply cursor")(hooks.context, dialog.cursor_hold);
        need(hooks.free_object, "free object")(hooks.context, dialog.cursor_hold);
    }
    need(hooks.destroy_message_box, "destroy message box")(hooks.context, dialog);
}

void ui_return_to_main_menu(
    int32_t answer, KingdomsGame& game, ScreenMenuState& menu, const ScreenHooks& hooks
) {
    if (answer != 4)
        return;
    need(hooks.dismiss_view, "dismiss view")(hooks.context, game.mission_object);
    if (menu.surrender_choice == 0) {
        game.link_flags = static_cast<uint16_t>(game.link_flags | 2u);
        need(hooks.leave_windows, "leave windows")(hooks.context);
        return;
    }
    if (menu.surrender_choice == 1) {
        need(hooks.restore_display, "restore display")(hooks.context);
        build_main_menu(menu, hooks);
    }
}

void ui_set_ingame_chat_off(InterfacePage& page, const ScreenHooks& hooks) {
    InterfaceChoices& choices =
        need(hooks.interface_choices, "interface choices")(hooks.context, page.options);
    auto bind = [&](oa_ref32 slider_ref, int32_t value) {
        KingdomsSlider& slider = need(hooks.slider, "slider")(hooks.context, slider_ref);
        need(hooks.bind_slider, "bind slider")(hooks.context, slider, value);
    };
    bind(page.game_speed, choices.game_speed);
    bind(page.scroll_speed, choices.scroll_speed - 1);
    bind(page.text_delay, choices.text_delay);
    bind(page.text_lines, choices.text_lines);
    auto label = [&](oa_ref32 control, const char* text) {
        KingdomsWindow& window = need(hooks.control, "control")(hooks.context, control);
        need(hooks.set_label, "set label")(hooks.context, window, text);
    };
    char buffer[12];
    std::snprintf(buffer, sizeof buffer, "%d", choices.game_speed - 10);
    label(page.game_speed_value, buffer);
    std::snprintf(buffer, sizeof buffer, "%d", choices.scroll_speed);
    label(page.scroll_speed_value, buffer);
    std::snprintf(buffer, sizeof buffer, "%d", choices.text_delay);
    label(page.text_delay_value, buffer);
    if (choices.text_lines == 0) {
        const char* off = need(hooks.lookup, "lookup")(hooks.context, "IN-GAME_CHAT_OFF");
        label(page.text_lines_value, off);
    } else {
        std::snprintf(buffer, sizeof buffer, "%d", choices.text_lines);
        label(page.text_lines_value, buffer);
    }
    KingdomsWindow& chat = need(hooks.control, "control")(hooks.context, page.show_chat);
    need(hooks.set_check, "set check")(hooks.context, chat, choices.show_chat != 0 ? 4 : 3);
    KingdomsWindow& interface_box =
        need(hooks.control, "control")(hooks.context, page.interface_box);
    need(hooks.set_check, "set check")(
        hooks.context, interface_box, choices.use_left_click != 0 ? 3 : 4
    );
}

InterfacePage& ui_bind_interface_options(
    InterfacePage& page,
    KingdomsWindow& parent,
    InterfaceChoices& choices,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    build_empty_panel(page.help, hooks);
    page.help.window.calls = hooks.interface_calls;
    ui_submit_help_line(page.help, "InterfaceOptions.gui", 1, menu, hooks);
    KingdomsWindow* guide = need(hooks.find_child, "find child")(
        hooks.context, &parent, "PlaceHolderForOptionPages", "GroupBox"
    );
    place_on_guide(page.help.window, guide, hooks);
    page.options = need(hooks.keep_choices, "keep choices")(hooks.context, choices);
    auto find_ref = [&](const char* name, const char* kind) {
        KingdomsWindow* control =
            need(hooks.find_child, "find child")(hooks.context, &page.help.window, name, kind);
        if (control == nullptr)
            missing("interface control");
        return need(hooks.identify, "identify")(hooks.context, control);
    };
    page.game_speed = find_ref("GameSpeed", "Slider");
    page.scroll_speed = find_ref("ScrollSpeed", "Slider");
    page.text_delay = find_ref("TextDelay", "Slider");
    page.text_lines = find_ref("TextLines", "Slider");
    page.game_speed_value = find_ref("GameSpeedVal", "Static");
    page.scroll_speed_value = find_ref("ScrollSpeedVal", "Static");
    page.text_delay_value = find_ref("TextDelayVal", "Static");
    page.text_lines_value = find_ref("TextLinesVal", "Static");
    page.show_chat = find_ref("ShowChat", "CheckBox");
    page.interface_box = find_ref("Interface", "CheckBox");
    auto set_max = [&](oa_ref32 slider_ref, int32_t maximum) {
        KingdomsSlider& slider = need(hooks.slider, "slider")(hooks.context, slider_ref);
        need(hooks.set_slider_max, "set slider max")(hooks.context, slider, maximum);
        slider.step = 1;
    };
    set_max(page.game_speed, 0x14);
    set_max(page.scroll_speed, 0x3f);
    set_max(page.text_delay, 0x14);
    set_max(page.text_lines, 0x14);
    ui_set_ingame_chat_off(page, hooks);
    return page;
}

SoundPage& ui_open_sound_options(
    SoundPage& page,
    KingdomsWindow& parent,
    SoundChoices& choices,
    ScreenMenuState& menu,
    const ScreenHooks& hooks
) {
    build_empty_panel(page.help, hooks);
    page.help.window.calls = hooks.sound_calls;
    ui_submit_help_line(page.help, "SoundOptions.gui", 1, menu, hooks);
    KingdomsWindow* guide = need(hooks.find_child, "find child")(
        hooks.context, &parent, "PlaceHolderForOptionPages", "GroupBox"
    );
    place_on_guide(page.help.window, guide, hooks);
    page.options = need(hooks.keep_sound, "keep sound")(hooks.context, choices);
    auto find_ref = [&](const char* name, const char* kind) {
        KingdomsWindow* control =
            need(hooks.find_child, "find child")(hooks.context, &page.help.window, name, kind);
        if (control == nullptr)
            missing("interface control");
        return need(hooks.identify, "identify")(hooks.context, control);
    };
    page.sound_on = find_ref("SoundOn", "CheckBox");
    page.unit_sounds = find_ref("UnitSounds", "CheckBox");
    page.volume = find_ref("SoundVolume", "Slider");
    page.volume_value = find_ref("SoundVolumeVal", "Static");
    page.loudness = 64.0f;
    page.loudness_span = 100.0f;
    KingdomsSlider& volume = need(hooks.slider, "slider")(hooks.context, page.volume);
    need(hooks.set_slider_max, "set slider max")(hooks.context, volume, 0x64);
    volume.step = 1;
    need(hooks.refresh_sound, "refresh sound")(hooks.context, page);
    return page;
}

} // namespace oa::kingdoms::ui::frontend::screens
