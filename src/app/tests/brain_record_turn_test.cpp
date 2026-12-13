// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A turn's record lines reach the stream after the turn returns, in the same
// order and bytes as writing each line immediately. A line past the file's
// cap is left out, and it is not kept.

#include "oa/app/brain_record_file.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <sstream>
#include <streambuf>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

class CountingBuf : public std::stringbuf {
  public:

    std::size_t writes{};
    int syncs{};

  protected:

    std::streamsize xsputn(const char* text, std::streamsize count) override {
        if (count > 0)
            writes += static_cast<std::size_t>(count);
        return std::stringbuf::xsputn(text, count);
    }

    int sync() override {
        ++syncs;
        return std::stringbuf::sync();
    }
};

/// The refusal the record file used before a turn kept its lines: the line
/// must fit, and the full line must still fit after it.
std::string bytes_under_the_old_rule(const std::vector<std::string>& lines, uint64_t cap) {
    std::string out;
    bool stopped = false;
    uint64_t used = 0;
    const uint64_t full_bytes = static_cast<uint64_t>(oa::app::brain_record_full_line.size());
    for (std::string line : lines) {
        if (stopped || line.empty())
            continue;
        if (line.back() != '\n')
            line.push_back('\n');
        const uint64_t bytes = static_cast<uint64_t>(line.size());
        bool refuse = bytes > cap;
        if (!refuse)
            refuse = used > cap - bytes;
        if (!refuse)
            refuse = used + bytes + full_bytes > cap;
        if (refuse) {
            stopped = true;
            if (full_bytes <= cap && used <= cap - full_bytes)
                out.append(oa::app::brain_record_full_line);
            continue;
        }
        out.append(line);
        used += bytes;
    }
    return out;
}

std::string through_hold(const std::vector<std::string>& lines, uint64_t cap) {
    CountingBuf buf;
    std::ostream out(&buf);
    oa::app::BrainRecordWriter writer(out, cap);
    writer.begin_turn(1);
    for (const std::string& line : lines)
        (void)writer.take_line(line);
    writer.end_turn(1);
    return buf.str();
}

std::string through_now(const std::vector<std::string>& lines, uint64_t cap) {
    CountingBuf buf;
    std::ostream out(&buf);
    oa::app::BrainRecordWriter writer(out, cap);
    for (const std::string& line : lines)
        (void)writer.write_line(line);
    return buf.str();
}

void held_lines_match_an_immediate_write() {
    constexpr uint64_t cap = oa::app::brain_record_byte_cap;
    CountingBuf buf;
    std::ostream out(&buf);
    oa::app::BrainRecordWriter writer(out, cap);
    writer.begin_turn(0);
    OA_CHECK(!writer.take_line("one\n"));
    OA_CHECK(!writer.take_line("two"));
    OA_CHECK(writer.turn_open(0));
    OA_CHECK(buf.writes == 0);
    OA_CHECK(buf.syncs == 0);
    OA_CHECK(writer.held_bytes() == 8);
    writer.end_turn(0);
    OA_CHECK(!writer.turn_open(0));
    OA_CHECK(buf.syncs == 0);
    OA_CHECK(buf.str() == "one\ntwo\n");
    OA_CHECK(writer.bytes_written() == 8);
    OA_CHECK(writer.held_bytes() == 0);
    writer.flush();
    OA_CHECK(buf.syncs == 1);
    const std::vector<std::string> lines{"one\n", "two"};
    OA_CHECK(through_hold(lines, cap) == through_now(lines, cap));
    OA_CHECK(through_hold(lines, cap) == bytes_under_the_old_rule(lines, cap));
}

void seats_keep_their_order() {
    CountingBuf buf;
    std::ostream out(&buf);
    oa::app::BrainRecordWriter writer(out);
    writer.begin_turn(0);
    OA_CHECK(!writer.take_line("a\n"));
    writer.end_turn(0);
    writer.begin_turn(1);
    OA_CHECK(!writer.take_line("b\n"));
    writer.end_turn(1);
    OA_CHECK(buf.str() == "a\nb\n");
    OA_CHECK(buf.syncs == 0);
}

void lines_reach_the_file_after_the_turn() {
    const auto scratch = oa::test::make_scratch_directory("F13-brain-record");

    struct RemoveTree {
        std::filesystem::path path;

        ~RemoveTree() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } remove_tree{scratch};

    const auto path = scratch / "record.jsonl";
    {
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        oa::app::BrainRecordWriter writer(out);
        OA_CHECK(!writer.write_line("{\"kind\":\"header\"}\n"));
        writer.flush();
        const auto header_bytes = std::filesystem::file_size(path);
        writer.begin_turn(0);
        OA_CHECK(!writer.take_line("{\"kind\":\"sample\"}\n"));
        OA_CHECK(std::filesystem::file_size(path) == header_bytes);
        writer.end_turn(0);
        OA_CHECK(std::filesystem::file_size(path) == header_bytes);
        writer.flush();
        OA_CHECK(std::filesystem::file_size(path) > header_bytes);
    }
    std::ifstream in(path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    OA_CHECK(text == "{\"kind\":\"header\"}\n{\"kind\":\"sample\"}\n");
}

void a_line_past_the_cap_is_left_out() {
    constexpr uint64_t cap = 40;
    const std::string first(19, 'a');
    const std::string first_line = first + "\n";
    OA_CHECK(first_line.size() == 20);
    std::string huge(31, 'b');
    huge += "\n";
    huge += "HUGE-LINE-MARKER";
    CountingBuf buf;
    std::ostream out(&buf);
    oa::app::BrainRecordWriter writer(out, cap);
    writer.begin_turn(3);
    OA_CHECK(!writer.take_line(first_line));
    OA_CHECK(buf.writes == 0);
    OA_CHECK(writer.take_line(huge));
    OA_CHECK(writer.stopped());
    OA_CHECK(writer.held_bytes() == first_line.size() + oa::app::brain_record_full_line.size());
    OA_CHECK(writer.held_bytes() <= cap);
    OA_CHECK(buf.writes == 0);
    OA_CHECK(buf.syncs == 0);
    writer.end_turn(3);
    OA_CHECK(buf.syncs == 1);
    const std::string expected = first_line + std::string(oa::app::brain_record_full_line);
    OA_CHECK(buf.str() == expected);
    OA_CHECK(buf.str().find("HUGE-LINE-MARKER") == std::string::npos);
    OA_CHECK(!writer.take_line("later\n"));
    OA_CHECK(buf.str() == expected);
    const std::vector<std::string> lines{first_line, huge, "later\n"};
    OA_CHECK(through_hold(lines, cap) == expected);
    OA_CHECK(through_now(lines, cap) == expected);
    OA_CHECK(bytes_under_the_old_rule(lines, cap) == expected);
}

void a_cap_too_small_for_the_line_writes_only_the_full_line() {
    constexpr uint64_t cap = 30;
    const std::string first_line(20, 'c');
    const std::vector<std::string> lines{first_line};
    const std::string expected(oa::app::brain_record_full_line);
    OA_CHECK(through_hold(lines, cap) == expected);
    OA_CHECK(through_now(lines, cap) == expected);
    OA_CHECK(bytes_under_the_old_rule(lines, cap) == expected);
    OA_CHECK(expected.find("c") == std::string::npos);
}

void a_cap_smaller_than_the_full_line_writes_nothing() {
    constexpr uint64_t cap = 10;
    const std::vector<std::string> lines{"abcd\n", "efgh\n"};
    OA_CHECK(through_hold(lines, cap).empty());
    OA_CHECK(through_now(lines, cap).empty());
    OA_CHECK(bytes_under_the_old_rule(lines, cap).empty());
}

void an_exact_fit_keeps_room_for_the_full_line() {
    const std::string line = "ddd\n";
    constexpr uint64_t cap = 4 + 16;
    const std::vector<std::string> one{line};
    const std::vector<std::string> two{line, line};
    const std::string full(oa::app::brain_record_full_line);
    OA_CHECK(through_hold(one, cap) == line);
    OA_CHECK(through_hold(two, cap) == line + full);
    OA_CHECK(through_hold(two, cap) == through_now(two, cap));
    OA_CHECK(through_hold(two, cap) == bytes_under_the_old_rule(two, cap));
}

void a_turn_that_is_not_open_writes_now() {
    CountingBuf buf;
    std::ostream out(&buf);
    oa::app::BrainRecordWriter writer(out, 100);
    writer.begin_turn(10);
    OA_CHECK(!writer.turn_open(0));
    OA_CHECK(!writer.take_line("now\n"));
    OA_CHECK(buf.str() == "now\n");
    OA_CHECK(buf.syncs == 0);
    OA_CHECK(!writer.write_line(""));
    OA_CHECK(buf.str() == "now\n");
}

} // namespace

int main() {
    held_lines_match_an_immediate_write();
    seats_keep_their_order();
    lines_reach_the_file_after_the_turn();
    a_line_past_the_cap_is_left_out();
    a_cap_too_small_for_the_line_writes_only_the_full_line();
    a_cap_smaller_than_the_full_line_writes_nothing();
    an_exact_fit_keeps_room_for_the_full_line();
    a_turn_that_is_not_open_writes_now();
    return oa::test::check_exit_status();
}
