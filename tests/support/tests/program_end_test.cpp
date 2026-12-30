// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The checks of a call that must end the program: every way a call can end,
// the text it wrote, and what a check that does not hold counts.
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <string>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

using oa::test::Ending;
using oa::test::run_apart;

/// Ends the program as the engine does when an operation is missing.
void stop_naming_the_operation() {
    std::fputs("not implemented: pick a side\n", stderr);
    std::abort();
}

#if defined(_WIN32)
constexpr unsigned long crash_code = EXCEPTION_ACCESS_VIOLATION;
#else
constexpr unsigned long crash_code = SIGTERM;
#endif

/// Ends the program with a fault, or with a signal where there are signals.
void crash() {
#if defined(_WIN32)
    RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
#else
    std::raise(SIGTERM);
#endif
}

/// Each ending of a call that ran is told apart, with its code and its text.
void test_endings() {
    int seen = 1;
    const auto returned = run_apart([&] {
        std::fprintf(stderr, "seen %d\n", seen);
        seen = 2;
    });
    OA_CHECK(returned.ending == Ending::returned);
    OA_CHECK(returned.text == "seen 1\n");
    OA_CHECK(seen == 1);

    const auto aborted = run_apart(stop_naming_the_operation);
    OA_CHECK(aborted.ending == Ending::aborted);
    OA_CHECK(aborted.code == 0);
    OA_CHECK(aborted.text == "not implemented: pick a side\n");

    const auto exited = run_apart([] { std::exit(3); });
    OA_CHECK(exited.ending == Ending::exited);
    OA_CHECK(exited.code == 3);
    OA_CHECK(exited.text.empty());

    const auto failed = run_apart([] { OA_CHECK(1 + 1 == 3); });
    OA_CHECK(failed.ending == Ending::failed_checks);
    OA_CHECK(failed.text.find("check failed: 1 + 1 == 3") != std::string::npos);

    const auto crashed = run_apart(crash);
    OA_CHECK(crashed.ending == Ending::crashed);
    OA_CHECK(crashed.code == crash_code);
    OA_CHECK(
        oa::test::describe({Ending::crashed, 11, "a note\n"}) ==
        "the call crashed (11) and wrote:\na note\n"
    );
}

/// A call that does not run is told apart from every ending.
void test_calls_that_do_not_run() {
    // The status of a process that could not begin its call.
    OA_CHECK(run_apart([] { std::_Exit(214); }).ending == Ending::not_run);

    // A call within a call, and the check of one.
    const auto outer = run_apart([] { OA_CHECK(run_apart([] {}).ending == Ending::not_run); });
    OA_CHECK(outer.ending == Ending::returned);
    const auto checked = run_apart([] { oa::test::expect_return([] {}); });
    OA_CHECK(checked.ending == Ending::failed_checks);
    OA_CHECK(checked.text.find("cannot run another one apart") != std::string::npos);

#if defined(_WIN32)
    // The program started again comes to another call than the one it is for.
    const bool started_again = GetEnvironmentVariableA("OA_TEST_RUN_APART", nullptr, 0) != 0;
    oa::test::ProgramEnd other;
    if (started_again)
        other = run_apart([] { std::exit(4); });
    else
        other = run_apart([] { std::exit(3); });
    OA_CHECK(other.ending == Ending::not_run);
    OA_CHECK(
        other.text.find("the call run apart begins: program_end_test.cpp:") != std::string::npos
    );
#endif
}

/// A text longer than a pipe holds arrives whole.
void test_long_text() {
    constexpr int lines = 20000;
    const auto end = run_apart([] {
        for (int line = 0; line < lines; ++line)
            std::fprintf(stderr, "line %05d\n", line);
        std::abort();
    });
    OA_CHECK(end.ending == Ending::aborted);
    OA_CHECK(end.text.size() == std::size_t{lines} * 11);
    OA_CHECK(end.text.starts_with("line 00000\nline 00001\n"));
    OA_CHECK(end.text.ends_with("line 19999\n"));
}

/// The checks pass for the ending and the text they name.
void test_checks_that_hold() {
    oa::test::expect_abort([] { std::abort(); });
    oa::test::expect_abort("", [] { std::abort(); });
    oa::test::expect_abort("not implemented: pick a side\n", stop_naming_the_operation);
    oa::test::expect_abort_with("pick a side", stop_naming_the_operation);
    oa::test::expect_not_implemented("pick a side", stop_naming_the_operation);
    oa::test::expect_return([] { OA_CHECK(1 + 1 == 2); });
    oa::test::expect_return("a note\n", [] { std::fputs("a note\n", stderr); });
}

/// A test may handle abort's signal itself; the call does not see that handler.
void test_a_handler_of_the_test() {
    const auto before = std::signal(SIGABRT, [](int) { std::_Exit(5); });
    oa::test::expect_abort_with("pick a side", stop_naming_the_operation);
    std::signal(SIGABRT, before);
}

/// Makes a check that does not hold and tells whether it was counted once.
///
/// @param check the check, which prints its report
/// @return true when it was counted; the count is as before
template <class Check>
bool counted(Check check) {
    const int before = oa::test::failed_checks();
    check();
    const int after = oa::test::failed_checks();
    oa::test::failed_checks() = before;
    return after == before + 1;
}

/// A check counts a wrong ending and a wrong text as one failure.
void test_checks_that_do_not_hold() {
    std::fputs("the eight reports that follow are expected\n", stderr);
    OA_CHECK(counted([] { oa::test::expect_abort([] {}); }));
    OA_CHECK(counted([] { oa::test::expect_abort([] { std::exit(3); }); }));
    OA_CHECK(counted([] {
        oa::test::expect_abort("not implemented: pick a side", stop_naming_the_operation);
    }));
    OA_CHECK(counted([] { oa::test::expect_abort_with("a team", stop_naming_the_operation); }));
    OA_CHECK(counted([] { oa::test::expect_not_implemented("pick", stop_naming_the_operation); }));
    OA_CHECK(counted([] { oa::test::expect_return(stop_naming_the_operation); }));
    OA_CHECK(counted([] { oa::test::expect_return([] { OA_CHECK(1 + 1 == 3); }); }));
    OA_CHECK(counted([] { oa::test::expect_return("a note\n", [] {}); }));
}

} // namespace

int main() {
    test_endings();
    test_calls_that_do_not_run();
    test_long_text();
    test_checks_that_hold();
    test_a_handler_of_the_test();
    test_checks_that_do_not_hold();
    return oa::test::check_exit_status();
}
