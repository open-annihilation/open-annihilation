// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The machine a suite runs on, as each system describes it, and the
// pre-flight's look at its load, busy processes, power and heat.
#include "oa/app/benchmark_suite.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_WIN32)
// windows.h's min and max macros would replace std::min and std::max.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#elif defined(__APPLE__)
#include <stdlib.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#else
#include <stdlib.h>
#include <sys/utsname.h>
#include <unistd.h>
#endif

namespace oa::app::benchmark_suite {
namespace {

/// Logical processors for each unit of the 1-minute load a quiet machine may carry.
constexpr double kProcessorsPerLoad = 4;
/// Bytes in a mebibyte.
constexpr uint64_t kBytesPerMebibyte = 1024 * 1024;

/// Returns a text without blanks at either end.
std::string trimmed(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos)
        return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return std::string(text.substr(first, last - first + 1));
}

/// Returns the power source and battery charge SDL reads.
void read_power(Quiet& quiet) {
    int percent = -1;
    switch (SDL_GetPowerInfo(nullptr, &percent)) {
    case SDL_POWERSTATE_ON_BATTERY:
        quiet.power = "battery";
        break;
    case SDL_POWERSTATE_NO_BATTERY:
    case SDL_POWERSTATE_CHARGING:
    case SDL_POWERSTATE_CHARGED:
        quiet.power = "ac";
        break;
    default:
        quiet.power = "unknown";
        break;
    }
    if (percent >= 0)
        quiet.battery_percent = percent;
}

/// The processor's architecture this program was built for.
std::string built_architecture() {
#if defined(__aarch64__) || defined(_M_ARM64)
    return "arm64";
#elif defined(__x86_64__) || defined(_M_X64)
    return "x86-64";
#elif defined(__i386__) || defined(_M_IX86)
    return "x86";
#elif defined(__arm__) || defined(_M_ARM)
    return "arm";
#else
    return "unknown";
#endif
}

#if !defined(_WIN32)
/// The most bytes read of a command's output.
constexpr std::size_t kMostOutputBytes = 1 << 20;

/// Returns what a command printed, at most kMostOutputBytes; empty when it
/// cannot run.
std::string command_output(const char* command) {
    FILE* pipe = popen(command, "r");
    if (pipe == nullptr)
        return {};
    std::string text;
    std::array<char, 4096> buffer{};
    std::size_t read = 0;
    while ((read = std::fread(buffer.data(), 1, buffer.size(), pipe)) > 0 &&
           text.size() < kMostOutputBytes)
        text.append(buffer.data(), read);
    pclose(pipe);
    return text;
}

/// Reads the processes using more than busy_process_percent of a core from
/// ps's view of them.
std::vector<std::pair<std::string, double>> busy_processes(const char* command) {
    std::vector<std::pair<std::string, double>> busy;
    std::istringstream lines(command_output(command));
    std::string line;
    while (std::getline(lines, line)) {
        std::istringstream words(line);
        double percent{};
        std::string name;
        if (!(words >> percent))
            continue;
        std::getline(words >> std::ws, name);
        name = trimmed(name);
        if (const auto slash = name.find_last_of('/'); slash != std::string::npos)
            name = name.substr(slash + 1);
        if (percent > busy_process_percent && !name.empty() && name != "ps")
            busy.emplace_back(name, percent);
    }
    std::sort(busy.begin(), busy.end(), [](const auto& first, const auto& second) {
        return first.second > second.second;
    });
    return busy;
}
#endif

#if defined(__APPLE__)
/// Returns a text sysctl value; empty where the system has none.
std::string sysctl_text(const char* name) {
    std::size_t size = 0;
    if (sysctlbyname(name, nullptr, &size, nullptr, 0) != 0 || size == 0)
        return {};
    std::string value(size, '\0');
    if (sysctlbyname(name, value.data(), &size, nullptr, 0) != 0)
        return {};
    value.resize(std::strlen(value.c_str()));
    return value;
}

/// Returns a whole-number sysctl value; 0 where the system has none.
uint64_t sysctl_number(const char* name) {
    uint64_t wide = 0;
    std::size_t size = sizeof wide;
    if (sysctlbyname(name, &wide, &size, nullptr, 0) != 0)
        return 0;
    if (size == sizeof(uint32_t)) {
        uint32_t narrow{};
        std::memcpy(&narrow, &wide, sizeof narrow);
        return narrow;
    }
    return wide;
}
#endif

#if defined(__linux__)
/// Returns a file's first line; empty when it cannot be read.
std::string first_line(const char* path) {
    std::ifstream file(path);
    std::string line;
    std::getline(file, line);
    return trimmed(line);
}

/// Returns the maker an Arm processor's "CPU implementer" code in
/// /proc/cpuinfo names, as lscpu's table does; empty for a code not listed.
std::string arm_implementer(std::string_view code) {
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 13> makers{{
        {"0x41", "Arm"},
        {"0x42", "Broadcom"},
        {"0x43", "Cavium"},
        {"0x46", "Fujitsu"},
        {"0x48", "HiSilicon"},
        {"0x4e", "NVIDIA"},
        {"0x50", "APM"},
        {"0x51", "Qualcomm"},
        {"0x53", "Samsung"},
        {"0x61", "Apple"},
        {"0x69", "Intel"},
        {"0x6d", "Microsoft"},
        {"0xc0", "Ampere"},
    }};
    for (const auto& [listed, maker] : makers)
        if (listed == code)
            return std::string(maker);
    return {};
}
#endif

#if defined(_WIN32)
/// Returns a registry text under HKEY_LOCAL_MACHINE; empty where there is
/// none. Windows XP's calls, which every release since has.
std::string registry_text(const wchar_t* key, const wchar_t* name) {
    HKEY opened{};
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_QUERY_VALUE, &opened) != ERROR_SUCCESS)
        return {};
    DWORD type = 0;
    DWORD bytes = 0;
    std::wstring wide;
    if (RegQueryValueExW(opened, name, nullptr, &type, nullptr, &bytes) == ERROR_SUCCESS &&
        type == REG_SZ && bytes != 0) {
        wide.assign(bytes / sizeof(wchar_t) + 1, L'\0');
        if (RegQueryValueExW(
                opened, name, nullptr, &type, reinterpret_cast<BYTE*>(wide.data()), &bytes
            ) != ERROR_SUCCESS)
            wide.clear();
    }
    RegCloseKey(opened);
    wide.resize(std::wcslen(wide.c_str()));
    if (wide.empty())
        return {};
    const int length = WideCharToMultiByte(
        CP_UTF8, 0, wide.c_str(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr
    );
    std::string text(static_cast<std::size_t>(std::max(length, 0)), '\0');
    if (length > 0)
        WideCharToMultiByte(
            CP_UTF8,
            0,
            wide.c_str(),
            static_cast<int>(wide.size()),
            text.data(),
            length,
            nullptr,
            nullptr
        );
    return trimmed(text);
}

// GetSystemTimes, GetProcessTimes and GetLogicalProcessorInformation are
// Windows XP's; a build for Windows 95 (_WIN32_WINNT 0x0400) leaves the
// processors' busy share, the busy processes and the core count unread.
#if _WIN32_WINNT >= 0x0501
/// Returns a FILETIME as a count of 100-nanosecond steps.
uint64_t steps(const FILETIME& time) {
    return (static_cast<uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
}

/// Returns each process's processor time, by its id, with its name.
std::map<DWORD, std::pair<std::string, uint64_t>> process_times() {
    std::map<DWORD, std::pair<std::string, uint64_t>> times;
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        return times;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof entry;
    for (BOOL more = Process32FirstW(snapshot, &entry); more;
         more = Process32NextW(snapshot, &entry)) {
        const HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, entry.th32ProcessID);
        if (process == nullptr)
            continue;
        FILETIME created{}, exited{}, kernel{}, user{};
        if (GetProcessTimes(process, &created, &exited, &kernel, &user)) {
            const int length =
                WideCharToMultiByte(CP_UTF8, 0, entry.szExeFile, -1, nullptr, 0, nullptr, nullptr);
            std::string name(static_cast<std::size_t>(std::max(length, 1) - 1), '\0');
            if (length > 1)
                WideCharToMultiByte(
                    CP_UTF8, 0, entry.szExeFile, -1, name.data(), length, nullptr, nullptr
                );
            times[entry.th32ProcessID] = {name, steps(kernel) + steps(user)};
        }
        CloseHandle(process);
    }
    CloseHandle(snapshot);
    return times;
}
#endif
#endif

} // namespace

Machine read_machine() {
    Machine machine;
    machine.architecture = built_architecture();
    machine.logical_cores = static_cast<uint32_t>(std::max(1, SDL_GetNumLogicalCPUCores()));
    machine.memory_bytes =
        static_cast<uint64_t>(std::max(0, SDL_GetSystemRAM())) * kBytesPerMebibyte;
#if defined(__APPLE__)
    machine.platform = "macos";
    machine.os = "macOS " + sysctl_text("kern.osproductversion");
    if (const auto build = sysctl_text("kern.osversion"); !build.empty())
        machine.os += " (" + build + ")";
    machine.model = sysctl_text("hw.model");
    machine.cpu = sysctl_text("machdep.cpu.brand_string");
    if (const auto logical = sysctl_number("hw.logicalcpu"))
        machine.logical_cores = static_cast<uint32_t>(logical);
    machine.physical_cores = static_cast<uint32_t>(sysctl_number("hw.physicalcpu"));
    // Apple's processors number their performance cores' level 0 and their
    // efficiency cores' level 1; one level means they are not told apart.
    if (sysctl_number("hw.nperflevels") > 1) {
        machine.performance_cores =
            static_cast<uint32_t>(sysctl_number("hw.perflevel0.physicalcpu"));
        machine.efficiency_cores =
            static_cast<uint32_t>(sysctl_number("hw.perflevel1.physicalcpu"));
    }
    if (const auto memory = sysctl_number("hw.memsize"))
        machine.memory_bytes = memory;
    if (sysctl_number("sysctl.proc_translated") == 1)
        machine.architecture += " (translated)";
#elif defined(_WIN32)
    machine.platform = "windows";
    const wchar_t* version_key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    std::string product = registry_text(version_key, L"ProductName");
    const std::string build = registry_text(version_key, L"CurrentBuild");
    // Windows 11 still calls itself Windows 10 there; its builds start at 22000.
    if (product.starts_with("Windows 10") && std::atoi(build.c_str()) >= 22000)
        product.replace(0, 10, "Windows 11");
    machine.os = product.empty() ? "Windows" : product;
    if (const auto display = registry_text(version_key, L"DisplayVersion"); !display.empty())
        machine.os += " " + display;
    if (!build.empty())
        machine.os += " (build " + build + ")";
    machine.model = registry_text(L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"SystemProductName");
    machine.cpu = registry_text(
        L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString"
    );
#if _WIN32_WINNT >= 0x0501
    // Windows XP's call: the cores, without the efficiency classes later
    // releases tell apart.
    DWORD bytes = 0;
    GetLogicalProcessorInformation(nullptr, &bytes);
    if (bytes != 0) {
        std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> entries(
            bytes / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION)
        );
        if (GetLogicalProcessorInformation(entries.data(), &bytes))
            for (const auto& entry : entries)
                machine.physical_cores += entry.Relationship == RelationProcessorCore;
    }
#endif
#elif defined(__linux__)
    machine.platform = "linux";
    {
        std::ifstream release("/etc/os-release");
        std::string line;
        while (std::getline(release, line))
            if (line.starts_with("PRETTY_NAME=")) {
                machine.os = trimmed(line.substr(12));
                if (machine.os.size() >= 2 && machine.os.front() == '"')
                    machine.os = machine.os.substr(1, machine.os.size() - 2);
            }
    }
    utsname name{};
    if (uname(&name) == 0)
        machine.os = machine.os.empty() ? "Linux " + std::string(name.release)
                                        : machine.os + " (Linux " + name.release + ")";
    machine.model = first_line("/sys/devices/virtual/dmi/id/product_name");
    if (machine.model.empty())
        machine.model = first_line("/proc/device-tree/model");
    {
        std::ifstream cpuinfo("/proc/cpuinfo");
        std::string line;
        std::set<std::pair<std::string, std::string>> cores;
        std::string physical;
        std::string implementer;
        std::string part;
        while (std::getline(cpuinfo, line)) {
            const auto colon = line.find(':');
            if (colon == std::string::npos)
                continue;
            const auto key = trimmed(line.substr(0, colon));
            const auto value = trimmed(line.substr(colon + 1));
            if ((key == "model name" || key == "Model" || key == "Hardware") && machine.cpu.empty())
                machine.cpu = value;
            else if (key == "physical id")
                physical = value;
            else if (key == "core id")
                cores.emplace(physical, value);
            else if (key == "CPU implementer" && implementer.empty())
                implementer = value;
            else if (key == "CPU part" && part.empty())
                part = value;
        }
        machine.physical_cores = static_cast<uint32_t>(cores.size());
        // An Arm machine's /proc/cpuinfo, a virtual one's above all, names no
        // model: its maker and part codes stand in, then the architecture.
        if (machine.cpu.empty() && !implementer.empty()) {
            const auto maker = arm_implementer(implementer);
            machine.cpu =
                maker.empty() ? "Arm processor, implementer " + implementer : maker + " processor";
            if (!part.empty())
                machine.cpu += ", part " + part;
        }
        if (machine.cpu.empty() && name.machine[0] != '\0')
            machine.cpu = std::string(name.machine) + " processor";
    }
#else
    machine.platform = SDL_GetPlatform();
    machine.os = SDL_GetPlatform();
#endif
    return machine;
}

Quiet look_at_machine() {
    Quiet quiet;
    quiet.checked = true;
    const auto processors = static_cast<double>(std::max(1, SDL_GetNumLogicalCPUCores()));
    quiet.load_limit = processors / kProcessorsPerLoad;
    read_power(quiet);
    quiet.thermal = "unknown";
#if defined(_WIN32)
#if _WIN32_WINNT >= 0x0501
    // Windows reports no load average: the processors' busy share over a
    // second stands in for it, the quiet limit the same share of them.
    FILETIME idle_before{}, kernel_before{}, user_before{};
    const bool before = GetSystemTimes(&idle_before, &kernel_before, &user_before) != 0;
    const auto processes_before = process_times();
    Sleep(1000);
    FILETIME idle_after{}, kernel_after{}, user_after{};
    if (before && GetSystemTimes(&idle_after, &kernel_after, &user_after)) {
        const double idle = static_cast<double>(steps(idle_after) - steps(idle_before));
        const double total = static_cast<double>(
            steps(kernel_after) - steps(kernel_before) + steps(user_after) - steps(user_before)
        );
        if (total > 0)
            quiet.busy_percent = 100.0 * (1.0 - idle / total);
    }
    constexpr double steps_per_second = 1e7;
    for (const auto& [id, after] : process_times()) {
        const auto found = processes_before.find(id);
        if (found == processes_before.end() || id == 0 || id == GetCurrentProcessId())
            continue;
        const double percent =
            100.0 * static_cast<double>(after.second - found->second.second) / steps_per_second;
        if (percent > busy_process_percent)
            quiet.busy.emplace_back(after.first, percent);
    }
    std::sort(quiet.busy.begin(), quiet.busy.end(), [](const auto& first, const auto& second) {
        return first.second > second.second;
    });
#endif
    quiet.quiet = quiet.busy.empty() &&
                  (!quiet.busy_percent || *quiet.busy_percent < 100.0 / kProcessorsPerLoad);
#else
    double load[1]{};
    if (getloadavg(load, 1) == 1)
        quiet.load = load[0];
#if defined(__APPLE__)
    quiet.busy = busy_processes("ps -A -o %cpu= -o comm= 2>/dev/null");
    {
        // pmset's settings hold a line "lowpowermode N" where the Mac has the mode.
        std::istringstream settings(command_output("pmset -g 2>/dev/null"));
        std::string setting;
        while (std::getline(settings, setting)) {
            std::istringstream words(setting);
            std::string name, value;
            if (words >> name >> value && name == "lowpowermode")
                quiet.low_power = value == "1";
        }
    }
    // pmset says whether the system has slowed the processors for heat.
    const std::string therm = command_output("pmset -g therm 2>/dev/null");
    std::istringstream lines(therm);
    std::string line;
    bool limited = false;
    bool recorded = false;
    while (std::getline(lines, line)) {
        // pmset writes each state as a note: "Note: No thermal warning level
        // has been recorded".
        auto text = trimmed(line);
        if (text.starts_with("Note:"))
            text = trimmed(text.substr(5));
        if (text.empty())
            continue;
        if (!quiet.thermal_detail.empty())
            quiet.thermal_detail += "; ";
        quiet.thermal_detail += text;
        if (text.find("No thermal warning level has been recorded") != std::string::npos ||
            text.find("No performance warning level has been recorded") != std::string::npos)
            recorded = true;
        if (const auto limit = text.find("CPU_Speed_Limit"); limit != std::string::npos) {
            const auto equals = text.find('=', limit);
            if (equals != std::string::npos && std::atoi(text.c_str() + equals + 1) < 100)
                limited = true;
        }
        if (text.find("warning level") != std::string::npos &&
            text.find("No ") == std::string::npos)
            limited = true;
    }
    if (limited)
        quiet.thermal = "throttled";
    else if (recorded)
        quiet.thermal = "nominal";
#elif defined(__linux__)
    quiet.busy = busy_processes("ps -e -o pcpu= -o comm= 2>/dev/null");
    // The hottest of the thermal zones the kernel reports, in degrees.
    double hottest = -1;
    for (int zone = 0; zone < 64; ++zone) {
        const std::string path = "/sys/class/thermal/thermal_zone" + std::to_string(zone) + "/temp";
        const auto text = first_line(path.c_str());
        if (text.empty())
            break;
        hottest = std::max(hottest, std::atof(text.c_str()) / 1000.0);
    }
    if (hottest >= 0) {
        constexpr double hot_degrees = 90;
        quiet.thermal = hottest < hot_degrees ? "nominal" : "hot";
        quiet.thermal_detail = "hottest zone " + std::to_string(static_cast<int>(hottest)) + " C";
    }
#endif
    quiet.quiet = quiet.busy.empty() && (!quiet.load || *quiet.load < quiet.load_limit);
#endif
    return quiet;
}

} // namespace oa::app::benchmark_suite
