// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks of a call that must end the program: the call runs in a process of
// its own, and the test carries on with how that process ended and what it
// wrote to its standard error.
//
//     oa::test::expect_abort("list full: units\n", [&] { add_unit(list); });
//
// Linux and macOS copy the running program, so the call finds everything as
// it is at that moment. Windows cannot copy a program. There the test program
// is started again for every such call: it runs the same main(), passes over
// the calls before the wanted one, runs that one and ends. So that both give
// the same answer, a test must mind this:
//
// - The calls are made in the same order in every run, from one thread.
// - main() reaches every call again: it does not leave early after a failed
//   check, and what it does before the calls can be done twice. A folder made
//   for the test before the calls stays behind once for each of them.
// - The calls come before slow checks where they can, since on Windows all
//   that stands before a call runs again for it.
// - A handler the test has set for SIGABRT does not run in the call.
// - What the call changes in memory is gone when it is over.
// - A call run this way makes no such call itself: that one does not run, on
//   any system, and a check of it fails.
//
// Linking oa-test-support brings the library that holds these functions.
#pragma once

#include <functional>
#include <source_location>
#include <string>
#include <string_view>

namespace oa::test {

/// The ways a call run in a process of its own can end.
enum class Ending {
    not_run,       ///< no process could be started, or it did not reach the call
    returned,      ///< the call returned, and every check it made passed
    failed_checks, ///< the call returned after a failed OA_CHECK
    aborted,       ///< the call ended the program with std::abort()
    exited,        ///< the call ended the program with an exit status
    crashed,       ///< a signal other than abort's, or a fault, ended the program
};

/// How a call run in a process of its own ended.
struct ProgramEnd {
    Ending ending{};
    /// The exit status, or the number of the signal or the fault that ended
    /// the program; 0 for the other endings.
    unsigned long code{};
    std::string text{}; ///< all the call wrote to standard error
};

/// Runs a call in a process of its own and waits for its end.
///
/// The exit statuses 211 to 214 are kept for this function's own use.
///
/// On Windows the program started again must run the call of the same place; when
/// it comes to another one, the ending is not_run and the text names that one.
///
/// @param call the call; what it returns is dropped
/// @param where the place that asks for the call
/// @return how it ended
[[nodiscard]] ProgramEnd run_apart(
    const std::function<void()>& call, std::source_location where = std::source_location::current()
);

/// Says in words how a call ended and what it wrote, for a test's own report.
///
/// @param end how the call ended
/// @return the ending with its code, and all the text on the lines after it
[[nodiscard]] std::string describe(const ProgramEnd& end);

/// Checks that a call ends the program with std::abort().
///
/// @param call the call, run in a process of its own
/// @param where the place a failed check names
void expect_abort(
    const std::function<void()>& call, std::source_location where = std::source_location::current()
);

/// Checks that a call ends the program with std::abort() after writing
/// exactly `text` to standard error.
///
/// @param text all the call writes, with its line ends
/// @param call the call, run in a process of its own
/// @param where the place a failed check names
void expect_abort(
    std::string_view text,
    const std::function<void()>& call,
    std::source_location where = std::source_location::current()
);

/// Checks that a call ends the program with std::abort() after writing text
/// that holds `part` to standard error.
///
/// @param part what the text must hold
/// @param call the call, run in a process of its own
/// @param where the place a failed check names
void expect_abort_with(
    std::string_view part,
    const std::function<void()>& call,
    std::source_location where = std::source_location::current()
);

/// Checks that a call ends the program with std::abort() after writing
/// exactly the line "not implemented: " and `name` to standard error.
///
/// @param name the operation the line names
/// @param call the call, run in a process of its own
/// @param where the place a failed check names
void expect_not_implemented(
    std::string_view name,
    const std::function<void()>& call,
    std::source_location where = std::source_location::current()
);

/// Checks that a call which could end the program returns, and that every
/// OA_CHECK it makes passes.
///
/// @param call the call, run in a process of its own
/// @param where the place a failed check names
void expect_return(
    const std::function<void()>& call, std::source_location where = std::source_location::current()
);

/// Checks the same, and that the call writes exactly `text` to standard error.
///
/// @param text all the call writes, with its line ends
/// @param call the call, run in a process of its own
/// @param where the place a failed check names
void expect_return(
    std::string_view text,
    const std::function<void()>& call,
    std::source_location where = std::source_location::current()
);

} // namespace oa::test
