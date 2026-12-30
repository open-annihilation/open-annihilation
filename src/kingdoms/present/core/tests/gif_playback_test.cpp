// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <sstream>
#include <string>

namespace {

using namespace oa::kingdoms::present::core;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/gif_playback_test.txt"
};

enum ConstructBuffer : int8_t { construct_file };

struct ConstructCase {
    oa::test::Ref arg_file{};
    oa::test::Ref result{};
    /// Index into construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& construct_cases = reference_file.cases<ConstructCase, 1>("construct");
inline const auto& construct_changes = reference_file.changes<78>("construct");

/// Replays the changed bytes over the case's starting record, keeping every other byte.
template <typename T>
void overlay(T& record, const auto& test, const auto& changes, int buffer) {
    auto* bytes = reinterpret_cast<uint8_t*>(&record);
    for (uint32_t i = 0; i < test.change_count; ++i) {
        const auto change = changes[test.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof record);
            if (change.offset < sizeof record)
                bytes[change.offset] = change.value;
        }
    }
}

template <typename T>
void check_record(const T& actual, const T& expected) {
    const auto* a = reinterpret_cast<const uint8_t*>(&actual);
    const auto* b = reinterpret_cast<const uint8_t*>(&expected);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        if (a[i] != b[i]) {
            std::fprintf(
                stderr, "record byte %zu is %u, expected %u\n", i, unsigned(a[i]), unsigned(b[i])
            );
            OA_CHECK(a[i] == b[i]);
            break;
        }
    }
}

template <typename T>
T filled(uint8_t value = 0xa5) {
    T result{};
    std::fill_n(reinterpret_cast<uint8_t*>(&result), sizeof result, value);
    return result;
}

void check_cleanup() {
    for (const auto& test : construct_cases) {
        auto file = filled<Giffile>(0x67);
        auto expected = file;
        overlay(expected, test, construct_changes, construct_file);
        OA_CHECK(test.result.buffer == test.arg_file.buffer);
        OA_CHECK(imagefile::construct(file, 17) == &file);
        OA_CHECK(file.calls == 17 && expected.calls != 0);
        expected.calls = 17;
        check_record(file, expected);
    }
}

void check_read_wrapper() {
    ImageBuffers buffers;
    Giffile file{};
    const std::string bytes = std::string("GIF89a\x03\x00\x01\x00\x80\x00\x00", 13) +
                              std::string("\x00\x00\x00\x00\x00\x00", 6) +
                              std::string(",\x00\x00\x00\x00\x03\x00\x01\x00\x00", 10) +
                              std::string("\x02\x01\x29\x00\x00;", 6);
    std::istringstream input(bytes);
    OA_CHECK(render_read_gif(file, buffers, input));
    OA_CHECK(file.count() == 1);
    // The frame store's limit comes back with the range. One frame fills the
    // first block, so the limit sits on the last byte of that frame.
    OA_CHECK(file.limit == file.end);
    if (file.count()) {
        const auto frame = file.frame(buffers, 0);
        OA_CHECK(frame.width == 3 && frame.height == 1);
    }
}

} // namespace

void check_gif_playback() {
    check_cleanup();
    check_read_wrapper();
}
