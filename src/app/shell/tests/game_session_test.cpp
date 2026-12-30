// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One game session: a start runs create, drive loops receive, step and
// produce until one of them ends the run, and shutdown runs once. A second
// start is refused while the first is up, including during its shutdown,
// and is allowed once shutdown has returned. A create that is null, returns
// false or throws leaves nothing running and calls no shutdown.
#include "oa/app/shell/extension.hpp"
#include "oa/app/shell/game_hooks.hpp"

#include "oa/test/check.hpp"

#include <stdexcept>
#include <string>

namespace {

using oa::app::GameHooks;
using oa::app::GameSession;

/// Counts of one stand-in game, and how its hooks answer.
struct Probe {
    int creates = 0;
    int receives = 0;
    int steps = 0;
    int produces = 0;
    int shutdowns = 0;
    /// receive returns false once this many calls have been made.
    int receive_limit = 3;
    bool create_ok = true;
    bool step_ok = true;
    bool throw_on_create = false;
    bool always_receive = false;
    /// A session a shutdown hook tries to start, when set.
    GameSession* block = nullptr;
    bool blocked = false;
};

bool create_game(void* context) {
    auto* probe = static_cast<Probe*>(context);
    if (probe->throw_on_create)
        throw std::runtime_error("create failed");
    ++probe->creates;
    return probe->create_ok;
}

bool receive_input(void* context) {
    auto* probe = static_cast<Probe*>(context);
    ++probe->receives;
    if (probe->always_receive)
        return true;
    return probe->receives < probe->receive_limit;
}

bool step_game(void* context) {
    auto* probe = static_cast<Probe*>(context);
    ++probe->steps;
    return probe->step_ok;
}

void produce_frame(void* context) {
    auto* probe = static_cast<Probe*>(context);
    ++probe->produces;
}

void shutdown_game(void* context) {
    auto* probe = static_cast<Probe*>(context);
    OA_CHECK(GameSession::active());
    ++probe->shutdowns;
    if (probe->block == nullptr)
        return;
    GameHooks hooks;
    hooks.context = context;
    hooks.create = create_game;
    try {
        probe->block->start(hooks);
        probe->blocked = false;
    } catch (const std::runtime_error&) {
        probe->blocked = true;
    }
    probe->block = nullptr;
}

GameHooks hooks_for(Probe& probe) {
    GameHooks hooks;
    hooks.context = &probe;
    hooks.create = create_game;
    hooks.receive_input = receive_input;
    hooks.step = step_game;
    hooks.produce_frame = produce_frame;
    hooks.shutdown = shutdown_game;
    return hooks;
}

void a_run_loops_until_receive_ends_it_and_shuts_down_once() {
    Probe probe;
    GameSession session;
    OA_CHECK(!GameSession::active());
    OA_CHECK(session.start(hooks_for(probe)));
    OA_CHECK(GameSession::active());
    session.drive();
    OA_CHECK(!GameSession::active());
    session.drive();
    OA_CHECK(probe.creates == 1);
    OA_CHECK(probe.receives == 3);
    OA_CHECK(probe.steps == 2);
    OA_CHECK(probe.produces == 2);
    OA_CHECK(probe.shutdowns == 1);
}

void a_second_start_is_refused_until_shutdown_returns() {
    Probe probe;
    GameSession first;
    OA_CHECK(first.start(hooks_for(probe)));
    GameSession second;
    bool refused = false;
    try {
        second.start(hooks_for(probe));
    } catch (const std::runtime_error& error) {
        refused = std::string(error.what()) == "a game is already running";
    }
    OA_CHECK(refused);
    OA_CHECK(probe.creates == 1);
    first.drive();
    OA_CHECK(second.start(hooks_for(probe)));
    second.drive();
    OA_CHECK(probe.creates == 2);
    OA_CHECK(probe.shutdowns == 2);
}

void a_start_from_inside_shutdown_is_refused() {
    Probe probe;
    GameSession extra;
    probe.block = &extra;
    probe.receive_limit = 1;
    GameSession session;
    OA_CHECK(session.start(hooks_for(probe)));
    session.drive();
    OA_CHECK(probe.blocked);
    OA_CHECK(probe.shutdowns == 1);
    OA_CHECK(extra.start(hooks_for(probe)));
    extra.drive();
}

void a_null_or_false_create_calls_no_shutdown_and_clears_the_flag() {
    Probe probe;
    probe.create_ok = false;
    GameSession session;
    OA_CHECK(!session.start(hooks_for(probe)));
    OA_CHECK(probe.creates == 1);
    OA_CHECK(probe.shutdowns == 0);
    GameHooks missing = hooks_for(probe);
    missing.create = nullptr;
    OA_CHECK(!session.start(missing));
    OA_CHECK(probe.shutdowns == 0);
    probe.create_ok = true;
    OA_CHECK(session.start(hooks_for(probe)));
    session.drive();
}

void a_create_that_throws_calls_no_shutdown_and_clears_the_flag() {
    Probe probe;
    probe.throw_on_create = true;
    GameSession session;
    bool threw = false;
    try {
        session.start(hooks_for(probe));
    } catch (const std::runtime_error&) {
        threw = true;
    }
    OA_CHECK(threw);
    OA_CHECK(probe.shutdowns == 0);
    probe.throw_on_create = false;
    OA_CHECK(session.start(hooks_for(probe)));
    session.drive();
}

void receive_or_step_false_ends_before_the_frame_is_produced() {
    Probe probe;
    probe.receive_limit = 1;
    {
        GameSession session;
        OA_CHECK(session.start(hooks_for(probe)));
        session.drive();
    }
    OA_CHECK(probe.receives == 1);
    OA_CHECK(probe.steps == 0);
    OA_CHECK(probe.produces == 0);
    OA_CHECK(probe.shutdowns == 1);

    Probe stepped;
    stepped.step_ok = false;
    GameSession session;
    OA_CHECK(session.start(hooks_for(stepped)));
    session.drive();
    OA_CHECK(stepped.receives == 1);
    OA_CHECK(stepped.steps == 1);
    OA_CHECK(stepped.produces == 0);
    OA_CHECK(stepped.shutdowns == 1);
}

void a_null_receive_or_step_ends_the_run_and_a_null_produce_does_not() {
    Probe probe;
    probe.always_receive = true;
    GameHooks hooks = hooks_for(probe);
    hooks.receive_input = nullptr;
    {
        GameSession session;
        OA_CHECK(session.start(hooks));
        session.drive();
    }
    OA_CHECK(probe.receives == 0);
    OA_CHECK(probe.steps == 0);
    OA_CHECK(probe.shutdowns == 1);

    Probe no_step;
    no_step.always_receive = true;
    GameHooks step_hooks = hooks_for(no_step);
    step_hooks.step = nullptr;
    {
        GameSession session;
        OA_CHECK(session.start(step_hooks));
        session.drive();
    }
    OA_CHECK(no_step.receives == 1);
    OA_CHECK(no_step.steps == 0);
    OA_CHECK(no_step.produces == 0);
    OA_CHECK(no_step.shutdowns == 1);

    Probe no_produce;
    GameHooks produce_hooks = hooks_for(no_produce);
    produce_hooks.produce_frame = nullptr;
    GameSession session;
    OA_CHECK(session.start(produce_hooks));
    session.drive();
    OA_CHECK(no_produce.steps == 2);
    OA_CHECK(no_produce.produces == 0);
    OA_CHECK(no_produce.shutdowns == 1);
}

void destroying_a_session_without_drive_shuts_the_game_down() {
    Probe probe;
    {
        GameSession session;
        OA_CHECK(session.start(hooks_for(probe)));
    }
    OA_CHECK(probe.shutdowns == 1);
    OA_CHECK(probe.steps == 0);
    GameSession again;
    OA_CHECK(again.start(hooks_for(probe)));
    again.drive();
}

void a_null_shutdown_still_allows_another_start() {
    Probe probe;
    probe.receive_limit = 1;
    GameHooks hooks = hooks_for(probe);
    hooks.shutdown = nullptr;
    GameSession session;
    OA_CHECK(session.start(hooks));
    session.drive();
    OA_CHECK(probe.shutdowns == 0);
    OA_CHECK(session.start(hooks_for(probe)));
    session.drive();
    OA_CHECK(probe.shutdowns == 1);
}

void shell_hooks_belong_to_the_process() {
    using namespace oa::app;
    ShellExtension before;
    before.text = [](void*, ExtensionText) { return "Help"; };
    before.switch_handler = [](void*) -> const ShellSwitchHandler* { return nullptr; };
    auto after = before;
    OA_CHECK(before == after);
    after.text = nullptr;
    OA_CHECK(before != after);
    after = before;
    after.switch_handler = nullptr;
    OA_CHECK(before != after);
    after = before;
    after.context = &before;
    OA_CHECK(before != after);
}

void drive_without_a_start_does_nothing() {
    Probe probe;
    GameSession session;
    session.drive();
    OA_CHECK(probe.shutdowns == 0);
}

} // namespace

int main() {
    a_run_loops_until_receive_ends_it_and_shuts_down_once();
    a_second_start_is_refused_until_shutdown_returns();
    a_start_from_inside_shutdown_is_refused();
    a_null_or_false_create_calls_no_shutdown_and_clears_the_flag();
    a_create_that_throws_calls_no_shutdown_and_clears_the_flag();
    receive_or_step_false_ends_before_the_frame_is_produced();
    a_null_receive_or_step_ends_the_run_and_a_null_produce_does_not();
    destroying_a_session_without_drive_shuts_the_game_down();
    a_null_shutdown_still_allows_another_start();
    drive_without_a_start_does_nothing();
    shell_hooks_belong_to_the_process();
    return oa::test::check_exit_status();
}
