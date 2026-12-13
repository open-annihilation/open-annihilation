// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Paths the front end keeps, the widget line, the sound loader, opening the
// menus, and the rendering-device list.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::ui::frontend::BattleMenu;
using oa::kingdoms::ui::frontend::DesktopSize;
using oa::kingdoms::ui::frontend::FontSet;
using oa::kingdoms::ui::frontend::FrontendBootHooks;
using oa::kingdoms::ui::frontend::FrontendBootInput;
using oa::kingdoms::ui::frontend::FrontendBootState;
using oa::kingdoms::ui::frontend::MainMenu;
using oa::kingdoms::ui::frontend::MenuRoot;
using oa::kingdoms::ui::frontend::RenderChoice;
using oa::kingdoms::ui::frontend::RenderDeviceList;
using oa::kingdoms::ui::frontend::RenderDeviceOps;
using oa::kingdoms::ui::frontend::RenderDialogHooks;
using oa::kingdoms::ui::frontend::SoundHandler;
using oa::kingdoms::ui::frontend::WidgetLabel;
using oa::kingdoms::ui::frontend::main_menu_methods;
using oa::kingdoms::ui::frontend::ui_accept_path_character;
using oa::kingdoms::ui::frontend::ui_boot_frontend;
using oa::kingdoms::ui::frontend::ui_boot_scheduled_step;
using oa::kingdoms::ui::frontend::ui_choose_render_device;
using oa::kingdoms::ui::frontend::ui_copy_widget_string;
using oa::kingdoms::ui::frontend::ui_replace_widget_text;
using oa::kingdoms::ui::frontend::ui_set_sound_loader;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMessage;

const char k_methods_unset = 0;

struct BootProbe {
    std::vector<std::string> calls;
    int speed_token = 0;
    char platform_token = 0;
    char lock_token = 0;
    void* speed = nullptr;
    char* base_dir = nullptr;
    KingdomsMessage* messages = nullptr;
    void* platform_read = nullptr;
    void* platform_released = nullptr;
    void* lock_bound = nullptr;
    FontSet* fonts_reloaded = nullptr;
    FontSet* fonts_bold = nullptr;
    uint8_t* palette = nullptr;
    uint8_t* palette_reloaded = nullptr;
    uint8_t* palette_replaced = nullptr;
    int32_t clear_value = -1;
    int32_t named_value = -1;
    int32_t finish_value = -1;
    int finish_count = 0;
    int32_t load_mode = -1;
    int32_t replace_origin = -1;
    int32_t replace_count = -1;
    uint32_t palette_key = 0;
    int32_t bold_left = -1;
    int32_t bold_top = -1;
    int32_t bold_width = -1;
    int32_t bold_height = -1;
    const char* palette_dir = nullptr;
    const char* palette_name = nullptr;
    const char* palette_kind = nullptr;
    const char* anims = nullptr;
    const char* sounds = nullptr;
    uint32_t cursor = 0;
    uint32_t mission = 0;
    void (*scheduled)() = nullptr;
    int32_t schedule_value = -1;
    int32_t mark = 0;
    int32_t lobby = 0;
    int32_t explain = 0;
    uint32_t join[6]{};
    const char* report = nullptr;
    uint32_t hud_mission = 0;
    uint8_t* hud_anchor = nullptr;
    int32_t clear_entered = -1;
    const MainMenu* constructed = nullptr;
    const void* methods_at_construct = &k_methods_unset;
    const char* menu_file = nullptr;
    int32_t menu_flag = -1;
    const MainMenu* chosen = nullptr;
    const void* methods_at_choose = nullptr;
    void* logo_player = nullptr;
    const char* logo_path = nullptr;
    int32_t battle_kind = -1;
    int32_t battle_flag = -1;
    DesktopSize desk{};

    void note(const char* name) { calls.emplace_back(name); }
};

MenuRoot* boot_create_root(void* context, MenuRoot* storage) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("create_menu_root");
    storage->speed = &probe.speed_token;
    return storage;
}

void boot_prepare(void* context) {
    static_cast<BootProbe*>(context)->note("prepare");
}

int32_t boot_view_width(void* context) {
    static_cast<BootProbe*>(context)->note("view_width");
    return 640;
}

int32_t boot_view_height(void* context) {
    static_cast<BootProbe*>(context)->note("view_height");
    return 480;
}

void boot_clear_net(void* context, int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("clear_net");
    probe.clear_value = value;
}

void boot_play_named(void* context, int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("play_named");
    probe.named_value = value;
}

void boot_scan_base(void* context, char* base_dir) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("scan_base");
    probe.base_dir = base_dir;
}

void boot_snap_speed(void* context, void* speed) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("snap_speed");
    probe.speed = speed;
}

void boot_load_effect_art(void* context) {
    static_cast<BootProbe*>(context)->note("load_effect_art");
}

void boot_report_audio(void* context) {
    static_cast<BootProbe*>(context)->note("report_audio");
}

void boot_alloc_movie(void* context) {
    static_cast<BootProbe*>(context)->note("alloc_movie_player");
}

void boot_init_packets(void* context, KingdomsMessage* messages) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("init_packets");
    probe.messages = messages;
}

void boot_register_labels(void* context) {
    static_cast<BootProbe*>(context)->note("register_labels");
}

void boot_read_render(void* context) {
    static_cast<BootProbe*>(context)->note("read_render_info");
}

void boot_defs_a(void* context) {
    static_cast<BootProbe*>(context)->note("load_defs_a");
}

void boot_defs_b(void* context) {
    static_cast<BootProbe*>(context)->note("load_defs_b");
}

void boot_defs_c(void* context) {
    static_cast<BootProbe*>(context)->note("load_defs_c");
}

void boot_units(void* context) {
    static_cast<BootProbe*>(context)->note("start_unit_files");
}

FontSet* boot_create_fonts(void* context, FontSet* storage) {
    static_cast<BootProbe*>(context)->note("create_fonts");
    return storage;
}

uint32_t
boot_compose(void* context, char*, const char* directory, const char* name, const char* kind) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("compose_palette");
    probe.palette_dir = directory;
    probe.palette_name = name;
    probe.palette_kind = kind;
    return 7;
}

void boot_build(
    void* context, uint32_t key, char*, const char* directory, const char* name, const char* kind
) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("build_path");
    probe.palette_key = key;
    probe.palette_dir = directory;
    probe.palette_name = name;
    probe.palette_kind = kind;
}

std::unique_ptr<uint8_t[]> boot_load(void* context, char*, int32_t mode) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("load_palette");
    probe.load_mode = mode;
    auto file = std::make_unique<uint8_t[]>(1);
    probe.palette = file.get();
    return file;
}

void boot_reload(void* context, FontSet* fonts, uint8_t* file) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("reload_fonts");
    probe.fonts_reloaded = fonts;
    probe.palette_reloaded = file;
}

void boot_replace(void* context, uint8_t* file, int32_t origin, int32_t count) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("replace_palette");
    probe.palette_replaced = file;
    probe.replace_origin = origin;
    probe.replace_count = count;
}

void* boot_platform(void* context) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("platform_object");
    return &probe.platform_token;
}

DesktopSize* boot_desktop(void* context, void* platform) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("read_desktop");
    probe.platform_read = platform;
    probe.desk.width = 800;
    probe.desk.height = 600;
    return &probe.desk;
}

void boot_bold(
    void* context, FontSet* fonts, int32_t left, int32_t top, int32_t width, int32_t height
) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("load_bold");
    probe.fonts_bold = fonts;
    probe.bold_left = left;
    probe.bold_top = top;
    probe.bold_width = width;
    probe.bold_height = height;
}

void boot_anims(void* context, FontSet*, const char* path) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("forward_anims");
    probe.anims = path;
}

void* boot_lock(void* context) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("text_lock");
    return &probe.lock_token;
}

void boot_bind(void* context, void* lock, FontSet*) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("bind_fonts");
    probe.lock_bound = lock;
}

void boot_cursors(void* context) {
    static_cast<BootProbe*>(context)->note("load_cursors");
}

void boot_music(void* context) {
    static_cast<BootProbe*>(context)->note("load_music");
}

void boot_window(void* context) {
    static_cast<BootProbe*>(context)->note("platform_window");
}

void boot_cursor(void* context, uint32_t token) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("cursor_token");
    probe.cursor = token;
}

void boot_mission(void* context, FontSet*, uint32_t mission) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("forward_mission");
    probe.mission = mission;
}

void boot_sounds(void* context, FontSet*, const char* path) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("forward_sounds");
    probe.sounds = path;
}

void boot_dialogue(void* context) {
    static_cast<BootProbe*>(context)->note("open_dialogue");
}

void boot_release(void* context, void* platform) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("release_platform");
    probe.platform_released = platform;
}

void boot_session(void* context) {
    static_cast<BootProbe*>(context)->note("alloc_session");
}

void boot_mark(void* context, int32_t mark) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("mark_step");
    probe.mark = mark;
}

void boot_schedule(void* context, void (*step)(), int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("schedule");
    probe.scheduled = step;
    probe.schedule_value = value;
}

int32_t boot_lobby(void* context) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("lobby_names");
    return probe.lobby;
}

int32_t boot_explain(
    void* context,
    uint32_t first,
    uint32_t second,
    uint32_t third,
    uint32_t fourth,
    uint32_t seat,
    int32_t tail
) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("explain_join");
    probe.join[0] = first;
    probe.join[1] = second;
    probe.join[2] = third;
    probe.join[3] = fourth;
    probe.join[4] = seat;
    probe.join[5] = static_cast<uint32_t>(tail);
    return probe.explain;
}

void boot_report(void* context, const char* text) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("report_join");
    probe.report = text;
}

void boot_hud(void* context, uint32_t mission, uint8_t* anchor) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("open_hud");
    probe.hud_mission = mission;
    probe.hud_anchor = anchor;
}

void boot_clear_entered(void* context, int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("clear_entered");
    probe.clear_entered = value;
}

void boot_console(void* context) {
    static_cast<BootProbe*>(context)->note("open_console");
}

void boot_construct(void* context, MainMenu* menu, const char* file, int32_t flag) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("construct_menu");
    probe.constructed = menu;
    probe.methods_at_construct = menu->methods;
    probe.menu_file = file;
    probe.menu_flag = flag;
}

void boot_choose(void* context, MainMenu* menu) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("choose_skirmish");
    probe.chosen = menu;
    probe.methods_at_choose = menu->methods;
}

void boot_logo(void* context, void* player, const char* path) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("play_logo");
    probe.logo_player = player;
    probe.logo_path = path;
}

void boot_battle(void* context, BattleMenu*, int32_t kind, int32_t flag) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("open_battle");
    probe.battle_kind = kind;
    probe.battle_flag = flag;
}

void boot_finish(void* context, int32_t value) {
    auto& probe = *static_cast<BootProbe*>(context);
    probe.note("finish");
    probe.finish_value = value;
    ++probe.finish_count;
}

void bind_boot(FrontendBootHooks& hooks, BootProbe& probe) {
    hooks.context = &probe;
    hooks.create_menu_root = boot_create_root;
    hooks.prepare = boot_prepare;
    hooks.view_width = boot_view_width;
    hooks.view_height = boot_view_height;
    hooks.clear_net = boot_clear_net;
    hooks.play_named = boot_play_named;
    hooks.scan_base = boot_scan_base;
    hooks.snap_speed = boot_snap_speed;
    hooks.load_effect_art = boot_load_effect_art;
    hooks.report_audio = boot_report_audio;
    hooks.alloc_movie_player = boot_alloc_movie;
    hooks.init_packets = boot_init_packets;
    hooks.register_labels = boot_register_labels;
    hooks.read_render_info = boot_read_render;
    hooks.load_defs_a = boot_defs_a;
    hooks.load_defs_b = boot_defs_b;
    hooks.load_defs_c = boot_defs_c;
    hooks.start_unit_files = boot_units;
    hooks.create_fonts = boot_create_fonts;
    hooks.compose_palette = boot_compose;
    hooks.build_path = boot_build;
    hooks.load_palette_file = boot_load;
    hooks.reload_fonts = boot_reload;
    hooks.replace_palette = boot_replace;
    hooks.platform_object = boot_platform;
    hooks.read_desktop = boot_desktop;
    hooks.load_bold = boot_bold;
    hooks.forward_anims = boot_anims;
    hooks.text_lock = boot_lock;
    hooks.bind_fonts = boot_bind;
    hooks.load_cursors = boot_cursors;
    hooks.load_music = boot_music;
    hooks.platform_window = boot_window;
    hooks.cursor_token = boot_cursor;
    hooks.forward_mission = boot_mission;
    hooks.forward_sounds = boot_sounds;
    hooks.open_dialogue = boot_dialogue;
    hooks.release_platform = boot_release;
    hooks.alloc_session = boot_session;
    hooks.mark_step = boot_mark;
    hooks.schedule_step = boot_schedule;
    hooks.lobby_names = boot_lobby;
    hooks.explain_join = boot_explain;
    hooks.report_join = boot_report;
    hooks.open_hud = boot_hud;
    hooks.clear_entered = boot_clear_entered;
    hooks.open_console = boot_console;
    hooks.construct_menu = boot_construct;
    hooks.choose_skirmish = boot_choose;
    hooks.play_logo = boot_logo;
    hooks.open_battle = boot_battle;
    hooks.finish = boot_finish;
}

struct BootCase {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    FrontendBootState state{};
    FrontendBootInput input{};
    BootProbe probe{};
};

void prepare_case(BootCase& item) {
    item.game->input_block = 0x55;
    item.game->local_seat = 4;
    item.game->send_enable = 0x80;
    item.game->restart = 1;
    item.game->movie_index = 4;
    item.game->mission_script = 9;
    item.game->mission_object = 0x22222222u;
    item.game->movie_due = 0x12345678u;
    item.game->sea_level = 0x5a;
    item.game->base_dir[0] = 'K';
    item.state.join_word = 0x0100;
    item.state.sea_mark = 9;
    item.state.movie_hold[0] = 4;
    item.state.movie_hold[1] = 5;
    item.state.movie_hold[2] = 6;
    item.state.view_width = 98;
    item.state.view_height = 97;
    item.state.saved_view_width = 96;
    item.state.saved_view_height = 95;
    item.input.player_name = "ABCDEFGHIJKLMNOPQRST";
    item.input.listed_name = "Taros";
    item.input.cursor_token = 0x11111111u;
    item.input.movie_player = reinterpret_cast<void*>(static_cast<uintptr_t>(0x33333333u));
    item.input.join_words[0] = 11;
    item.input.join_words[1] = 22;
    item.input.join_words[2] = 33;
    item.input.join_words[3] = 44;
}

void run_case(BootCase& item) {
    FrontendBootHooks hooks;
    bind_boot(hooks, item.probe);
    ui_boot_frontend(*item.game, item.state, item.input, hooks);
}

std::vector<std::string> boot_prefix() {
    return {
        "create_menu_root", "prepare",          "view_width",         "view_height",
        "clear_net",        "play_named",       "scan_base",          "snap_speed",
        "load_effect_art",  "report_audio",     "alloc_movie_player", "init_packets",
        "register_labels",  "read_render_info", "load_defs_a",        "load_defs_b",
        "load_defs_c",      "start_unit_files", "create_fonts",       "compose_palette",
        "build_path",       "load_palette",     "reload_fonts",       "replace_palette",
        "platform_object",  "read_desktop",     "load_bold",          "forward_anims",
        "text_lock",        "bind_fonts",       "load_cursors",       "load_music",
        "platform_window",  "cursor_token",     "forward_mission",    "forward_sounds",
        "open_dialogue",    "platform_object",  "release_platform",   "alloc_session",
        "mark_step",        "prepare",          "schedule",           "lobby_names",
    };
}

void expect_calls(const std::vector<std::string>& got, std::vector<std::string> expect) {
    if (got != expect) {
        for (const std::string& name : got)
            std::printf("call %s\n", name.c_str());
    }
    OA_CHECK(got == expect);
}

void expect_opened(const BootCase& item) {
    OA_CHECK(item.probe.clear_value == 0);
    OA_CHECK(item.probe.named_value == 0);
    OA_CHECK(item.probe.finish_value == 0);
    OA_CHECK(item.probe.finish_count == 1);
    OA_CHECK(item.probe.schedule_value == 0);
    OA_CHECK(item.probe.scheduled == &ui_boot_scheduled_step);
    OA_CHECK(item.probe.mark == 254);
    OA_CHECK(item.probe.load_mode == 0);
    OA_CHECK(item.probe.palette_key == 7);
    OA_CHECK(item.probe.replace_origin == 0);
    OA_CHECK(item.probe.replace_count == 256);
    OA_CHECK(item.probe.palette != nullptr);
    OA_CHECK(item.probe.palette_reloaded == item.probe.palette);
    OA_CHECK(item.probe.palette_replaced == item.probe.palette);
    OA_CHECK(item.probe.bold_left == 0);
    OA_CHECK(item.probe.bold_top == 0);
    OA_CHECK(item.probe.bold_width == 800);
    OA_CHECK(item.probe.bold_height == 600);
    OA_CHECK(item.probe.cursor == 0x11111111u);
    OA_CHECK(item.probe.mission == 0x22222222u);
    OA_CHECK(std::strcmp(item.probe.anims, "anims\\") == 0);
    OA_CHECK(std::strcmp(item.probe.sounds, "sounds\\") == 0);
    OA_CHECK(std::strcmp(item.probe.palette_dir, "palettes") == 0);
    OA_CHECK(std::strcmp(item.probe.palette_name, "guipal") == 0);
    OA_CHECK(std::strcmp(item.probe.palette_kind, "PAL") == 0);
    OA_CHECK(item.probe.base_dir == item.game->base_dir);
    OA_CHECK(item.probe.messages == &item.game->messages[0]);
    OA_CHECK(item.probe.speed == &item.probe.speed_token);
    OA_CHECK(item.probe.platform_read == &item.probe.platform_token);
    OA_CHECK(item.probe.platform_released == &item.probe.platform_token);
    OA_CHECK(item.probe.lock_bound == &item.probe.lock_token);
    OA_CHECK(item.probe.fonts_bold == item.state.fonts.get());
    OA_CHECK(item.probe.fonts_reloaded == item.state.fonts.get());
    OA_CHECK(item.game->restart == 0);
    OA_CHECK(item.game->movie_index == 0);
    OA_CHECK(item.game->mission_script == 0);
    OA_CHECK(item.game->movie_due == 0x12345678u);
    OA_CHECK(item.game->sea_level == 0x5a);
    OA_CHECK(item.game->input_block == 0x55u);
    OA_CHECK(item.state.input_bytes != nullptr);
    OA_CHECK(item.state.input_bytes[32] == 0);
    OA_CHECK(item.state.view_width == 640);
    OA_CHECK(item.state.saved_view_width == 640);
    OA_CHECK(item.state.view_height == 480);
    OA_CHECK(item.state.saved_view_height == 480);
    OA_CHECK(item.state.sea_mark == 0);
    OA_CHECK(item.state.movie_hold[0] == 0);
    OA_CHECK(item.state.movie_hold[1] == 0);
    OA_CHECK(item.state.movie_hold[2] == 0);
}

void check_paths() {
    const char* accepted[] = {
        "C:\\",      "C:\\foo",      "c:\\foo", "C:\\foo bar", "C:\\foo.txt", "C:\\a-b",
        "C:\\a_b",   "C:\\foo\\bar", "C:\\.",   "C:\\..",      "C:\\foo ",    "D:\\Maps\\x.kmp",
        "C:\\foo\\", "C:\\A",        "C:\\9",   "C:\\[",       "C:\\@",       "C:\\~",
        "C:\\`",     "C:\\{",        "C:\\ ",   "C:\\0",       "C:\\a",       "C:\\z",
        "Z:\\foo",   "C:\\.",
    };
    for (const char* text : accepted)
        OA_CHECK(ui_accept_path_character(text));
    const char* refused[] = {
        "",
        "C:/foo",
        "foo",
        "AB:\\foo",
        "1:\\foo",
        "C:foo",
        "\\\\server\\share",
        "C:\\foo*",
        "C:\\foo?",
        "C:\\foo|bar",
        "C:\\foo\\\t",
        "C:\\\\",
        "C:\\foo:bar",
        "C:\\foo:bar\\",
        "C:\\/",
        "C:\\:",
    };
    for (const char* text : refused)
        OA_CHECK(!ui_accept_path_character(text));
    OA_CHECK(!ui_accept_path_character(nullptr));
}

void check_lines() {
    WidgetLabel widget;
    widget.text = "Hello";
    ui_copy_widget_string(widget, "Hello");
    OA_CHECK(widget.text == "Hello");
    ui_copy_widget_string(widget, "hello");
    OA_CHECK(widget.text == "hello");
    ui_copy_widget_string(widget, "Hello!");
    OA_CHECK(widget.text == "Hello!");
    ui_copy_widget_string(widget, nullptr);
    OA_CHECK(widget.text == "Hello!");
    widget.text = "Hi";
    ui_copy_widget_string(widget, "Yo");
    OA_CHECK(widget.text == "Yo");
    widget.text = "";
    ui_copy_widget_string(widget, "a");
    OA_CHECK(widget.text == "a");
    ui_copy_widget_string(widget, "");
    OA_CHECK(widget.text == "");

    widget.text = "Hello";
    ui_replace_widget_text(widget, "Hello");
    OA_CHECK(widget.text == "Hello");
    ui_replace_widget_text(widget, "hello");
    OA_CHECK(widget.text == "Hello");
    ui_replace_widget_text(widget, "HELLO");
    OA_CHECK(widget.text == "Hello");
    ui_replace_widget_text(widget, "Hellp");
    OA_CHECK(widget.text == "Hellp");
    widget.text = "Hi";
    ui_replace_widget_text(widget, "hi!");
    OA_CHECK(widget.text == "hi!");
    widget.text = "A";
    ui_replace_widget_text(widget, "a");
    OA_CHECK(widget.text == "A");
    widget.text = "[";
    ui_replace_widget_text(widget, "{");
    OA_CHECK(widget.text == "{");
    widget.text = "";
    ui_replace_widget_text(widget, "");
    OA_CHECK(widget.text == "");
    widget.text = "Hello";
    ui_replace_widget_text(widget, nullptr);
    OA_CHECK(widget.text == "Hello");
}

void check_loader() {
    SoundHandler handler;
    handler.before = 0x11111111u;
    handler.after = 0x22222222u;
    ui_set_sound_loader(handler, reinterpret_cast<void*>(static_cast<uintptr_t>(0x12345678u)));
    OA_CHECK(handler.loader == reinterpret_cast<void*>(static_cast<uintptr_t>(0x12345678u)));
    OA_CHECK(handler.before == 0x11111111u);
    OA_CHECK(handler.after == 0x22222222u);
    ui_set_sound_loader(handler, nullptr);
    OA_CHECK(handler.loader == nullptr);
    OA_CHECK(handler.before == 0x11111111u);
}

void check_caret() {
    oa::boneyards::SingleEdit edit{};
    edit.length = 5;
    edit.scroll = 0;
    edit.first_visible = 1;
    edit.last_visible = 4;
    oa::boneyards::single_edit_set_caret(&edit, 3);
    OA_CHECK(edit.caret == 3);
    OA_CHECK(edit.first_visible == 1);
    OA_CHECK(edit.last_visible == 4);

    oa::boneyards::single_edit_set_caret(&edit, -1);
    OA_CHECK(edit.caret == 0);
    oa::boneyards::single_edit_set_caret(&edit, 9);
    OA_CHECK(edit.caret == 5);

    edit.length = 0;
    oa::boneyards::single_edit_set_caret(&edit, 1);
    OA_CHECK(edit.caret == 0);

    edit.length = 4;
    edit.scroll = 0;
    edit.first_visible = 0;
    edit.last_visible = 1;
    oa::boneyards::single_edit_set_caret(&edit, 4);
    OA_CHECK(edit.caret == 4);
    OA_CHECK(edit.first_visible == 0);
    OA_CHECK(edit.last_visible == 1);

    edit.length = 10;
    edit.scroll = 1;
    edit.first_visible = 2;
    edit.last_visible = 8;
    oa::boneyards::single_edit_set_caret(&edit, 4);
    OA_CHECK(edit.caret == 4);
    OA_CHECK(edit.first_visible == 2);
    OA_CHECK(edit.last_visible == 8);
}

void check_boot() {
    {
        BootCase item;
        prepare_case(item);
        run_case(item);
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("construct_menu");
        expect.push_back("choose_skirmish");
        expect.push_back("play_logo");
        expect.push_back("finish");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(std::strcmp(item.state.player_name, "ABCDEFGHIJKLMNOP") == 0);
        OA_CHECK(std::strcmp(item.state.listed_name, "Taros") == 0);
        OA_CHECK(item.game->send_enable == 0x80);
        OA_CHECK(item.state.join_word == 0x0100);
        OA_CHECK(item.probe.constructed != nullptr);
        OA_CHECK(item.probe.methods_at_construct == nullptr);
        OA_CHECK(item.probe.chosen == item.probe.constructed);
        OA_CHECK(item.probe.methods_at_choose == &main_menu_methods());
        OA_CHECK(std::strcmp(item.probe.menu_file, "MainMenu1.gui") == 0);
        OA_CHECK(item.probe.menu_flag == 0);
        OA_CHECK(item.probe.logo_player == item.input.movie_player);
        OA_CHECK(std::strcmp(item.probe.logo_path, "Movies\\logo.bik") == 0);
        OA_CHECK(item.state.main_menu != nullptr);
        OA_CHECK(item.state.battle_menu == nullptr);
        OA_CHECK(item.probe.battle_kind == -1);
    }
    {
        BootCase item;
        prepare_case(item);
        std::memset(item.state.player_name, 'Z', sizeof item.state.player_name);
        std::memset(item.state.listed_name, 'Z', sizeof item.state.listed_name);
        item.input.player_name = "";
        item.input.listed_name = nullptr;
        item.input.skip_logo = 1;
        run_case(item);
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("construct_menu");
        expect.push_back("choose_skirmish");
        expect.push_back("finish");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(item.state.player_name[0] == '\0');
        OA_CHECK(item.state.player_name[1] == 'Z');
        OA_CHECK(item.state.player_name[16] == 'Z');
        OA_CHECK(item.state.listed_name[0] == '\0');
        OA_CHECK(item.state.listed_name[1] == 'Z');
        OA_CHECK(item.probe.logo_path == nullptr);
    }
    {
        BootCase item;
        prepare_case(item);
        item.input.entered = 2;
        run_case(item);
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("open_hud");
        expect.push_back("clear_entered");
        expect.push_back("open_console");
        expect.push_back("finish");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(item.probe.hud_mission == 0x22222222u);
        OA_CHECK(item.probe.hud_anchor == &item.state.hud_anchor);
        OA_CHECK(item.probe.clear_entered == 0);
        OA_CHECK(item.state.main_menu == nullptr);
        OA_CHECK(item.probe.logo_path == nullptr);
        OA_CHECK(item.game->send_enable == 0x80);
    }
    {
        BootCase item;
        prepare_case(item);
        item.probe.lobby = 1;
        item.probe.explain = 0;
        run_case(item);
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("explain_join");
        expect.push_back("report_join");
        expect.push_back("finish");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(item.game->send_enable == 0x81);
        OA_CHECK(item.state.join_word == 0x0101);
        OA_CHECK(item.probe.join[0] == 11u);
        OA_CHECK(item.probe.join[1] == 22u);
        OA_CHECK(item.probe.join[2] == 33u);
        OA_CHECK(item.probe.join[3] == 44u);
        OA_CHECK(item.probe.join[4] == 4u);
        OA_CHECK(item.probe.join[5] == 0u);
        OA_CHECK(std::strcmp(item.probe.report, "Unable to join game") == 0);
        OA_CHECK(item.state.battle_menu == nullptr);
        OA_CHECK(item.probe.logo_path == nullptr);
    }
    {
        BootCase item;
        prepare_case(item);
        item.probe.lobby = 2;
        item.probe.explain = 1;
        run_case(item);
        std::vector<std::string> expect = boot_prefix();
        expect.push_back("explain_join");
        expect.push_back("open_hud");
        expect.push_back("open_battle");
        expect.push_back("finish");
        expect_calls(item.probe.calls, std::move(expect));
        expect_opened(item);
        OA_CHECK(item.game->send_enable == 0x81);
        OA_CHECK(item.state.join_word == 0x0101);
        OA_CHECK(item.probe.hud_anchor == &item.state.hud_anchor);
        OA_CHECK(item.probe.battle_kind == 3);
        OA_CHECK(item.probe.battle_flag == 0);
        OA_CHECK(item.state.battle_menu != nullptr);
        OA_CHECK(item.state.main_menu == nullptr);
        OA_CHECK(item.probe.logo_path == nullptr);
        OA_CHECK(item.probe.finish_count == 1);
    }
}

struct DialogProbe {
    std::vector<std::string> calls;
    std::vector<std::string> lines;
    std::vector<uint32_t> sends;
    const char* title = nullptr;
    const char* class_name = nullptr;
    uint32_t style = 0;
    int32_t x = -1;
    int32_t y = -1;
    int32_t width = -1;
    int32_t height = -1;
    void* instance = nullptr;
    int32_t id_index = 0;
    int32_t id_value = 0;
    int32_t average = 10;
    int32_t extent_cx[4]{};
    int extent_ok = 1;
    int extent_index = 0;
    int32_t extent_count = -1;
    uintptr_t extent_word = 1;
    intptr_t choice = 4;
    intptr_t ended = 99;
    void* destroyed = nullptr;
    bool ended_called = false;
    char list_token = 0;
    char font_token = 0;
    char previous_token = 0;
    char dc_token = 0;
};

struct DeviceWalk {
    DialogProbe* probe = nullptr;
    int index = 0;
    int count = 0;
    const char* kinds[2]{};
    const char* labels[2]{};
    std::vector<std::string> order;
};

int32_t device_more(RenderDeviceList* list) {
    auto* walk = static_cast<DeviceWalk*>(list->user);
    if (walk->index >= walk->count)
        return 0;
    ++walk->index;
    return 1;
}

const char* device_kind(RenderDeviceList* list) {
    auto* walk = static_cast<DeviceWalk*>(list->user);
    walk->order.emplace_back("kind");
    return walk->kinds[walk->index - 1];
}

const char* device_label(RenderDeviceList* list) {
    auto* walk = static_cast<DeviceWalk*>(list->user);
    walk->order.emplace_back("label");
    return walk->labels[walk->index - 1];
}

void dialog_title(void* context, void*, const char* title) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("set_title");
    probe.title = title;
}

void dialog_client(void* context, void*, int32_t* right, int32_t* bottom) {
    static_cast<DialogProbe*>(context)->calls.emplace_back("client_size");
    *right = 100;
    *bottom = 80;
}

void* dialog_list(
    void* context,
    void*,
    const char* class_name,
    uint32_t style,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    void* instance
) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("create_list");
    probe.class_name = class_name;
    probe.style = style;
    probe.x = x;
    probe.y = y;
    probe.width = width;
    probe.height = height;
    probe.instance = instance;
    return &probe.list_token;
}

void dialog_id(void* context, void*, int32_t index, int32_t id) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("set_list_id");
    probe.id_index = index;
    probe.id_value = id;
}

void* dialog_dc(void* context, void*) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("device_context");
    return &probe.dc_token;
}

intptr_t dialog_send(void* context, void*, uint32_t message, uintptr_t word, intptr_t value) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("send");
    probe.sends.push_back(message);
    if (message == 0x31u)
        return reinterpret_cast<intptr_t>(&probe.font_token);
    if (message == 0x180u)
        probe.lines.emplace_back(reinterpret_cast<const char*>(value));
    if (message == 0x194u)
        probe.extent_word = word;
    if (message == 0x188u)
        return probe.choice;
    (void)word;
    return value;
}

void* dialog_font(void* context, void*, void* font) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("select_font");
    if (font == &probe.font_token)
        return &probe.previous_token;
    return font;
}

void dialog_metrics(void* context, void*, int32_t* average) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("metrics");
    *average = probe.average;
}

int32_t dialog_extent(void* context, void*, const char*, int32_t count, int32_t* cx) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("extent");
    probe.extent_count = count;
    *cx = probe.extent_cx[probe.extent_index];
    ++probe.extent_index;
    return probe.extent_ok;
}

void dialog_release(void* context, void*, void*) {
    static_cast<DialogProbe*>(context)->calls.emplace_back("release_dc");
}

void dialog_end(void* context, void*, intptr_t result) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("end_dialog");
    probe.ended = result;
    probe.ended_called = true;
}

void dialog_destroy(void* context, void* window) {
    auto& probe = *static_cast<DialogProbe*>(context);
    probe.calls.emplace_back("destroy_window");
    probe.destroyed = window;
}

void bind_dialog(RenderDialogHooks& hooks, DialogProbe& probe) {
    hooks.context = &probe;
    hooks.set_title = dialog_title;
    hooks.client_size = dialog_client;
    hooks.create_list = dialog_list;
    hooks.set_list_id = dialog_id;
    hooks.device_context = dialog_dc;
    hooks.send = dialog_send;
    hooks.select_font = dialog_font;
    hooks.metrics = dialog_metrics;
    hooks.extent = dialog_extent;
    hooks.release_dc = dialog_release;
    hooks.end_dialog = dialog_end;
    hooks.destroy_window = dialog_destroy;
}

void check_one_device(int32_t cx, int32_t average, uintptr_t expected_width) {
    DialogProbe probe;
    probe.average = average;
    probe.extent_cx[0] = cx;
    DeviceWalk walk;
    walk.probe = &probe;
    walk.count = 1;
    walk.kinds[0] = "Hardware";
    walk.labels[0] = "Primary";
    RenderDeviceOps ops;
    ops.more = device_more;
    ops.kind = device_kind;
    ops.label = device_label;
    RenderDeviceList devices;
    devices.ops = &ops;
    devices.instance = &probe.font_token;
    devices.user = &walk;
    RenderDialogHooks hooks;
    bind_dialog(hooks, probe);
    RenderChoice choice;
    const int32_t result = ui_choose_render_device(&probe, 0x110, 0, &devices, choice, hooks);
    OA_CHECK(result == 1);
    OA_CHECK(std::strcmp(probe.title, "Choose a rendering device:") == 0);
    OA_CHECK(std::strcmp(probe.class_name, "LISTBOX") == 0);
    OA_CHECK(probe.style == 0x50300001u);
    OA_CHECK(probe.x == 5);
    OA_CHECK(probe.y == 5);
    OA_CHECK(probe.width == 90);
    OA_CHECK(probe.height == 70);
    OA_CHECK(probe.instance == &probe.font_token);
    OA_CHECK(probe.id_index == -12);
    OA_CHECK(probe.id_value == 0x29a);
    OA_CHECK(choice.list_window == &probe.list_token);
    OA_CHECK(choice.devices == &devices);
    OA_CHECK(walk.order.size() == 2u);
    OA_CHECK(walk.order[0] == "label");
    OA_CHECK(walk.order[1] == "kind");
    OA_CHECK(probe.lines.size() == 1u);
    OA_CHECK(probe.lines[0] == "Hardware: Primary");
    OA_CHECK(probe.extent_count == 17);
    OA_CHECK(probe.extent_word == expected_width);
    OA_CHECK(probe.sends.size() == 4u);
    OA_CHECK(probe.sends[0] == 0x31u);
    OA_CHECK(probe.sends[1] == 0x180u);
    OA_CHECK(probe.sends[2] == 0x194u);
    OA_CHECK(probe.sends[3] == 0x186u);
}

void check_device() {
    check_one_device(30, 10, 40);
    check_one_device(1989, 10, 1999);
    check_one_device(1990, 10, 0);

    DialogProbe skipped;
    skipped.average = 10;
    skipped.extent_ok = 0;
    skipped.extent_cx[0] = 50;
    DeviceWalk walk;
    walk.count = 1;
    walk.kinds[0] = "Hardware";
    walk.labels[0] = "Primary";
    RenderDeviceOps ops{device_more, device_kind, device_label};
    RenderDeviceList devices;
    devices.ops = &ops;
    devices.user = &walk;
    RenderDialogHooks hooks;
    bind_dialog(hooks, skipped);
    RenderChoice choice;
    OA_CHECK(ui_choose_render_device(&skipped, 0x110, 0, &devices, choice, hooks) == 1);
    OA_CHECK(skipped.extent_word == 0);

    DialogProbe pair;
    pair.average = 10;
    pair.extent_cx[0] = 30;
    pair.extent_cx[1] = 5;
    DeviceWalk two;
    two.count = 2;
    two.kinds[0] = "Hardware";
    two.labels[0] = "Primary";
    two.kinds[1] = "Software";
    two.labels[1] = "Tiny";
    devices.user = &two;
    bind_dialog(hooks, pair);
    OA_CHECK(ui_choose_render_device(&pair, 0x110, 0, &devices, choice, hooks) == 1);
    OA_CHECK(pair.extent_word == 40);
    OA_CHECK(pair.lines.size() == 2u);
    OA_CHECK(pair.lines[1] == "Software: Tiny");

    DialogProbe empty;
    bind_dialog(hooks, empty);
    DeviceWalk none;
    devices.user = &none;
    OA_CHECK(ui_choose_render_device(&empty, 0x110, 0, &devices, choice, hooks) == 1);
    OA_CHECK(empty.lines.empty());
    OA_CHECK(empty.extent_word == 0);
    OA_CHECK(empty.sends.size() == 3u);
    OA_CHECK(empty.sends[0] == 0x31u);
    OA_CHECK(empty.sends[1] == 0x194u);
    OA_CHECK(empty.sends[2] == 0x186u);

    DialogProbe other;
    bind_dialog(hooks, other);
    OA_CHECK(ui_choose_render_device(&other, 0x100, 0, &devices, choice, hooks) == 0);
    OA_CHECK(other.calls.empty());

    char list_window = 0;
    choice.list_window = &list_window;
    choice.devices = &devices;
    DialogProbe ok;
    ok.choice = 4;
    bind_dialog(hooks, ok);
    OA_CHECK(ui_choose_render_device(&ok, 0x111, 1u, &devices, choice, hooks) == 1);
    OA_CHECK(ok.ended == 4);
    OA_CHECK(ok.destroyed == &list_window);
    OA_CHECK(choice.devices == nullptr);
    OA_CHECK(ok.sends.size() == 1u);
    OA_CHECK(ok.sends[0] == 0x188u);

    choice.list_window = &list_window;
    choice.devices = &devices;
    DialogProbe cancel;
    bind_dialog(hooks, cancel);
    OA_CHECK(ui_choose_render_device(&cancel, 0x111, 2u, &devices, choice, hooks) == 1);
    OA_CHECK(cancel.ended == -1);
    OA_CHECK(cancel.sends.empty());
    OA_CHECK(choice.devices == nullptr);

    choice.devices = &devices;
    DialogProbe clicked;
    clicked.choice = 6;
    bind_dialog(hooks, clicked);
    const uint32_t click = (2u << 16) | 0x29au;
    OA_CHECK(ui_choose_render_device(&clicked, 0x111, click, &devices, choice, hooks) == 1);
    OA_CHECK(clicked.ended == 6);
    OA_CHECK(clicked.sends.size() == 1u);
    OA_CHECK(clicked.sends[0] == 0x188u);

    choice.devices = &devices;
    DialogProbe glance;
    bind_dialog(hooks, glance);
    const uint32_t notice = (1u << 16) | 0x29au;
    OA_CHECK(ui_choose_render_device(&glance, 0x111, notice, &devices, choice, hooks) == 1);
    OA_CHECK(!glance.ended_called);
    OA_CHECK(choice.devices == &devices);

    DialogProbe stray;
    bind_dialog(hooks, stray);
    OA_CHECK(ui_choose_render_device(&stray, 0x111, 3u, &devices, choice, hooks) == 1);
    OA_CHECK(!stray.ended_called);
}

#ifndef _WIN32
void expect_abort(void (*call)(), const char* name) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[120];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_boot() {
    auto game = std::make_unique<KingdomsGame>();
    FrontendBootState state;
    FrontendBootInput input;
    FrontendBootHooks hooks;
    ui_boot_frontend(*game, state, input, hooks);
}

void abort_step() {
    ui_boot_scheduled_step();
}

void abort_dialog() {
    RenderChoice choice;
    RenderDialogHooks hooks;
    ui_choose_render_device(nullptr, 0x110, 0, nullptr, choice, hooks);
}
#endif

} // namespace

void check_startup() {
    OA_CHECK(oa::kingdoms::ui::frontend::startup::not_implemented_routines().empty());
    check_paths();
    check_lines();
    check_loader();
    check_caret();
    check_boot();
    check_device();
#ifndef _WIN32
    expect_abort(abort_boot, "create the menu root");
    expect_abort(abort_step, "run the scheduled front-end step");
    expect_abort(abort_dialog, "set the window title");
#endif
}
