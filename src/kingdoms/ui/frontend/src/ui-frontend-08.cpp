// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Drive paths and front-end startup.

#include "oa/kingdoms/ui/frontend.hpp"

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

constexpr int k_name_limit = 16;
constexpr int k_input_bytes = 33;
constexpr int k_input_tail = 32;
constexpr int k_palette_bytes = 256;
constexpr int k_palette_count = 256;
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
    state.options.reset(new (std::nothrow) SavedOptions);
    if (state.options) {
        SavedOptions* made =
            need(hooks.create_options, "create the saved options")(context, state.options.get());
        if (made != state.options.get())
            state.options.reset(made);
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

    const oa_ref32 speed_options = state.options ? state.options->speed_options : 0;
    need(hooks.snap_speed, "snap the game speed")(context, speed_options);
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

    state.interface_object.reset(new (std::nothrow) KingdomsUi);
    if (state.interface_object) {
        KingdomsUi* made =
            need(hooks.create_ui, "create the interface")(context, state.interface_object.get());
        if (made != state.interface_object.get())
            state.interface_object.reset(made);
    }
    KingdomsUi* interface_object = state.interface_object.get();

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
        need(hooks.reload_fonts, "reload the fonts")(context, interface_object, bytes);
        need(hooks.replace_palette, "replace the palette")(context, bytes, 0, k_palette_count);
    }

    void* platform = need(hooks.platform_object, "read the platform object")(context);
    DesktopSize* desktop = need(hooks.read_desktop, "read the desktop size")(context, platform);
    need(hooks.load_bold, "load the bold face")(
        context, interface_object, 0, 0, desktop->width, desktop->height
    );
    need(hooks.forward_anims, "forward the anims")(context, interface_object, "anims\\");
    void* lock = need(hooks.text_lock, "take the text lock")(context);
    need(hooks.bind_ui, "bind the interface")(context, lock, interface_object);
    need(hooks.load_cursors, "load the cursors")(context);
    need(hooks.load_music, "load the music")(context);
    need(hooks.platform_window, "open the platform window")(context);
    need(hooks.cursor_token, "forward the cursor token")(context, input.cursor_token);
    need(hooks.forward_sound_loader, "forward the sound loader")(
        context, interface_object, game.mission_object
    );
    need(hooks.forward_sounds, "forward the sounds")(context, interface_object, "sounds\\");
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

} // namespace oa::kingdoms::ui::frontend
