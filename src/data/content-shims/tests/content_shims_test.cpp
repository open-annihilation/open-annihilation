// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The compatibility shims: a shim corrects only the exact bytes it names, a
// file whose words are not where the table says is left as it is, the
// shims of one file apply together, and the engine's own table is usable.

#include "oa/data/content_shims.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace {

using namespace oa::data::content_shims;

/// A made-up script of 32 bytes: 0..31, with the word 3781490 at byte 8 and
/// the word 7 at byte 20.
///
/// @return the bytes
std::vector<uint8_t> sample_file() {
    std::vector<uint8_t> bytes(32);
    for (size_t index = 0; index < bytes.size(); ++index)
        bytes[index] = static_cast<uint8_t>(index);
    const std::array<uint8_t, 4> height{0x72, 0xb3, 0x39, 0x00}; // 3781490
    for (size_t index = 0; index < height.size(); ++index)
        bytes[8 + index] = height[index];
    bytes[20] = 7;
    bytes[21] = bytes[22] = bytes[23] = 0;
    return bytes;
}

/// Reads a little-endian word of a file.
///
/// @param bytes the file
/// @param offset byte offset of the word
/// @return the word
uint32_t word_at(const std::vector<uint8_t>& bytes, size_t offset) {
    return static_cast<uint32_t>(bytes[offset]) | static_cast<uint32_t>(bytes[offset + 1]) << 8 |
           static_cast<uint32_t>(bytes[offset + 2]) << 16 |
           static_cast<uint32_t>(bytes[offset + 3]) << 24;
}

/// A shim of the sample file replacing the height at byte 8.
///
/// @param file the sample file
/// @return the shim
Shim height_shim(const std::vector<uint8_t>& file) {
    return {
        "sample-height",
        "scripts/SAMPLE.cob",
        "the sample finds its upgrade",
        FileKind::unit_script,
        static_cast<uint32_t>(file.size()),
        oa::base::sha256::digest_of(file),
        {8, 3781490, 1820443},
    };
}

void test_exact_bytes_are_corrected() {
    auto file = sample_file();
    const std::array<Shim, 1> table{height_shim(file)};
    const auto applied = apply_shims(FileKind::unit_script, file, table);
    OA_CHECK(applied.size() == 1);
    OA_CHECK(applied.data() == table.data());
    OA_CHECK(word_at(file, 8) == 1820443);
    // Only that word changes: 1820443 is 1b c7 1b 00, low byte first.
    auto expected = sample_file();
    expected[8] = 0x1b;
    expected[9] = 0xc7;
    expected[10] = 0x1b;
    expected[11] = 0x00;
    OA_CHECK(word_at(expected, 8) == 1820443);
    OA_CHECK(file == expected);
}

void test_other_bytes_are_left_alone() {
    const auto original = sample_file();
    const std::array<Shim, 1> table{height_shim(original)};
    // One byte away from the file the shim names, at the same size.
    auto other = sample_file();
    other[31] = 0xff;
    const auto unchanged = other;
    OA_CHECK(apply_shims(FileKind::unit_script, other, table).empty());
    OA_CHECK(other == unchanged);
    // Another size.
    auto longer = sample_file();
    longer.push_back(0);
    const auto longer_unchanged = longer;
    OA_CHECK(apply_shims(FileKind::unit_script, longer, table).empty());
    OA_CHECK(longer == longer_unchanged);
    // The same bytes, empty.
    std::vector<uint8_t> nothing;
    OA_CHECK(apply_shims(FileKind::unit_script, nothing, table).empty());
}

void test_wrong_word_guard() {
    auto file = sample_file();
    // The file's SHA-256 matches, but the table expects another word at its
    // offset: the table is wrong, so the file is left as it is.
    Shim wrong = height_shim(file);
    wrong.patch.expected = 3009819;
    const std::array<Shim, 1> table{wrong};
    const auto unchanged = file;
    OA_CHECK(apply_shims(FileKind::unit_script, file, table).empty());
    OA_CHECK(file == unchanged);
    // A word past the file's end is never written.
    Shim past = height_shim(file);
    past.patch.offset = 30;
    const std::array<Shim, 1> past_table{past};
    OA_CHECK(apply_shims(FileKind::unit_script, file, past_table).empty());
    OA_CHECK(file == unchanged);
}

void test_shims_of_one_file_apply_together() {
    auto file = sample_file();
    Shim second = height_shim(file);
    second.id = "sample-count";
    second.patch = {20, 7, 9};
    const std::array<Shim, 2> table{height_shim(file), second};
    size_t index = 0;
    OA_CHECK(table_problem(table, index) == TableProblem::none);
    const auto applied = apply_shims(FileKind::unit_script, file, table);
    OA_CHECK(applied.size() == 2);
    OA_CHECK(word_at(file, 8) == 1820443);
    OA_CHECK(word_at(file, 20) == 9);
    // When one of a file's shims finds another word, none applies.
    auto again = sample_file();
    again[20] = 8;
    Shim moved = height_shim(again);
    moved.id = "moved-count";
    moved.patch = {20, 7, 9};
    const std::array<Shim, 2> one_wrong{height_shim(again), moved};
    const auto unchanged = again;
    OA_CHECK(apply_shims(FileKind::unit_script, again, one_wrong).empty());
    OA_CHECK(again == unchanged);
}

void test_table_problems() {
    const auto file = sample_file();
    size_t index = 99;
    const std::array<Shim, 1> good{height_shim(file)};
    OA_CHECK(table_problem(good, index) == TableProblem::none);
    OA_CHECK(index == 99);

    Shim nameless = height_shim(file);
    nameless.id = {};
    const std::array<Shim, 1> no_id{nameless};
    OA_CHECK(table_problem(no_id, index) == TableProblem::empty_id);
    OA_CHECK(index == 0);

    Shim twin = height_shim(file);
    twin.patch = {20, 7, 9};
    const std::array<Shim, 2> twins{height_shim(file), twin};
    OA_CHECK(table_problem(twins, index) == TableProblem::duplicate_id);
    OA_CHECK(index == 1);

    Shim past = height_shim(file);
    past.patch.offset = 29;
    const std::array<Shim, 1> past_end{past};
    OA_CHECK(table_problem(past_end, index) == TableProblem::patch_outside_file);

    Shim same = height_shim(file);
    same.patch.replacement = same.patch.expected;
    const std::array<Shim, 1> no_change{same};
    OA_CHECK(table_problem(no_change, index) == TableProblem::patch_changes_none);

    Shim overlap = height_shim(file);
    overlap.id = "overlap";
    overlap.patch.offset = 10;
    const std::array<Shim, 2> overlapping{height_shim(file), overlap};
    OA_CHECK(table_problem(overlapping, index) == TableProblem::patches_overlap);
    OA_CHECK(index == 1);

    auto other_file = sample_file();
    other_file[0] = 0xee;
    Shim other = height_shim(other_file);
    other.id = "other";
    Shim later = height_shim(file);
    later.id = "later";
    later.patch = {20, 7, 9};
    const std::array<Shim, 3> split{height_shim(file), other, later};
    OA_CHECK(table_problem(split, index) == TableProblem::file_split);
    OA_CHECK(index == 2);
}

void test_engine_table() {
    // The engine's own table is usable, and each shim corrects a unit script.
    size_t index = 0;
    OA_CHECK(table_problem(shims(), index) == TableProblem::none);
    OA_CHECK(shims().size() == 2);
    for (const Shim& shim : shims()) {
        OA_CHECK(shim.kind == FileKind::unit_script);
        OA_CHECK(shim.sha256 != oa::base::sha256::Digest{});
    }
    // A mod's 10.2.0 release: ARMBRTHA.cob compares with CORINT_UPGRADE's height
    // and ARMASP.cob with CORASP_UPGRADE's; each takes its own upgrade's.
    OA_CHECK(shims()[0].file == "scripts/ARMBRTHA.cob");
    OA_CHECK(shims()[0].patch.expected == 3781490);
    OA_CHECK(shims()[0].patch.replacement == 1820443);
    OA_CHECK(shims()[1].file == "scripts/ARMASP.cob");
    OA_CHECK(shims()[1].patch.expected == 3009819);
    OA_CHECK(shims()[1].patch.replacement == 1711415);
    // A file of the size a shim names, but other bytes, is left alone.
    std::vector<uint8_t> same_size(shims()[0].size, 0);
    OA_CHECK(apply_shims(FileKind::unit_script, same_size).empty());
    OA_CHECK(same_size == std::vector<uint8_t>(shims()[0].size, 0));
}

} // namespace

int main() {
    test_exact_bytes_are_corrected();
    test_other_bytes_are_left_alone();
    test_wrong_word_guard();
    test_shims_of_one_file_apply_together();
    test_table_problems();
    test_engine_table();
    return oa::test::check_exit_status();
}
