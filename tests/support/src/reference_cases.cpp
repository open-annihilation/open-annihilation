// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads and checks the files of reference cases. This is the one source that
// knows where the engine's tree lies (OA_REFERENCE_CASES_TREE); the tests
// name their file by its path in the tree.
#include "oa/test/reference_cases.hpp"

#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace oa::test::reference {

/// The rows of one section, as texts that each end in a zero byte.
struct Section {
    std::string label{}; ///< the file and the section, for messages
    std::size_t rows{};
    std::size_t first_line{};             ///< the line of the first row
    std::vector<const char*> cells{};     ///< every row's cells, one after another
    std::vector<std::size_t> row_cells{}; ///< where each row's cells begin, and the end
    std::size_t columns{};                ///< what the line of names counts
};

namespace {

constexpr std::string_view format_line = "open-annihilation reference cases, format 1";
constexpr std::string_view checksum_word = "checksum ";
/// The cells of a call before its arguments: called, argument_count, result.
constexpr std::size_t call_columns = 3;

/// A file's text, which the cells point into, and its sections by "name kind".
struct File {
    std::string text{};
    std::map<std::string, Section, std::less<>> sections{};
};

/// Throws the error every problem is reported by.
[[noreturn]] void fail(std::string_view where, const std::string& problem) {
    throw ReferenceCasesError(std::string(where) + ": " + problem);
}

/// Computes the checksum of a file's rows, the 64-bit FNV-1a hash. Changing
/// one byte always changes it.
///
/// @return 16 hexadecimal digits
std::string checksum(std::string_view text) {
    uint64_t hash = 0xcbf29ce484222325U;
    for (const char byte : text)
        hash = (hash ^ static_cast<unsigned char>(byte)) * 0x100000001b3U;
    char digits[17];
    std::snprintf(digits, sizeof digits, "%016llx", static_cast<unsigned long long>(hash));
    return digits;
}

/// Reads a whole file, each CR LF as LF, as a checkout may have written it.
std::string read_text(const char* name) {
    std::ifstream stream(
        std::filesystem::path(OA_REFERENCE_CASES_TREE) / name, std::ios::in | std::ios::binary
    );
    if (!stream)
        fail(name, "the file cannot be opened");
    std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    std::size_t kept = 0;
    for (std::size_t i = 0; i < text.size(); ++i)
        if (text[i] != '\r' || i + 1 == text.size() || text[i + 1] != '\n')
            text[kept++] = text[i];
    text.resize(kept);
    return text;
}

/// Turns the escapes of a cell into the characters they stand for, in place.
void unescape(char* cell, std::string_view where) {
    char* out = cell;
    for (const char* in = cell; *in != 0; ++in) {
        if (*in != '\\') {
            *out++ = *in;
            continue;
        }
        switch (*++in) {
        case '\\':
            *out++ = '\\';
            break;
        case 't':
            *out++ = '\t';
            break;
        case 'n':
            *out++ = '\n';
            break;
        case 'r':
            *out++ = '\r';
            break;
        case 'f':
            *out++ = '\f';
            break;
        default:
            fail(where, "a backslash is followed by none of \\ t n r f");
        }
    }
    *out = 0;
}

/// Reads a decimal count that is the whole of `text`.
bool parse_count(std::string_view text, std::size_t& count) {
    const char* end = text.data() + text.size();
    const auto read = std::from_chars(text.data(), end, count);
    return !text.empty() && read.ec == std::errc{} && read.ptr == end;
}

/// Walks a file's lines and cuts them into sections.
class Parser {
  public:

    Parser(const char* name, File& file) : name_(name), file_(file) {}

    void run() {
        if (file_.text.empty())
            fail(name_, "the file is empty");
        std::string_view line;
        if (!next(line) || line != format_line)
            fail(name_, "the first line is not \"" + std::string(format_line) + "\"");
        if (!next(line) || !line.starts_with(checksum_word))
            fail(name_, "the second line states no checksum");
        const std::string found = checksum(std::string_view(file_.text).substr(at_));
        const std::string stated(line.substr(checksum_word.size()));
        if (stated != found)
            fail(
                name_,
                "the file was changed or cut short: it states the checksum " + stated +
                    " and its rows have " + found
            );
        // What the file is, up to the first empty line.
        while (next(line) && !line.empty()) {
        }
        while (next(line))
            if (!line.empty())
                read_section(line);
    }

  private:

    /// Takes the next line, without its end.
    bool next(std::string_view& line) {
        if (at_ >= file_.text.size())
            return false;
        std::size_t end = file_.text.find('\n', at_);
        if (end == std::string::npos)
            end = file_.text.size();
        line = std::string_view(file_.text).substr(at_, end - at_);
        at_ = end + 1;
        ++line_;
        return true;
    }

    [[nodiscard]] std::string here() const {
        return std::string(name_) + ":" + std::to_string(line_);
    }

    /// Reads "name kind rows", the line of column names, and the rows.
    void read_section(std::string_view head) {
        const std::size_t last = head.rfind(' ');
        Section section;
        if (last == std::string_view::npos || head.find(' ') == last ||
            !parse_count(head.substr(last + 1), section.rows))
            fail(here(), "a section begins with its name, its kind and its number of rows");
        std::string key(head.substr(0, last));
        section.label = std::string(name_) + ": " + key;
        std::string_view line;
        if (!next(line) || line.empty())
            fail(here(), key + " has no line of column names");
        section.columns = count_columns(line);
        section.first_line = line_ + 1;
        for (std::size_t row = 0; row < section.rows; ++row) {
            if (!next(line) || line.empty())
                fail(
                    here(),
                    key + " states " + std::to_string(section.rows) + " rows and has " +
                        std::to_string(row)
                );
            cut_row(section, line, key.ends_with(" calls"));
        }
        section.row_cells.push_back(section.cells.size());
        if (next(line) && !line.empty())
            fail(
                here(),
                key + " has more rows than the " + std::to_string(section.rows) + " it states"
            );
        if (!file_.sections.emplace(key, std::move(section)).second)
            fail(here(), key + " is there twice");
    }

    /// Counts the columns that a line of names stands for: `field[4]` is four.
    [[nodiscard]] std::size_t count_columns(std::string_view names) const {
        std::size_t columns = 0;
        while (true) {
            const std::size_t tab = names.find('\t');
            const std::string_view name = names.substr(0, tab);
            std::size_t elements = 1;
            const std::size_t bracket = name.find('[');
            if (bracket != std::string_view::npos &&
                (!name.ends_with(']') ||
                 !parse_count(name.substr(bracket + 1, name.size() - bracket - 2), elements)))
                fail(here(), "\"" + std::string(name) + "\" is no column name");
            columns += elements;
            if (tab == std::string_view::npos)
                return columns;
            names.remove_prefix(tab + 1);
        }
    }

    /// Cuts a row at its tabs. A call has a cell for each of its arguments.
    void cut_row(Section& section, std::string_view line, bool is_call) {
        section.row_cells.push_back(section.cells.size());
        char* cell = file_.text.data() + (line.data() - file_.text.data());
        char* const end = cell + line.size();
        *end = 0; // the line's end, or the zero byte after the text
        std::size_t cells = 0;
        for (char* c = cell; c <= end; ++c) {
            if (c != end && *c != '\t')
                continue;
            *c = 0;
            unescape(cell, here());
            section.cells.push_back(cell);
            ++cells;
            cell = c + 1;
        }
        std::size_t expected = section.columns;
        if (is_call) {
            std::size_t arguments = 0;
            if (cells < call_columns ||
                !parse_count(section.cells[section.row_cells.back() + 1], arguments))
                fail(here(), "a call begins with called, argument_count and result");
            expected = call_columns + arguments;
        }
        if (cells != expected)
            fail(
                here(),
                "the row has " + std::to_string(cells) + " columns instead of " +
                    std::to_string(expected)
            );
    }

    const char* name_;
    File& file_;
    std::size_t at_{};
    std::size_t line_{};
};

/// Returns a file's sections, read the first time it is asked for.
const File& open_file(const char* name) {
    // Never destroyed: the rows are used until the program ends.
    static auto& files = *new std::map<std::string, File, std::less<>>;
    const auto known = files.find(std::string_view(name));
    if (known != files.end())
        return known->second;
    File& file = files[name];
    try {
        file.text = read_text(name);
        Parser(name, file).run();
    } catch (...) {
        files.erase(name);
        throw;
    }
    return file;
}

/// Returns a cell's text.
std::string_view text_of(const Cell& cell) {
    return cell.section.cells[cell.section.row_cells[cell.row] + cell.column];
}

/// Reports a cell that is no value of its field.
[[noreturn]] void bad_cell(const Cell& cell, const char* wanted) {
    fail(
        cell.section.label,
        "line " + std::to_string(cell.section.first_line + cell.row) + ", column " +
            std::to_string(cell.column + 1) + ": \"" + std::string(text_of(cell)) + "\" is not " +
            wanted
    );
}

/// Reads the digits of a number, hexadecimal after 0x.
bool parse_whole(std::string_view text, uint64_t& value) {
    int base = 10;
    if (text.starts_with("0x")) {
        text.remove_prefix(2);
        base = 16;
    }
    const char* end = text.data() + text.size();
    const auto read = std::from_chars(text.data(), end, value, base);
    return !text.empty() && read.ec == std::errc{} && read.ptr == end;
}

/// Reads a number from -most - 1 to `most`.
bool parse_signed(std::string_view text, int64_t most, int64_t& value) {
    const bool negative = text.starts_with('-');
    uint64_t size = 0;
    if (!parse_whole(text.substr(negative ? 1 : 0), size) ||
        size > static_cast<uint64_t>(most) + (negative ? 1U : 0U))
        return false;
    value = static_cast<int64_t>(negative ? uint64_t{0} - size : size);
    return true;
}

} // namespace

const Section& find_section(
    const char* file, const char* name, const char* kind, std::size_t rows, std::size_t columns
) {
    const File& found = open_file(file);
    const std::string key = std::string(name) + " " + kind;
    const auto entry = found.sections.find(key);
    if (entry == found.sections.end())
        fail(file, "there is no section \"" + key + "\"");
    const Section& section = entry->second;
    if (section.rows != rows)
        fail(
            section.label,
            "there are " + std::to_string(section.rows) + " rows and the test expects " +
                std::to_string(rows)
        );
    if (std::string_view(kind) == "calls") {
        for (std::size_t row = 0; row < rows; ++row)
            if (section.row_cells[row + 1] - section.row_cells[row] > call_columns + columns)
                fail(
                    section.label,
                    "line " + std::to_string(section.first_line + row) +
                        ": the call has more arguments than the test's " + std::to_string(columns)
                );
    } else if (section.columns != columns) {
        fail(
            section.label,
            "there are " + std::to_string(section.columns) + " columns and the test's record has " +
                std::to_string(columns)
        );
    }
    return section;
}

void stop(const ReferenceCasesError& problem) {
    std::fprintf(stderr, "reference cases: %s\n", problem.what());
    std::fflush(stderr);
    std::_Exit(1);
}

Cell::operator Ref() const {
    const std::string_view text = text_of(*this);
    const std::size_t colon = text.find(':');
    int64_t buffer = -1;
    int64_t offset = 0;
    const bool whole_buffer =
        colon == std::string_view::npos || parse_signed(text.substr(0, colon), INT8_MAX, buffer);
    if (!whole_buffer ||
        !parse_signed(
            text.substr(colon == std::string_view::npos ? 0 : colon + 1), INT64_MAX, offset
        ))
        bad_cell(*this, "a reference");
    return {static_cast<int8_t>(buffer), offset};
}

Cell::operator const char*() const {
    return text_of(*this).data();
}

uint64_t Cell::whole(uint64_t most) const {
    uint64_t value = 0;
    if (!parse_whole(text_of(*this), value) || value > most)
        bad_cell(*this, "a number its field can hold");
    return value;
}

int64_t Cell::signed_whole(int64_t most) const {
    int64_t value = 0;
    if (!parse_signed(text_of(*this), most, value))
        bad_cell(*this, "a number its field can hold");
    return value;
}

} // namespace oa::test::reference
