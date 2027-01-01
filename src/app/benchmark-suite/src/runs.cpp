// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A run's numbers read back from what the game printed or wrote, and a
// scene's medians over its runs.
#include "oa/app/benchmark_suite.hpp"

#include "oa/formats/json.hpp"

#include <algorithm>
#include <cmath>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::benchmark_suite {
namespace {

/// Nanoseconds in a millisecond.
constexpr double kNanosecondsPerMillisecond = 1e6;

/// Returns a line's words, split at blanks.
std::vector<std::string_view> words_of(std::string_view line) {
    std::vector<std::string_view> words;
    std::size_t at = 0;
    while (at < line.size()) {
        const auto start = line.find_first_not_of(' ', at);
        if (start == std::string_view::npos)
            break;
        const auto end = line.find(' ', start);
        words.push_back(line.substr(start, end == std::string_view::npos ? end : end - start));
        at = end == std::string_view::npos ? line.size() : end;
    }
    return words;
}

/// Reads a number of a word, in the classic locale.
std::optional<double> number_of(std::string_view word) {
    // A rate's word may close a parenthesis: "(30.0/s)".
    while (!word.empty() && (word.front() == '(' || word.back() == ')'))
        word = word.front() == '(' ? word.substr(1) : word.substr(0, word.size() - 1);
    std::istringstream stream{std::string(word)};
    stream.imbue(std::locale::classic());
    double value{};
    if (!(stream >> value) || !(stream >> std::ws).eof() || !std::isfinite(value))
        return std::nullopt;
    return value;
}

/// Returns the number after a word of a line's words, if there is one.
std::optional<double> after(const std::vector<std::string_view>& words, std::string_view word) {
    for (std::size_t index = 0; index + 1 < words.size(); ++index)
        if (words[index] == word)
            return number_of(words[index + 1]);
    return std::nullopt;
}

/// Returns the sum of the two sides' numbers after a word, written A+B.
std::optional<double>
both_sides(const std::vector<std::string_view>& words, std::string_view word) {
    for (std::size_t index = 0; index + 1 < words.size(); ++index) {
        if (words[index] != word)
            continue;
        const auto plus = words[index + 1].find('+');
        if (plus == std::string_view::npos)
            return std::nullopt;
        const auto first = number_of(words[index + 1].substr(0, plus));
        const auto second = number_of(words[index + 1].substr(plus + 1));
        return first && second ? std::optional<double>(*first + *second) : std::nullopt;
    }
    return std::nullopt;
}

/// Returns a stage timer's name as a metric's: `stage.` and the name, each
/// run of characters other than letters, digits and _ written as one _.
std::string stage_metric(std::string_view name) {
    std::string out = "stage.";
    for (const char letter : name) {
        const bool kept = (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
                          (letter >= '0' && letter <= '9') || letter == '_';
        if (kept)
            out += letter;
        else if (!out.ends_with('_') && !out.ends_with('.'))
            out += '_';
    }
    while (out.ends_with('_'))
        out.pop_back();
    return out;
}

/// Adds a metric to a list.
void add(std::vector<Metric>& metrics, std::string name, std::optional<double> value) {
    if (value)
        metrics.push_back({std::move(name), *value});
}

/// Reads a number member of a JSON object.
std::optional<double> json_number(const oa::formats::json::Json* object, std::string_view name) {
    if (object == nullptr)
        return std::nullopt;
    const auto* member = object->find(name);
    if (member == nullptr || member->number_text() == nullptr)
        return std::nullopt;
    return number_of(*member->number_text());
}

} // namespace

void read_bench_output(std::string_view text, Run& played) {
    played.measured = false;
    played.metrics.clear();
    played.segments.clear();
    played.device.clear();
    bool result = false;
    bool done = false;
    std::string failed;
    std::optional<double> away;
    std::optional<double> fallback;
    std::optional<double> path_frames;
    // The frames each whole second of the span drew (its SEC lines).
    std::optional<double> fewest_frames;
    std::optional<double> most_frames;
    std::size_t at = 0;
    while (at < text.size()) {
        const auto end = text.find('\n', at);
        std::string_view line = text.substr(at, end == std::string_view::npos ? end : end - at);
        at = end == std::string_view::npos ? text.size() : end + 1;
        while (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        // The bench's lines may follow a log's time.
        const auto start = line.find("bench: ");
        if (start == std::string_view::npos)
            continue;
        line.remove_prefix(start + 7);
        const auto words = words_of(line);
        if (words.empty())
            continue;
        const auto& tag = words[0];
        if (tag == "FAILED") {
            failed = std::string(line.substr(std::min<std::size_t>(line.size(), 7)));
        } else if (tag == "DONE") {
            done = true;
        } else if (tag == "RESULT") {
            result = true;
            add(played.metrics, "fps", after(words, "fps"));
            add(played.metrics, "low1_fps", after(words, "low1_fps"));
            add(played.metrics, "frames", after(words, "frames"));
            add(played.metrics, "seconds", after(words, "seconds"));
            add(played.metrics, "ticks", after(words, "ticks"));
            if (const auto ticks = after(words, "ticks")) {
                const auto seconds = after(words, "seconds");
                if (seconds && *seconds > 0)
                    played.metrics.push_back({"ticks_per_second", *ticks / *seconds});
            }
        } else if (tag == "SEC") {
            if (const auto frames = after(words, "frames")) {
                fewest_frames = std::min(fewest_frames.value_or(*frames), *frames);
                most_frames = std::max(most_frames.value_or(*frames), *frames);
            }
        } else if (tag == "AWAY") {
            away = after(words, "frames");
        } else if (tag == "PATH") {
            path_frames = after(words, "frames");
            fallback = after(words, "fallback");
            add(played.metrics, "turned_frames", after(words, "turned"));
        } else if (tag == "COMBAT") {
            // What the two armies did to each other through the span, each
            // word's number a side: "shots 120+98".
            for (const std::string_view field : {"shots", "damage", "deaths"})
                add(played.metrics, "battle_" + std::string(field), both_sides(words, field));
        } else if (tag == "COPIED") {
            add(played.metrics, "upload_mb", after(words, "upload_mb"));
            add(played.metrics, "readback_mb", after(words, "readback_mb"));
        } else if (tag == "MEASURE" && words.size() >= 2) {
            const std::string name = std::string(words[1]);
            if (name == "tick(per") {
                add(played.metrics, "tick_ms", after(words, "avg"));
                continue;
            }
            const std::string base = name == "sim(per" ? "sim" : name;
            if (base != "frame" && base != "work" && base != "sim" && base != "draw" &&
                base != "present")
                continue;
            for (const std::string_view field : {"avg", "p50", "p95", "p99", "low1", "max"})
                add(played.metrics,
                    base + "_" + std::string(field == "avg" ? "mean" : field) + "_ms",
                    after(words, field));
        } else if (tag == "STAGE" && words.size() >= 3) {
            const auto name_end = line.find_last_of(' ');
            const auto name = line.substr(6, name_end - 6);
            std::string_view trimmed = name;
            while (!trimmed.empty() && trimmed.front() == ' ')
                trimmed.remove_prefix(1);
            while (!trimmed.empty() && trimmed.back() == ' ')
                trimmed.remove_suffix(1);
            add(played.metrics, stage_metric(trimmed), number_of(words.back()));
        } else if (tag == "COUNTS") {
            add(played.metrics, "units", after(words, "units"));
            add(played.metrics, "units_drawn", after(words, "drawn"));
            add(played.metrics, "vertices", after(words, "vertices"));
            add(played.metrics, "card_models", after(words, "card_models"));
        } else if (tag == "SEGMENT" && words.size() >= 2) {
            Segment segment;
            segment.from_tick = static_cast<uint32_t>(after(words, "ticks").value_or(0));
            segment.to_tick = static_cast<uint32_t>(after(words, "to").value_or(0));
            add(segment.metrics, "frames", after(words, "frames"));
            add(segment.metrics, "fps", after(words, "fps"));
            add(segment.metrics, "low1_fps", after(words, "low1_fps"));
            add(segment.metrics, "frame_p50_ms", after(words, "p50"));
            add(segment.metrics, "frame_p99_ms", after(words, "p99"));
            played.segments.push_back(std::move(segment));
        } else if (tag == "DEVICE") {
            // Numbers by their words, then driver=..., the adapters last:
            // an adapter's name holds blanks.
            for (const std::string_view field :
                 {"output",
                  "pixels",
                  "refresh",
                  "density",
                  "vsync",
                  "max_fps",
                  "vram_mb",
                  "turned_vram_mb",
                  "unified"})
                for (std::size_t index = 0; index + 1 < words.size(); ++index)
                    if (words[index] == field)
                        played.device.emplace_back(
                            std::string(field), std::string(words[index + 1])
                        );
            for (const std::string_view field :
                 {"driver=", "turned_driver=", "adapter=", "turned_adapter="}) {
                const auto found = line.find(" " + std::string(field));
                if (found == std::string_view::npos)
                    continue;
                const auto value_start = found + 1 + field.size();
                std::size_t value_end = line.size();
                for (const std::string_view next :
                     {" driver=", " turned_driver=", " adapter=", " turned_adapter="}) {
                    const auto later = line.find(next, value_start);
                    if (later != std::string_view::npos)
                        value_end = std::min(value_end, later);
                }
                played.device.emplace_back(
                    std::string(field.substr(0, field.size() - 1)),
                    std::string(line.substr(value_start, value_end - value_start))
                );
            }
        }
    }
    // The slowest and the fastest whole second, beside the span's mean.
    if (fewest_frames && most_frames) {
        played.metrics.push_back({"fps_min", *fewest_frames});
        played.metrics.push_back({"fps_max", *most_frames});
    }
    if (!failed.empty()) {
        played.reason = "the bench stopped: " + failed;
        return;
    }
    if (!result || !done) {
        played.reason = "the game ended before the bench finished";
        return;
    }
    if (away && *away > 0) {
        played.reason = "the window was away for " + std::to_string(static_cast<int64_t>(*away)) +
                        " frames, so the run did not measure what a player sees";
        return;
    }
    if (!path_frames || !fallback) {
        played.reason = "the bench did not say which path drew its frames";
        return;
    }
    if (*fallback > 0) {
        played.reason = "the renderer asked for did not draw " +
                        std::to_string(static_cast<int64_t>(*fallback)) + " of the " +
                        std::to_string(static_cast<int64_t>(*path_frames)) +
                        " frames: the game fell back";
        return;
    }
    played.measured = true;
    played.reason.clear();
}

void read_battle_report(std::string_view text, Run& played) {
    namespace json = oa::formats::json;
    played.measured = false;
    played.metrics.clear();
    json::JsonError error;
    const auto report = json::parse_json(text, error);
    if (!report || report->type() != json::JsonType::object) {
        played.reason = "the battle report is not JSON";
        return;
    }
    const auto* completed = report->find("completed");
    if (completed == nullptr || completed->boolean() != true) {
        const auto* message = report->find("error");
        played.reason = "the battle report did not complete";
        if (message != nullptr && message->string() != nullptr && !message->string()->empty())
            played.reason += ": " + *message->string();
        return;
    }
    const auto* ticks = report->find("tick_ns");
    const auto ms = [&](const json::Json* timing, std::string_view field) {
        const auto value = json_number(timing, field);
        return value ? std::optional<double>(*value / kNanosecondsPerMillisecond) : std::nullopt;
    };
    add(played.metrics, "tick_p50_ms", ms(ticks, "p50"));
    add(played.metrics, "tick_p95_ms", ms(ticks, "p95"));
    add(played.metrics, "tick_p99_ms", ms(ticks, "p99"));
    add(played.metrics, "tick_mean_ms", ms(ticks, "mean"));
    add(played.metrics, "tick_max_ms", ms(ticks, "max"));
    add(played.metrics, "over_budget_ticks", json_number(ticks, "over_budget"));
    add(played.metrics, "ticks", json_number(report.operator->(), "successful_ticks"));
    if (const auto mean = json_number(ticks, "mean"); mean && *mean > 0)
        played.metrics.push_back({"ticks_per_second", 1e9 / *mean});
    add(played.metrics, "units", json_number(report.operator->(), "initial_units"));
    add(played.metrics, "final_units", json_number(report.operator->(), "final_units"));
    if (const auto* phases = report->find("simulation_phase_ns"))
        for (std::size_t index = 0; index < phases->names().size(); ++index)
            add(played.metrics,
                "phase." + phases->names()[index] + "_ms",
                ms(&phases->values()[index], "mean"));
    if (played.metrics.empty() || json_number(ticks, "p50") == std::nullopt) {
        played.reason = "the battle report holds no tick times";
        return;
    }
    played.measured = true;
    played.reason.clear();
}

void summarise(SceneResult& scene) {
    scene.summary.clear();
    std::vector<std::string> order;
    std::map<std::string, std::vector<double>> values;
    std::size_t measured = 0;
    for (const Run& each : scene.runs) {
        if (!each.measured)
            continue;
        ++measured;
        for (const Metric& metric : each.metrics) {
            auto& list = values[metric.name];
            if (list.empty())
                order.push_back(metric.name);
            list.push_back(metric.value);
        }
        for (const Segment& segment : each.segments)
            for (const Metric& metric : segment.metrics) {
                const std::string name = "segment." + std::to_string(segment.from_tick) + "-" +
                                         std::to_string(segment.to_tick) + "." + metric.name;
                auto& list = values[name];
                if (list.empty())
                    order.push_back(name);
                list.push_back(metric.value);
            }
    }
    scene.measured = measured != 0;
    if (!scene.measured) {
        scene.reason.clear();
        for (const Run& each : scene.runs)
            if (!each.reason.empty()) {
                scene.reason = each.reason;
                break;
            }
        if (scene.reason.empty())
            scene.reason = "no run measured it";
        return;
    }
    scene.reason.clear();
    for (const auto& name : order) {
        auto list = values[name];
        std::sort(list.begin(), list.end());
        const std::size_t count = list.size();
        const double median =
            count % 2 == 1 ? list[count / 2] : (list[count / 2 - 1] + list[count / 2]) / 2;
        scene.summary.push_back({name, median, list.front(), list.back()});
    }
}

} // namespace oa::app::benchmark_suite
