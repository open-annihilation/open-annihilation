// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "hook_record.hpp"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <utility>

namespace oa::app::hook_recorder {

namespace {

struct Record {
    std::string counts_file{};                // empty writes no counts
    std::map<std::string, uint64_t> counts{}; // by "<hook>[ <detail>]"
    std::string order_file{};                 // empty keeps no order
    std::string order{"process\n"};           // the calls, one line each
};

void write_at_exit();

/// Returns the record of this process, which is written as the process exits.
Record& kept() {
    static Record record = [] {
        Record made;
        if (const char* file = std::getenv("OA_RECORD_HOOK_ORDER"))
            made.order_file = file;
        return made;
    }();
    static const int registered = std::atexit(write_at_exit);
    static_cast<void>(registered);
    return record;
}

/// Writes a text to a file, saying so on standard error when it cannot.
///
/// @param path the file
/// @param mode how it is opened, as std::fopen takes it
/// @param text what is written
void write(const std::string& path, const char* mode, const std::string& text) {
    std::FILE* file = std::fopen(path.c_str(), mode);
    if (file == nullptr) {
        std::fprintf(stderr, "recorder: cannot write %s\n", path.c_str());
        return;
    }
    std::fwrite(text.data(), 1, text.size(), file);
    std::fclose(file);
}

void write_at_exit() {
    const Record& record = kept();
    if (!record.counts_file.empty()) {
        std::string lines;
        for (const auto& [key, count] : record.counts)
            lines += key + " " + std::to_string(count) + "\n";
        write(record.counts_file, "w", lines);
    }
    if (!record.order_file.empty())
        write(record.order_file, "a", record.order);
}

/// Returns the key a hook's calls are counted under.
std::string key_of(const char* hook, const char* detail) {
    std::string key = hook;
    if (detail != nullptr)
        key += std::string(" ") + detail;
    return key;
}

} // namespace

void record(const char* hook, const char* detail) {
    Record& record = kept();
    const std::string key = key_of(hook, detail);
    ++record.counts[key];
    if (!record.order_file.empty())
        record.order += key + "\n";
}

uint64_t calls(const char* hook, const char* detail) {
    const auto& counts = kept().counts;
    const auto found = counts.find(key_of(hook, detail));
    return found != counts.end() ? found->second : 0;
}

void write_counts_to(std::string path) {
    kept().counts_file = std::move(path);
}

} // namespace oa::app::hook_recorder
