// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/recorder_commands.hpp"

#include "oa/base/text/line_break.hpp"

#include <cstring>
#include <string_view>

namespace oa::netgame {

namespace {

/// The most of a line that is read: four of the recorder's 65-byte records.
constexpr std::size_t most_line_bytes = 260;

struct CommandName {
    std::string_view word;
    RecorderCommand command{};
    uint8_t integrity_op{};
};

constexpr CommandName command_names[] = {
    {"report", RecorderCommand::report, 0},
    {"players", RecorderCommand::players, 0},
    {"reportmod", RecorderCommand::report_mod, 0},
    {"date", RecorderCommand::date, 0},
    {"status", RecorderCommand::status, 0},
    {"syncon", RecorderCommand::speed_lock, 0},
    {"syncoff", RecorderCommand::speed_unlock, 0},
    {"autopause", RecorderCommand::autopause, 0},
    {"voteready", RecorderCommand::vote_ready, 0},
    {"ready", RecorderCommand::ready, 0},
    {"cmdwarp", RecorderCommand::commander_warp, 0},
    {"votego", RecorderCommand::vote_go, 0},
    {"forcego", RecorderCommand::force_go, 0},
    {"units", RecorderCommand::units, 0},
    {"fakewatch", RecorderCommand::fake_watch, 0},
    {"give", RecorderCommand::give, 0},
    {"stopgive", RecorderCommand::stop_give, 0},
    {"take", RecorderCommand::take, 0},
    {"takecmd", RecorderCommand::take_commander, 0},
    {"base", RecorderCommand::base_file, 0},
    {"dobase", RecorderCommand::do_base, 0},
    {"baseoff", RecorderCommand::base_off, 0},
    {"record", RecorderCommand::record, 0},
    {"sharemappos", RecorderCommand::share_camera, 0},
    {"sharelos", RecorderCommand::share_sight, 0},
    {"f1off", RecorderCommand::f1_off, 0},
    {"forcecd", RecorderCommand::force_cd, 0},
    {"randmap", RecorderCommand::random_map, 0},
    {"randmapex", RecorderCommand::random_map_ex, 0},
    // The integrity reports ask every machine for the line naming one of its parts.
    {"tdreport", RecorderCommand::integrity_report, 3},
    {"gp3report", RecorderCommand::integrity_report, 4},
    {"tpreport", RecorderCommand::integrity_report, 5},
    {"exereport", RecorderCommand::integrity_report, 6},
    {"crcreport", RecorderCommand::integrity_report, 7},
};

bool same_nocase(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        auto x = a[i];
        auto y = b[i];
        if (x >= 'A' && x <= 'Z')
            x = static_cast<char>(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z')
            y = static_cast<char>(y - 'A' + 'a');
        if (x != y)
            return false;
    }
    return true;
}

/// Takes the next word off the front of a view.
///
/// @param[in,out] text the rest of the line
/// @return the word, without the spaces around it
std::string_view next_word(std::string_view& text) noexcept {
    while (!text.empty() && text.front() == ' ')
        text.remove_prefix(1);
    std::size_t end = 0;
    while (end < text.size() && text[end] != ' ')
        ++end;
    const auto word = text.substr(0, end);
    text.remove_prefix(end);
    return word;
}

/// Reads a decimal number; 0 for anything else.
int32_t number_of(std::string_view word) noexcept {
    int32_t value = 0;
    bool negative = false;
    std::size_t at = 0;
    if (!word.empty() && word[0] == '-') {
        negative = true;
        at = 1;
    }
    for (; at < word.size(); ++at) {
        if (word[at] < '0' || word[at] > '9')
            return 0;
        if (value < 100000)
            value = value * 10 + (word[at] - '0');
    }
    return negative ? -value : value;
}

} // namespace

RecorderCommandLine parse_recorder_command(const char* line) noexcept {
    RecorderCommandLine out{};
    if (line == nullptr)
        return out;
    std::string_view text{line, ::strnlen(line, most_line_bytes)};
    // A chat line names its sender first: "<Name> .cmd args".
    if (!text.empty() && text.front() == '<') {
        const auto close = text.find("> ");
        if (close == std::string_view::npos)
            return out;
        text.remove_prefix(close + 2);
    }
    while (!text.empty() && text.front() == ' ')
        text.remove_prefix(1);
    if (text.size() < 2 || text.front() != '.')
        return out;
    text.remove_prefix(1);
    const auto word = next_word(text);
    for (const auto& name : command_names) {
        if (!same_nocase(word, name.word))
            continue;
        out.command = name.command;
        out.integrity_op = name.integrity_op;
        break;
    }
    if (out.command == RecorderCommand::none)
        return out;
    auto rest = text;
    const auto first = next_word(rest);
    // The argument keeps what fits, less a UTF-8 character the cut would
    // split.
    std::memcpy(
        out.argument,
        first.data(),
        oa::base::text::whole_character_bytes(first, sizeof out.argument - 1)
    );
    out.first = number_of(first);
    out.second = number_of(next_word(rest));
    const auto all = text.size() < sizeof out.arguments ? text.size() : sizeof out.arguments - 1;
    std::memcpy(out.arguments, text.data(), all);
    return out;
}

bool recorder_arguments_name(
    const RecorderCommandLine& line, const char* name, std::size_t length
) noexcept {
    if (name == nullptr || length == 0)
        return false;
    const std::string_view wanted{name, ::strnlen(name, length)};
    std::string_view words{line.arguments, ::strnlen(line.arguments, sizeof line.arguments)};
    for (auto word = next_word(words); !word.empty(); word = next_word(words))
        if (same_nocase(word, wanted))
            return true;
    return false;
}

std::string_view recorder_arguments_as_name(const RecorderCommandLine& line) noexcept {
    std::string_view text{line.arguments, ::strnlen(line.arguments, sizeof line.arguments)};
    const auto trim = [&text] {
        while (!text.empty() && text.front() == ' ')
            text.remove_prefix(1);
        while (!text.empty() && text.back() == ' ')
            text.remove_suffix(1);
    };
    trim();
    if (text.size() >= 2 && text.front() == '"' && text.back() == '"') {
        text = text.substr(1, text.size() - 2);
        trim();
    }
    return text;
}

RecorderNameMatch
recorder_name_match(std::string_view typed, const char* name, std::size_t length) noexcept {
    if (name == nullptr || typed.empty())
        return RecorderNameMatch::none;
    const std::string_view whole{name, ::strnlen(name, length)};
    if (typed.size() > whole.size() || !same_nocase(typed, whole.substr(0, typed.size())))
        return RecorderNameMatch::none;
    return typed.size() == whole.size() ? RecorderNameMatch::whole : RecorderNameMatch::start;
}

bool recorder_command_host_only(RecorderCommand command) noexcept {
    switch (command) {
    case RecorderCommand::speed_lock:
    case RecorderCommand::speed_unlock:
    case RecorderCommand::autopause:
    case RecorderCommand::commander_warp:
    case RecorderCommand::base_file:
    case RecorderCommand::base_off:
    case RecorderCommand::f1_off:
    case RecorderCommand::random_map:
    case RecorderCommand::random_map_ex:
        return true;
    default:
        return false;
    }
}

bool recorder_session_command(RecorderCommand command) noexcept {
    switch (command) {
    case RecorderCommand::autopause:
    case RecorderCommand::vote_ready:
    case RecorderCommand::ready:
    case RecorderCommand::force_go:
    case RecorderCommand::vote_go:
    case RecorderCommand::fake_watch:
    case RecorderCommand::force_cd:
    case RecorderCommand::f1_off:
    case RecorderCommand::random_map:
    case RecorderCommand::random_map_ex:
        return true;
    default:
        return false;
    }
}

bool recorder_speed_command(RecorderCommand command) noexcept {
    return command == RecorderCommand::speed_lock || command == RecorderCommand::speed_unlock;
}

} // namespace oa::netgame
