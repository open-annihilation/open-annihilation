// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Brain Lab setup, its file, when its match ends, and the lines a headless
// one prints.
#include "oa/app/brain_lab.hpp"

#include "oa/formats/oabrain/manifest.hpp"
#include "oa/formats/oascript/document.hpp"

#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <ios>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {
namespace {

namespace document = oa::formats::oascript;

[[nodiscard]] bool builtin_level(std::string_view level) noexcept {
    return level == "easy" || level == "medium" || level == "hard";
}

/// The place a node starts, as an error names it.
std::string place(const document::TextPosition& position) {
    return "line " + std::to_string(position.line) + ", column " + std::to_string(position.column) +
           ": ";
}

/// Reads a whole number from 0 to `most`. A number written with decimal
/// places is not whole, even when they are zeros.
bool whole_number(const document::Node& node, uint64_t most, uint64_t& value) {
    if (node.kind != document::NodeKind::number || node.number.places != 0 ||
        node.number.mantissa < 0)
        return false;
    const auto read = static_cast<uint64_t>(node.number.mantissa);
    if (read > most)
        return false;
    value = read;
    return true;
}

/// Tells whether a folder is absolute: it starts with `/` or `\`, or with
/// a drive letter and a colon.
bool absolute_folder(std::string_view folder) noexcept {
    if (folder.empty())
        return false;
    if (folder.front() == '/' || folder.front() == '\\')
        return true;
    return folder.size() >= 2 && folder[1] == ':' &&
           ((folder[0] >= 'A' && folder[0] <= 'Z') || (folder[0] >= 'a' && folder[0] <= 'z'));
}

/// Reads one option's value: a string as written, a number as its decimal
/// text, a boolean as `true` or `false`.
bool option_text(const document::Node& node, std::string& text) {
    switch (node.kind) {
    case document::NodeKind::string:
        text = node.text;
        return true;
    case document::NodeKind::number:
        text = document::decimal_text(node.number);
        return true;
    case document::NodeKind::boolean:
        text = node.boolean ? "true" : "false";
        return true;
    default:
        return false;
    }
}

/// Reads one seat's mapping into `seat`, or sets `error`.
bool read_seat(
    const document::Node& node, std::string_view folder, BrainLabSeat& seat, std::string& error
) {
    if (node.kind != document::NodeKind::mapping) {
        error = place(node.position) + "a seat is a mapping";
        return false;
    }
    const document::Node* brain = document::find_entry(node, "brain");
    if (brain == nullptr) {
        error = place(node.position) + "a seat names its brain";
        return false;
    }
    for (const document::Node& entry : node.children) {
        const std::string& key = entry.key;
        if (key == "brain") {
            if (entry.kind != document::NodeKind::string || entry.text.empty()) {
                error = place(entry.position) + "brain is builtin, a brain id or a folder";
                return false;
            }
            seat.brain = entry.text;
            if (brain_lab_seat_folder(seat.brain) && !folder.empty() &&
                !absolute_folder(seat.brain)) {
                std::string joined(folder);
                if (joined.back() != '/' && joined.back() != '\\')
                    joined.push_back('/');
                seat.brain = joined + seat.brain;
            }
        } else if (key == "level") {
            if (entry.kind != document::NodeKind::string) {
                error = place(entry.position) + "level is a level id";
                return false;
            }
            seat.level = entry.text;
        } else if (key == "side") {
            uint64_t side = 0;
            if (!whole_number(entry, static_cast<uint64_t>(INT32_MAX), side)) {
                error = place(entry.position) + "side is a whole number from 0";
                return false;
            }
            seat.side = static_cast<int32_t>(side);
        } else if (key == "team") {
            uint64_t team = 0;
            if (entry.kind == document::NodeKind::string && entry.text == "none") {
                seat.team = brain_lab_no_team;
            } else if (whole_number(entry, brain_lab_team_count, team) && team >= 1) {
                seat.team = static_cast<uint8_t>(team);
            } else {
                error = place(entry.position) + "team is none or a whole number from 1 to " +
                        std::to_string(brain_lab_team_count);
                return false;
            }
        } else if (key == "options") {
            if (entry.kind != document::NodeKind::mapping) {
                error = place(entry.position) + "options is a mapping of option ids to values";
                return false;
            }
            if (entry.children.size() > brain_lab_most_seat_options) {
                error = place(entry.position) + "a seat names at most " +
                        std::to_string(brain_lab_most_seat_options) + " options";
                return false;
            }
            for (const document::Node& option : entry.children) {
                std::string value;
                if (!option_text(option, value)) {
                    error = place(option.position) + "an option's value is a string, a number " +
                            "or true or false";
                    return false;
                }
                seat.options.emplace_back(option.key, std::move(value));
            }
        } else {
            error = place(entry.key_position) + "a seat has no key " + key;
            return false;
        }
    }
    return true;
}

[[nodiscard]] document::Node string_node(std::string key, std::string text) {
    document::Node node;
    node.kind = document::NodeKind::string;
    node.key = std::move(key);
    node.text = std::move(text);
    return node;
}

[[nodiscard]] document::Node number_node(std::string key, uint64_t value) {
    document::Node node;
    node.kind = document::NodeKind::number;
    node.key = std::move(key);
    node.number.mantissa = static_cast<int64_t>(value);
    return node;
}

/// The teams standing and fallen: bit t for team t, and a lone seat n as
/// bit brain_lab_team_count + 1 + n.
struct Standing {
    uint32_t standing{};
    uint32_t fallen{};
    uint16_t standing_seats{};
    uint16_t fallen_seats{};
};

[[nodiscard]] uint32_t team_bit(const BrainLabSeat& seat, std::size_t index) noexcept {
    if (seat.team >= 1 && seat.team <= brain_lab_team_count)
        return uint32_t{1} << seat.team;
    return uint32_t{1} << (brain_lab_team_count + 1 + index);
}

void append_json_string(std::string& out, std::string_view text) {
    static constexpr char hex[] = "0123456789abcdef";
    out.push_back('"');
    for (unsigned char byte : text) {
        if (byte == '\\' || byte == '"') {
            out.push_back('\\');
            out.push_back(static_cast<char>(byte));
        } else if (byte < 0x20) {
            out.append("\\u00");
            out.push_back(hex[byte >> 4]);
            out.push_back(hex[byte & 0x0f]);
        } else {
            out.push_back(static_cast<char>(byte));
        }
    }
    out.push_back('"');
}

} // namespace

bool brain_lab_seat_builtin(std::string_view brain) noexcept {
    return brain == brain_lab_builtin;
}

bool brain_lab_seat_folder(std::string_view brain) noexcept {
    if (brain.empty())
        return false;
    if (brain.front() == '.')
        return true;
    return brain.find('/') != std::string_view::npos || brain.find('\\') != std::string_view::npos;
}

BrainLabSetup brain_lab_first_setup(std::string_view map) {
    BrainLabSetup setup;
    setup.map = std::string(map);
    brain_lab_set_seat_count(setup, brain_lab_least_seats);
    return setup;
}

void brain_lab_set_seat_count(BrainLabSetup& setup, std::size_t count) {
    if (count < brain_lab_least_seats)
        count = brain_lab_least_seats;
    if (count > brain_lab_most_seats)
        count = brain_lab_most_seats;
    while (setup.seats.size() > count)
        setup.seats.pop_back();
    while (setup.seats.size() < count) {
        BrainLabSeat seat;
        seat.side = static_cast<int32_t>(setup.seats.size() % 2);
        setup.seats.push_back(std::move(seat));
    }
}

bool check_brain_lab_setup(const BrainLabSetup& setup, std::string& error) {
    if (setup.map.empty()) {
        error = "a Brain Lab match names its map";
        return false;
    }
    if (setup.seats.size() < brain_lab_least_seats || setup.seats.size() > brain_lab_most_seats) {
        error = "a Brain Lab match has " + std::to_string(brain_lab_least_seats) + " to " +
                std::to_string(brain_lab_most_seats) + " seats";
        return false;
    }
    uint32_t teams = 0;
    for (std::size_t index = 0; index < setup.seats.size(); ++index) {
        const BrainLabSeat& seat = setup.seats[index];
        const std::string named = "seat " + std::to_string(index + 1) + ": ";
        if (brain_lab_seat_builtin(seat.brain)) {
            if (!seat.level.empty() && !builtin_level(seat.level)) {
                error = named + "a built-in level is easy, medium or hard";
                return false;
            }
            if (!seat.options.empty()) {
                error = named + "the built-in player has no options";
                return false;
            }
        } else if (
            !brain_lab_seat_folder(seat.brain) && !oa::formats::oabrain::brain_id(seat.brain)
        ) {
            error = named + seat.brain + " is not builtin, a brain id or a folder";
            return false;
        }
        if (seat.side < 0) {
            error = named + "a side is a whole number from 0";
            return false;
        }
        if (seat.team > brain_lab_team_count) {
            error = named + "a team is none or 1 to " + std::to_string(brain_lab_team_count);
            return false;
        }
        teams |= team_bit(seat, index);
    }
    if ((teams & (teams - 1)) == 0) {
        error = "every seat is on one team, so nobody plays against anybody";
        return false;
    }
    error.clear();
    return true;
}

std::optional<BrainLabSetup>
read_brain_lab_setup(std::span<const uint8_t> text, std::string_view folder, std::string& error) {
    if (text.size() > brain_lab_setup_most_bytes) {
        error =
            "the setup is longer than " + std::to_string(brain_lab_setup_most_bytes >> 10) + " KiB";
        return std::nullopt;
    }
    document::Node root;
    document::ReadError read_error;
    if (!document::read_document(text, root, read_error)) {
        error = place(read_error.position) + document::read_status_message(read_error.status);
        return std::nullopt;
    }
    const document::Node* version = document::find_entry(root, "brain-lab");
    uint64_t version_number = 0;
    if (version == nullptr || !whole_number(*version, brain_lab_most_number, version_number) ||
        version_number != brain_lab_setup_version) {
        error = place(version != nullptr ? version->position : root.position) +
                "a setup starts with brain-lab: " + std::to_string(brain_lab_setup_version);
        return std::nullopt;
    }
    BrainLabSetup setup;
    bool has_seats = false;
    for (const document::Node& entry : root.children) {
        const std::string& key = entry.key;
        if (key == "brain-lab")
            continue;
        if (key == "map") {
            if (entry.kind != document::NodeKind::string || entry.text.empty()) {
                error = place(entry.position) + "map is the map's name";
                return std::nullopt;
            }
            setup.map = entry.text;
        } else if (key == "seats") {
            if (entry.kind != document::NodeKind::sequence) {
                error = place(entry.position) + "seats is a list of seats";
                return std::nullopt;
            }
            if (entry.children.size() > brain_lab_most_seats) {
                error = place(entry.position) + "a Brain Lab match has at most " +
                        std::to_string(brain_lab_most_seats) + " seats";
                return std::nullopt;
            }
            for (const document::Node& item : entry.children) {
                BrainLabSeat seat;
                if (!read_seat(item, folder, seat, error))
                    return std::nullopt;
                setup.seats.push_back(std::move(seat));
            }
            has_seats = true;
        } else if (key == "seed") {
            uint64_t seed = 0;
            if (!whole_number(entry, brain_lab_most_number, seed)) {
                error = place(entry.position) + "seed is a whole number from 0 to 4294967295";
                return std::nullopt;
            }
            setup.seed = static_cast<uint32_t>(seed);
        } else if (key == "time-limit") {
            uint64_t limit = 0;
            if (!whole_number(entry, brain_lab_most_number, limit)) {
                error = place(entry.position) +
                        "time-limit is a whole number of ticks from 0 to 4294967295";
                return std::nullopt;
            }
            setup.time_limit = static_cast<uint32_t>(limit);
        } else if (key == "end") {
            if (entry.kind == document::NodeKind::string && entry.text == "last-standing") {
                setup.end = BrainLabEndRule::last_standing;
            } else if (entry.kind == document::NodeKind::string && entry.text == "first-defeat") {
                setup.end = BrainLabEndRule::first_defeat;
            } else {
                error = place(entry.position) + "end is last-standing or first-defeat";
                return std::nullopt;
            }
        } else {
            error = place(entry.key_position) + "a setup has no key " + key;
            return std::nullopt;
        }
    }
    if (!has_seats) {
        error = place(root.position) + "a setup lists its seats";
        return std::nullopt;
    }
    if (!check_brain_lab_setup(setup, error))
        return std::nullopt;
    return setup;
}

std::string write_brain_lab_setup(const BrainLabSetup& setup) {
    document::Node root;
    root.kind = document::NodeKind::mapping;
    root.children.push_back(number_node("brain-lab", brain_lab_setup_version));
    root.children.push_back(string_node("map", setup.map));
    document::Node seats;
    seats.kind = document::NodeKind::sequence;
    seats.key = "seats";
    for (const BrainLabSeat& seat : setup.seats) {
        document::Node item;
        item.kind = document::NodeKind::mapping;
        item.children.push_back(string_node("brain", seat.brain));
        if (!seat.level.empty())
            item.children.push_back(string_node("level", seat.level));
        item.children.push_back(number_node("side", static_cast<uint64_t>(seat.side)));
        if (seat.team >= 1 && seat.team <= brain_lab_team_count)
            item.children.push_back(number_node("team", seat.team));
        if (!seat.options.empty()) {
            document::Node options;
            options.kind = document::NodeKind::mapping;
            options.key = "options";
            for (const auto& [id, value] : seat.options) {
                // A later value of the same id replaces an earlier one, as a
                // seat's choice reads them; a mapping holds each key once.
                bool replaced = false;
                for (document::Node& written : options.children) {
                    if (written.key == id) {
                        written.text = value;
                        replaced = true;
                    }
                }
                if (!replaced)
                    options.children.push_back(string_node(id, value));
            }
            item.children.push_back(std::move(options));
        }
        seats.children.push_back(std::move(item));
    }
    root.children.push_back(std::move(seats));
    if (setup.seed)
        root.children.push_back(number_node("seed", *setup.seed));
    if (setup.time_limit != 0)
        root.children.push_back(number_node("time-limit", setup.time_limit));
    if (setup.end == BrainLabEndRule::first_defeat)
        root.children.push_back(string_node("end", "first-defeat"));
    return document::write_document(root, document::DocumentForm::yaml);
}

int32_t brain_lab_alliance(uint8_t team) noexcept {
    if (team >= 1 && team <= brain_lab_team_count)
        return static_cast<int32_t>(team) - 1;
    return static_cast<int32_t>(brain_lab_team_count);
}

BrainLabResult brain_lab_end(
    std::span<const BrainLabSeat> seats,
    std::span<const uint32_t> live_units,
    uint32_t tick,
    uint32_t time_limit,
    BrainLabEndRule rule
) noexcept {
    Standing standing;
    const std::size_t count =
        seats.size() < brain_lab_most_seats ? seats.size() : brain_lab_most_seats;
    for (std::size_t index = 0; index < count; ++index) {
        const uint32_t team = team_bit(seats[index], index);
        const uint32_t units = index < live_units.size() ? live_units[index] : 0;
        if (units > 0) {
            standing.standing |= team;
            standing.standing_seats |= static_cast<uint16_t>(1U << index);
        } else {
            standing.fallen_seats |= static_cast<uint16_t>(1U << index);
        }
    }
    // A team falls when none of its seats has units.
    for (std::size_t index = 0; index < count; ++index) {
        const uint32_t team = team_bit(seats[index], index);
        if ((standing.standing & team) == 0)
            standing.fallen |= team;
    }
    BrainLabResult result;
    result.defeated = standing.fallen_seats;
    const bool one_standing =
        standing.standing != 0 && (standing.standing & (standing.standing - 1)) == 0;
    if (standing.standing == 0) {
        result.reason = BrainLabEnd::draw;
        return result;
    }
    if (one_standing) {
        result.reason = BrainLabEnd::last_standing;
        result.winners = standing.standing_seats;
        return result;
    }
    if (rule == BrainLabEndRule::first_defeat && standing.fallen != 0) {
        result.reason = BrainLabEnd::first_defeat;
        return result;
    }
    if (time_limit != 0 && tick >= time_limit) {
        result.reason = BrainLabEnd::time;
        return result;
    }
    result.reason = BrainLabEnd::going;
    return result;
}

std::string brain_lab_seat_list(uint16_t seats) {
    std::string text;
    for (std::size_t index = 0; index < brain_lab_most_seats; ++index) {
        if ((seats & (1U << index)) == 0)
            continue;
        if (!text.empty())
            text.push_back(',');
        text += std::to_string(index + 1);
    }
    return text.empty() ? std::string("none") : text;
}

std::string_view brain_lab_end_word(BrainLabEnd reason) noexcept {
    switch (reason) {
    case BrainLabEnd::last_standing:
        return "last-standing";
    case BrainLabEnd::first_defeat:
        return "first-defeat";
    case BrainLabEnd::draw:
        return "draw";
    case BrainLabEnd::game_rules:
        return "game-rules";
    case BrainLabEnd::going:
    case BrainLabEnd::time:
        break;
    }
    return "time";
}

std::string_view
brain_record_outcome(bool winner, uint32_t units, std::string_view reason) noexcept {
    if (winner)
        return "won";
    // Nobody left, or this seat is still in a match that named no winner.
    if (reason == "draw" || (units > 0 && reason != "last-standing"))
        return "draw";
    return "lost";
}

std::string brain_record_builtin_level(std::string_view level) {
    if (level.empty())
        return std::string(brain_lab_builtin_default_level);
    return std::string(level);
}

std::string brain_record_turn_line(uint32_t tick, int seat, uint64_t micros, uint64_t charge) {
    std::string line = "{\"kind\":\"turn\",\"tick\":";
    line += std::to_string(tick);
    line += ",\"seat\":";
    line += std::to_string(seat);
    line += ",\"micros\":";
    line += std::to_string(micros);
    line += ",\"charge\":";
    line += std::to_string(charge);
    line += "}\n";
    return line;
}

std::string brain_record_result_line(const BrainRecordSeat& seat, uint32_t tick) {
    std::string line = "{\"kind\":\"result\",\"seat\":";
    line += std::to_string(seat.seat);
    line += seat.winner ? ",\"winner\":true" : ",\"winner\":false";
    line += ",\"tick\":";
    line += std::to_string(tick);
    line += ",\"units\":";
    line += std::to_string(seat.units);
    line += ",\"team\":";
    line += std::to_string(seat.team);
    line += ",\"outcome\":\"";
    line.append(seat.outcome);
    line += "\",\"reason\":\"";
    line.append(seat.reason);
    line += "\"}\n";
    return line;
}

std::string brain_record_replay_result_line(
    int seat,
    std::string_view outcome,
    uint32_t tick,
    uint32_t units,
    std::optional<uint32_t> decided,
    std::optional<uint32_t> removed,
    std::span<const uint8_t> alliance
) {
    std::string line = "{\"kind\":\"result\",\"seat\":";
    line += std::to_string(seat);
    line += outcome == "won" ? ",\"winner\":true" : ",\"winner\":false";
    line += ",\"tick\":";
    line += std::to_string(tick);
    line += ",\"units\":";
    line += std::to_string(units);
    line += ",\"outcome\":";
    append_json_string(line, outcome);
    line += removed ? ",\"reason\":\"removed\"" : ",\"reason\":\"replay\"";
    if (decided) {
        line += ",\"decided\":";
        line += std::to_string(*decided);
    }
    if (removed) {
        line += ",\"removed\":";
        line += std::to_string(*removed);
    }
    if (decided) {
        line += ",\"alliance\":[";
        for (std::size_t index = 0; index < alliance.size(); ++index) {
            if (index != 0)
                line += ',';
            line += std::to_string(static_cast<unsigned>(alliance[index]));
        }
        line += ']';
    }
    line += "}\n";
    return line;
}

void write_brain_lab_heading(
    std::ostream& out, std::string_view map, std::size_t seats, uint32_t seed, uint64_t ticks
) {
    out << "brain lab: map " << map << " seats " << seats << " seed " << seed << " ticks " << ticks
        << '\n';
}

void write_brain_lab_seat(
    std::ostream& out,
    int seat,
    std::string_view id,
    std::string_view version,
    std::string_view level,
    int32_t side,
    uint8_t team
) {
    out << "brain lab: seat " << seat << ' ';
    if (id.empty())
        out << "built-in";
    else
        out << id << ' ' << version;
    out << " level " << level << " side " << side << " team ";
    if (team >= 1 && team <= brain_lab_team_count)
        out << static_cast<int>(team);
    else
        out << "none";
    out << '\n';
}

void write_brain_lab_end(std::ostream& out, uint32_t tick, const BrainLabResult& result) {
    out << "brain lab: end tick " << tick << " winner " << brain_lab_seat_list(result.winners)
        << " reason " << brain_lab_end_word(result.reason) << '\n';
}

void write_brain_lab_totals(
    std::ostream& out, int seat, const BrainLabTotals& totals, std::string_view status
) {
    out << "brain lab: seat " << seat << " units " << totals.units << " built " << totals.built
        << " lost " << totals.lost << " kills " << totals.kills << " metal " << totals.metal
        << " energy " << totals.energy << " metal-produced " << totals.metal_produced
        << " energy-produced " << totals.energy_produced << " instructions ";
    if (totals.has_instructions)
        out << totals.instructions;
    else
        out << '-';
    out << " status " << status << '\n';
}

void write_brain_lab_stopped(std::ostream& out, int seat, std::string_view reason) {
    out << "brain lab: seat " << seat << " stopped: " << reason << '\n';
}

void write_brain_lab_unseated(
    std::ostream& out, int seat, std::string_view id, std::string_view reason
) {
    out << "brain lab: seat " << seat << ' ' << id << " was not seated: " << reason << '\n';
}

void write_brain_lab_refused(std::ostream& out, std::string_view reason) {
    out << "brain lab: cannot start: " << reason << '\n';
}

void write_brain_lab_digest(std::ostream& out, uint64_t digest) {
    std::ostringstream text;
    text << std::hex << std::nouppercase << std::setw(16) << std::setfill('0') << digest;
    out << "brain lab: digest " << text.str() << '\n';
}

void write_brain_lab_reload(
    std::ostream& out,
    int seat,
    uint32_t tick,
    std::string_view id,
    std::string_view version,
    std::string_view saved,
    std::size_t bytes,
    std::string_view failure
) {
    out << "brain lab: reload seat " << seat << " at tick " << tick << ": " << id << ' ' << version
        << ", save " << saved << ' ' << bytes << " bytes";
    if (!failure.empty())
        out << ", not seated: " << failure;
    out << '\n';
}

void write_brain_lab_changed(std::ostream& out, std::span<const BrainLabReload> reloads) {
    if (reloads.empty())
        return;
    out << "brain lab: changed by a reload at tick " << reloads.front().tick << "; reloads";
    for (const BrainLabReload& reload : reloads)
        out << ' ' << static_cast<int>(reload.seat) + 1 << '@' << reload.tick;
    out << '\n';
}

} // namespace oa::app
