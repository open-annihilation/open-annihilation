// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight-grid byte counts, the command-line save path, and the block scramble.
// An unset hook names itself and ends the program.

#include "oa/data/save_bank/squash.hpp"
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

namespace bank = oa::data::save_bank;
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

void check_layout() {
    const auto& l = persist::bank_layout;
    OA_CHECK(std::strcmp(persist::savegame_description, "Kingdoms Saved Game v1") == 0);
    OA_CHECK(l.header_bytes == 0x22);
    OA_CHECK(l.format_version == 1);
    OA_CHECK(std::memcmp(l.magic, "HAPIBANK", 8) == 0);
    OA_CHECK(l.magic_bytes == 8);
    OA_CHECK(l.magic_at == 0);
    OA_CHECK(l.description_at == 0x08);
    OA_CHECK(l.pool_offset_at == 0x0c);
    OA_CHECK(l.first_account_at == 0x10);
    OA_CHECK(l.version_at == 0x14);
    OA_CHECK(l.pool_packed_at == 0x18);
    OA_CHECK(l.account_header_bytes == 0x20);
    OA_CHECK(l.account_size_at == 0);
    OA_CHECK(l.account_name_at == 4);
    OA_CHECK(l.account_int_count_at == 8);
    OA_CHECK(l.account_real_count_at == 0x0c);
    OA_CHECK(l.account_text_count_at == 0x10);
    OA_CHECK(l.account_blob_count_at == 0x14);
    OA_CHECK(l.account_packed_at == 0x18);
    OA_CHECK(l.packed_flag == 1);
    OA_CHECK(l.int_stride == 8);
    OA_CHECK(l.int_name_at == 0);
    OA_CHECK(l.int_value_at == 4);
    OA_CHECK(l.real_stride == 12);
    OA_CHECK(l.real_name_at == 0);
    OA_CHECK(l.real_bits_at == 4);
    OA_CHECK(l.text_stride == 8);
    OA_CHECK(l.text_name_at == 0);
    OA_CHECK(l.text_value_at == 4);
    OA_CHECK(l.blob_stride == 16);
    OA_CHECK(l.blob_name_at == 0);
    OA_CHECK(l.blob_id_at == 4);
    OA_CHECK(l.blob_data_at == 8);
    OA_CHECK(l.blob_size_at == 0x0c);
    OA_CHECK(l.blob_id_marker == -1);
    OA_CHECK(!l.carry_real_name_into_blob_id);
    OA_CHECK(l.blob_id_initial == 0x22);
}

void check_grid_transfers() {
    struct Case {
        int32_t x{};
        int32_t y{};
        uint32_t grid{};
        int32_t count{};
    };

    const Case cases[] = {
        {3, 5, 0x10, 7},
        {5, 5, 0x20, 12},
        {0x40000000, 2, 0, 0},
        {0x40000001, 2, 0x40, 1},
        {8, 2, 0x11, 8},
        {6, 2, 0x19, 6},
    };
    for (const Case& item : cases) {
        bank::Bank saved{};
        OA_CHECK(bank::bank_reset(&saved));
        set_map(item.x, item.y, item.grid);
        uint8_t source[] = {99, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 98};
        const persist::SightGridStorage storage =
            item.count == 0 ? persist::SightGridStorage{}
                            : persist::SightGridStorage{item.grid - 1, source};
        persist::save_write_terrain_mapping(match(), saved, storage);
        OA_CHECK(saved.accounts->count == 1);
        OA_CHECK(saved.accounts->open == 0);
        OA_CHECK(bank::bank_blob_size(&saved) == item.count);
        if (saved.accounts->count == 1) {
            const auto& account = saved.accounts->items[0];
            OA_CHECK(std::strcmp(account.name, "Mapping") == 0);
            OA_CHECK(account.blob_count == 1);
            OA_CHECK(account.open_blob == 0);
            if (account.blob_count == 1) {
                const auto& blob = account.blobs[0];
                OA_CHECK(blob.named == 1);
                OA_CHECK(std::strcmp(blob.name, "Data") == 0);
                OA_CHECK(blob.position == item.count);
            }
        }
        bank::bank_blob_seek(&saved, 0);
        uint8_t destination[14]{};
        // Leave a byte on each side of the grid.
        if (item.count != 0) {
            persist::save_read_terrain_mapping(match(), saved, {item.grid - 1, destination});
            OA_CHECK(
                std::memcmp(destination + 1, source + 1, static_cast<std::size_t>(item.count)) == 0
            );
            OA_CHECK(destination[0] == 0);
            OA_CHECK(destination[item.count + 1] == 0);
        } else {
            persist::save_read_terrain_mapping(match(), saved, {});
        }
        bank::bank_destroy(&saved);
    }
}

void check_missing_or_wrong_grid() {
    bank::Bank saved{};
    OA_CHECK(bank::bank_reset(&saved));
    set_map(5, 5, 0x20);
    uint8_t grid[13]{};
    persist::save_read_terrain_mapping(match(), saved, {0x20, grid});
    OA_CHECK(bank::bank_open_account(&saved, "Mapping"));
    OA_CHECK(bank::bank_find_blob_name(&saved, "Data", false) == -1);
    persist::save_read_terrain_mapping(match(), saved, {0x20, grid});
    OA_CHECK(bank::bank_find_blob_name(&saved, "Data", false) == 0);
    OA_CHECK(bank::bank_blob_size(&saved) == 0);
    const uint8_t data[13] = {42};
    for (const uint32_t size : {11u, 13u}) {
        OA_CHECK(bank::bank_blob_write(&saved, data, size) == size);
        bank::bank_blob_seek(&saved, 0);
        persist::save_read_terrain_mapping(match(), saved, {0x20, grid});
        OA_CHECK(grid[0] == 0);
        OA_CHECK(saved.accounts->items[0].blobs[0].position == 0);
    }
    OA_CHECK(bank::bank_reset(&saved));
    OA_CHECK(saved.accounts->count == 0);
    OA_CHECK(saved.accounts->open == -1);
    bank::bank_destroy(&saved);
}

void check_count_past_half_a_gibibyte() {
    // A tile product of 0x40000002 counts 0x20000001 bytes, so a blob of one
    // byte is not the grid and nothing is copied.
    bank::Bank saved{};
    OA_CHECK(bank::bank_reset(&saved));
    bank::bank_open_account(&saved, "Mapping");
    bank::bank_open_blob_name(&saved, "Data");
    const uint8_t one[1] = {42};
    OA_CHECK(bank::bank_blob_write(&saved, one, 1) == 1);
    bank::bank_blob_seek(&saved, 0);
    set_map(0x40000002, 1, 0x20);
    uint8_t grid[4]{};
    persist::save_read_terrain_mapping(match(), saved, {0x20, grid});
    OA_CHECK(grid[0] == 0);
    OA_CHECK(saved.accounts->items[0].blobs[0].position == 0);
    bank::bank_destroy(&saved);
}

void check_block_codec() {
    const uint8_t plain[] = {0x00, 0x10, 0x7f, 0xff, 0x01};
    uint8_t block[128]{};
    uint32_t size = sizeof block;
    OA_CHECK(
        bank::squash_pack(block, &size, plain, 5, bank::SquashType::lz77, false) ==
        bank::SquashStatus::ok
    );
    OA_CHECK(size == 28);
    const uint8_t header[] = {
        'S', 'Q', 'S', 'H', 2, 1, 0, 9, 0, 0, 0, 5, 0, 0, 0, 0xaf, 0x01, 0, 0
    };
    OA_CHECK(std::memcmp(block, header, 19) == 0);
    OA_CHECK(bank::squash_unpacked_size(block, size) == 5);
    uint8_t restored[5]{};
    OA_CHECK(bank::squash_unpack(restored, 5, block, size) == bank::SquashStatus::ok);
    OA_CHECK(std::memcmp(restored, plain, 5) == 0);

    OA_CHECK(bank::squash_bound(100, bank::SquashType::lz77) == 239);
    OA_CHECK(bank::squash_bound(100, bank::SquashType::zlib) == 229);
    OA_CHECK(bank::squash_bound(100, bank::SquashType::stored) == 0);
    OA_CHECK(bank::squash_bound(100, static_cast<bank::SquashType>(3)) == 0);
    const char* names[] = {
        "SQUASHERR_OK",
        "SQUASHERR_BADHEADER",
        "SQUASHERR_BADCHECKSUM",
        "SQUASHERR_BADUNPACKSIZE",
        "SQUASHERR_BADUNPACKTYPE",
        "SQUASHERR_BADPACKTYPE",
        "SQUASHERR_BADPARAMS"
    };
    for (int i = 0; i < 7; ++i)
        OA_CHECK(
            std::strcmp(bank::squash_status_name(static_cast<bank::SquashStatus>(i)), names[i]) == 0
        );
    OA_CHECK(bank::squash_status_name(static_cast<bank::SquashStatus>(7)) == nullptr);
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

void abort_short_storage() {
    bank::Bank saved{};
    OA_CHECK(bank::bank_reset(&saved));
    set_map(3, 5, 0x10);
    uint8_t grid[6]{};
    persist::save_write_terrain_mapping(match(), saved, {0x10, grid});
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
    check_layout();
    check_grid_transfers();
    check_missing_or_wrong_grid();
    check_count_past_half_a_gibibyte();
    check_block_codec();
    check_command_save();
    check_path_buffer();
    check_scramble();
#ifndef _WIN32
    expect_abort(abort_layout, "not implemented: layout");
    expect_abort(abort_short_storage, "sight grid outside its storage");
    expect_abort(abort_token, "not implemented: token");
    expect_abort(abort_make_directory, "not implemented: make_directory");
    expect_abort(abort_write_sections, "not implemented: write_sections");
#endif
    return oa::test::check_exit_status();
}
