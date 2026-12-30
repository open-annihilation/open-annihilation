// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reference cases: tables of what the game does in fixed cases, which tests
// hold the engine to. The rows lie in text files, tests/cases/<test>.txt in
// each module, and a test names the sections it reads:
//
//   inline constexpr oa::test::ReferenceCases reference{"src/.../tests/cases/fire_test.txt"};
//   inline const auto& fire_cases = reference.cases<FireCase, 12>("fire");
//   inline const auto& fire_changes = reference.changes<40>("fire");
//   inline const auto& fire_calls = reference.calls<FireCalled, 3, 25>("fire");
//
// Each name is a plain array of records, filled before main() runs. A file
// that is missing, changed, cut short, or not of the shape the test states
// stops the program with a message and a non-zero exit status, so no test
// passes without its rows. docs/development/testing.md describes the format.
#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace oa::test {

/// A value of a case that may point at something: a buffer of the case and an
/// offset into it. Buffer -1 is a plain number, which the offset holds, -2 a
/// place the engine does not compare, and -3 a constant of the game.
struct Ref {
    int8_t buffer{};
    int64_t offset{};
};

/// One byte that the routine leaves different from before.
struct Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

/// One call the routine makes, with what it passes and what it gets back.
///
/// @tparam Called the enumeration of the routines the set's cases call
/// @tparam Arguments the most arguments any call of the set takes
template <class Called, std::size_t Arguments>
struct Call {
    Called called{};
    uint8_t argument_count{};
    Ref arguments[Arguments]{}; ///< zero past argument_count
    Ref result{};
};

/// The number of rows of an array that a reference names, as a constant. A
/// reference to rows read at start-up is itself no constant, so std::size()
/// of it cannot stand in a static_assert.
///
/// @tparam Rows decltype of the array's name
template <class Rows>
inline constexpr std::size_t row_count = std::extent_v<std::remove_reference_t<Rows>>;

/// What is wrong with a file of reference cases.
class ReferenceCasesError : public std::runtime_error {
  public:

    using std::runtime_error::runtime_error;
};

/// The parts of the reader the templates below are made of.
namespace reference {

struct Section;

/// One cell of a row, which turns into the type of the field it fills. A
/// text that is no value of that type throws ReferenceCasesError.
struct Cell {
    const Section& section;
    std::size_t row{};
    std::size_t column{};

    /// Reads a whole number, decimal or hexadecimal, that `Number` can hold; a
    /// bool is 0 or 1.
    ///
    /// @return the number
    template <class Number>
        requires std::is_integral_v<Number>
    operator Number() const {
        if constexpr (std::is_same_v<Number, bool>)
            return whole(1) != 0;
        else if constexpr (std::is_signed_v<Number>)
            return static_cast<Number>(signed_whole(std::numeric_limits<Number>::max()));
        else
            return static_cast<Number>(whole(std::numeric_limits<Number>::max()));
    }

    /// Reads a reference: `buffer:offset`, or a plain number for buffer -1.
    ///
    /// @return the reference
    operator Ref() const;

    /// Reads a text.
    ///
    /// @return the text, kept until the program ends
    operator const char*() const;

    /// Reads a number that is not negative.
    ///
    /// @param most the largest number allowed
    /// @return the number
    [[nodiscard]] uint64_t whole(uint64_t most) const;

    /// Reads a number of either sign.
    ///
    /// @param most the largest number allowed; the smallest is -most - 1
    /// @return the number
    [[nodiscard]] int64_t signed_whole(int64_t most) const;
};

/// Stands for a cell where only the types matter.
struct AnyCell {
    /// Turns into every type a cell can fill.
    template <class Field>
        requires(
            std::is_integral_v<Field> || std::is_same_v<Field, Ref> ||
            std::is_same_v<Field, const char*>
        )
    operator Field() const;
};

/// Says whether a record can be written as a list of so many cells.
///
/// @return true when the record has at least that many values
template <class Record, std::size_t... Column>
consteval bool takes(std::index_sequence<Column...>) {
    return requires { Record{(static_cast<void>(Column), AnyCell{})...}; };
}

/// Counts the values of a record, each element of an array as one.
///
/// @tparam Least a number of cells the record takes
/// @tparam Most a number of cells it does not take; a value is at least a byte
/// @return the number of columns that fill the record
template <class Record, std::size_t Least = 0, std::size_t Most = sizeof(Record) + 1>
consteval std::size_t column_count() {
    constexpr std::size_t middle = Least + (Most - Least) / 2;
    if constexpr (Most - Least == 1)
        return Least;
    else if constexpr (takes<Record>(std::make_index_sequence<middle>{}))
        return column_count<Record, middle, Most>();
    else
        return column_count<Record, Least, middle>();
}

/// Finds a section of a file, which is read and checked the first time.
///
/// @param file the file's path in the engine's tree, or an absolute path
/// @param name the section's name
/// @param kind what its rows are: "cases", "changes" or "calls"
/// @param rows how many rows the test states
/// @param columns how many columns the test's record fills; for calls, the
///        most arguments one takes
/// @return the section, kept until the program ends
/// @throws ReferenceCasesError when the file or the section is not as stated
const Section& find_section(
    const char* file, const char* name, const char* kind, std::size_t rows, std::size_t columns
);

/// Prints what is wrong and ends the program with exit status 1.
///
/// @param problem what is wrong
[[noreturn]] void stop(const ReferenceCasesError& problem);

#if defined(__clang__)
#pragma clang diagnostic push
// The cells run through the elements of a record's arrays without braces.
#pragma clang diagnostic ignored "-Wmissing-braces"
#endif

/// Fills a record from the cells of a row, in the order of its fields.
///
/// @param section the section the row is in
/// @param row the row's index
/// @return the record
template <class Record, std::size_t... Column>
Record read_record(const Section& section, std::size_t row, std::index_sequence<Column...>) {
    return Record{Cell{section, row, Column}...};
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

/// The rows of one array.
template <class Record, std::size_t Rows>
struct Block {
    Record rows[Rows];
};

} // namespace reference

/// A file of reference cases, by its path in the engine's tree. The file is
/// read when the first of its sections is asked for.
class ReferenceCases {
  public:

    /// Names the file.
    ///
    /// @param file its path from the top of the engine's tree, or an absolute
    ///        path
    explicit constexpr ReferenceCases(const char* file) : file_(file) {}

    /// Reads the cases of a set, or stops the program.
    ///
    /// @tparam Case the set's own record of one case
    /// @tparam Rows how many cases the set has
    /// @param set the set's name
    /// @return the cases, kept until the program ends
    template <class Case, std::size_t Rows>
    [[nodiscard]] const Case (&cases(const char* set) const)[Rows] {
        return or_stop([&]() -> auto& { return read_cases<Case, Rows>(set); });
    }

    /// Reads the changed bytes of a set, or stops the program.
    ///
    /// @tparam Rows how many changes the set's cases make together
    /// @param set the set's name
    /// @return the changes, kept until the program ends
    template <std::size_t Rows>
    [[nodiscard]] const Change (&changes(const char* set) const)[Rows] {
        return or_stop([&]() -> auto& { return read_changes<Rows>(set); });
    }

    /// Reads the calls of a set, or stops the program.
    ///
    /// @tparam Called the enumeration of the routines called
    /// @tparam Arguments the most arguments a call takes
    /// @tparam Rows how many calls the set's cases make together
    /// @param set the set's name
    /// @return the calls, kept until the program ends
    template <class Called, std::size_t Arguments, std::size_t Rows>
    [[nodiscard]] const Call<Called, Arguments> (&calls(const char* set) const)[Rows] {
        return or_stop([&]() -> auto& { return read_calls<Called, Arguments, Rows>(set); });
    }

    /// Reads the cases of a set as cases() does.
    ///
    /// @param set the set's name
    /// @return the cases, kept until the program ends
    /// @throws ReferenceCasesError when the rows are not as stated
    template <class Case, std::size_t Rows>
    [[nodiscard]] const Case (&read_cases(const char* set) const)[Rows] {
        return read_records<Case, Rows>(set, "cases");
    }

    /// Reads the changed bytes of a set as changes() does.
    ///
    /// @param set the set's name
    /// @return the changes, kept until the program ends
    /// @throws ReferenceCasesError when the rows are not as stated
    template <std::size_t Rows>
    [[nodiscard]] const Change (&read_changes(const char* set) const)[Rows] {
        return read_records<Change, Rows>(set, "changes");
    }

    /// Reads the calls of a set as calls() does.
    ///
    /// @param set the set's name
    /// @return the calls, kept until the program ends
    /// @throws ReferenceCasesError when the rows are not as stated
    template <class Called, std::size_t Arguments, std::size_t Rows>
    [[nodiscard]] const Call<Called, Arguments> (&read_calls(const char* set) const)[Rows] {
        using Number = std::underlying_type_t<Called>;
        const auto& section = reference::find_section(file_, set, "calls", Rows, Arguments);
        auto& filled = *new reference::Block<Call<Called, Arguments>, Rows>;
        for (std::size_t row = 0; row < Rows; ++row) {
            auto& made = filled.rows[row];
            made.called =
                static_cast<Called>(static_cast<Number>(reference::Cell{section, row, 0}));
            made.argument_count = reference::Cell{section, row, 1};
            made.result = reference::Cell{section, row, 2};
            for (std::size_t i = 0; i < made.argument_count; ++i)
                made.arguments[i] = reference::Cell{section, row, 3 + i};
        }
        return filled.rows;
    }

  private:

    template <class Record, std::size_t Rows>
    [[nodiscard]] const Record (&read_records(const char* set, const char* kind) const)[Rows] {
        constexpr std::size_t record_columns = reference::column_count<Record>();
        const auto& section = reference::find_section(file_, set, kind, Rows, record_columns);
        auto& filled = *new reference::Block<Record, Rows>;
        for (std::size_t row = 0; row < Rows; ++row)
            filled.rows[row] = reference::read_record<Record>(
                section, row, std::make_index_sequence<record_columns>{}
            );
        return filled.rows;
    }

    template <class Read>
    static decltype(auto) or_stop(const Read& read) {
        try {
            return read();
        } catch (const ReferenceCasesError& problem) {
            reference::stop(problem);
        }
    }

    const char* file_;
};

} // namespace oa::test
