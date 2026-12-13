// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The feature-animation list move, the record size, the link that ends a
// list, and the three match fields that head the lists. Calling the helper
// ends the program and names what it was given.

#include "oa/kingdoms/sim/features.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using namespace oa::kingdoms::sim::features;

constexpr int16_t none = static_cast<int16_t>(feature_link_none);

struct Table {
    static constexpr int32_t count = 8;
    KingdomsGame game{};
    FeatureAnimation records[count]{};

    Table() {
        game.feature_index = feature_link_none;
        game.feature_slot = feature_link_none;
        game.feature_extra = static_cast<uint32_t>(feature_link_none);
    }

    void move(int32_t slot, int32_t* destination) {
        sim_unlink_feature_slot(records, slot, destination, game);
    }
};

int32_t signed_free(const KingdomsGame& game) {
    int32_t value = 0;
    std::memcpy(&value, &game.feature_extra, sizeof value);
    return value;
}

void check_names() {
    const auto names = not_implemented_routines();
    const auto registered = pool_not_implemented;
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    OA_CHECK(registered.empty());
    OA_CHECK(names.size() == registered.size());
}

void check_parameters() {
    std::printf(
        "parameters feature_anim_bytes=%d feature_count=%d feature_link_none=%d\n",
        feature_anim_bytes,
        OA_KINGDOMS_FEATURE_ANIM_COUNT,
        feature_link_none
    );
    std::printf("lists active=feature_index settled=feature_slot free=feature_extra\n");
    OA_CHECK(feature_anim_bytes == 0x60);
    OA_CHECK(OA_KINGDOMS_FEATURE_ANIM_COUNT == 2048);
    OA_CHECK(OA_KINGDOMS_FEATURE_ANIM_COUNT * feature_anim_bytes == 0x30000);
    OA_CHECK(feature_link_none == -1);
    OA_CHECK(active_list == &KingdomsGame::feature_index);
    OA_CHECK(settled_list == &KingdomsGame::feature_slot);
    OA_CHECK(free_list == &KingdomsGame::feature_extra);
    OA_CHECK(sizeof(FeatureAnimation) == static_cast<std::size_t>(feature_anim_bytes));
    OA_CHECK(offsetof(FeatureAnimation, next) == 0);
    OA_CHECK(offsetof(FeatureAnimation, prev) == 2);
}

// Slot 1 sits feature_anim_bytes past slot 0. A marker halfway through slot 0
// stays put, which is the stride of one record.
void move_keeps_the_record_stride() {
    auto table = std::make_unique<Table>();
    table->records[0].next = 1;
    table->records[0].prev = none;
    table->records[1].next = none;
    table->records[1].prev = 0;
    table->game.feature_index = 0;
    constexpr int midpoint = feature_anim_bytes / 2;
    reinterpret_cast<uint8_t*>(&table->records[0])[midpoint] = 0xab;

    table->move(1, &table->game.feature_slot);

    OA_CHECK(reinterpret_cast<uint8_t*>(&table->records[0])[midpoint] == 0xab);
    OA_CHECK(table->records[0].next == none);
    OA_CHECK(table->records[0].prev == none);
    OA_CHECK(table->records[1].next == none);
    OA_CHECK(table->records[1].prev == none);
    OA_CHECK(table->game.feature_slot == 1);
    OA_CHECK(table->game.feature_index == 0);
}

// The free head holds slot 0. Moving it onto the active list leaves slot 1
// heading the free list.
void move_pops_the_free_head() {
    auto table = std::make_unique<Table>();
    table->records[0].next = 1;
    table->records[0].prev = none;
    table->records[1].next = none;
    table->records[1].prev = 0;
    table->game.feature_extra = 0;

    table->move(0, &table->game.feature_index);

    OA_CHECK(table->game.feature_extra == 1u);
    OA_CHECK(signed_free(table->game) == 1);
    OA_CHECK(table->game.feature_index == 0);
    OA_CHECK(table->records[0].next == none);
    OA_CHECK(table->records[0].prev == none);
    OA_CHECK(table->records[1].prev == none);
    OA_CHECK(table->records[1].next == none);
}

// Slot 1 sits between slot 0 and slot 2. Both neighbours take its links, and
// the settled head becomes slot 1.
void move_unlinks_the_middle() {
    auto table = std::make_unique<Table>();
    table->records[0].next = 1;
    table->records[0].prev = none;
    table->records[1].next = 2;
    table->records[1].prev = 0;
    table->records[2].next = none;
    table->records[2].prev = 1;
    table->game.feature_index = 0;

    table->move(1, &table->game.feature_slot);

    OA_CHECK(table->records[0].next == 2);
    OA_CHECK(table->records[0].prev == none);
    OA_CHECK(table->records[2].prev == 0);
    OA_CHECK(table->records[2].next == none);
    OA_CHECK(table->records[1].next == none);
    OA_CHECK(table->records[1].prev == none);
    OA_CHECK(table->game.feature_slot == 1);
    OA_CHECK(table->game.feature_index == 0);
}

// No head names slot 3. It is pushed onto the settled list in front of slot 5.
void move_pushes_onto_a_head() {
    auto table = std::make_unique<Table>();
    table->records[3].next = none;
    table->records[3].prev = none;
    table->records[5].next = 4;
    table->records[5].prev = 9;
    table->game.feature_index = 0;
    table->game.feature_slot = 5;
    table->game.feature_extra = 1;

    table->move(3, &table->game.feature_slot);

    OA_CHECK(table->game.feature_slot == 3);
    OA_CHECK(table->game.feature_index == 0);
    OA_CHECK(table->game.feature_extra == 1u);
    OA_CHECK(table->records[3].next == 5);
    OA_CHECK(table->records[3].prev == none);
    OA_CHECK(table->records[5].prev == 3);
    OA_CHECK(table->records[5].next == 4);
}

// An empty next link written into the free head is all ones in that unsigned word.
void move_writes_the_free_head_signed() {
    auto table = std::make_unique<Table>();
    table->records[0].next = none;
    table->records[0].prev = none;
    table->game.feature_extra = 0;

    table->move(0, &table->game.feature_slot);

    OA_CHECK(table->game.feature_extra == 0xffffffffu);
    OA_CHECK(signed_free(table->game) == feature_link_none);
    OA_CHECK(table->game.feature_slot == 0);
    OA_CHECK(table->records[0].next == none);
    OA_CHECK(table->records[0].prev == none);
}

// A destination head of 65537 is stored in the next link as its low 16 bits.
void move_keeps_sixteen_bits_of_the_head() {
    auto table = std::make_unique<Table>();
    table->records[0].next = none;
    table->records[0].prev = none;
    table->records[1].prev = 9;
    table->game.feature_index = 65537;

    table->move(0, &table->game.feature_index);

    OA_CHECK(table->records[0].next == 1);
    OA_CHECK(table->records[0].prev == none);
    OA_CHECK(table->game.feature_index == 0);
    OA_CHECK(table->records[1].prev == 0);
    OA_CHECK(table->game.feature_slot == feature_link_none);
}

// The active and settled heads both name slot 4. Only the active head,
// searched first, takes the next link.
void move_updates_the_first_matching_head() {
    auto table = std::make_unique<Table>();
    table->records[4].next = 7;
    table->records[4].prev = none;
    table->game.feature_index = 4;
    table->game.feature_slot = 4;
    int32_t parked = feature_link_none;

    table->move(4, &parked);

    OA_CHECK(table->game.feature_index == 7);
    OA_CHECK(table->game.feature_slot == 4);
    OA_CHECK(table->game.feature_extra == static_cast<uint32_t>(feature_link_none));
    OA_CHECK(parked == 4);
    OA_CHECK(table->records[4].next == none);
    OA_CHECK(table->records[4].prev == none);
    OA_CHECK(table->records[7].prev == none);
}

// The destination is the active head, which also names the slot. The next
// link becomes the head's value after that head has been updated.
void move_reads_the_destination_after_the_unlink() {
    auto table = std::make_unique<Table>();
    table->records[0].next = 1;
    table->records[0].prev = none;
    table->records[1].next = none;
    table->records[1].prev = 0;
    table->game.feature_index = 0;

    table->move(0, &table->game.feature_index);

    OA_CHECK(table->game.feature_index == 0);
    OA_CHECK(table->records[0].next == 1);
    OA_CHECK(table->records[0].prev == none);
    OA_CHECK(table->records[1].prev == 0);
    OA_CHECK(table->records[1].next == none);
}

#ifndef _WIN32
void expect_named_end() {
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
        not_implemented("feature_pool");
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
    OA_CHECK(std::strcmp(buffer, "not implemented: feature_pool\n") == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

int main() {
    check_names();
    check_parameters();
    move_keeps_the_record_stride();
    move_pops_the_free_head();
    move_unlinks_the_middle();
    move_pushes_onto_a_head();
    move_writes_the_free_head_signed();
    move_keeps_sixteen_bits_of_the_head();
    move_updates_the_first_matching_head();
    move_reads_the_destination_after_the_unlink();
    std::printf("moves checked\n");
#ifndef _WIN32
    expect_named_end();
#endif
    return oa::test::check_exit_status();
}
