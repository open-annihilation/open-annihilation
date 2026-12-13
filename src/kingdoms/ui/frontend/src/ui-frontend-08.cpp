// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opening the menus: which typed paths are kept, the widget line, the sound
// loader, the front end itself, and the rendering-device list.

#include "oa/kingdoms/ui/frontend.hpp"

#include <cstdio>
#include <new>

namespace oa::kingdoms::ui::frontend {
namespace {

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

constexpr char k_path_marks[] = {
    ' ', '$', '%', '\'', '-', '_', '@', '~', '`', '!', '(', ')',
    '{', '}', '^', '#',  '&', '+', ',', ';', '=', '[', ']', '.',
};
constexpr int k_path_mark_count = 24;
constexpr unsigned char k_upper_stop = '[';
constexpr unsigned char k_upper_first = 'A';
constexpr unsigned char k_upper_last = 'Z';
constexpr unsigned char k_lower_first = 'a';
constexpr unsigned char k_lower_last = 'z';
constexpr unsigned char k_digit_first = '0';
constexpr unsigned char k_digit_last = '9';
constexpr unsigned char k_separator = '\\';
constexpr unsigned char k_colon = ':';
constexpr int k_path_state = 2;
constexpr int k_separator_state = 3;
constexpr int k_drive_state = 0;

constexpr unsigned char k_fold_bias = 0xbf;
constexpr unsigned char k_fold_span = 0x1a;
constexpr unsigned char k_fold_lower = 0x20;
constexpr unsigned char k_fold_base = 0x41;

constexpr int k_name_limit = 16;
constexpr int k_input_bytes = 33;
constexpr int k_input_tail = 32;
constexpr int k_palette_bytes = 256;
constexpr int k_palette_count = 256;
constexpr int k_line_bytes = 512;
constexpr int k_list_margin = 5;
constexpr int k_list_inset = 10;
constexpr int k_list_id = 0x29a;
constexpr int k_list_id_index = -12;
constexpr int k_extent_limit = 2000;
constexpr uint32_t k_list_style = 0x50300001u;
constexpr int k_init_message = 0x110;
constexpr int k_command_message = 0x111;
constexpr uint32_t k_font_message = 0x31;
constexpr uint32_t k_add_message = 0x180;
constexpr uint32_t k_extent_message = 0x194;
constexpr uint32_t k_select_message = 0x186;
constexpr uint32_t k_choice_message = 0x188;
constexpr int k_ok_id = 1;
constexpr int k_cancel_id = 2;
constexpr int k_double_click = 2;
constexpr int k_step_mark = 0xfe;
constexpr int k_battle_kind = 3;

bool path_mark(unsigned char character) {
    if (character < k_upper_stop && character >= k_upper_first)
        return true;
    if (character >= k_lower_first && character <= k_lower_last)
        return true;
    if (character >= k_digit_first && character <= k_digit_last)
        return true;
    for (int index = 0; index < k_path_mark_count; ++index) {
        if (static_cast<unsigned char>(k_path_marks[index]) == character)
            return true;
    }
    return false;
}

unsigned char fold_letter(unsigned char character) {
    const unsigned char biased = static_cast<unsigned char>(character + k_fold_bias);
    const unsigned char lowered =
        static_cast<unsigned char>(biased + (biased < k_fold_span ? k_fold_lower : 0));
    return static_cast<unsigned char>(lowered + k_fold_base);
}

bool text_differs_ignoring_case(const char* left, const char* right) {
    const auto* first = reinterpret_cast<const unsigned char*>(left);
    const auto* second = reinterpret_cast<const unsigned char*>(right);
    for (;;) {
        if (*first == *second) {
            if (*first == 0)
                return false;
            ++first;
            ++second;
            continue;
        }
        if (fold_letter(*first) != fold_letter(*second))
            return true;
        ++first;
        ++second;
    }
}

void copy_name(char* destination, const char* source) {
    if (source == nullptr || source[0] == '\0') {
        destination[0] = '\0';
        return;
    }
    int index = 0;
    for (; index < k_name_limit && source[index] != '\0'; ++index)
        destination[index] = source[index];
    destination[index] = '\0';
}

} // namespace

namespace startup {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace startup

bool ui_accept_path_character(const char* text) {
    if (text == nullptr || text[0] == '\0')
        return false;
    const char* cursor = text;
    while (cursor[1] != '\0')
        ++cursor;
    int state = k_path_state;
    for (;;) {
        const unsigned char character = static_cast<unsigned char>(*cursor);
        if (state == k_path_state) {
            if (character == k_separator)
                state = k_separator_state;
            else if (!path_mark(character))
                return false;
        } else if (state == k_separator_state) {
            if (character == k_colon)
                state = k_drive_state;
            else if (!path_mark(character))
                return false;
            else
                state = k_path_state;
        } else if (state == k_drive_state) {
            const bool letter = (character >= k_upper_first && character <= k_upper_last) ||
                                (character >= k_lower_first && character <= k_lower_last);
            if (!letter)
                return false;
            return cursor == text;
        } else {
            return false;
        }
        if (cursor == text)
            return false;
        --cursor;
    }
}

void ui_copy_widget_string(WidgetLabel& widget, const char* text) {
    if (text == nullptr || widget.text == text)
        return;
    widget.text = text;
}

void ui_replace_widget_text(WidgetLabel& widget, const char* text) {
    if (text == nullptr || !text_differs_ignoring_case(text, widget.text.c_str()))
        return;
    widget.text = text;
}

void ui_set_sound_loader(SoundHandler& handler, void* loader) {
    handler.loader = loader;
}

void ui_boot_scheduled_step() {
    not_implemented("run the scheduled front-end step");
}

const MainMenuMethods& main_menu_methods() {
    static const MainMenuMethods methods;
    return methods;
}

void ui_boot_frontend(
    oa::kingdoms::KingdomsGame& game,
    FrontendBootState& state,
    const FrontendBootInput& input,
    const FrontendBootHooks& hooks
) {
    void* context = hooks.context;
    state.menu_root.reset(new (std::nothrow) MenuRoot);
    if (state.menu_root) {
        MenuRoot* made =
            need(hooks.create_menu_root, "create the menu root")(context, state.menu_root.get());
        if (made != state.menu_root.get())
            state.menu_root.reset(made);
    }

    state.input_bytes.reset(new (std::nothrow) uint8_t[k_input_bytes]);
    if (state.input_bytes)
        state.input_bytes[k_input_tail] = 0;

    need(hooks.prepare, "prepare the front end")(context);
    state.view_width = need(hooks.view_width, "read the view width")(context);
    state.saved_view_width = state.view_width;
    state.view_height = need(hooks.view_height, "read the view height")(context);
    state.saved_view_height = state.view_height;
    game.restart = 0;
    need(hooks.clear_net, "clear the network")(context, 0);
    need(hooks.play_named, "play the named movie")(context, 0);
    need(hooks.scan_base, "scan the base directory")(context, game.base_dir);

    void* speed = state.menu_root ? state.menu_root->speed : nullptr;
    need(hooks.snap_speed, "snap the game speed")(context, speed);
    need(hooks.load_effect_art, "load the effect art")(context);
    need(hooks.report_audio, "report the audio")(context);
    need(hooks.alloc_movie_player, "allocate the movie player")(context);
    need(hooks.init_packets, "init the packets")(context, &game.messages[0]);
    need(hooks.register_labels, "register the labels")(context);
    need(hooks.read_render_info, "read the render info")(context);
    need(hooks.load_defs_a, "load the first definitions")(context);
    need(hooks.load_defs_b, "load the second definitions")(context);
    copy_name(state.player_name, input.player_name);
    copy_name(state.listed_name, input.listed_name);
    need(hooks.load_defs_c, "load the third definitions")(context);
    need(hooks.start_unit_files, "start the unit files")(context);

    state.fonts.reset(new (std::nothrow) FontSet);
    if (state.fonts) {
        FontSet* made = need(hooks.create_fonts, "create the fonts")(context, state.fonts.get());
        if (made != state.fonts.get())
            state.fonts.reset(made);
    }
    FontSet* fonts = state.fonts.get();

    char palette[k_palette_bytes];
    const uint32_t key = need(hooks.compose_palette, "compose the palette key")(
        context, palette, "palettes", "guipal", "PAL"
    );
    need(hooks.build_path, "build the palette path")(
        context, key, palette, "palettes", "guipal", "PAL"
    );
    {
        std::unique_ptr<uint8_t[]> file =
            need(hooks.load_palette_file, "load the palette file")(context, palette, 0);
        uint8_t* bytes = file.get();
        need(hooks.reload_fonts, "reload the fonts")(context, fonts, bytes);
        need(hooks.replace_palette, "replace the palette")(context, bytes, 0, k_palette_count);
    }

    void* platform = need(hooks.platform_object, "read the platform object")(context);
    DesktopSize* desktop = need(hooks.read_desktop, "read the desktop size")(context, platform);
    need(hooks.load_bold, "load the bold face")(
        context, fonts, 0, 0, desktop->width, desktop->height
    );
    need(hooks.forward_anims, "forward the anims")(context, fonts, "anims\\");
    void* lock = need(hooks.text_lock, "take the text lock")(context);
    need(hooks.bind_fonts, "bind the fonts")(context, lock, fonts);
    need(hooks.load_cursors, "load the cursors")(context);
    need(hooks.load_music, "load the music")(context);
    need(hooks.platform_window, "open the platform window")(context);
    need(hooks.cursor_token, "forward the cursor token")(context, input.cursor_token);
    need(hooks.forward_mission, "forward the mission")(context, fonts, game.mission_object);
    need(hooks.forward_sounds, "forward the sounds")(context, fonts, "sounds\\");
    need(hooks.open_dialogue, "open the dialogue")(context);
    void* held = need(hooks.platform_object, "read the platform object")(context);
    need(hooks.release_platform, "release the platform")(context, held);
    need(hooks.alloc_session, "allocate the session")(context);
    need(hooks.mark_step, "mark the step")(context, k_step_mark);

    state.sea_mark = 0;
    game.movie_index = 0;
    state.movie_hold[0] = 0;
    state.movie_hold[1] = 0;
    state.movie_hold[2] = 0;
    game.mission_script = 0;
    need(hooks.prepare, "prepare the front end")(context);
    need(hooks.schedule_step, "schedule the step")(context, &ui_boot_scheduled_step, 0);

    const int32_t lobby = need(hooks.lobby_names, "read the lobby names")(context);
    if (lobby == 0) {
        if (input.entered != 0) {
            need(hooks.open_hud, "open the heads-up display")(
                context, game.mission_object, &state.hud_anchor
            );
            need(hooks.clear_entered, "clear the entered flag")(context, 0);
            need(hooks.open_console, "open the console")(context);
            need(hooks.finish, "finish the front end")(context, 0);
            return;
        }
        state.main_menu.reset(new (std::nothrow) MainMenu);
        if (state.main_menu) {
            need(hooks.construct_menu, "construct the menu")(
                context, state.main_menu.get(), "MainMenu1.gui", 0
            );
            state.main_menu->methods = &main_menu_methods();
            need(hooks.choose_skirmish, "choose the skirmish")(context, state.main_menu.get());
        }
        if (input.skip_logo == 0) {
            need(hooks.play_logo, "play the logo")(context, input.movie_player, "Movies\\logo.bik");
        }
        need(hooks.finish, "finish the front end")(context, 0);
        return;
    }

    game.send_enable = static_cast<uint8_t>(game.send_enable | OA_KINGDOMS_SEND_ENABLE);
    state.join_word = static_cast<uint16_t>(state.join_word | 1u);
    const int32_t explained = need(hooks.explain_join, "explain the join")(
        context,
        input.join_words[0],
        input.join_words[1],
        input.join_words[2],
        input.join_words[3],
        game.local_seat,
        0
    );
    if (explained == 0) {
        need(hooks.report_join, "report the join")(context, "Unable to join game");
        need(hooks.finish, "finish the front end")(context, 0);
        return;
    }
    need(hooks.open_hud, "open the heads-up display")(
        context, game.mission_object, &state.hud_anchor
    );
    state.battle_menu.reset(new (std::nothrow) BattleMenu);
    if (state.battle_menu) {
        need(hooks.open_battle, "open the battle menu")(
            context, state.battle_menu.get(), k_battle_kind, 0
        );
    }
    need(hooks.finish, "finish the front end")(context, 0);
}

int32_t ui_choose_render_device(
    void* window,
    int32_t message,
    uint32_t parameter,
    RenderDeviceList* devices,
    RenderChoice& choice,
    const RenderDialogHooks& hooks
) {
    void* context = hooks.context;
    if (message == k_init_message) {
        need(hooks.set_title, "set the window title")(
            context, window, "Choose a rendering device:"
        );
        choice.devices = devices;
        int32_t right = 0;
        int32_t bottom = 0;
        need(hooks.client_size, "read the client size")(context, window, &right, &bottom);
        void* instance = devices == nullptr ? nullptr : devices->instance;
        void* list = need(hooks.create_list, "create the list")(
            context,
            window,
            "LISTBOX",
            k_list_style,
            k_list_margin,
            k_list_margin,
            right - k_list_inset,
            bottom - k_list_inset,
            instance
        );
        choice.list_window = list;
        need(hooks.set_list_id, "set the list id")(context, list, k_list_id_index, k_list_id);
        void* dc = need(hooks.device_context, "open the device context")(context, list);
        const intptr_t font =
            need(hooks.send, "send the list message")(context, list, k_font_message, 0, 0);
        void* previous =
            need(hooks.select_font, "select the font")(context, dc, reinterpret_cast<void*>(font));
        int32_t average = 0;
        need(hooks.metrics, "read the text metrics")(context, dc, &average);
        int32_t width = 0;
        const RenderDeviceOps* ops = devices == nullptr ? nullptr : devices->ops;
        for (;;) {
            const int32_t another =
                ops == nullptr ? 0 : need(ops->more, "read the next device")(devices);
            if (another == 0) {
                need(hooks.select_font, "select the font")(context, dc, previous);
                need(hooks.release_dc, "release the device context")(context, list, dc);
                need(hooks.send, "send the list message")(
                    context, list, k_extent_message, static_cast<uintptr_t>(width), 0
                );
                need(hooks.send, "send the list message")(context, list, k_select_message, 0, 0);
                return 1;
            }
            const char* label = need(ops->label, "read the device label")(devices);
            const char* kind = need(ops->kind, "read the device kind")(devices);
            char line[k_line_bytes];
            std::snprintf(line, sizeof line, "%s: %s", kind, label);
            need(hooks.send, "send the list message")(
                context, list, k_add_message, 0, reinterpret_cast<intptr_t>(line)
            );
            int32_t count = 0;
            while (line[count] != '\0')
                ++count;
            int32_t measured = 0;
            if (need(hooks.extent, "measure the text")(context, dc, line, count, &measured) != 0) {
                const int32_t sum = measured + average;
                if (sum > width && sum < k_extent_limit)
                    width = sum;
            }
        }
    }
    if (message != k_command_message)
        return 0;

    const uint32_t id = parameter & 0xffffu;
    const uint32_t notice = parameter >> 16;
    intptr_t result = -1;
    if (id != static_cast<uint32_t>(k_ok_id)) {
        if (id == static_cast<uint32_t>(k_cancel_id)) {
            need(hooks.end_dialog, "end the dialog")(context, window, result);
            need(hooks.destroy_window, "destroy the window")(context, choice.list_window);
            choice.devices = nullptr;
            return 1;
        }
        if (id != static_cast<uint32_t>(k_list_id) ||
            notice != static_cast<uint32_t>(k_double_click))
            return 1;
    }
    result = need(hooks.send, "send the list message")(
        context, choice.list_window, k_choice_message, 0, 0
    );
    need(hooks.end_dialog, "end the dialog")(context, window, result);
    need(hooks.destroy_window, "destroy the window")(context, choice.list_window);
    choice.devices = nullptr;
    return 1;
}

} // namespace oa::kingdoms::ui::frontend
