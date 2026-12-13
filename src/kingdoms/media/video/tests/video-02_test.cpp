// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu clips, the mission chosen before a side movie, and the colour tables
// released when the display shuts down. An unset call ends the program and
// names the call.

#include "oa/kingdoms/media/video.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace video = oa::kingdoms::media::video;

constexpr int k_event_limit = 16;

enum class Step { release_display, release_search, free_block, trails };

struct Event {
    Step step = Step::release_display;
    void* pointer = nullptr;
    uint32_t action = 0;
    uint32_t count = 0;
    void* extra = nullptr;
    int profile = 0;
};

Event g_events[k_event_limit];
int g_event_count = 0;
bool g_record = false;

void note(Event event) {
    if (!g_record || g_event_count >= k_event_limit)
        return;
    g_events[g_event_count++] = event;
}

void note_free(void* block) {
    Event event;
    event.step = Step::free_block;
    event.pointer = block;
    note(event);
}

struct OpenLog {
    int count = 0;
    std::string paths[8];
    int32_t lefts[8]{};
    int32_t tops[8]{};
    video::MenuClip* clips[8]{};
};

void open_clip(void* context, video::MenuClip& clip, const char* path, int32_t left, int32_t top) {
    auto* log = static_cast<OpenLog*>(context);
    if (log->count < 8) {
        log->paths[log->count] = path;
        log->lefts[log->count] = left;
        log->tops[log->count] = top;
        log->clips[log->count] = &clip;
    }
    log->count++;
}

struct SideLog {
    oa::kingdoms::KingdomsGame* game = nullptr;
    int selects = 0;
    oa::kingdoms::oa_ref32 missions[4]{};
    int32_t numbers[4]{};
    oa::kingdoms::oa_ref32 number_mission = 0;
    int32_t loaded = 0;
    int plays = 0;
    int32_t phase = 0;
};

void select_mission(void* context, oa::kingdoms::oa_ref32 mission, int32_t number) {
    auto* log = static_cast<SideLog*>(context);
    if (log->selects < 4) {
        log->missions[log->selects] = mission;
        log->numbers[log->selects] = number;
    }
    log->selects++;
    log->game->mission = 0x2222u;
}

int32_t mission_number(void* context, oa::kingdoms::oa_ref32 mission) {
    auto* log = static_cast<SideLog*>(context);
    log->number_mission = mission;
    return log->loaded;
}

void play_named_movie(void* context, int32_t phase) {
    auto* log = static_cast<SideLog*>(context);
    log->plays++;
    log->phase = phase;
}

void release_display(void*) {
    Event event;
    event.step = Step::release_display;
    note(event);
}

void release_search(void*, video::DisplayTables& display) {
    Event event;
    event.step = Step::release_search;
    event.pointer = &display;
    note(event);
}

void restore_mouse_trails(void*, uint32_t action, uint32_t count, void* extra, int update_profile) {
    Event event;
    event.step = Step::trails;
    event.action = action;
    event.count = count;
    event.extra = extra;
    event.profile = update_profile;
    note(event);
}

void select_noop(void*, oa::kingdoms::oa_ref32, int32_t) {
}

int32_t number_noop(void*, oa::kingdoms::oa_ref32) {
    return 0;
}

void release_noop(void*) {
}

void search_noop(void*, video::DisplayTables&) {
}

struct Blocks {
    uint8_t* alpha = nullptr;
    uint8_t* shade = nullptr;
    uint8_t* light = nullptr;
    uint8_t* gray = nullptr;
    uint8_t* blue = nullptr;
};

uint8_t* make_block(std::size_t bytes) {
    return static_cast<uint8_t*>(::operator new(bytes));
}

Blocks make_blocks() {
    Blocks blocks;
    blocks.alpha = make_block(65536);
    blocks.shade = make_block(8192);
    blocks.light = make_block(8192);
    blocks.gray = make_block(256);
    blocks.blue = make_block(256);
    return blocks;
}

bool was_freed(void* block) {
    for (int index = 0; index < g_event_count; ++index) {
        if (g_events[index].step == Step::free_block && g_events[index].pointer == block)
            return true;
    }
    return false;
}

void drop_if_held(uint8_t* block) {
    if (block != nullptr && !was_freed(block))
        ::operator delete(block);
}

void check_shutdown_frame(video::DisplayTables& display, uint32_t trails, int frees) {
    OA_CHECK(g_event_count == frees + 3);
    OA_CHECK(g_events[0].step == Step::release_display);
    OA_CHECK(g_events[1].step == Step::release_search);
    OA_CHECK(g_events[1].pointer == &display);
    for (int index = 0; index < frees; ++index)
        OA_CHECK(g_events[2 + index].step == Step::free_block);
    const Event& last = g_events[g_event_count - 1];
    OA_CHECK(last.step == Step::trails);
    OA_CHECK(last.action == 93u);
    OA_CHECK(last.count == trails);
    OA_CHECK(last.extra == nullptr);
    OA_CHECK(last.profile == 1);
}

void check_unchanged(const video::DisplayTables& display, const video::DisplayTables& before) {
    OA_CHECK(display.colour_flags == before.colour_flags);
    OA_CHECK(display.alpha == before.alpha);
    OA_CHECK(display.shade == before.shade);
    OA_CHECK(display.light == before.light);
    OA_CHECK(display.gray == before.gray);
    OA_CHECK(display.blue == before.blue);
    OA_CHECK(display.mounted_files == before.mounted_files);
}

void check_prefix(const char* prefix, const char* const* paths) {
    video::MenuClipButton button{};
    button.window.left = 17;
    button.window.top = 29;
    button.window.width = 101;
    button.window.height = 202;
    OpenLog log;
    video::MenuClipHooks hooks{};
    hooks.context = &log;
    hooks.open_clip = open_clip;
    video::video_open_bink_slots(button, prefix, hooks);
    OA_CHECK(log.count == 4);
    const auto base = reinterpret_cast<uintptr_t>(&button);
    const uintptr_t offsets[] = {0xd9u, 0xd9u + 24u, 0xd9u + 48u, 0xd9u + 72u};
    for (int index = 0; index < 4; ++index) {
        OA_CHECK(log.paths[index] == paths[index]);
        OA_CHECK(log.lefts[index] == 17);
        OA_CHECK(log.tops[index] == 29);
        OA_CHECK(log.clips[index] == &button.clips[4 + index]);
        OA_CHECK(reinterpret_cast<uintptr_t>(log.clips[index]) - base == offsets[index]);
    }
    OA_CHECK(log.clips[0] != &button.clips[0]);
    OA_CHECK(log.clips[0] != &button.clips[3]);
}

void check_menu_clips() {
    const char* girl[] = {
        "Movies\\gui\\girl4.bik",
        "Movies\\gui\\girl5.bik",
        "Movies\\gui\\girl6.bik",
        "Movies\\gui\\girl7.bik",
    };
    const char* knight[] = {
        "Movies\\gui\\knight4.bik",
        "Movies\\gui\\knight5.bik",
        "Movies\\gui\\knight6.bik",
        "Movies\\gui\\knight7.bik",
    };
    const char* machine[] = {
        "Movies\\gui\\machine4.bik",
        "Movies\\gui\\machine5.bik",
        "Movies\\gui\\machine6.bik",
        "Movies\\gui\\machine7.bik",
    };
    const char* snort[] = {
        "Movies\\gui\\snort4.bik",
        "Movies\\gui\\snort5.bik",
        "Movies\\gui\\snort6.bik",
        "Movies\\gui\\snort7.bik",
    };
    check_prefix("Movies\\gui\\girl", girl);
    check_prefix("Movies\\gui\\knight", knight);
    check_prefix("Movies\\gui\\machine", machine);
    check_prefix("Movies\\gui\\snort", snort);
}

void check_side(int32_t index, uint32_t advance, int32_t loaded, int32_t second) {
    oa::kingdoms::KingdomsGame game{};
    game.mission = 0x1111u;
    SideLog log;
    log.game = &game;
    log.loaded = loaded;
    video::SideMovieHooks hooks{};
    hooks.context = &log;
    hooks.select_mission = select_mission;
    hooks.mission_number = mission_number;
    hooks.play_named_movie = play_named_movie;
    video::video_start_side_movie(game, index, advance, hooks);
    OA_CHECK(log.selects == 2);
    OA_CHECK(log.numbers[0] == index);
    OA_CHECK(log.numbers[1] == second);
    OA_CHECK(log.missions[0] == 0x1111u);
    OA_CHECK(log.missions[1] == 0x2222u);
    OA_CHECK(log.number_mission == 0x2222u);
    OA_CHECK(log.plays == 1);
    OA_CHECK(log.phase == 1);
}

void check_side_movie() {
    check_side(7, 0u, 40, 40);
    check_side(7, 1u, 40, 41);
    check_side(7, 0x100u, 40, 40);
    check_side(7, 0x201u, 40, 41);
    check_side(7, 5u, 40, 41);
    check_side(-1, 0u, -1, -1);
    check_side(-1, 1u, -1, 0);
    check_side(0, 0u, 0, 0);
}

void check_one_table(uint32_t flags, uint8_t* Blocks::* field) {
    g_event_count = 0;
    g_record = true;
    Blocks blocks = make_blocks();
    int search_mark = 0;
    video::DisplayTables display{};
    display.alpha = blocks.alpha;
    display.shade = blocks.shade;
    display.light = blocks.light;
    display.gray = blocks.gray;
    display.blue = blocks.blue;
    display.colour_flags = flags;
    display.mounted_files = &search_mark;
    const video::DisplayTables before = display;
    video::ShutdownHooks hooks{};
    hooks.release_display = release_display;
    hooks.release_search = release_search;
    hooks.restore_mouse_trails = restore_mouse_trails;
    video::video_shutdown_display(display, 9u, hooks);
    check_shutdown_frame(display, 9u, 1);
    OA_CHECK(g_events[2].pointer == blocks.*field);
    check_unchanged(display, before);
    g_record = false;
    drop_if_held(blocks.alpha);
    drop_if_held(blocks.shade);
    drop_if_held(blocks.light);
    drop_if_held(blocks.gray);
    drop_if_held(blocks.blue);
}

void check_shutdown() {
    check_one_table(1u, &Blocks::alpha);
    check_one_table(2u, &Blocks::shade);
    check_one_table(4u, &Blocks::light);
    check_one_table(8u, &Blocks::gray);
    check_one_table(16u, &Blocks::blue);

    g_event_count = 0;
    g_record = true;
    Blocks blocks = make_blocks();
    int search_mark = 0;
    video::DisplayTables display{};
    display.alpha = blocks.alpha;
    display.shade = blocks.shade;
    display.light = blocks.light;
    display.gray = blocks.gray;
    display.blue = blocks.blue;
    display.colour_flags = 31u;
    display.mounted_files = &search_mark;
    const video::DisplayTables before = display;
    video::ShutdownHooks hooks{};
    hooks.release_display = release_display;
    hooks.release_search = release_search;
    hooks.restore_mouse_trails = restore_mouse_trails;
    video::video_shutdown_display(display, 9u, hooks);
    check_shutdown_frame(display, 9u, 5);
    OA_CHECK(g_events[2].pointer == blocks.shade);
    OA_CHECK(g_events[3].pointer == blocks.alpha);
    OA_CHECK(g_events[4].pointer == blocks.light);
    OA_CHECK(g_events[5].pointer == blocks.gray);
    OA_CHECK(g_events[6].pointer == blocks.blue);
    check_unchanged(display, before);
    g_record = false;

    g_event_count = 0;
    g_record = true;
    Blocks wide = make_blocks();
    int wide_mark = 0;
    video::DisplayTables wide_display{};
    wide_display.alpha = wide.alpha;
    wide_display.shade = wide.shade;
    wide_display.light = wide.light;
    wide_display.gray = wide.gray;
    wide_display.blue = wide.blue;
    wide_display.colour_flags = 0x11fu;
    wide_display.mounted_files = &wide_mark;
    const video::DisplayTables wide_before = wide_display;
    video::video_shutdown_display(wide_display, 3u, hooks);
    check_shutdown_frame(wide_display, 3u, 5);
    OA_CHECK(g_events[2].pointer == wide.shade);
    OA_CHECK(g_events[3].pointer == wide.alpha);
    OA_CHECK(g_events[4].pointer == wide.light);
    OA_CHECK(g_events[5].pointer == wide.gray);
    OA_CHECK(g_events[6].pointer == wide.blue);
    check_unchanged(wide_display, wide_before);
    g_record = false;

    g_record = false;
    Blocks missing = make_blocks();
    ::operator delete(missing.alpha);
    missing.alpha = nullptr;
    g_event_count = 0;
    g_record = true;
    int missing_mark = 0;
    video::DisplayTables missing_display{};
    missing_display.alpha = nullptr;
    missing_display.shade = missing.shade;
    missing_display.light = missing.light;
    missing_display.gray = missing.gray;
    missing_display.blue = missing.blue;
    missing_display.colour_flags = 31u;
    missing_display.mounted_files = &missing_mark;
    const video::DisplayTables missing_before = missing_display;
    video::video_shutdown_display(missing_display, 9u, hooks);
    check_shutdown_frame(missing_display, 9u, 5);
    OA_CHECK(g_events[2].pointer == missing.shade);
    OA_CHECK(g_events[3].pointer == nullptr);
    OA_CHECK(g_events[4].pointer == missing.light);
    OA_CHECK(g_events[5].pointer == missing.gray);
    OA_CHECK(g_events[6].pointer == missing.blue);
    check_unchanged(missing_display, missing_before);
    g_record = false;

    auto run_none = [](uint32_t flags, uint32_t trails) {
        g_event_count = 0;
        g_record = true;
        Blocks held = make_blocks();
        int mark = 0;
        video::DisplayTables tables{};
        tables.alpha = held.alpha;
        tables.shade = held.shade;
        tables.light = held.light;
        tables.gray = held.gray;
        tables.blue = held.blue;
        tables.colour_flags = flags;
        tables.mounted_files = &mark;
        const video::DisplayTables saved = tables;
        video::ShutdownHooks calls{};
        calls.release_display = release_display;
        calls.release_search = release_search;
        calls.restore_mouse_trails = restore_mouse_trails;
        video::video_shutdown_display(tables, trails, calls);
        check_shutdown_frame(tables, trails, 0);
        check_unchanged(tables, saved);
        g_record = false;
        drop_if_held(held.alpha);
        drop_if_held(held.shade);
        drop_if_held(held.light);
        drop_if_held(held.gray);
        drop_if_held(held.blue);
    };
    run_none(0u, 0u);
    run_none(0x100u, 9u);
}

void check_preamble() {
    int mark = 51;
    video::DisplayTables display{};
    display.colour_flags = 31u;
    display.mounted_files = &mark;
    video::video_shutdown_preamble();
    OA_CHECK(mark == 51);
    OA_CHECK(display.colour_flags == 31u);
    OA_CHECK(display.mounted_files == &mark);
    OA_CHECK(display.alpha == nullptr);
    OA_CHECK(display.shade == nullptr);
}

void open_unset() {
    video::MenuClipButton button{};
    video::MenuClipHooks hooks{};
    video::video_open_bink_slots(button, "Movies\\gui\\girl", hooks);
}

void select_unset() {
    oa::kingdoms::KingdomsGame game{};
    video::SideMovieHooks hooks{};
    video::video_start_side_movie(game, 7, 0u, hooks);
}

void number_unset() {
    oa::kingdoms::KingdomsGame game{};
    video::SideMovieHooks hooks{};
    hooks.select_mission = select_noop;
    video::video_start_side_movie(game, 7, 0u, hooks);
}

void play_unset() {
    oa::kingdoms::KingdomsGame game{};
    video::SideMovieHooks hooks{};
    hooks.select_mission = select_noop;
    hooks.mission_number = number_noop;
    video::video_start_side_movie(game, 7, 1u, hooks);
}

void release_unset() {
    video::DisplayTables display{};
    video::ShutdownHooks hooks{};
    video::video_shutdown_display(display, 9u, hooks);
}

void search_unset() {
    video::DisplayTables display{};
    video::ShutdownHooks hooks{};
    hooks.release_display = release_noop;
    video::video_shutdown_display(display, 9u, hooks);
}

void trails_unset() {
    video::DisplayTables display{};
    video::ShutdownHooks hooks{};
    hooks.release_display = release_noop;
    hooks.release_search = search_noop;
    video::video_shutdown_display(display, 9u, hooks);
}

#ifndef _WIN32
void expect_named_end(const char* name, void (*body)()) {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1)
            body();
        _exit(0);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s", name);
    OA_CHECK(std::strstr(text, expected) != nullptr);
}
#endif

} // namespace

void operator delete(void* block) noexcept {
    note_free(block);
    std::free(block);
}

void operator delete(void* block, std::size_t) noexcept {
    ::operator delete(block);
}

int main() {
    check_menu_clips();
    check_side_movie();
    check_shutdown();
    check_preamble();
#ifndef _WIN32
    expect_named_end("open_clip", open_unset);
    expect_named_end("select_mission", select_unset);
    expect_named_end("mission_number", number_unset);
    expect_named_end("play_named_movie", play_unset);
    expect_named_end("release_display", release_unset);
    expect_named_end("release_search", search_unset);
    expect_named_end("restore_mouse_trails", trails_unset);
#endif
    return oa::test::check_exit_status();
}
