// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/picker_screen/option.hpp"

#include "oa/formats/oamod.hpp"
#include "oa/formats/oamut/manifest.hpp"

#include <cstddef>
#include <limits>

namespace oa::ui::picker_screen {
namespace {

namespace oamod = formats::oamod;
namespace oamut = formats::oamut;

/// The largest significand a sum or a product may reach.
constexpr uint64_t most_significand = std::numeric_limits<uint64_t>::max();

/// Reads a number in the manifest's grammar: no plus sign, no leading zeros.
///
/// @param text the number's text
/// @return the number, or nothing when the text is not one
std::optional<oamod::Number> read_number(std::string_view text) {
    oamod::Number number{};
    if (oamod::parse_number(text, number) != oamod::NumberStatus::ok)
        return std::nullopt;
    return number;
}

/// Makes a number, moving the significand's trailing zeros into the exponent.
///
/// @param negative below zero
/// @param significand the digits' value
/// @param exponent the power of ten the significand is scaled by
/// @return the number; zero is never negative
oamod::Number trimmed(bool negative, uint64_t significand, int64_t exponent) {
    oamod::Number number{};
    if (significand == 0)
        return number;
    while (significand % 10 == 0) {
        significand /= 10;
        ++exponent;
    }
    number.negative = negative;
    number.significand = significand;
    number.exponent = static_cast<int32_t>(exponent);
    return number;
}

/// Returns a number with its sign turned over.
///
/// @param number the number
/// @return its negation; zero stays zero
oamod::Number negated(oamod::Number number) {
    if (number.significand != 0)
        number.negative = !number.negative;
    return number;
}

/// Multiplies a number by a count, exactly.
///
/// @param number the number
/// @param count the count
/// @return the product, or nothing when its significand would not fit
std::optional<oamod::Number> times(const oamod::Number& number, uint64_t count) {
    if (count == 0 || number.significand == 0)
        return oamod::Number{};
    if (number.significand > most_significand / count)
        return std::nullopt;
    return trimmed(number.negative, number.significand * count, number.exponent);
}

/// Adds two numbers, exactly.
///
/// The sum is worked out at the lower exponent. When its significand would
/// not fit, the sum has more significant digits than the number grammar
/// holds (its last digit is the lower number's, which is not zero), so no
/// number the grammar reads can equal it.
///
/// @param left one number
/// @param right the other
/// @return the sum, or nothing when its significand would not fit
std::optional<oamod::Number> sum(const oamod::Number& left, const oamod::Number& right) {
    if (left.significand == 0)
        return trimmed(right.negative, right.significand, right.exponent);
    if (right.significand == 0)
        return trimmed(left.negative, left.significand, left.exponent);
    const bool left_high = left.exponent >= right.exponent;
    const oamod::Number& high = left_high ? left : right;
    const oamod::Number& low = left_high ? right : left;
    uint64_t scaled = high.significand;
    for (int64_t shift = int64_t{high.exponent} - int64_t{low.exponent}; shift > 0; --shift) {
        if (scaled > most_significand / 10)
            return std::nullopt;
        scaled *= 10;
    }
    if (high.negative == low.negative) {
        if (scaled > most_significand - low.significand)
            return std::nullopt;
        return trimmed(high.negative, scaled + low.significand, low.exponent);
    }
    if (scaled >= low.significand)
        return trimmed(high.negative, scaled - low.significand, low.exponent);
    return trimmed(low.negative, low.significand - scaled, low.exponent);
}

/// The numbers a number option offers, lowest first.
///
/// Each is the minimum plus a whole number of steps, up to the maximum, and
/// is kept only when the number grammar writes it and reads it back as the
/// same number. None when the option is not a number, when its minimum,
/// maximum or step does not read, when the step is not above zero, when the
/// minimum is above the maximum, or when the range holds more than
/// `most_number_steps` steps.
///
/// @param spec the option
/// @return the numbers
std::vector<oamod::Number> stops_of(const OptionSpec& spec) {
    std::vector<oamod::Number> stops;
    if (spec.type != OptionSpec::Type::number)
        return stops;
    const std::optional<oamod::Number> least = read_number(spec.least);
    const std::optional<oamod::Number> most = read_number(spec.most);
    const std::optional<oamod::Number> step = read_number(spec.step);
    if (!least || !most || !step)
        return stops;
    if (oamod::compare_numbers(*step, oamod::Number{}) <= 0 ||
        oamod::compare_numbers(*least, *most) > 0)
        return stops;
    const std::optional<oamod::Number> span = sum(*most, negated(*least));
    if (!span)
        return stops;
    std::vector<oamod::Number> offsets;
    for (std::size_t count = 0;; ++count) {
        const std::optional<oamod::Number> offset = times(*step, count);
        if (!offset || oamod::compare_numbers(*offset, *span) > 0)
            break;
        if (count > oamut::most_number_steps)
            return stops;
        offsets.push_back(*offset);
    }
    stops.reserve(offsets.size());
    for (const oamod::Number& offset : offsets) {
        const std::optional<oamod::Number> value = sum(*least, offset);
        if (!value)
            continue;
        oamod::Number written{};
        if (oamod::parse_number(oamod::canonical_number_text(*value), written) !=
                oamod::NumberStatus::ok ||
            oamod::compare_numbers(written, *value) != 0)
            continue;
        stops.push_back(written);
    }
    return stops;
}

} // namespace

std::vector<std::string> number_values(const OptionSpec& spec) {
    std::vector<std::string> values;
    const std::vector<oamod::Number> stops = stops_of(spec);
    values.reserve(stops.size());
    for (const oamod::Number& stop : stops)
        values.push_back(oamod::canonical_number_text(stop));
    return values;
}

std::optional<std::string> kept_value(const OptionSpec& spec, std::string_view value) {
    if (spec.type == OptionSpec::Type::number) {
        const std::optional<oamod::Number> number = read_number(value);
        if (!number)
            return std::nullopt;
        for (const oamod::Number& stop : stops_of(spec)) {
            if (oamod::compare_numbers(stop, *number) == 0)
                return oamod::canonical_number_text(stop);
        }
        return std::nullopt;
    }
    for (const std::string& allowed : spec.values)
        if (allowed == value)
            return allowed;
    return std::nullopt;
}

std::string default_value(const OptionSpec& spec) {
    if (spec.type == OptionSpec::Type::number) {
        if (const std::optional<oamod::Number> number = read_number(spec.fallback))
            return oamod::canonical_number_text(*number);
    }
    return spec.fallback;
}

} // namespace oa::ui::picker_screen
