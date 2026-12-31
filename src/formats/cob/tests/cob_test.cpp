// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/cob.hpp"
#include "oa/base/bytes.hpp"

#include <array>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
void put32(std::vector<uint8_t>& bytes, std::size_t offset, uint32_t value) {
    oa::base::bytes::store_le32(bytes.data() + offset, value);
}

std::vector<uint8_t> fixture() {
    // v4 header, 3 code words, two scripts, one piece, and an absolute name
    // pool, in the section order of the game's COB files.
    std::vector<uint8_t> bytes(95, 0);
    const std::array<uint32_t, 11> header{4, 2, 1, 3, 5, 0, 56, 64, 72, 44, 76};
    for (std::size_t i = 0; i < header.size(); ++i)
        put32(bytes, i * 4, header[i]);
    put32(bytes, 44, 0x1000000U);
    put32(bytes, 48, 0x1000001U);
    put32(bytes, 52, 0xFFFFFFFFU);
    put32(bytes, 56, 0);
    put32(bytes, 60, 2);
    put32(bytes, 64, 76);
    put32(bytes, 68, 82);
    put32(bytes, 72, 87);
    const char names[] = "start\0stop\0root\0";
    std::copy(std::begin(names), std::end(names), bytes.begin() + static_cast<std::ptrdiff_t>(76));
    return bytes;
}

// The fixture with a version 6 header: two more words after the eleven (a
// sound-name table's offset and its count) and every table eight bytes later.
std::vector<uint8_t> extended_header_fixture() {
    const auto plain = fixture();
    constexpr std::size_t extra = 8;
    std::vector<uint8_t> bytes(plain.size() + extra, 0);
    std::copy(plain.begin() + 44, plain.end(), bytes.begin() + 44 + extra);
    const std::array<uint32_t, 13> header{6, 2, 1, 3, 5, 0, 64, 72, 80, 52, 84, 84, 0};
    for (std::size_t i = 0; i < header.size(); ++i)
        put32(bytes, i * 4, header[i]);
    put32(bytes, 72, 84);
    put32(bytes, 76, 90);
    put32(bytes, 80, 95);
    return bytes;
}

// A version 6 script whose code starts after the two string-table words.
// One script, no pieces. `code` is the instruction words. `text` is one
// string the table names, or empty when the file has no string table.
std::vector<uint8_t>
kingdoms_file(std::span<const uint32_t> code, std::string_view script, std::string_view text) {
    const uint32_t string_count = text.empty() ? 0U : 1U;
    const uint32_t code_words = static_cast<uint32_t>(code.size());
    const uint32_t code_offset = 52;
    const uint32_t entry_offset = code_offset + code_words * 4U;
    const uint32_t name_table = entry_offset + 4U;
    const uint32_t piece_table = name_table + 4U;
    const uint32_t pool = piece_table;
    const uint32_t string_at = pool + string_count * 4U;
    const uint32_t script_at =
        string_at + static_cast<uint32_t>(text.size()) + (text.empty() ? 0U : 1U);
    const std::size_t size = static_cast<std::size_t>(script_at) + script.size() + 1U;
    std::vector<uint8_t> bytes(size, 0);
    const std::array<uint32_t, 13> header{
        6,
        1,
        0,
        code_words,
        0,
        0,
        entry_offset,
        name_table,
        piece_table,
        code_offset,
        pool,
        pool,
        string_count
    };
    for (std::size_t i = 0; i < header.size(); ++i)
        put32(bytes, i * 4, header[i]);
    for (uint32_t i = 0; i < code_words; ++i)
        put32(bytes, code_offset + i * 4U, code[i]);
    put32(bytes, entry_offset, 0);
    put32(bytes, name_table, script_at);
    if (string_count != 0U) {
        put32(bytes, pool, string_at);
        std::copy(text.begin(), text.end(), bytes.begin() + static_cast<std::ptrdiff_t>(string_at));
    }
    std::copy(script.begin(), script.end(), bytes.begin() + static_cast<std::ptrdiff_t>(script_at));
    return bytes;
}

void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}

oa::formats::cob::ParseLimits kingdoms_rules() {
    auto limits = oa::formats::cob::ParseLimits{};
    limits.rules = oa::formats::cob::Rules::kingdoms;
    return limits;
}
} // namespace

int main() {
    try {
        auto bytes = fixture();
        const auto parsed = oa::formats::cob::parse_cob(bytes);
        require(parsed.ok(), "valid v4 COB rejected");
        require(parsed.value->header.static_variable_count == 5, "static variable count");
        require(
            parsed.value->code.size() == 3 && parsed.value->code[0] == 0x1000000U, "code words"
        );
        require(
            parsed.value->entry_points.size() == 2 && parsed.value->entry_points[1] == 2,
            "script entry words"
        );
        require(
            parsed.value->scripts[0].name == "start" && parsed.value->scripts[1].name == "stop" &&
                parsed.value->piece_names[0] == "root",
            "absolute names"
        );

        // The VersionSignature is not checked: a file whose tables are laid out
        // as the header's offsets say loads whatever the word holds.
        for (const uint32_t version : {0U, 6U, 7U, 0xFFFFFFFFU}) {
            auto other_version = bytes;
            put32(other_version, 0, version);
            const auto other_parsed = oa::formats::cob::parse_cob(other_version);
            require(
                other_parsed.ok() && other_parsed.value->header.version_signature == version &&
                    other_parsed.value->code == parsed.value->code &&
                    other_parsed.value->entry_points == parsed.value->entry_points &&
                    other_parsed.value->scripts[1].name == "stop" &&
                    other_parsed.value->piece_names == parsed.value->piece_names,
                "a COB of another VersionSignature with valid tables rejected"
            );
        }
        // Total Annihilation ignores the two words after the header. Version 6
        // with the code against the header still parses, and has no strings.
        auto version_six_short = bytes;
        put32(version_six_short, 0, 6);
        const auto short_six = oa::formats::cob::parse_cob(version_six_short);
        require(
            short_six.ok() && short_six.value->header.string_count == 0 &&
                short_six.value->header.string_table_offset == 0 &&
                short_six.value->strings.empty() && short_six.value->code == parsed.value->code,
            "version 6 with the code against the header changed under Total Annihilation"
        );
        // Kingdoms refuses that file: the code starts inside the two words.
        const auto short_six_kingdoms =
            oa::formats::cob::parse_cob(version_six_short, kingdoms_rules());
        require(
            !short_six_kingdoms.ok() &&
                short_six_kingdoms.error.code == oa::base::bytes::DecodeCode::malformed &&
                short_six_kingdoms.error.offset == 36,
            "Kingdoms accepted code that starts inside the string-table words"
        );
        // Junk in those two words does not change a Total Annihilation read.
        auto junk_tail = extended_header_fixture();
        put32(junk_tail, 44, 0x11111111U);
        put32(junk_tail, 48, 99);
        const auto junk_parsed = oa::formats::cob::parse_cob(junk_tail);
        const auto extended_ta = oa::formats::cob::parse_cob(extended_header_fixture());
        require(
            junk_parsed.ok() && extended_ta.ok() && junk_parsed.value->strings.empty() &&
                junk_parsed.value->header.string_count == 0 &&
                junk_parsed.value->code == extended_ta.value->code &&
                junk_parsed.value->scripts[0].name == "start" &&
                junk_parsed.value->piece_names == extended_ta.value->piece_names,
            "Total Annihilation read the string-table words"
        );
        // Kingdoms reads the two words as an empty string table.
        const auto extended =
            oa::formats::cob::parse_cob(extended_header_fixture(), kingdoms_rules());
        require(
            extended.ok() && extended.value->header.version_signature == 6 &&
                extended.value->header.code_offset == 52 &&
                extended.value->header.string_table_offset == 84 &&
                extended.value->header.string_count == 0 && extended.value->strings.empty() &&
                extended.value->code == parsed.value->code &&
                extended.value->entry_points == parsed.value->entry_points &&
                extended.value->scripts[0].name == "start" &&
                extended.value->scripts[1].name == "stop" &&
                extended.value->piece_names == parsed.value->piece_names,
            "a version 6 COB with an extended header and valid tables rejected"
        );
        // A version above 6 is refused only when Kingdoms is asking. Total
        // Annihilation still loads it and still does not read the two words.
        auto version_seven = extended_header_fixture();
        put32(version_seven, 0, 7);
        put32(version_seven, 48, 0xFFFFFFFFU);
        const auto seven = oa::formats::cob::parse_cob(version_seven);
        require(
            seven.ok() && seven.value->header.string_count == 0 && seven.value->strings.empty(),
            "Total Annihilation refused a version above 6"
        );
        const auto seven_kingdoms = oa::formats::cob::parse_cob(version_seven, kingdoms_rules());
        require(
            !seven_kingdoms.ok() &&
                seven_kingdoms.error.code == oa::base::bytes::DecodeCode::unsupported_version &&
                seven_kingdoms.error.offset == 0,
            "Kingdoms accepted a version above 6"
        );
        // A version 6 file still gets every bound: here its code runs past the
        // entry table.
        auto extended_bad = extended_header_fixture();
        put32(extended_bad, 12, 4);
        const auto extended_bad_parsed = oa::formats::cob::parse_cob(extended_bad);
        require(
            !extended_bad_parsed.ok() &&
                extended_bad_parsed.error.code == oa::base::bytes::DecodeCode::out_of_range,
            "a version 6 COB with overlapping sections accepted"
        );
        auto sounds = bytes;
        put32(sounds, 20, 1);
        const auto sounds_parsed = oa::formats::cob::parse_cob(sounds);
        require(
            !sounds_parsed.ok() &&
                sounds_parsed.error.code == oa::base::bytes::DecodeCode::unsupported_version &&
                sounds_parsed.error.offset == 20,
            "a non-zero sound count accepted"
        );
        // A header whose tables are all empty and start where it ends is a
        // script with nothing in it.
        std::vector<uint8_t> empty(oa::formats::cob::header_bytes, 0);
        const std::array<uint32_t, 11> empty_header{4, 0, 0, 0, 0, 0, 44, 44, 44, 44, 44};
        for (std::size_t i = 0; i < empty_header.size(); ++i)
            put32(empty, i * 4, empty_header[i]);
        const auto empty_parsed = oa::formats::cob::parse_cob(empty);
        require(
            empty_parsed.ok() && empty_parsed.value->code.empty() &&
                empty_parsed.value->scripts.empty() && empty_parsed.value->piece_names.empty(),
            "a COB of empty tables rejected"
        );
        auto bad_entry = bytes;
        put32(bad_entry, 56, 3);
        const auto bad_entry_parsed = oa::formats::cob::parse_cob(bad_entry);
        require(
            !bad_entry_parsed.ok() &&
                bad_entry_parsed.error.code == oa::base::bytes::DecodeCode::out_of_range &&
                bad_entry_parsed.error.offset == 56,
            "out-of-range entry accepted or reported at the wrong offset"
        );
        const auto short_parsed =
            oa::formats::cob::parse_cob(std::span(bytes).first(oa::formats::cob::header_bytes - 1));
        require(
            !short_parsed.ok() && short_parsed.error.code == oa::base::bytes::DecodeCode::truncated,
            "a file shorter than its header must be truncated"
        );
        auto bad_name = bytes;
        put32(bad_name, 64, 95);
        require(!oa::formats::cob::parse_cob(bad_name).ok(), "unterminated name accepted");
        auto unlimited_name = oa::formats::cob::ParseLimits{};
        unlimited_name.max_name_bytes = static_cast<std::size_t>(-1);
        require(
            oa::formats::cob::parse_cob(bytes, unlimited_name).ok(),
            "maximum name limit rejected valid name"
        );
        auto low_static_limit = oa::formats::cob::ParseLimits{};
        low_static_limit.max_static_variables = 4;
        require(
            !oa::formats::cob::parse_cob(bytes, low_static_limit).ok(),
            "static-variable bound was not enforced"
        );
        // Names copied in all: the scripts' "start" and "stop" fill a
        // ten-byte budget to nine, and the piece's name passes it, even
        // where it names a pool string a script already took.
        auto low_name_total = oa::formats::cob::ParseLimits{};
        low_name_total.max_total_name_bytes = 10;
        auto shared_name = bytes;
        put32(shared_name, 72, 76);
        for (const auto* file : {&bytes, &shared_name}) {
            const auto over = oa::formats::cob::parse_cob(*file, low_name_total);
            require(
                !over.ok() && over.error.code == oa::base::bytes::DecodeCode::limit_exceeded &&
                    over.error.offset == 72,
                "the total name byte bound was not enforced"
            );
        }
        low_name_total.max_total_name_bytes = 13;
        require(
            oa::formats::cob::parse_cob(bytes, low_name_total).ok(),
            "names that fit the total name byte bound were refused"
        );

        const uint32_t sound_code[] = {0x10021001U, 1U, 0x10072000U, 0U, 0x10065000U};
        const auto sound = kingdoms_file(sound_code, "Start", "boom");
        const auto sound_parsed = oa::formats::cob::parse_cob(sound, kingdoms_rules());
        require(
            sound_parsed.ok() && sound_parsed.value->strings.size() == 1 &&
                sound_parsed.value->strings[0] == "boom" &&
                sound_parsed.value->scripts[0].name == "Start",
            "a version 6 sound string was not read"
        );
        // The last text of the file loses its zero, so it ends with the file.
        auto unterminated = sound;
        unterminated.pop_back();
        const auto open_ended = oa::formats::cob::parse_cob(unterminated, kingdoms_rules());
        require(
            open_ended.ok() && open_ended.value->scripts[0].name == "Start",
            "text that ends with a Kingdoms file was refused"
        );
        auto unterminated_ta = bytes;
        while (unterminated_ta.back() == 0)
            unterminated_ta.pop_back();
        require(
            !oa::formats::cob::parse_cob(unterminated_ta).ok(),
            "text that ends with a Total Annihilation file was accepted"
        );
        auto short_name = kingdoms_rules();
        short_name.max_name_bytes = 5;
        require(
            !oa::formats::cob::parse_cob(unterminated, short_name).ok(),
            "text that ends with the file passed the name byte bound"
        );
        auto version_five = sound;
        put32(version_five, 0, 5);
        const auto five_parsed = oa::formats::cob::parse_cob(version_five, kingdoms_rules());
        require(
            five_parsed.ok() && five_parsed.value->header.version_signature == 5 &&
                five_parsed.value->strings.size() == 1 && five_parsed.value->strings[0] == "boom",
            "a version 5 string table was not read"
        );
        const char* sound_listing = ".version 6\n"
                                    ".statics 0\n"
                                    ".string \"boom\"\n"
                                    "\n"
                                    ".script Start\n"
                                    "0000  PUSH_CONST           1\n"
                                    "0008  PLAY_SOUND           0\n"
                                    "0010  RETURN\n"
                                    "\n";
        require(
            oa::formats::cob::assembly_listing(*sound_parsed.value) == sound_listing,
            "the sound-string listing does not match"
        );

        const uint32_t loop_code[] = {0x10021001U, 0U, 0x10066000U, 0U, 0x10065000U};
        const auto loop = kingdoms_file(loop_code, "Start", {});
        const auto loop_parsed = oa::formats::cob::parse_cob(loop, kingdoms_rules());
        require(loop_parsed.ok() && loop_parsed.value->strings.empty(), "a file with no strings");
        const char* loop_listing = ".version 6\n"
                                   ".statics 0\n"
                                   "\n"
                                   ".script Start\n"
                                   "0000  PUSH_CONST           0\n"
                                   "0008  JUMP_IF_FALSE        0       ; -> 0x0000 (loop)\n"
                                   "0010  RETURN\n"
                                   "\n";
        require(
            oa::formats::cob::assembly_listing(*loop_parsed.value) == loop_listing,
            "a backward jump was not marked as a loop"
        );

        oa::formats::cob::CobProgram quoted;
        quoted.header.version_signature = 6;
        quoted.strings.push_back(std::string("a\"b\\c\n") + '\x01');
        require(
            oa::formats::cob::assembly_listing(quoted) ==
                ".version 6\n.statics 0\n.string \"a\\\"b\\\\c\\n\\x01\"\n\n",
            "a quoted string does not escape"
        );

        auto past_end = sound;
        put32(past_end, 48, 100);
        const auto past_end_parsed = oa::formats::cob::parse_cob(past_end, kingdoms_rules());
        require(
            !past_end_parsed.ok() &&
                past_end_parsed.error.code == oa::base::bytes::DecodeCode::out_of_range &&
                past_end_parsed.error.offset == 44,
            "a string table past the end of the file was accepted"
        );
        auto overlapping = sound;
        put32(overlapping, 44, 52);
        const auto overlapping_parsed = oa::formats::cob::parse_cob(overlapping, kingdoms_rules());
        require(
            !overlapping_parsed.ok() &&
                overlapping_parsed.error.code == oa::base::bytes::DecodeCode::out_of_range &&
                overlapping_parsed.error.offset == 44,
            "a string table overlapping the code was accepted"
        );
        auto sounds_six = sound;
        put32(sounds_six, 20, 1);
        const auto sounds_six_parsed = oa::formats::cob::parse_cob(sounds_six);
        require(
            !sounds_six_parsed.ok() &&
                sounds_six_parsed.error.code == oa::base::bytes::DecodeCode::unsupported_version &&
                sounds_six_parsed.error.offset == 20,
            "a non-zero sound count on version 6 was accepted"
        );
        auto string_budget = kingdoms_rules();
        string_budget.max_total_name_bytes = 5;
        const auto over_string = oa::formats::cob::parse_cob(sound, string_budget);
        require(
            !over_string.ok() &&
                over_string.error.code == oa::base::bytes::DecodeCode::limit_exceeded &&
                over_string.error.offset == 80,
            "a string past the name byte bound was accepted"
        );
        auto too_many = kingdoms_rules();
        too_many.max_strings = 0;
        const auto too_many_parsed = oa::formats::cob::parse_cob(sound, too_many);
        require(
            !too_many_parsed.ok() &&
                too_many_parsed.error.code == oa::base::bytes::DecodeCode::limit_exceeded &&
                too_many_parsed.error.offset == 48,
            "a string count past its bound was accepted"
        );

        const uint32_t forward_code[] = {0x10064000U, 2U, 0x10065000U};
        const auto forward = kingdoms_file(forward_code, "Start", {});
        const auto forward_parsed = oa::formats::cob::parse_cob(forward, kingdoms_rules());
        require(forward_parsed.ok(), "a forward jump was rejected");
        const auto forward_listing = oa::formats::cob::assembly_listing(*forward_parsed.value);
        require(
            forward_listing.find("-> 0x0008") != std::string::npos &&
                forward_listing.find("(loop)") == std::string::npos,
            "a forward jump was marked as a loop"
        );

        // Enough jumps that searching the script for each destination would
        // not finish inside the limit. The destinations match no instruction.
        constexpr uint32_t jump_count = 40000;
        std::vector<uint32_t> many_jumps;
        many_jumps.reserve(static_cast<std::size_t>(jump_count) * 2U);
        for (uint32_t index = 0; index < jump_count; ++index) {
            many_jumps.push_back(0x10064000U);
            many_jumps.push_back(0x7fffffffU);
        }
        const auto many = kingdoms_file(many_jumps, "Start", {});
        const auto many_parsed = oa::formats::cob::parse_cob(many, kingdoms_rules());
        require(many_parsed.ok(), "a script of many jumps was rejected");
        const auto started = std::chrono::steady_clock::now();
        const auto many_listing = oa::formats::cob::assembly_listing(*many_parsed.value);
        const auto elapsed = std::chrono::steady_clock::now() - started;
        require(elapsed < std::chrono::seconds(2), "listing a few thousand jumps took too long");
        require(
            many_listing.find("(loop)") == std::string::npos &&
                many_listing.find("-> 0xFFFFFFFC") != std::string::npos,
            "a jump to nowhere was marked as a loop"
        );
        std::cout << "COB parser tests passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
