// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight-grid byte counts, the command-line save path, and the block scramble.
// An unset hook names itself and ends the program.

#include "oa/formats/sqsh.hpp"
#include "oa/kingdoms/data/persist.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace persist = oa::kingdoms::data::persist;

oa::kingdoms::KingdomsGame& match() {
    static oa::kingdoms::KingdomsGame game{};
    return game;
}

void set_map(int32_t tiles_x, int32_t tiles_y, uint32_t grid) {
    match().map_tiles_x = tiles_x;
    match().map_tiles_y = tiles_y;
    match().sight_grid = grid;
}

struct GridFake {
    int32_t account_result = 1;
    int32_t blob_result = 1;
    uint32_t size_result = 0;
    bool set_on_account = false;
    int32_t account_tiles_x = 0;
    int32_t account_tiles_y = 0;
    uint32_t account_grid = 0;
    bool set_on_blob = false;
    int32_t blob_tiles_x = 0;
    int32_t blob_tiles_y = 0;
    uint32_t blob_grid = 0;
    bool set_on_size = false;
    uint32_t size_grid = 0;
    int account_calls = 0;
    int blob_calls = 0;
    int size_calls = 0;
    int write_calls = 0;
    int read_calls = 0;
    char account_name[32]{};
    char blob_name[32]{};
    uint32_t io_grid = 0;
    uint32_t io_bytes = 0;
    char order[8]{};
};

void note(GridFake* fake, char mark) {
    const std::size_t used = std::strlen(fake->order);
    if (used + 1 < sizeof fake->order) {
        fake->order[used] = mark;
        fake->order[used + 1] = '\0';
    }
}

int32_t open_account(void* context, const char* name) {
    auto* fake = static_cast<GridFake*>(context);
    note(fake, 'a');
    fake->account_calls += 1;
    std::snprintf(fake->account_name, sizeof fake->account_name, "%s", name);
    if (fake->set_on_account) {
        set_map(fake->account_tiles_x, fake->account_tiles_y, fake->account_grid);
    }
    return fake->account_result;
}

int32_t open_blob(void* context, const char* name) {
    auto* fake = static_cast<GridFake*>(context);
    note(fake, 'b');
    fake->blob_calls += 1;
    std::snprintf(fake->blob_name, sizeof fake->blob_name, "%s", name);
    if (fake->set_on_blob) {
        set_map(fake->blob_tiles_x, fake->blob_tiles_y, fake->blob_grid);
    }
    return fake->blob_result;
}

uint32_t blob_size(void* context) {
    auto* fake = static_cast<GridFake*>(context);
    note(fake, 's');
    fake->size_calls += 1;
    if (fake->set_on_size) {
        match().sight_grid = fake->size_grid;
    }
    return fake->size_result;
}

void write_blob(void* context, uint32_t grid, uint32_t bytes) {
    auto* fake = static_cast<GridFake*>(context);
    note(fake, 'w');
    fake->write_calls += 1;
    fake->io_grid = grid;
    fake->io_bytes = bytes;
}

void read_blob(void* context, uint32_t grid, uint32_t bytes) {
    auto* fake = static_cast<GridFake*>(context);
    note(fake, 'r');
    fake->read_calls += 1;
    fake->io_grid = grid;
    fake->io_bytes = bytes;
}

persist::SightGridHooks grid_hooks(GridFake& fake) {
    persist::SightGridHooks hooks{};
    hooks.context = &fake;
    hooks.open_account = open_account;
    hooks.open_blob = open_blob;
    hooks.blob_size = blob_size;
    hooks.write_blob = write_blob;
    hooks.read_blob = read_blob;
    return hooks;
}

struct CommandFake {
    const char* token_text = "";
    int token_calls = 0;
    int32_t token_index = 0;
    bool fallback_null = false;
    char fallback[8]{};
    int dir_calls = 0;
    char dir_path[64]{};
    int write_calls = 0;
    char write_path[300]{};
    char write_description[64]{};
    int32_t write_game_id = 0;
    char order[8]{};
};

void note_command(CommandFake* fake, char mark) {
    const std::size_t used = std::strlen(fake->order);
    if (used + 1 < sizeof fake->order) {
        fake->order[used] = mark;
        fake->order[used + 1] = '\0';
    }
}

const char* token_at(void* context, int32_t index, const char* fallback) {
    auto* fake = static_cast<CommandFake*>(context);
    note_command(fake, 't');
    fake->token_calls += 1;
    fake->token_index = index;
    if (fallback == nullptr) {
        fake->fallback_null = true;
    } else {
        std::snprintf(fake->fallback, sizeof fake->fallback, "%s", fallback);
    }
    return fake->token_text;
}

void make_directory(void* context, const char* path) {
    auto* fake = static_cast<CommandFake*>(context);
    note_command(fake, 'd');
    fake->dir_calls += 1;
    std::snprintf(fake->dir_path, sizeof fake->dir_path, "%s", path);
}

void write_sections(void* context, const char* path, const char* description, int32_t game_id) {
    auto* fake = static_cast<CommandFake*>(context);
    note_command(fake, 'w');
    fake->write_calls += 1;
    std::snprintf(fake->write_path, sizeof fake->write_path, "%s", path);
    std::snprintf(fake->write_description, sizeof fake->write_description, "%s", description);
    fake->write_game_id = game_id;
}

persist::CommandSaveHooks command_hooks(CommandFake& fake) {
    persist::CommandSaveHooks hooks{};
    hooks.context = &fake;
    hooks.token = token_at;
    hooks.make_directory = make_directory;
    hooks.write_sections = write_sections;
    return hooks;
}

CommandFake run_command(int32_t count, const char* token) {
    CommandFake fake{};
    fake.token_text = token;
    const persist::CommandSaveHooks hooks = command_hooks(fake);
    persist::save_prepare_multiplayer_savegame_path(count, hooks);
    return fake;
}

void check_not_implemented_set() {
    const auto listed = persist::not_implemented_routines();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(listed.empty());
}

void check_write_byte_counts() {
    struct Case {
        int32_t tiles_x;
        int32_t tiles_y;
        uint32_t grid;
        uint32_t bytes;
    };

    const Case cases[] = {
        {3, 5, 0x10u, 7u},
        {5, 5, 0x20u, 12u},
        {0x40000000, 2, 0x30u, 0u},
        {0x40000001, 2, 0x40u, 1u},
        {-1, 1, 0x50u, 0x3fffffffu},
    };
    for (const Case& item : cases) {
        set_map(item.tiles_x, item.tiles_y, item.grid);
        GridFake fake{};
        fake.account_result = 0;
        fake.blob_result = 0;
        persist::save_write_terrain_mapping(match(), grid_hooks(fake));
        OA_CHECK(fake.write_calls == 1);
        OA_CHECK(fake.io_grid == item.grid);
        OA_CHECK(fake.io_bytes == item.bytes);
        OA_CHECK(std::strcmp(fake.account_name, "Mapping") == 0);
        OA_CHECK(std::strcmp(fake.blob_name, "Data") == 0);
        OA_CHECK(std::strcmp(fake.order, "abw") == 0);
    }
}

void check_write_reads_tiles_before_the_blob() {
    set_map(1, 1, 0x1u);
    GridFake fake{};
    fake.account_result = 0;
    fake.set_on_account = true;
    fake.account_tiles_x = 8;
    fake.account_tiles_y = 2;
    fake.account_grid = 0x111u;
    fake.set_on_blob = true;
    fake.blob_tiles_x = 100;
    fake.blob_tiles_y = 100;
    fake.blob_grid = 0x222u;
    persist::save_write_terrain_mapping(match(), grid_hooks(fake));
    OA_CHECK(fake.write_calls == 1);
    OA_CHECK(fake.io_bytes == 8u);
    OA_CHECK(fake.io_grid == 0x222u);
    OA_CHECK(std::strcmp(fake.order, "abw") == 0);
}

void check_read_byte_counts() {
    struct Case {
        int32_t tiles_x;
        int32_t tiles_y;
        uint32_t grid;
        uint32_t size;
        bool copies;
        uint32_t bytes;
    };

    const Case cases[] = {
        {5, 5, 0x20u, 12u, true, 12u},
        {5, 5, 0x20u, 13u, false, 0u},
        {5, 5, 0x20u, 11u, false, 0u},
        {3, 5, 0x10u, 7u, true, 7u},
        {0x40000000, 2, 0x30u, 0u, true, 0u},
        {0x40000001, 2, 0x40u, 1u, true, 1u},
        {0x40000001, 2, 0x40u, 2u, false, 0u},
        {-1, 1, 0x50u, 0x3fffffffu, true, 0x3fffffffu},
    };
    for (const Case& item : cases) {
        set_map(item.tiles_x, item.tiles_y, item.grid);
        GridFake fake{};
        fake.account_result = 1;
        fake.blob_result = 1;
        fake.size_result = item.size;
        persist::save_read_terrain_mapping(match(), grid_hooks(fake));
        OA_CHECK(std::strcmp(fake.account_name, "Mapping") == 0);
        OA_CHECK(std::strcmp(fake.blob_name, "Data") == 0);
        if (item.copies) {
            OA_CHECK(fake.read_calls == 1);
            OA_CHECK(fake.io_grid == item.grid);
            OA_CHECK(fake.io_bytes == item.bytes);
            OA_CHECK(std::strcmp(fake.order, "absr") == 0);
        } else {
            OA_CHECK(fake.read_calls == 0);
            OA_CHECK(std::strcmp(fake.order, "abs") == 0);
        }
    }
}

void check_read_whole_results() {
    set_map(3, 5, 0x10u);
    GridFake created{};
    created.account_result = 0;
    persist::SightGridHooks created_hooks{};
    created_hooks.context = &created;
    created_hooks.open_account = open_account;
    persist::save_read_terrain_mapping(match(), created_hooks);
    OA_CHECK(created.account_calls == 1);
    OA_CHECK(created.blob_calls == 0);
    OA_CHECK(std::strcmp(created.order, "a") == 0);

    GridFake wide{};
    wide.account_result = 0x100;
    wide.blob_result = 0;
    persist::SightGridHooks wide_hooks{};
    wide_hooks.context = &wide;
    wide_hooks.open_account = open_account;
    wide_hooks.open_blob = open_blob;
    persist::save_read_terrain_mapping(match(), wide_hooks);
    OA_CHECK(wide.blob_calls == 1);
    OA_CHECK(wide.size_calls == 0);
    OA_CHECK(std::strcmp(wide.order, "ab") == 0);

    GridFake held{};
    held.account_result = 1;
    held.blob_result = 0x100;
    held.size_result = 8;
    persist::save_read_terrain_mapping(match(), grid_hooks(held));
    OA_CHECK(held.size_calls == 1);
    OA_CHECK(held.read_calls == 0);
    OA_CHECK(std::strcmp(held.order, "abs") == 0);
}

void check_read_uses_tiles_after_the_blob_opens() {
    set_map(1, 1, 0x1u);
    GridFake fake{};
    fake.account_result = 1;
    fake.blob_result = 1;
    fake.set_on_account = true;
    fake.account_tiles_x = 2;
    fake.account_tiles_y = 2;
    fake.set_on_blob = true;
    fake.blob_tiles_x = 6;
    fake.blob_tiles_y = 2;
    fake.blob_grid = 0x55u;
    fake.set_on_size = true;
    fake.size_grid = 0x99u;
    fake.size_result = 6;
    persist::save_read_terrain_mapping(match(), grid_hooks(fake));
    OA_CHECK(fake.read_calls == 1);
    OA_CHECK(fake.io_bytes == 6u);
    OA_CHECK(fake.io_grid == 0x99u);
    OA_CHECK(std::strcmp(fake.order, "absr") == 0);
}

void check_command_save() {
    const int32_t quiet[] = {1, 0, -1, INT32_MIN};
    for (int32_t count : quiet) {
        const CommandFake fake = run_command(count, "hill");
        OA_CHECK(fake.token_calls == 0);
        OA_CHECK(fake.dir_calls == 0);
        OA_CHECK(fake.write_calls == 0);
        OA_CHECK(fake.order[0] == '\0');
    }

    const CommandFake hill = run_command(2, "hill");
    OA_CHECK(hill.token_calls == 1);
    OA_CHECK(hill.token_index == 1);
    OA_CHECK(!hill.fallback_null);
    OA_CHECK(std::strcmp(hill.fallback, "") == 0);
    OA_CHECK(hill.dir_calls == 1);
    OA_CHECK(std::strcmp(hill.dir_path, "savegame") == 0);
    OA_CHECK(hill.write_calls == 1);
    OA_CHECK(std::strcmp(hill.write_path, "savegame\\hill.sav") == 0);
    OA_CHECK(std::strcmp(hill.write_description, "Generic Game Description") == 0);
    OA_CHECK(hill.write_game_id == 0x29a);
    OA_CHECK(std::strcmp(hill.order, "tdw") == 0);

    const CommandFake empty = run_command(2, "");
    OA_CHECK(std::strcmp(empty.write_path, "savegame\\.sav") == 0);
    OA_CHECK(std::strcmp(empty.dir_path, "savegame") == 0);
}

void check_path_buffer() {
    char name[244];
    std::memset(name, 'a', 242);
    name[242] = '\0';
    const CommandFake fit = run_command(2, name);
    OA_CHECK(std::strlen(fit.write_path) == 255);
    OA_CHECK(std::strncmp(fit.write_path, "savegame\\", 9) == 0);
    OA_CHECK(std::strcmp(fit.write_path + 251, ".sav") == 0);

    std::memset(name, 'a', 243);
    name[243] = '\0';
    const CommandFake cut = run_command(2, name);
    OA_CHECK(std::strlen(cut.write_path) == 255);
    OA_CHECK(std::strncmp(cut.write_path, "savegame\\", 9) == 0);
    OA_CHECK(std::strcmp(cut.write_path + 252, ".sa") == 0);
}

void check_scramble() {
    uint8_t scrambled[5] = {0x00, 0x10, 0x7f, 0xff, 0x01};
    oa::formats::sqsh::encrypt_chunk(scrambled);
    const uint8_t expect_scrambled[5] = {0x00, 0x12, 0x7f, 0xff, 0x09};
    OA_CHECK(std::memcmp(scrambled, expect_scrambled, 5) == 0);

    uint8_t plain[5] = {0x00, 0x12, 0x7f, 0xff, 0x09};
    oa::formats::sqsh::decrypt_chunk(plain);
    const uint8_t expect_plain[5] = {0x00, 0x10, 0x7f, 0xff, 0x01};
    OA_CHECK(std::memcmp(plain, expect_plain, 5) == 0);

    const uint8_t sum_bytes[5] = {0x00, 0x10, 0x7f, 0xff, 0x01};
    OA_CHECK(oa::formats::sqsh::chunk_checksum(sum_bytes) == 0x18f);
    OA_CHECK(oa::formats::sqsh::chunk_checksum({}) == 0);

    uint8_t wrapped[257] = {};
    wrapped[256] = 0x5a;
    oa::formats::sqsh::encrypt_chunk(wrapped);
    OA_CHECK(wrapped[0] == 0x00);
    OA_CHECK(wrapped[255] == 0xfe);
    OA_CHECK(wrapped[256] == 0x5a);
}

using AbortFn = void (*)();

void abort_layout() {
    persist::not_implemented("layout");
}

void abort_open_account() {
    persist::SightGridHooks hooks{};
    persist::save_write_terrain_mapping(match(), hooks);
}

void abort_open_blob() {
    GridFake fake{};
    persist::SightGridHooks hooks{};
    hooks.context = &fake;
    hooks.open_account = open_account;
    persist::save_write_terrain_mapping(match(), hooks);
}

void abort_write_blob() {
    GridFake fake{};
    persist::SightGridHooks hooks{};
    hooks.context = &fake;
    hooks.open_account = open_account;
    hooks.open_blob = open_blob;
    persist::save_write_terrain_mapping(match(), hooks);
}

void abort_blob_size() {
    set_map(0, 0, 0);
    GridFake fake{};
    fake.account_result = 1;
    fake.blob_result = 1;
    persist::SightGridHooks hooks{};
    hooks.context = &fake;
    hooks.open_account = open_account;
    hooks.open_blob = open_blob;
    persist::save_read_terrain_mapping(match(), hooks);
}

void abort_read_blob() {
    set_map(5, 5, 1);
    GridFake fake{};
    fake.account_result = 1;
    fake.blob_result = 1;
    fake.size_result = 12;
    persist::SightGridHooks hooks{};
    hooks.context = &fake;
    hooks.open_account = open_account;
    hooks.open_blob = open_blob;
    hooks.blob_size = blob_size;
    persist::save_read_terrain_mapping(match(), hooks);
}

void abort_token() {
    persist::CommandSaveHooks hooks{};
    persist::save_prepare_multiplayer_savegame_path(2, hooks);
}

void abort_make_directory() {
    CommandFake fake{};
    fake.token_text = "hill";
    persist::CommandSaveHooks hooks{};
    hooks.context = &fake;
    hooks.token = token_at;
    persist::save_prepare_multiplayer_savegame_path(2, hooks);
}

void abort_write_sections() {
    CommandFake fake{};
    fake.token_text = "hill";
    persist::CommandSaveHooks hooks{};
    hooks.context = &fake;
    hooks.token = token_at;
    hooks.make_directory = make_directory;
    persist::save_prepare_multiplayer_savegame_path(2, hooks);
}

#ifndef _WIN32
void expect_abort(AbortFn fn, const char* needle) {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(stdout);
    std::fflush(stderr);
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1) {
            fn();
        }
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, needle) != nullptr);
}
#endif

} // namespace

int main() {
    check_not_implemented_set();
    check_write_byte_counts();
    check_write_reads_tiles_before_the_blob();
    check_read_byte_counts();
    check_read_whole_results();
    check_read_uses_tiles_after_the_blob_opens();
    check_command_save();
    check_path_buffer();
    check_scramble();
#ifndef _WIN32
    expect_abort(abort_layout, "not implemented: layout");
    expect_abort(abort_open_account, "not implemented: open_account");
    expect_abort(abort_open_blob, "not implemented: open_blob");
    expect_abort(abort_write_blob, "not implemented: write_blob");
    expect_abort(abort_blob_size, "not implemented: blob_size");
    expect_abort(abort_read_blob, "not implemented: read_blob");
    expect_abort(abort_token, "not implemented: token");
    expect_abort(abort_make_directory, "not implemented: make_directory");
    expect_abort(abort_write_sections, "not implemented: write_sections");
#endif
    return oa::test::check_exit_status();
}
