// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// An option a player sets in a picker, and the values a number offers. A
// number is read with the manifest's number grammar and kept in its
// canonical text, never as a floating-point value.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::picker_screen {

/// One option a mutator or a brain offers, as the host read it.
///
/// A choice lists `values` and their `captions` in the same order. A toggle
/// lists its two values, off first, and may list a caption for each. A
/// number's range and step are numbers as the manifest writes them, read
/// with the manifest's number grammar. `fallback` is the default, in the
/// same form as a value.
struct OptionSpec {
    /// What kind of value the option holds.
    enum class Type : uint8_t {
        toggle, ///< one of two values, off first
        choice, ///< one of `values`
        number, ///< a decimal in range, on `step`
    };

    std::string id{};                    ///< the option's id
    Type type{Type::toggle};             ///< toggle, choice or number
    std::string label{};                 ///< the words the row shows
    std::vector<std::string> values{};   ///< a choice's values, or a toggle's two
    std::vector<std::string> captions{}; ///< the caption of each value, in order
    std::string least{};                 ///< a number's minimum, as written
    std::string most{};                  ///< a number's maximum, as written
    std::string step{};                  ///< a number's step, as written
    std::string fallback{};              ///< the default value, as written
};

/// Returns the values a number option offers, lowest first, in canonical text.
///
/// The minimum, then each step up to the maximum: at most
/// `formats::oamut::most_number_steps` + 1 values. A value the number
/// grammar cannot write exactly (more significant digits than it holds) is
/// not offered. Empty for a toggle or a choice, and for a number whose
/// minimum, maximum or step cannot be read, whose step is not above zero,
/// whose minimum is above its maximum, or whose range holds more steps than
/// a manifest may.
///
/// @param spec the option
/// @return the values, such as 0, 0.5, 1 … 10
[[nodiscard]] std::vector<std::string> number_values(const OptionSpec& spec);

/// The text an option keeps for `value`, when the option allows it.
///
/// A choice or a toggle keeps one of its values, compared byte for byte. A
/// number keeps the canonical text of one of its stops.
///
/// This is the mutator picker's rule: any spelling of a stop is taken. The
/// brain picker has its own, which takes a number's canonical text alone.
///
/// @param spec the option
/// @param value the value as given
/// @return the text to keep, or nothing when the value is refused
[[nodiscard]] std::optional<std::string> kept_value(const OptionSpec& spec, std::string_view value);

/// The default an option starts from: a number in its canonical text.
///
/// This is the mutator picker's rule: the default as written, even when the
/// option does not offer it. The brain picker has its own, which then takes
/// the first value the option offers.
///
/// @param spec the option
/// @return the default
[[nodiscard]] std::string default_value(const OptionSpec& spec);

} // namespace oa::ui::picker_screen
