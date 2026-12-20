// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "chat_text.hpp"

#include <cstddef>
#include <utility>

namespace oa::boneyards::kingdoms_ui_screens_by_war {
namespace {

constexpr std::string_view kWhisperSaid = ": <Eg95>";
constexpr std::string_view kWhisperShown = ": <Whispered>";
constexpr std::string_view kIntelMark = "<Eg91>";

} // namespace

ChatLine spoken_line(std::string_view name, std::string_view text, bool privileged) {
    ChatLine line{std::string(name) + ": " + std::string(text)};
    if (const auto at = line.text.find(kWhisperSaid); at != std::string::npos) {
        line.text.replace(at, kWhisperSaid.size(), kWhisperShown);
        line.style = LineStyle::whisper;
    } else if (const auto mark = line.text.find(kIntelMark); mark != std::string::npos) {
        line.text.erase(mark, kIntelMark.size());
        line.style = LineStyle::intel;
    }
    if (privileged)
        line.style = LineStyle::privileged;
    return line;
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_war
