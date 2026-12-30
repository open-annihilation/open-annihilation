// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Runs a call in a process of its own (oa/test/program_end.hpp).
#include "oa/test/program_end.hpp"

#include "oa/test/check.hpp"

#include <csignal>
#include <cstdio>
#include <cstdlib>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <fcntl.h>
#include <io.h>
#else
#include <cerrno>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace oa::test {
namespace {

// The exit statuses with which the process of a call tells its end.
constexpr int returned_status = 211;
constexpr int failed_checks_status = 212;
constexpr int aborted_status = 213;
constexpr int not_run_status = 214;

/// True in the process of a call, from the call's start.
bool in_call = false;

/// Runs the call and ends this process with a status that says it returned.
[[noreturn]] void run_and_leave(const std::function<void()>& call) {
    const int failed = failed_checks();
    in_call = true;
    call();
    std::fflush(stderr);
    std::_Exit(failed_checks() == failed ? returned_status : failed_checks_status);
}

/// Tells the end an exit status stands for.
///
/// @param status the exit status of the call's process
/// @param[in,out] end takes the ending and its code
void read_status(unsigned long status, ProgramEnd& end) {
    switch (status) {
    case returned_status:
        end.ending = Ending::returned;
        break;
    case failed_checks_status:
        end.ending = Ending::failed_checks;
        break;
    case aborted_status:
        end.ending = Ending::aborted;
        break;
    case not_run_status:
        end.ending = Ending::not_run;
        break;
    default:
        end.ending = Ending::exited;
        end.code = status;
    }
}

#if defined(_WIN32)

/// Holds the number of the call a program started again must run, from 1.
constexpr const char* wanted_variable = "OA_TEST_RUN_APART";

/// Returns the line that stands in the standard error where the wanted call
/// begins; what earlier checks wrote comes before it. It names the call, so
/// that the test program sees when another one ran.
///
/// @param where the place that asks for the call; its folder is left out, since
///     a compiler's cache may write that in another way
std::string call_begins(const std::source_location& where) {
    const std::string_view path = where.file_name();
    return "\n-- the call run apart begins: " +
           std::string(path.substr(path.find_last_of("/\\") + 1)) + ":" +
           std::to_string(where.line()) + " --\n";
}

/// Windows' statuses for a program a fault ended start here.
constexpr unsigned long first_fault_status = 0x80000000UL;

/// Returns the number of the call this process was started for.
///
/// @return the number, or 0 in a program started in the ordinary way
unsigned long wanted_call() {
    static const unsigned long wanted = [] {
        char text[16]{};
        const DWORD length = GetEnvironmentVariableA(wanted_variable, text, sizeof text);
        return length != 0 && length < sizeof text ? std::strtoul(text, nullptr, 10) : 0UL;
    }();
    return wanted;
}

/// Runs the call in this process, which was started for it, and ends it.
[[noreturn]] void run_wanted(const std::function<void()>& call, const std::source_location& where) {
    // No box may wait for a click, and abort() adds no message of its own.
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
#if defined(_MSC_VER)
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
    std::signal(SIGABRT, [](int) { std::_Exit(aborted_status); });
    std::fflush(stderr);
    _setmode(_fileno(stderr), _O_BINARY);
    std::fputs(call_begins(where).c_str(), stderr);
    std::fflush(stderr);
    run_and_leave(call);
}

/// Starts this program again for one of its calls and waits for its end.
///
/// @param number the call's number, from 1
/// @param where the place that asks for the call
/// @return how the call ended; not_run when the program ran another call
ProgramEnd start_again(unsigned long number, const std::source_location& where) {
    ProgramEnd end;
    std::wstring program(32768, L'\0');
    program.resize(GetModuleFileNameW(nullptr, program.data(), static_cast<DWORD>(program.size())));
    std::wstring command = GetCommandLineW();
    SECURITY_ATTRIBUTES inherited{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE from_call = nullptr;
    HANDLE to_test = nullptr;
    if (!CreatePipe(&from_call, &to_test, &inherited, 0))
        return end;
    const HANDLE nothing = CreateFileW(
        L"NUL",
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        &inherited,
        OPEN_EXISTING,
        0,
        nullptr
    );
    STARTUPINFOW start{};
    start.cb = sizeof start;
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdInput = nothing;
    start.hStdOutput = nothing;
    start.hStdError = to_test;
    PROCESS_INFORMATION process{};
    SetEnvironmentVariableA(wanted_variable, std::to_string(number).c_str());
    const BOOL started = CreateProcessW(
        program.c_str(),
        command.data(),
        nullptr,
        nullptr,
        TRUE,
        0,
        nullptr,
        nullptr,
        &start,
        &process
    );
    SetEnvironmentVariableA(wanted_variable, nullptr);
    CloseHandle(nothing);
    CloseHandle(to_test);
    if (started) {
        char part[4096];
        DWORD got = 0;
        while (ReadFile(from_call, part, sizeof part, &got, nullptr) && got != 0)
            end.text.append(part, got);
        WaitForSingleObject(process.hProcess, INFINITE);
        DWORD status = 0;
        GetExitCodeProcess(process.hProcess, &status);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        const std::string line = call_begins(where);
        const auto begins = end.text.find(line);
        if (begins != std::string::npos) {
            end.text.erase(0, begins + line.size());
            read_status(status, end);
            if (end.ending == Ending::exited && status >= first_fault_status)
                end.ending = Ending::crashed;
        }
    }
    CloseHandle(from_call);
    return end;
}

#endif

/// Tells whether this program was started again and is on its way to the wanted
/// call, so that run_apart() passes over the others and their checks say
/// nothing.
bool passing_over() {
#if defined(_WIN32)
    return wanted_call() != 0 && !in_call;
#else
    return false;
#endif
}

/// Checks how a call ended, and prints what happened when it was otherwise.
///
/// @param check the function of the test that asks, for the report
/// @param call the call
/// @param wanted the ending the test expects
/// @param text_fits tells whether the text is as expected
/// @param where the place the report names
void expect_end(
    const char* check,
    const std::function<void()>& call,
    Ending wanted,
    const std::function<bool(const std::string&)>& text_fits,
    const std::source_location& where
) {
    const ProgramEnd end = run_apart(call, where);
    if (passing_over() || (end.ending == wanted && text_fits(end.text)))
        return;
    report_failed_check(where.file_name(), static_cast<int>(where.line()), check);
    std::fprintf(stderr, "%s\n", describe(end).c_str());
}

} // namespace

std::string describe(const ProgramEnd& end) {
    static constexpr const char* endings[] = {
        "did not run", "returned", "returned after a failed check", "aborted", "exited", "crashed"
    };
    return std::string("the call ") + endings[static_cast<int>(end.ending)] + " (" +
           std::to_string(end.code) + ") and wrote:\n" + end.text;
}

ProgramEnd
run_apart(const std::function<void()>& call, [[maybe_unused]] std::source_location where) {
    std::fflush(nullptr);
    // Windows cannot run a call within a call, so no system does.
    if (in_call)
        return {Ending::not_run, 0, "a call run apart cannot run another one apart\n"};
#if defined(_WIN32)
    static unsigned long number = 0;
    ++number;
    if (!passing_over())
        return start_again(number, where);
    if (number == wanted_call())
        run_wanted(call, where);
    return {};
#else
    ProgramEnd end;
    int ends[2] = {-1, -1};
    if (pipe(ends) != 0)
        return end;
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(ends[1], STDERR_FILENO) == -1)
            std::_Exit(not_run_status);
        close(ends[0]);
        close(ends[1]);
        // One byte, and not none: a system that hands the memory of a stopped
        // program to another program ignores a limit of none.
        const rlimit no_core{1, 1};
        (void)setrlimit(RLIMIT_CORE, &no_core);
        std::signal(SIGABRT, SIG_DFL);
        run_and_leave(call);
    }
    close(ends[1]);
    if (child > 0) {
        char part[4096];
        for (;;) {
            const ssize_t got = read(ends[0], part, sizeof part);
            if (got > 0)
                end.text.append(part, static_cast<std::size_t>(got));
            else if (got == 0 || errno != EINTR)
                break;
        }
        int status = 0;
        pid_t ended = 0;
        do
            ended = waitpid(child, &status, 0);
        while (ended == -1 && errno == EINTR);
        if (ended == child && WIFSIGNALED(status)) {
            const int signal = WTERMSIG(status);
            end.ending = signal == SIGABRT ? Ending::aborted : Ending::crashed;
            end.code = signal == SIGABRT ? 0UL : static_cast<unsigned long>(signal);
        } else if (ended == child) {
            read_status(static_cast<unsigned long>(WEXITSTATUS(status)), end);
        }
    }
    close(ends[0]);
    return end;
#endif
}

void expect_abort(const std::function<void()>& call, std::source_location where) {
    expect_end(
        "expect_abort", call, Ending::aborted, [](const std::string&) { return true; }, where
    );
}

void expect_abort(
    std::string_view text, const std::function<void()>& call, std::source_location where
) {
    expect_end(
        "expect_abort",
        call,
        Ending::aborted,
        [&](const std::string& written) { return written == text; },
        where
    );
}

void expect_abort_with(
    std::string_view part, const std::function<void()>& call, std::source_location where
) {
    expect_end(
        "expect_abort_with",
        call,
        Ending::aborted,
        [&](const std::string& written) { return written.find(part) != std::string::npos; },
        where
    );
}

void expect_not_implemented(
    std::string_view name, const std::function<void()>& call, std::source_location where
) {
    const std::string line = "not implemented: " + std::string(name) + "\n";
    expect_end(
        "expect_not_implemented",
        call,
        Ending::aborted,
        [&](const std::string& written) { return written == line; },
        where
    );
}

void expect_return(const std::function<void()>& call, std::source_location where) {
    expect_end(
        "expect_return", call, Ending::returned, [](const std::string&) { return true; }, where
    );
}

void expect_return(
    std::string_view text, const std::function<void()>& call, std::source_location where
) {
    expect_end(
        "expect_return",
        call,
        Ending::returned,
        [&](const std::string& written) { return written == text; },
        where
    );
}

} // namespace oa::test
