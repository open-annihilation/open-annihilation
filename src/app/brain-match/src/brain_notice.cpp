// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/brain_match/brain_notice.hpp"

#include "oa/data/languages/interface_text.hpp"

#include <cstddef>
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

} // namespace oa::app
