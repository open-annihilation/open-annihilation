// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The reader of the reference cases: what it takes from a good file, and that
// it refuses a file that is missing, changed, cut short or of another shape,
// with a message that says which. Run with "--stop FILE", the program reads
// the file as a test does and ends with exit status 1 when it is refused;
// the test runs itself so for a good file and a missing one.
#include "oa/test/reference_cases.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>

namespace {

using oa::test::ReferenceCases;
using oa::test::ReferenceCasesError;

enum FireCalled : uint8_t { fire_calls_aim, fire_calls_shoot };

struct FireCase {
    const char* name{};
    oa::test::Ref unit{};
    int32_t heading{};
    uint8_t slots[3]{};
    oa::test::Ref targets[2]{};
    bool hit{};
    uint64_t mark{};
    uint32_t first_change{};
};

constexpr std::string_view format = "open-annihilation reference cases, format 1\n";
constexpr std::string_view good_rows =
    "What the file is.\n"
    "On two lines.\n"
    "\n"
    "fire cases 2\n"
    "name\tunit\theading\tslots[3]\ttargets[2]\thit\tmark\tfirst_change\n"
    "a \\\\ b\\tc\t2:-312\t-2147483648\t0\t0xff\t7\t-3:4\t12\t1\t0xffffffffffffffff\t0\n"
    "\t-9223372036854775808\t2147483647\t1\t2\t3\t0:0\t-2:0\t0\t0\t4294967295\n"
    "\n"
    "fire changes 3\n"
    "buffer\toffset\tvalue\n"
    "0\t0\t0x00\n"
    "-1\t4294967295\t255\n"
    "127\t16\t0x7f\n"
    "\n"
    "fire calls 2\n"
    "called\targument_count\tresult\targuments\n"
    "1\t2\t1:4\t5\t-3:0\n"
    "0\t0\t-6\n";

/// The checksum the format asks for: the 64-bit FNV-1a hash.
std::string checksum(std::string_view text) {
    uint64_t hash = 0xcbf29ce484222325U;
    for (const char byte : text)
        hash = (hash ^ static_cast<unsigned char>(byte)) * 0x100000001b3U;
    char digits[17];
    std::snprintf(digits, sizeof digits, "%016llx", static_cast<unsigned long long>(hash));
    return digits;
}

/// Returns a file with these rows and the checksum that belongs to them.
std::string file_of(std::string_view rows) {
    return std::string(format) + "checksum " + checksum(rows) + "\n" + std::string(rows);
}

/// Returns `text` with its only `old` replaced by `now`.
std::string with(std::string_view text, std::string_view old, std::string_view now) {
    std::string changed(text);
    const std::size_t at = changed.find(old);
    OA_CHECK(at != std::string::npos && changed.find(old, at + 1) == std::string::npos);
    if (at != std::string::npos)
        changed.replace(at, old.size(), now);
    return changed;
}

/// Writes files under fresh names, since the reader keeps each file it read.
class Files {
  public:

    ~Files() {
        std::error_code ignored;
        std::filesystem::remove_all(folder_, ignored);
    }

    /// Writes a file and returns its path.
    std::string write(std::string_view text) {
        const auto path = folder_ / (std::to_string(++count_) + ".txt");
        std::ofstream(path, std::ios::binary) << text;
        return path.string();
    }

    /// Returns the path of a file that is not there.
    [[nodiscard]] std::string missing() const { return (folder_ / "missing.txt").string(); }

  private:

    std::filesystem::path folder_ = oa::test::make_scratch_directory("reference-cases");
    int count_{};
};

/// Checks that a reading is refused with a message that holds `reason`.
void refused(const char* what, const std::function<void()>& read, std::string_view reason) {
    try {
        read();
    } catch (const ReferenceCasesError& problem) {
        if (std::string_view(problem.what()).find(reason) == std::string_view::npos)
            std::fprintf(stderr, "%s: the message is \"%s\"\n", what, problem.what());
        OA_CHECK(std::string_view(problem.what()).find(reason) != std::string_view::npos);
        return;
    }
    std::fprintf(stderr, "%s: the file was taken\n", what);
    OA_CHECK(false);
}

/// Reads all three sections of the good file.
void read_all(const std::string& path) {
    const ReferenceCases file{path.c_str()};
    static_cast<void>(file.read_cases<FireCase, 2>("fire"));
    static_cast<void>(file.read_changes<3>("fire"));
    static_cast<void>(file.read_calls<FireCalled, 3, 2>("fire"));
}

/// Checks that the file of these texts is refused.
void refused_file(Files& files, const char* what, std::string_view text, std::string_view reason) {
    const std::string path = files.write(text);
    refused(what, [&] { read_all(path); }, reason);
}

/// Every value of the good file arrives in its field.
void check_values(const std::string& path) {
    const ReferenceCases file{path.c_str()};
    const auto& cases = file.cases<FireCase, 2>("fire");
    static_assert(oa::test::row_count<decltype(cases)> == 2);
    const FireCase& first = cases[0];
    OA_CHECK(std::strcmp(first.name, "a \\ b\tc") == 0);
    OA_CHECK(first.unit.buffer == 2 && first.unit.offset == -312);
    OA_CHECK(first.heading == INT32_MIN);
    OA_CHECK(first.slots[0] == 0 && first.slots[1] == 255 && first.slots[2] == 7);
    OA_CHECK(first.targets[0].buffer == -3 && first.targets[0].offset == 4);
    OA_CHECK(first.targets[1].buffer == -1 && first.targets[1].offset == 12);
    OA_CHECK(first.hit && first.mark == UINT64_MAX && first.first_change == 0);
    const FireCase& second = cases[1];
    OA_CHECK(second.name[0] == 0);
    OA_CHECK(second.unit.buffer == -1 && second.unit.offset == INT64_MIN);
    OA_CHECK(second.heading == INT32_MAX && second.slots[2] == 3);
    OA_CHECK(second.targets[0].buffer == 0 && second.targets[1].buffer == -2);
    OA_CHECK(!second.hit && second.mark == 0 && second.first_change == UINT32_MAX);

    const auto& changes = file.changes<3>("fire");
    OA_CHECK(changes[0].buffer == 0 && changes[0].offset == 0 && changes[0].value == 0);
    OA_CHECK(changes[1].buffer == -1 && changes[1].offset == UINT32_MAX);
    OA_CHECK(changes[1].value == 255 && changes[2].buffer == 127 && changes[2].value == 127);

    const auto& calls = file.calls<FireCalled, 3, 2>("fire");
    OA_CHECK(calls[0].called == fire_calls_shoot && calls[0].argument_count == 2);
    OA_CHECK(calls[0].result.buffer == 1 && calls[0].result.offset == 4);
    OA_CHECK(calls[0].arguments[0].buffer == -1 && calls[0].arguments[0].offset == 5);
    OA_CHECK(calls[0].arguments[1].buffer == -3 && calls[0].arguments[2].buffer == 0);
    OA_CHECK(calls[1].called == fire_calls_aim && calls[1].argument_count == 0);
    OA_CHECK(calls[1].result.buffer == -1 && calls[1].result.offset == -6);
    OA_CHECK(calls[1].arguments[0].buffer == 0 && calls[1].arguments[0].offset == 0);
}

/// A checkout with CR LF line ends holds the same rows and the same checksum.
void check_line_ends(Files& files, const std::string& good) {
    std::string crlf;
    for (const char byte : good)
        crlf += byte == '\n' ? std::string("\r\n") : std::string(1, byte);
    check_values(files.write(crlf));
    refused_file(files, "a lone CR", with(good, "On two", "On\rtwo"), "changed or cut short");
}

/// Any change of the file that leaves its checksum alone is refused.
void check_changed_files(Files& files, const std::string& good) {
    refused("missing", [&] { read_all(files.missing()); }, "cannot be opened");
    refused_file(files, "empty", "", "the file is empty");
    refused_file(files, "another format", with(good, "format 1", "format 2"), "the first line");
    refused_file(files, "no checksum", format, "states no checksum");
    refused_file(files, "a byte more", good + "\n", "changed or cut short");
    for (const std::size_t kept : {good.size() / 4, good.size() / 2, good.size() - 1})
        refused_file(files, "cut", good.substr(0, kept), "changed or cut short");
    // Every byte counts, in the rows and in the lines before them.
    for (std::size_t at = 0; at < good.size(); ++at) {
        std::string changed = good;
        changed[at] = static_cast<char>(changed[at] ^ 1);
        refused_file(files, "one byte changed", changed, ": the ");
    }
}

/// A file whose checksum is right and whose rows are not as stated is refused.
void check_shapes(Files& files) {
    const auto bad = [&](const char* what, const std::string& rows, std::string_view reason) {
        refused_file(files, what, file_of(rows), reason);
    };
    const auto swap = [](std::string_view old, std::string_view now) {
        return with(good_rows, old, now);
    };
    bad("a row fewer", swap("127\t16\t0x7f\n", ""), "states 3 rows and has 2");
    bad("a row more", swap("127\t16\t0x7f\n", "127\t16\t0x7f\n1\t1\t1\n"), "more rows than the 3");
    bad("no last row", swap("0\t0\t-6\n", ""), "states 2 rows and has 1");
    bad("both counts lower",
        with(swap("127\t16\t0x7f\n", ""), "changes 3", "changes 2"),
        "there are 2 rows and the test expects 3");
    bad("no count", swap("fire changes 3", "fire changes"), "a section begins with");
    bad("no names", swap("buffer\toffset\tvalue\n", "\n"), "no line of column names");
    bad("a section missing", swap("fire calls 2", "fires calls 2"), "no section \"fire calls\"");
    bad("a section twice",
        swap("fire calls 2", "fire calls 2\nx\n0\t0\t0\n0\t0\t0\n\nfire calls 2"),
        "is there twice");
    bad("too few columns", swap("127\t16\t0x7f", "127\t16"), "2 columns instead of 3");
    bad("too many columns", swap("127\t16\t0x7f", "127\t16\t0x7f\t0"), "4 columns instead of 3");
    bad("too few arguments", swap("1\t2\t1:4\t5\t-3:0", "1\t2\t1:4\t5"), "4 columns instead of 5");
    bad("too many arguments", swap("0\t0\t-6", "0\t0\t-6\t1"), "4 columns instead of 3");
    bad("more arguments than the test takes",
        swap("0\t0\t-6", "0\t4\t-6\t1\t2\t3\t4"),
        "more arguments than the test's 3");
    bad("a name fewer in the header and the rows",
        with(
            with(swap("\tfirst_change", ""), "ffffffff\t0\n", "ffffffff\n"),
            "\t4294967295\n\n",
            "\n\n"
        ),
        "there are 10 columns and the test's record has 11");
    bad("a bad column name", swap("slots[3]", "slots[3"), "is no column name");
    bad("a bad escape", swap("b\\tc", "b\\qc"), "a backslash is followed by");
    bad("no number", swap("127\t16\t0x7f", "127\t16\tseven"), "\"seven\" is not a number");
    bad("a number too large", swap("127\t16\t0x7f", "127\t16\t256"), "\"256\" is not a number");
    bad("a buffer too large", swap("127\t16\t0x7f", "128\t16\t0x7f"), "\"128\" is not a number");
    bad("a sign too many", swap("127\t16\t0x7f", "127\t-16\t0x7f"), "\"-16\" is not a number");
    bad("an empty cell", swap("127\t16\t0x7f", "127\t\t0x7f"), "\"\" is not a number");
    bad("no reference", swap("\t2:-312\t", "\t2:\t"), "\"2:\" is not a reference");
    bad("no bool", swap("\t12\t1\t0xf", "\t12\t2\t0xf"), "\"2\" is not a number");
}

/// The test states another shape than the good file has.
void check_other_tests(const std::string& path) {
    const ReferenceCases file{path.c_str()};
    refused(
        "more cases",
        [&] { static_cast<void>(file.read_cases<FireCase, 3>("fire")); },
        "there are 2 rows and the test expects 3"
    );
    refused(
        "another record",
        [&] { static_cast<void>(file.read_cases<oa::test::Change, 2>("fire")); },
        "there are 11 columns and the test's record has 3"
    );
    refused(
        "another set",
        [&] { static_cast<void>(file.read_changes<3>("water")); },
        "no section \"water changes\""
    );
}

/// Runs this program on a file and returns whether it ended well.
bool runs(const char* program, const std::string& path) {
    std::string command = "\"" + std::string(program) + "\" --stop \"" + path + "\"";
#ifdef _WIN32
    command = "\"" + command + "\""; // the shell takes off the outer pair
#endif
    std::fflush(nullptr);
    return std::system(command.c_str()) == 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "--stop") == 0) {
        static_cast<void>(ReferenceCases{argv[2]}.changes<3>("fire"));
        return 0;
    }
    Files files;
    const std::string good = file_of(good_rows);
    const std::string path = files.write(good);
    check_values(path);
    check_line_ends(files, good);
    check_changed_files(files, good);
    check_shapes(files);
    check_other_tests(path);
    OA_CHECK(runs(argv[0], path));
    OA_CHECK(!runs(argv[0], files.missing()));
    OA_CHECK(!runs(argv[0], files.write("")));
    return oa::test::check_exit_status();
}
