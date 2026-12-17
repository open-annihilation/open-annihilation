// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The options dialog and the visual page: screen modes, the option
// checkboxes, and leaving the front end.

#include "oa/kingdoms/ui/frontend/options.hpp"

#include "oa/kingdoms/ui/frontend.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::ui::frontend {
namespace {

template <typename Function>
Function need(Function function, const char* label) {
    if (function == nullptr)
        not_implemented(label);
    return function;
}

constexpr int32_t k_mode_limit = 32;
constexpr int32_t k_min_width = 640;
constexpr int32_t k_min_height = 480;
constexpr int32_t k_mode_depth = 16;
constexpr int32_t k_state_on = 4;
constexpr int32_t k_state_off = 3;
constexpr int32_t k_state_hidden = 0;
constexpr int32_t k_state_chosen = 1;
constexpr int32_t k_load_flag = 1;
constexpr int32_t k_confirm_kind = 2;
constexpr int32_t k_decline_answer = 2;
constexpr int32_t k_caption_bytes = 32;
constexpr int32_t k_phase_front = 1;
constexpr int32_t k_phase_battle = 3;
constexpr int32_t k_speed_flag = 1;
constexpr int32_t k_online_kind = 8;
constexpr int32_t k_online_detail = 3;
constexpr int32_t k_shutdown_code = 1;
constexpr int32_t k_interface_bytes = 0xc5;
constexpr int32_t k_music_bytes = 0xb1;
constexpr int32_t k_sound_bytes = 0xb5;
constexpr int32_t k_confirm_bytes = 0xab;
constexpr int32_t k_visual_bytes = sizeof(VisualPage);
constexpr int32_t k_leave_words = 0x58;
constexpr int32_t k_prepare_first = 0;
constexpr int32_t k_prepare_second = 0;
constexpr int32_t k_caption_flag = 0;
constexpr int32_t k_cursor_off = 0;
constexpr int32_t k_window_flag = 0;
constexpr int32_t k_unnamed_kind = 0;
constexpr char k_size_format[] = "%dx%d";
constexpr char k_visual_file[] = "VisualOptions1.gui";
constexpr char k_options_file[] = "Options.gui";
constexpr char k_placeholder[] = "PlaceHolderForOptionPages";
constexpr char k_group[] = "GroupBox";
constexpr char k_slider_name[] = "ScreenSizeSlider";
constexpr char k_slider_kind[] = "Slider";
constexpr char k_size_name[] = "ScreenSizeVal";
constexpr char k_static_kind[] = "Static";
constexpr char k_check_kind[] = "CheckBox";
constexpr char k_show_blood[] = "ShowBlood";
constexpr char k_show_damage[] = "ShowDamage";
constexpr char k_shading[] = "Shading";
constexpr char k_antialiasing[] = "AntiAliasing";
constexpr char k_shadows[] = "Shadows";
constexpr char k_hardware[] = "HardwareCursor";
constexpr char k_filtering[] = "Filtering";
constexpr char k_defaults[] = "SetDefaults";
constexpr char k_confirm_key[] = "CONFIRM_HARDWARE_CURSOR";
constexpr char k_visual_window[] = "VisualOptions";
constexpr char k_interface_name[] = "Interface";
constexpr char k_radio_kind[] = "RadioButton";
constexpr char k_music_name[] = "Music";
constexpr char k_sound_name[] = "Sound";
constexpr char k_visual_name[] = "Visual";
constexpr char k_ok_name[] = "Ok";
constexpr char k_cancel_name[] = "Cancel";

int32_t shown_state(uint8_t value) {
    if (value != 0)
        return k_state_on;
    return k_state_off;
}

uint8_t toggled(uint8_t value) {
    if (value == 0)
        return 1;
    return 0;
}

uint8_t* bytes_of(const OptionsHooks& hooks, oa_ref32 ref, const char* label) {
    if (ref == 0)
        not_implemented(label);
    uint8_t* bytes = need(hooks.store.bytes, "store bytes")(hooks.store.context, ref);
    if (bytes == nullptr)
        not_implemented(label);
    return bytes;
}

KingdomsWindow& as_window(const OptionsHooks& hooks, oa_ref32 ref, const char* label) {
    return *reinterpret_cast<KingdomsWindow*>(bytes_of(hooks, ref, label));
}

messages::VisualSettings& as_visual(const OptionsHooks& hooks, oa_ref32 ref) {
    return *reinterpret_cast<messages::VisualSettings*>(bytes_of(hooks, ref, "visual settings"));
}

messages::InterfaceSettings& as_interface(const OptionsHooks& hooks, oa_ref32 ref) {
    return *reinterpret_cast<messages::InterfaceSettings*>(bytes_of(hooks, ref, "options"));
}

messages::MusicSettings& as_music(const OptionsHooks& hooks, oa_ref32 ref) {
    return *reinterpret_cast<messages::MusicSettings*>(bytes_of(hooks, ref, "music"));
}

messages::SoundSettings& as_sound(const OptionsHooks& hooks, oa_ref32 ref) {
    return *reinterpret_cast<messages::SoundSettings*>(bytes_of(hooks, ref, "options"));
}

/// `window_set_state` takes the toolkit's window, a different record, so the
/// two compares are written here.
void set_window_state(KingdomsWindow& window, int32_t state) {
    if (state >= 0 && state < window.state_count)
        window.state_index = state;
}

void show_flag(const OptionsHooks& hooks, oa_ref32 control, uint8_t value) {
    set_window_state(as_window(hooks, control, "option control"), shown_state(value));
}

oa_ref32 find_named(
    const OptionsHooks& hooks, KingdomsWindow& parent, const char* control_name, const char* kind
) {
    return need(hooks.find_child, "find_child")(parent, control_name, kind);
}

bool named(const OptionsHooks& hooks, oa_ref32 control, const char* control_name) {
    return need(hooks.window_named, "window_named")(control, control_name) != 0;
}

void hide_when_present(const OptionsHooks& hooks, VisualPage& page, const char* control_name) {
    const oa_ref32 control = find_named(hooks, page.window, control_name, k_check_kind);
    if (control == 0)
        return;
    set_window_state(as_window(hooks, control, "option control"), k_state_hidden);
}

oa_ref32 require_page(oa_ref32 page, const char* label) {
    if (page == 0)
        not_implemented(label);
    return page;
}

/// A new block of the store, or zero when none is left.
oa_ref32 allocate_block(const OptionsHooks& hooks, int32_t bytes) {
    return need(hooks.store.allocate, "store allocate")(
        hooks.store.context, static_cast<uint32_t>(bytes)
    );
}

bool visual_menu(const OptionsHooks& hooks, const KingdomsWindow& window) {
    return window.calls == hooks.visual_methods;
}

} // namespace

VisualPage& ui_bind_visual_options(
    VisualPage& page,
    KingdomsWindow& parent,
    oa_ref32 settings,
    uint8_t filters_offered,
    const OptionsHooks& hooks
) {
    need(hooks.prepare_page, "prepare_page")(page);
    page.window.calls = hooks.visual_methods;
    need(hooks.load_page_file, "load_page_file")(
        page, hooks.show_sizes ? "VisualOptions.gui" : k_visual_file, k_load_flag
    );
    const oa_ref32 placeholder = find_named(hooks, parent, k_placeholder, k_group);
    if (placeholder == 0)
        not_implemented(k_placeholder);
    KingdomsWindow& hold = as_window(hooks, placeholder, k_placeholder);
    need(hooks.set_parent, "set_parent")(page.window, hold);
    need(hooks.move_to, "move_to")(page.window, hold.left, hold.top);
    page.settings = settings;
    page.slider = find_named(hooks, page.window, k_slider_name, k_slider_kind);
    page.size_label = find_named(hooks, page.window, k_size_name, k_static_kind);
    page.show_blood = find_named(hooks, page.window, k_show_blood, k_check_kind);
    page.show_damage = find_named(hooks, page.window, k_show_damage, k_check_kind);
    page.shading = find_named(hooks, page.window, k_shading, k_check_kind);
    page.antialiasing = find_named(hooks, page.window, k_antialiasing, k_check_kind);
    page.shadows = find_named(hooks, page.window, k_shadows, k_check_kind);
    page.hardware_cursor = find_named(hooks, page.window, k_hardware, k_check_kind);
    if (hooks.show_sizes)
        return page;
    page.filtering = find_named(hooks, page.window, k_filtering, k_check_kind);

    DisplayLock* lock = need(hooks.fetch_lock, "fetch_lock")();
    DisplayObject* display = need(hooks.acquire_display, "acquire_display")(lock);
    ScreenMode listed[k_mode_limit]{};
    const int32_t count = need(hooks.list_modes, "list_modes")(display, listed);
    page.mode_count = 0;
    if (count > k_mode_limit)
        not_implemented("screen modes");
    if (count > 0) {
        for (int32_t index = 0; index < count; ++index) {
            const ScreenMode& mode = listed[index];
            if (mode.depth != k_mode_depth)
                continue;
            if (mode.width < k_min_width)
                continue;
            if (mode.height < k_min_height)
                continue;
            page.modes[page.mode_count] = mode;
            page.mode_count += 1;
        }
    }
    if (page.slider == 0)
        not_implemented(k_slider_name);
    need(hooks.set_slider_limit, "set_slider_limit")(
        as_window(hooks, page.slider, k_slider_name), page.mode_count - 1
    );
    if (filters_offered == 0) {
        hide_when_present(hooks, page, k_hardware);
        hide_when_present(hooks, page, k_filtering);
    }
    DisplayLock* release = need(hooks.fetch_lock, "fetch_lock")();
    need(hooks.release_display, "release_display")(release);
    return page;
}

void ui_format_screen_size(VisualPage& page, uint8_t filters_offered, const OptionsHooks& hooks) {
    if (page.settings == 0)
        not_implemented("visual settings");
    messages::VisualSettings& settings = as_visual(hooks, page.settings);
    if (hooks.show_sizes) {
        hooks.show_sizes(hooks.store.context, page, false);
        show_flag(hooks, page.hardware_cursor, settings.hardware_cursor);
    } else {
        int32_t index = 0;
        const int32_t count = page.mode_count;
        if (count > 0) {
            for (; index < count; ++index) {
                if (page.modes[index].width == settings.screen_width &&
                    page.modes[index].height == settings.screen_height)
                    break;
            }
        }
        if (index == count) {
            need(hooks.store_screen_size, "store_screen_size")(settings, k_min_width, k_min_height);
            index = 0;
        }
        if (page.slider == 0)
            not_implemented(k_slider_name);
        need(hooks.set_slider_index, "set_slider_index")(
            as_window(hooks, page.slider, k_slider_name), index
        );
        char caption[k_caption_bytes];
        std::snprintf(
            caption,
            sizeof caption,
            k_size_format,
            page.modes[index].width,
            page.modes[index].height
        );
        if (page.size_label == 0)
            not_implemented(k_size_name);
        need(hooks.set_caption, "set_caption")(
            as_window(hooks, page.size_label, k_size_name), caption, k_caption_flag
        );
    }
    show_flag(hooks, page.show_blood, settings.pixel_sampling);
    show_flag(hooks, page.show_damage, settings.damage_bars);
    show_flag(hooks, page.shading, settings.shading);
    show_flag(hooks, page.antialiasing, settings.anti_alias);
    show_flag(hooks, page.shadows, settings.draw_shadows);
    if (!hooks.show_sizes && filters_offered != 0) {
        DisplayLock* lock = need(hooks.fetch_lock, "fetch_lock")();
        need(hooks.acquire_display, "acquire_display")(lock);
        show_flag(hooks, page.hardware_cursor, settings.hardware_cursor);
        show_flag(hooks, page.filtering, settings.bilinear_filter);
        DisplayLock* release = need(hooks.fetch_lock, "fetch_lock")();
        need(hooks.release_display, "release_display")(release);
    }
}

void ui_apply_visual_defaults(
    VisualPage& page,
    const messages::ControlClick& event,
    uint8_t filters_offered,
    const OptionsHooks& hooks
) {
    if (page.settings == 0)
        not_implemented("visual settings");
    messages::VisualSettings& settings = as_visual(hooks, page.settings);
    if (named(hooks, event.source, k_defaults)) {
        DisplayLock* lock = need(hooks.fetch_lock, "fetch_lock")();
        DisplayObject* display = need(hooks.acquire_display, "acquire_display")(lock);
        need(hooks.set_hardware_cursor, "set_hardware_cursor")(display, k_cursor_off);
        settings.hardware_cursor = 0;
        need(hooks.apply_settings, "apply_settings")(settings);
        ui_format_screen_size(page, filters_offered, hooks);
        DisplayLock* release = need(hooks.fetch_lock, "fetch_lock")();
        need(hooks.release_display, "release_display")(release);
        return;
    }
    if (named(hooks, event.source, k_slider_name)) {
        if (hooks.show_sizes) {
            hooks.show_sizes(hooks.store.context, page, true);
            return;
        }
        if (page.slider == 0)
            not_implemented(k_slider_name);
        const int32_t index =
            reinterpret_cast<KingdomsSlider*>(bytes_of(hooks, page.slider, k_slider_name))->value;
        if (index < 0 || index >= k_mode_limit)
            not_implemented("screen mode");
        need(hooks.store_screen_size, "store_screen_size")(
            settings, page.modes[index].width, page.modes[index].height
        );
        ui_format_screen_size(page, filters_offered, hooks);
        return;
    }
    if (named(hooks, event.source, k_show_blood)) {
        settings.pixel_sampling = toggled(settings.pixel_sampling);
        return;
    }
    if (named(hooks, event.source, k_show_damage)) {
        settings.damage_bars = toggled(settings.damage_bars);
        return;
    }
    if (named(hooks, event.source, k_shading)) {
        settings.shading = toggled(settings.shading);
        return;
    }
    if (named(hooks, event.source, k_antialiasing)) {
        settings.anti_alias = toggled(settings.anti_alias);
        return;
    }
    if (named(hooks, event.source, k_shadows)) {
        settings.draw_shadows = toggled(settings.draw_shadows);
        return;
    }
    if (named(hooks, event.source, k_filtering)) {
        settings.bilinear_filter = toggled(settings.bilinear_filter);
        return;
    }
    if (named(hooks, event.source, k_hardware)) {
        DisplayLock* lock = need(hooks.fetch_lock, "fetch_lock")();
        DisplayObject* display = need(hooks.acquire_display, "acquire_display")(lock);
        const int32_t enabled = display->cursor_on == 0 ? 1 : 0;
        need(hooks.set_hardware_cursor, "set_hardware_cursor")(display, enabled);
        settings.hardware_cursor = toggled(settings.hardware_cursor);
        if (display->cursor_on != 0) {
            const oa_ref32 box = allocate_block(hooks, k_confirm_bytes);
            if (box == 0)
                not_implemented("confirm");
            const char* text = need(hooks.lookup_text, "lookup_text")(k_confirm_key);
            KingdomsMesgBox* built = need(hooks.open_confirm, "open_confirm")(
                *reinterpret_cast<KingdomsMesgBox*>(bytes_of(hooks, box, "confirm")),
                k_confirm_bytes,
                text,
                k_confirm_kind,
                &ui_select_visual_page
            );
            if (built == nullptr)
                not_implemented("confirm");
            built->hold = 0;
        }
        DisplayLock* release = need(hooks.fetch_lock, "fetch_lock")();
        need(hooks.release_display, "release_display")(release);
        return;
    }
    if (event.kind == k_unnamed_kind) {
        settings.hardware_cursor = 0;
        ui_format_screen_size(page, filters_offered, hooks);
    }
}

void ui_select_visual_page(int32_t answer, uint8_t filters_offered, const OptionsHooks& hooks) {
    if (answer != k_decline_answer)
        return;
    DisplayLock* lock = need(hooks.fetch_lock, "fetch_lock")();
    DisplayObject* display = need(hooks.acquire_display, "acquire_display")(lock);
    need(hooks.set_hardware_cursor, "set_hardware_cursor")(display, k_cursor_off);
    GuiLock* gui = need(hooks.fetch_gui_lock, "fetch_gui_lock")();
    need(hooks.acquire_gui_lock, "acquire_gui_lock")(gui);
    const oa_ref32 found =
        need(hooks.find_named_window, "find_named_window")(k_visual_window, k_window_flag);
    if (found != 0) {
        KingdomsWindow& window = as_window(hooks, found, k_visual_window);
        if (visual_menu(hooks, window)) {
            const messages::ControlClick event{k_unnamed_kind, found};
            ui_apply_visual_defaults(
                *reinterpret_cast<VisualPage*>(&window), event, filters_offered, hooks
            );
        }
    }
    GuiLock* release_gui = need(hooks.fetch_gui_lock, "fetch_gui_lock")();
    need(hooks.release_gui_lock, "release_gui_lock")(release_gui);
    DisplayLock* release = need(hooks.fetch_lock, "fetch_lock")();
    need(hooks.release_display, "release_display")(release);
}

OptionsDialog& ui_open_options(
    OptionsDialog& dialog, OptionsRoot& live, uint8_t& saved_mark, const OptionsHooks& hooks
) {
    need(hooks.open_options_file, "open_options_file")(
        dialog, k_options_file, k_load_flag, k_load_flag, k_load_flag
    );
    need(hooks.prepare_edited, "prepare_edited")(dialog.edited);
    need(hooks.copy_options, "copy_options")(dialog.edited, live);
    const oa_ref32 storage = allocate_block(hooks, k_interface_bytes);
    oa_ref32 page = 0;
    if (storage != 0) {
        if (dialog.edited.interface_options == 0)
            not_implemented("interface page");
        page = need(hooks.make_interface_page, "make_interface_page")(
            storage, k_interface_bytes, dialog, as_interface(hooks, dialog.edited.interface_options)
        );
    }
    if (page == 0)
        not_implemented("interface page");
    dialog.current = page;
    need(hooks.refresh_page, "refresh_page")(as_window(hooks, page, "interface page"));
    const oa_ref32 radio = find_named(hooks, dialog.window, k_interface_name, k_radio_kind);
    if (radio == 0)
        not_implemented(k_interface_name);
    set_window_state(as_window(hooks, radio, k_interface_name), k_state_chosen);
    if (live.music == 0)
        not_implemented("music");
    saved_mark = as_music(hooks, live.music).enabled;
    return dialog;
}

void ui_apply_closed_options(
    OptionsDialog& dialog,
    oa::kingdoms::KingdomsGame& game,
    OptionsRoot& live,
    int32_t& shown_width,
    int32_t& shown_height,
    const OptionsHooks& hooks
) {
    if (game.match_phase == k_phase_battle) {
        if (live.visual == 0)
            not_implemented("visual settings");
        const messages::VisualSettings& visual = as_visual(hooks, live.visual);
        shown_width = visual.screen_width;
        shown_height = visual.screen_height;
    }
    if (live.sound == 0 || live.music == 0 || live.interface_options == 0)
        not_implemented("options");
    messages::SoundSettings& sound = as_sound(hooks, live.sound);
    messages::MusicSettings& music = as_music(hooks, live.music);
    messages::InterfaceSettings& interface_options = as_interface(hooks, live.interface_options);
    need(hooks.apply_sound, "apply_sound")(sound, sound.volume);
    need(hooks.restore_music, "restore_music")(music, music.enabled);
    need(hooks.apply_music, "apply_music")(music, music.volume);
    need(hooks.send_speed, "send_speed")(
        interface_options, interface_options.game_speed, k_speed_flag
    );
    need(hooks.release_edited, "release_edited")(dialog.edited);
    need(hooks.close_dialog, "close_dialog")(dialog);
}

void ui_open_options_section(
    OptionsDialog& dialog,
    const messages::ControlClick& event,
    OptionsRoot& live,
    uint8_t& saved_mark,
    uint8_t filters_offered,
    const OptionsHooks& hooks
) {
    const bool interface_section = named(hooks, event.source, k_interface_name);
    const bool music_section = !interface_section && named(hooks, event.source, k_music_name);
    const bool sound_section =
        !interface_section && !music_section && named(hooks, event.source, k_sound_name);
    const bool visual_section = !interface_section && !music_section && !sound_section &&
                                named(hooks, event.source, k_visual_name);
    if (interface_section || music_section || sound_section || visual_section) {
        if (dialog.current == 0)
            not_implemented("options page");
        as_window(hooks, dialog.current, "options page").close = 1;
        oa_ref32 page = 0;
        if (interface_section) {
            const oa_ref32 storage = allocate_block(hooks, k_interface_bytes);
            if (storage != 0) {
                if (dialog.edited.interface_options == 0)
                    not_implemented("interface page");
                page = need(hooks.make_interface_page, "make_interface_page")(
                    storage,
                    k_interface_bytes,
                    dialog,
                    as_interface(hooks, dialog.edited.interface_options)
                );
            }
            page = require_page(page, "interface page");
        } else if (music_section) {
            const oa_ref32 storage = allocate_block(hooks, k_music_bytes);
            if (storage != 0) {
                if (dialog.edited.music == 0)
                    not_implemented("music page");
                page = need(hooks.make_music_page, "make_music_page")(
                    storage, k_music_bytes, dialog, as_music(hooks, dialog.edited.music)
                );
            }
            page = require_page(page, "music page");
        } else if (sound_section) {
            const oa_ref32 storage = allocate_block(hooks, k_sound_bytes);
            if (storage != 0) {
                if (dialog.edited.sound == 0)
                    not_implemented("sound page");
                page = need(hooks.make_sound_page, "make_sound_page")(
                    storage, k_sound_bytes, dialog, as_sound(hooks, dialog.edited.sound)
                );
            }
            page = require_page(page, "sound page");
        } else {
            const oa_ref32 storage = allocate_block(hooks, k_visual_bytes);
            if (storage != 0) {
                if (dialog.edited.visual == 0)
                    not_implemented("visual settings");
                ui_bind_visual_options(
                    *reinterpret_cast<VisualPage*>(bytes_of(hooks, storage, "visual page")),
                    dialog.window,
                    dialog.edited.visual,
                    filters_offered,
                    hooks
                );
                page = storage;
            }
            page = require_page(page, "visual page");
        }
        dialog.current = page;
        KingdomsWindow& shown = as_window(hooks, page, "options page");
        need(hooks.move_to, "move_to")(
            shown, dialog.window.left + shown.left, dialog.window.top + shown.top
        );
        if (visual_section)
            ui_format_screen_size(*reinterpret_cast<VisualPage*>(&shown), filters_offered, hooks);
        else
            need(hooks.refresh_page, "refresh_page")(shown);
    }
    if (named(hooks, event.source, k_ok_name)) {
        need(hooks.copy_options, "copy_options")(live, dialog.edited);
        need(hooks.save_options, "save_options")(live);
        dialog.window.close = 1;
        return;
    }
    if (named(hooks, event.source, k_cancel_name)) {
        if (live.music == 0)
            not_implemented("music");
        need(hooks.restore_music, "restore_music")(as_music(hooks, live.music), saved_mark);
        dialog.window.close = 1;
    }
}

void ui_clear_leave_match(LeaveMatchScratch& block) {
    for (int32_t index = 0; index < k_leave_words; ++index)
        block.words[index] = 0;
    block.tail = 0;
}

void ui_exit_front(oa::kingdoms::KingdomsGame& game, const OptionsHooks& hooks) {
    need(hooks.release_clip, "release_clip")();
    if (game.match_phase == k_phase_front) {
        if (hooks.request_shutdown) {
            hooks.request_shutdown(hooks.store.context, k_shutdown_code);
            return;
        }
        std::exit(k_shutdown_code);
    }
    if ((game.send_enable & OA_KINGDOMS_SEND_ENABLE) != 0) {
        need(hooks.report_online, "report_online")(k_online_kind, k_online_detail);
        need(hooks.drop_live_seats, "drop_live_seats")();
        need(hooks.leave_session, "leave_session")(game.session);
    }
    if (game.match_phase == k_phase_battle)
        need(hooks.find_ingame_panel, "find_ingame_panel")();
    need(hooks.prepare_exit, "prepare_exit")(k_prepare_first, k_prepare_second);
    game.link_flags = static_cast<uint16_t>(game.link_flags | OA_KINGDOMS_LINK_LOCAL_LOST);
    if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("local seat");
    const uint8_t block = game.players[game.local_seat].send_block;
    if (block == 0) {
        need(hooks.explain, "explain")(nullptr);
        return;
    }
    const char* text = need(hooks.reject_text, "reject_text")(block);
    need(hooks.explain, "explain")(text);
}

namespace options {

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace options

} // namespace oa::kingdoms::ui::frontend
