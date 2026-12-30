// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "chat_text.hpp"

#include "oa/boneyards/shown_text.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace oa::boneyards::kingdoms_ui_screens_by_war {
namespace {

constexpr std::string_view kWhisperSaid = ": <Eg95>";
constexpr std::string_view kWhisperShown = "<Whispered>";

} // namespace

ChatLine spoken_line(std::string_view name, std::string_view text, bool privileged) {
    ChatLine line{std::string(name) + ": " + std::string(text)};
    if (const auto at = line.text.find(kWhisperSaid); at != std::string::npos) {
        line.text.replace(at, kWhisperSaid.size(), ": " + worded(kWhisperShown));
        line.style = LineStyle::whisper;
    } else if (const auto mark = line.text.find(kIntelMark); mark != std::string::npos) {
        line.text.erase(mark, kIntelMark.size());
        line.style = LineStyle::intel;
    }
    if (privileged)
        line.style = LineStyle::privileged;
    return line;
}

std::vector<std::string> server_rows(std::string_view name) {
    constexpr std::size_t most = 22;
    std::vector<std::string> rows;
    while (!name.empty()) {
        std::size_t end = name.size();
        if (end > most) {
            end = name.substr(0, most).find_last_of(" \\/.");
            if (end == std::string_view::npos || end == 0)
                end = most - 1;
        }
        rows.emplace_back(rows.empty() ? "" : kHangingSpaces).append(name.substr(0, end));
        name.remove_prefix(end);
        name.remove_prefix(std::min(name.find_first_not_of(' '), name.size()));
    }
    return rows;
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_war
