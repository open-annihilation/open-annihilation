// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms datagram streams, including the byte that follows the end marker.

#include "oa/base/bytes.hpp"
#include "oa/formats/sqsh.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace {
namespace sqsh = oa::formats::sqsh;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/transport/tests/cases/compress_test.txt"
};

struct EnableCase {
    uint32_t enabled{};
    uint32_t result{};
    bool enabled_written{};
    uint32_t enabled_after{};
};

inline const auto& enable_cases = reference_file.cases<EnableCase, 1>("enable");

struct DisableCase {
    uint32_t enabled{};
    uint32_t result{};
    bool enabled_written{};
    uint32_t enabled_after{};
};

inline const auto& disable_cases = reference_file.cases<DisableCase, 1>("disable");

enum PresetBuffer : int8_t { preset_input, preset_window, preset_tree };

struct PresetCase {
    oa::test::Ref source{};
    uint32_t length{};
    uint8_t input_text[4]{};
    uint32_t ready{};
    uint32_t seed{};
    uint16_t root{};
    uint16_t parent18{};
    uint16_t parent19{};
    uint16_t parent20{};
    uint16_t parent21{};
    uint16_t parent22{};
    uint16_t upper18{};
    uint16_t upper19{};
    uint16_t upper20{};
    uint16_t upper21{};
    uint32_t result{};
    bool ready_written{};
    uint32_t ready_after{};
    bool seed_written{};
    uint32_t seed_after{};
    bool root_written{};
    uint16_t root_after{};
    bool parent18_written{};
    uint16_t parent18_after{};
    bool parent19_written{};
    uint16_t parent19_after{};
    bool parent20_written{};
    uint16_t parent20_after{};
    bool parent21_written{};
    uint16_t parent21_after{};
    bool parent22_written{};
    uint16_t parent22_after{};
    bool upper18_written{};
    uint16_t upper18_after{};
    bool upper19_written{};
    uint16_t upper19_after{};
    bool upper20_written{};
    uint16_t upper20_after{};
    bool upper21_written{};
    uint16_t upper21_after{};
    /// Index into preset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PresetCalled : uint8_t { preset_calls_allocate, preset_calls_release };

inline const auto& preset_cases = reference_file.cases<PresetCase, 1>("preset");
inline const auto& preset_calls = reference_file.calls<PresetCalled, 2, 4>("preset");

enum CompressBuffer : int8_t { compress_output, compress_input, compress_window, compress_tree };

struct CompressCase {
    const char* name{};
    oa::test::Ref dest{};
    oa::test::Ref source{};
    uint32_t length{};
    uint8_t input_prefix[19]{};
    uint8_t input_tail[16]{};
    uint32_t thread_id{};
    uint32_t exchange{};
    uint32_t event{};
    uint32_t ready{};
    uint32_t enabled{};
    uint32_t seed{};
    uint16_t root{};
    uint16_t parent18{};
    uint16_t parent19{};
    uint16_t parent20{};
    uint16_t parent21{};
    uint16_t parent22{};
    uint16_t upper18{};
    uint16_t upper19{};
    uint16_t upper20{};
    uint16_t upper21{};
    uint32_t result{};
    /// Index into compress_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into compress_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CompressCalled : uint8_t {
    compress_calls_thread,
    compress_calls_swap,
    compress_calls_signal,
    compress_calls_allocate,
    compress_calls_release
};

inline const auto& compress_cases = reference_file.cases<CompressCase, 13>("compress");
inline const auto& compress_changes = reference_file.changes<608>("compress");
inline const auto& compress_calls = reference_file.calls<CompressCalled, 2, 104>("compress");

enum ExpandBuffer : int8_t { expand_output, expand_input, expand_window };

struct ExpandCase {
    const char* name{};
    oa::test::Ref dest{};
    oa::test::Ref source{};
    uint8_t input_stream[14]{};
    uint32_t thread_id{};
    uint32_t exchange{};
    uint32_t event{};
    uint32_t ready{};
    uint32_t enabled{};
    uint32_t seed{};
    uint32_t result{};
    /// Index into expand_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into expand_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ExpandCalled : uint8_t {
    expand_calls_thread,
    expand_calls_swap,
    expand_calls_signal,
    expand_calls_allocate,
    expand_calls_release
};

inline const auto& expand_cases = reference_file.cases<ExpandCase, 7>("expand");
inline const auto& expand_changes = reference_file.changes<53>("expand");
inline const auto& expand_calls = reference_file.calls<ExpandCalled, 2, 42>("expand");

using Dictionary = std::array<uint8_t, 4096>;

/// Checks the window and lookahead against the storage requested for a stream.
void check_window(int64_t bytes) {
    constexpr int64_t window = sqsh::lz77::dictionary_bytes;
    constexpr int64_t lookahead = sqsh::lz77::minimum_match_bytes + sqsh::lz77::token_length_mask;
    OA_CHECK(bytes == window + lookahead);
}

/// Selects the saved window only while both switches are on.
std::span<const uint8_t> dictionary_for(const Dictionary& saved, uint32_t ready, uint32_t enabled) {
    if (ready != preset_cases[0].ready_after || enabled == disable_cases[0].enabled_after)
        return {};
    OA_CHECK(enabled == enable_cases[0].enabled_after);
    return saved;
}

/// Rebuilds a stream from the initial fill and all the bytes written to it.
template <class Case, class Change, size_t N>
std::vector<uint8_t> stream_bytes(const Case& item, const Change (&changes)[N], uint8_t fill) {
    std::vector<uint8_t> bytes(item.result, fill);
    for (const auto& change : std::span(changes).subspan(item.first_change, item.change_count)) {
        OA_CHECK(change.buffer == item.dest.buffer);
        bytes.at(change.offset) = change.value;
    }
    return bytes;
}

/// Checks each complete flag group and the final group, then expands the recorded stream.
void check_compression(const Dictionary& saved) {
    for (const auto& item : compress_cases) {
        const auto calls = std::span(compress_calls).subspan(item.first_call, item.call_count);
        check_window(calls[2].arguments[1].offset);
        OA_CHECK(calls[3].arguments[0].offset == sqsh::lz77::dictionary_bytes + 1);
        std::array<uint8_t, 4104> input{};
        std::ranges::copy(item.input_prefix, input.begin());
        std::ranges::copy(item.input_tail, input.end() - std::size(item.input_tail));
        const auto plain = std::span(input).first(item.length);
        const auto expected = stream_bytes(item, compress_changes, 0);
        const auto dictionary = dictionary_for(saved, item.ready, item.enabled);

        // The sender always starts fresh. Only the decoder takes a saved window.
        if (dictionary.empty()) {
            const auto encoded = sqsh::encode_lz77(plain, expected.size());
            OA_CHECK(encoded.ok());
            if (encoded.ok())
                OA_CHECK(*encoded.value == expected);
        }
        const auto decoded = sqsh::decode_lz77(expected, plain.size(), dictionary);
        OA_CHECK(decoded.ok());
        if (decoded.ok())
            OA_CHECK(std::ranges::equal(*decoded.value, plain));
    }
}

/// Checks overlapping copies, the window boundary and dictionary selection.
void check_expansion(const Dictionary& saved) {
    constexpr uint8_t untouched = 0xa5;
    for (const auto& item : expand_cases) {
        const auto calls = std::span(expand_calls).subspan(item.first_call, item.call_count);
        check_window(calls[2].arguments[1].offset);
        const auto dictionary = dictionary_for(saved, item.ready, item.enabled);
        auto expected = stream_bytes(item, expand_changes, untouched);
        const auto decoded = sqsh::decode_lz77(item.input_stream, expected.size(), dictionary);
        OA_CHECK(decoded.ok());
        if (decoded.ok())
            OA_CHECK(*decoded.value == expected);

        std::array<uint8_t, 32> output;
        output.fill(untouched);
        const auto result = sqsh::decode_lz77_into(item.input_stream, output, dictionary);
        OA_CHECK(result.status == sqsh::Lz77Status::ok);
        OA_CHECK(result.written == item.result);
        expected.resize(output.size(), untouched);
        OA_CHECK(std::ranges::equal(output, expected));
    }
}

/// Checks that the receiver rejects a match missing its second byte.
void check_short_token() {
    constexpr uint8_t incomplete[] = {0x01, 0x10};
    const auto decoded = sqsh::decode_lz77(incomplete, 32);
    OA_CHECK(!decoded.ok());
    OA_CHECK(decoded.error.code == oa::base::bytes::DecodeCode::truncated);
}
} // namespace

int main() {
    const auto& preset = preset_cases[0];
    check_window(preset_calls[preset.first_call].arguments[1].offset);
    constexpr size_t first_seed_byte = 19;
    Dictionary saved{};
    oa::base::bytes::store_le32(saved.data() + first_seed_byte, preset.seed_after);
    check_compression(saved);
    check_expansion(saved);
    check_short_token();
    return oa::test::check_exit_status();
}
