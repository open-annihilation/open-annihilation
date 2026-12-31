// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/brain_match/brain_notice.hpp"

#include "oa/data/languages/interface_text.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace oa::app {
namespace {

std::string_view cut_to_character(std::string_view text, std::size_t limit) {
    if (text.size() <= limit)
        return text;
    std::size_t end = limit;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0U) == 0x80U)
        --end;
    return text.substr(0, end);
}

} // namespace

std::string
fill_notice_token(std::string_view text, std::string_view token, std::string_view value) {
    std::string out;
    out.reserve(text.size() + value.size());
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t at = text.find(token, start);
        if (at == std::string_view::npos) {
            out.append(text.substr(start));
            break;
        }
        out.append(text.substr(start, at - start));
        out.append(value);
        start = at + token.size();
    }
    return out;
}

std::string brain_notice(std::string_view words, std::string_view brain, std::string_view reason) {
    const std::string_view pattern = oa::data::languages::interface_text(words);
    const std::string_view cut = cut_to_character(reason, 160);
    return fill_notice_token(fill_notice_token(pattern, "{brain}", brain), "{reason}", cut);
}

std::string brain_debt_notice(
    std::string_view brain,
    uint64_t time_micros,
    uint64_t instructions,
    uint32_t cut,
    uint32_t skipped
) {
    // Tenths, rounded to the nearest, written as whole.tenth.
    const auto tenths = [](uint64_t value, uint64_t per_unit) {
        const uint64_t rounded = (value + per_unit / 20) / (per_unit / 10);
        return std::to_string(rounded / 10) + "." + std::to_string(rounded % 10);
    };
    const std::string_view pattern = oa::data::languages::interface_text(brain_debt_words);
    std::string text = fill_notice_token(pattern, "{brain}", brain);
    text = fill_notice_token(text, "{seconds}", tenths(time_micros, 1'000'000));
    text = fill_notice_token(text, "{millions}", tenths(instructions, 1'000'000));
    text = fill_notice_token(text, "{cut}", std::to_string(cut));
    return fill_notice_token(text, "{skipped}", std::to_string(skipped));
}

} // namespace oa::app
