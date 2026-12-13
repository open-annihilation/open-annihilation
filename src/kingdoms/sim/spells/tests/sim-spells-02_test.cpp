// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mana of the selected units. Each expected amount is a literal. An unset
// call or a full store ends the program and names the list.

#include "oa/kingdoms/sim/spells.hpp"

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

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::spells::ManaHooks;
using oa::kingdoms::sim::spells::SelectedList;
using oa::kingdoms::sim::spells::append_selected_unit;
using oa::kingdoms::sim::spells::clear_selected_mana;
using oa::kingdoms::sim::spells::fill_selected_mana;
using oa::kingdoms::sim::spells::mana_not_implemented;

struct Trace {
    KingdomsUnit* pending[4]{};
    uint32_t pending_count = 0;
    int collects = 0;
    uint32_t count_at_collect = 0;
    int adds = 0;
    float amounts[4]{};
    int32_t seen_add[4]{};
    int spends = 0;
    float costs[4]{};
    int32_t seen_spend[4]{};
    uint8_t spend_result = 0;
    bool lie = false;
    bool overflow = false;
};

/// Sum is amount plus current. A strictly greater sum stores the maximum.
void add_mana(void* context, KingdomsUnit& unit, float amount) {
    Trace& trace = *static_cast<Trace*>(context);
    OA_CHECK(trace.adds < 4);
    trace.amounts[trace.adds] = amount;
    trace.seen_add[trace.adds] = unit.kill_count;
    trace.adds += 1;
    const float sum = amount + unit.mana_current;
    unit.mana_current = sum;
    if (sum > unit.mana_max)
        unit.mana_current = unit.mana_max;
}

/// Spends when cost is not strictly greater. Returns the byte the test set,
/// including 0, so a caller that stopped on 0 would leave a later unit.
uint8_t spend_mana(void* context, KingdomsUnit& unit, float cost) {
    Trace& trace = *static_cast<Trace*>(context);
    OA_CHECK(trace.spends < 4);
    trace.costs[trace.spends] = cost;
    trace.seen_spend[trace.spends] = unit.kill_count;
    trace.spends += 1;
    if (!(cost > unit.mana_current)) {
        unit.mana_current = unit.mana_current - cost;
        return trace.spend_result;
    }
    return 0;
}

void collect(void* context, SelectedList& selected) {
    Trace& trace = *static_cast<Trace*>(context);
    trace.collects += 1;
    trace.count_at_collect = selected.count;
    if (trace.lie) {
        selected.count = selected.capacity + 1;
        return;
    }
    if (trace.overflow) {
        append_selected_unit(selected, trace.pending[0]);
        append_selected_unit(selected, trace.pending[0]);
        return;
    }
    for (uint32_t index = 0; index < trace.pending_count; ++index)
        append_selected_unit(selected, trace.pending[index]);
}

ManaHooks hooks_for(Trace& trace) {
    ManaHooks hooks;
    hooks.context = &trace;
    hooks.collect = collect;
    hooks.add_mana = add_mana;
    hooks.spend_mana = spend_mana;
    return hooks;
}

void check_names() {
    std::printf("not implemented %zu\n", mana_not_implemented.size());
    OA_CHECK(mana_not_implemented.empty());
    OA_CHECK(oa::kingdoms::sim::spells::selected_unit_limit == 65535u);
}

void check_fill() {
    KingdomsUnit units[3]{};
    units[0].mana_current = 1.0f;
    units[0].mana_max = 2000000.0f;
    units[0].kill_count = 9;
    units[1].mana_current = 10.0f;
    units[1].mana_max = 40.0f;
    units[1].kill_count = 3;
    units[2].mana_current = 100.0f;
    units[2].mana_max = 40.0f;
    units[2].kill_count = 7;
    KingdomsUnit* slots[4]{};
    SelectedList selected{slots, 4, 7};
    Trace trace;
    trace.pending[0] = &units[0];
    trace.pending[1] = &units[1];
    trace.pending[2] = &units[2];
    trace.pending_count = 3;
    fill_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.collects == 1);
    OA_CHECK(trace.count_at_collect == 0);
    OA_CHECK(trace.adds == 3);
    OA_CHECK(trace.spends == 0);
    OA_CHECK(trace.amounts[0] == 999999.0f);
    OA_CHECK(trace.amounts[1] == 999999.0f);
    OA_CHECK(trace.amounts[2] == 999999.0f);
    OA_CHECK(trace.seen_add[0] == 9);
    OA_CHECK(trace.seen_add[1] == 3);
    OA_CHECK(trace.seen_add[2] == 7);
    OA_CHECK(units[0].mana_current == 1000000.0f);
    OA_CHECK(units[0].mana_max == 2000000.0f);
    OA_CHECK(units[0].kill_count == 9);
    OA_CHECK(units[1].mana_current == 40.0f);
    OA_CHECK(units[1].mana_max == 40.0f);
    OA_CHECK(units[1].kill_count == 3);
    OA_CHECK(units[2].mana_current == 40.0f);
    OA_CHECK(units[2].mana_max == 40.0f);
    OA_CHECK(units[2].kill_count == 7);
    OA_CHECK(selected.count == 0);
    std::printf("filled 3\n");
}

void check_fill_empty() {
    KingdomsUnit unit{};
    unit.mana_current = 5.0f;
    unit.mana_max = 9.0f;
    unit.kill_count = 4;
    KingdomsUnit* slots[1]{};
    SelectedList selected{slots, 1, 7};
    Trace trace;
    fill_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.collects == 1);
    OA_CHECK(trace.count_at_collect == 0);
    OA_CHECK(trace.adds == 0);
    OA_CHECK(unit.mana_current == 5.0f);
    OA_CHECK(unit.mana_max == 9.0f);
    OA_CHECK(selected.count == 0);
}

void check_fill_exactly_full() {
    KingdomsUnit unit{};
    unit.mana_current = 1.0f;
    unit.mana_max = 2000000.0f;
    unit.kill_count = 2;
    KingdomsUnit* slots[1]{};
    SelectedList selected{slots, 1, 0};
    Trace trace;
    trace.pending[0] = &unit;
    trace.pending_count = 1;
    fill_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.adds == 1);
    OA_CHECK(trace.amounts[0] == 999999.0f);
    OA_CHECK(unit.mana_current == 1000000.0f);
    OA_CHECK(selected.count == 0);
}

void check_clear() {
    KingdomsUnit units[2]{};
    units[0].mana_current = 12.5f;
    units[0].mana_max = 40.0f;
    units[0].kill_count = 9;
    units[1].mana_current = -4.0f;
    units[1].mana_max = 8.0f;
    units[1].kill_count = 4;
    KingdomsUnit* slots[2]{};
    SelectedList selected{slots, 2, 7};
    Trace trace;
    trace.spend_result = 0;
    trace.pending[0] = &units[0];
    trace.pending[1] = &units[1];
    trace.pending_count = 2;
    clear_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.collects == 1);
    OA_CHECK(trace.count_at_collect == 0);
    OA_CHECK(trace.adds == 0);
    OA_CHECK(trace.spends == 2);
    OA_CHECK(trace.costs[0] == 12.5f);
    OA_CHECK(trace.costs[1] == -4.0f);
    OA_CHECK(trace.seen_spend[0] == 9);
    OA_CHECK(trace.seen_spend[1] == 4);
    OA_CHECK(units[0].mana_current == 0.0f);
    OA_CHECK(units[0].mana_max == 40.0f);
    OA_CHECK(units[0].kill_count == 9);
    OA_CHECK(units[1].mana_current == 0.0f);
    OA_CHECK(units[1].mana_max == 8.0f);
    OA_CHECK(units[1].kill_count == 4);
    OA_CHECK(selected.count == 0);
    std::printf("cleared 2\n");
}

void check_clear_zero_and_empty() {
    KingdomsUnit unit{};
    unit.mana_current = 0.0f;
    unit.mana_max = 5.0f;
    unit.kill_count = 6;
    KingdomsUnit* slots[1]{};
    SelectedList selected{slots, 1, 3};
    Trace trace;
    trace.pending[0] = &unit;
    trace.pending_count = 1;
    clear_selected_mana(selected, hooks_for(trace));
    OA_CHECK(trace.spends == 1);
    OA_CHECK(trace.costs[0] == 0.0f);
    OA_CHECK(unit.mana_current == 0.0f);
    OA_CHECK(unit.mana_max == 5.0f);
    OA_CHECK(unit.kill_count == 6);
    OA_CHECK(selected.count == 0);

    Trace empty;
    SelectedList none{slots, 1, 3};
    clear_selected_mana(none, hooks_for(empty));
    OA_CHECK(empty.collects == 1);
    OA_CHECK(empty.count_at_collect == 0);
    OA_CHECK(empty.spends == 0);
    OA_CHECK(unit.mana_current == 0.0f);
    OA_CHECK(none.count == 0);
}

void check_pool_room() {
    static KingdomsUnit* slots[65535];
    KingdomsUnit unit{};
    unit.kill_count = 1;
    SelectedList selected{slots, 65535u, 65534u};
    append_selected_unit(selected, &unit);
    OA_CHECK(selected.count == 65535u);
    OA_CHECK(selected.units[65534] == &unit);
}

#ifndef _WIN32
template <typename Call>
void expect_named_end(const char* want, Call&& call) {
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
    if (std::strcmp(buffer, want) != 0)
        std::printf("ended with [%s]\n", buffer);
    OA_CHECK(std::strcmp(buffer, want) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void check_ends() {
    KingdomsUnit unit{};
    unit.mana_current = 3.0f;
    unit.mana_max = 9.0f;
    KingdomsUnit* slots[1]{};
    expect_named_end("not implemented: selected units\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        ManaHooks hooks = hooks_for(trace);
        hooks.collect = nullptr;
        fill_selected_mana(selected, hooks);
    });
    expect_named_end("not implemented: mana add\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        trace.pending[0] = &unit;
        trace.pending_count = 1;
        ManaHooks hooks = hooks_for(trace);
        hooks.add_mana = nullptr;
        fill_selected_mana(selected, hooks);
    });
    expect_named_end("not implemented: mana spend\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        trace.pending[0] = &unit;
        trace.pending_count = 1;
        ManaHooks hooks = hooks_for(trace);
        hooks.spend_mana = nullptr;
        clear_selected_mana(selected, hooks);
    });
    expect_named_end("not implemented: selected units\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        trace.pending[0] = &unit;
        trace.overflow = true;
        fill_selected_mana(selected, hooks_for(trace));
    });
    expect_named_end("not implemented: selected units\n", [&] {
        SelectedList selected{slots, 1, 0};
        Trace trace;
        trace.lie = true;
        fill_selected_mana(selected, hooks_for(trace));
    });
    expect_named_end("not implemented: selected units\n", [&] {
        static KingdomsUnit* wide[1];
        SelectedList selected{wide, 70000u, 65535u};
        append_selected_unit(selected, &unit);
    });

    SelectedList empty{slots, 1, 4};
    Trace quiet;
    ManaHooks hooks = hooks_for(quiet);
    hooks.add_mana = nullptr;
    hooks.spend_mana = nullptr;
    fill_selected_mana(empty, hooks);
    OA_CHECK(quiet.collects == 1);
    OA_CHECK(quiet.adds == 0);
    clear_selected_mana(empty, hooks);
    OA_CHECK(quiet.collects == 2);
    OA_CHECK(quiet.spends == 0);
    std::printf("ends named\n");
}
#endif

} // namespace

int main() {
    check_names();
    check_fill();
    check_fill_empty();
    check_fill_exactly_full();
    check_clear();
    check_clear_zero_and_empty();
    check_pool_room();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
