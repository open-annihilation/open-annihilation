// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Calls one game adds for its brains. The game names a library and lists its
// calls as plain functions. The host makes the Lua table, checks the
// arguments and hands back the results, so a game needs no Lua of its own.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

struct lua_State;

namespace oa::sim::brains {

/// The arguments and the results of one game call.
///
/// Arguments count from 1, as in Lua. A read that fails has already refused
/// the call: the caller returns, and the script gets an error that names the
/// call and the argument. Results reach the script in the order they are given.
class GameCallFrame {
  public:

    /// Binds a frame to the running call. The host makes every frame.
    ///
    /// @param lua the script's state
    /// @param given how many arguments the script passed
    GameCallFrame(lua_State* lua, int given) noexcept : state(lua), arguments(given) {}

    /// How many arguments the script passed.
    [[nodiscard]] int count() const noexcept { return arguments; }

    /// Whether an argument was left out, or is nil.
    ///
    /// @param index the argument, from 1
    [[nodiscard]] bool absent(int index) const noexcept;

    /// Reads a whole number.
    ///
    /// @param index the argument, from 1
    /// @param[out] value the number, unchanged on failure
    /// @return false when the call was refused
    [[nodiscard]] bool integer(int index, int64_t& value) noexcept;

    /// Reads a whole number and keeps its low 32 bits.
    ///
    /// @param index the argument, from 1
    /// @param[out] value the number, unchanged on failure
    /// @return false when the call was refused
    [[nodiscard]] bool word(int index, int32_t& value) noexcept;

    /// Reads a number.
    ///
    /// @param index the argument, from 1
    /// @param[out] value the number, unchanged on failure
    /// @return false when the call was refused
    [[nodiscard]] bool number(int index, double& value) noexcept;

    /// Reads a text. It lasts until the call returns.
    ///
    /// @param index the argument, from 1
    /// @param[out] value the text, unchanged on failure
    /// @return false when the call was refused
    [[nodiscard]] bool text(int index, std::string_view& value) noexcept;

    /// Reads a truth value. Nil and an argument left out are false.
    ///
    /// @param index the argument, from 1
    [[nodiscard]] bool flag(int index) const noexcept;

    /// Gives a whole number.
    void give(int64_t value) noexcept;
    /// Gives a number.
    void give_number(double value) noexcept;
    /// Gives a truth value.
    void give_flag(bool value) noexcept;
    /// Gives a text.
    void give_text(std::string_view value) noexcept;
    /// Gives nil.
    void give_nothing() noexcept;
    /// Gives an empty list. `add` appends to it until another result is given.
    ///
    /// @param room how many entries are expected
    void give_list(int32_t room) noexcept;
    /// Appends one whole number to the list given last.
    void add(int64_t value) noexcept;

    /// Refuses the call. The script gets an error with this text.
    ///
    /// @param reason a sentence that outlives the call
    /// @return false, so that a call can end with it
    bool refuse(const char* reason) noexcept;

    /// Refuses the call over one argument. The script gets an error that
    /// names the argument.
    ///
    /// @param index the argument, from 1
    /// @param reason the end of a sentence that starts with the argument
    /// @return false, so that a call can end with it
    bool refuse_argument(int index, const char* reason) noexcept;

    /// The reason of the refusal, or null.
    [[nodiscard]] const char* refusal() const noexcept { return reason_text; }

    /// The argument the refusal is about, or 0 when it is about the call.
    [[nodiscard]] int refused_argument() const noexcept { return reason_argument; }

    /// How many results have been given.
    [[nodiscard]] int results() const noexcept { return given_results; }

    /// Entries added to lists, which the host charges to the script.
    [[nodiscard]] uint32_t entries() const noexcept { return listed; }

  private:

    lua_State* state{};
    int arguments{};
    int given_results{};
    int64_t list_length{};
    uint32_t listed{};
    const char* reason_text{};
    int reason_argument{};
};

/// One call that a game adds.
struct GameCall {
    /// The table inside the library that holds the call. Null puts the call in
    /// the library itself. Calls of one group stand together in the list.
    const char* group{};
    /// The name a script calls.
    const char* name{};
    /// Passed to `run`, so that one function can answer for many names.
    int32_t code{};
    /// Answers the call. False means the frame holds a refusal.
    ///
    /// @param context the library's own
    /// @param code this entry's
    /// @param frame the arguments, and where the results go
    bool (*run)(void* context, int32_t code, GameCallFrame& frame){};
};

/// The calls one game adds, under one global name.
///
/// The host reads the name and the calls while the seat is open, so both
/// outlive the seat. A null name adds nothing.
struct GameLibrary {
    /// The global a script reads the library from, `kingdoms` for example.
    const char* name{};
    std::span<const GameCall> calls{};
    /// Passed to every call.
    void* context{};
    /// The fingerprint of the package that is this game's own computer player
    /// in Lua. A seat with exactly those files has Classic's calls. Empty
    /// leaves them to the Classic of Total Annihilation.
    std::string_view classic_fingerprint{};
};

} // namespace oa::sim::brains
