// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Result schema 1: the suite's one result file, written and read.
#include "oa/app/benchmark_suite.hpp"

#include "oa/formats/json.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app::benchmark_suite {
namespace {

namespace json = oa::formats::json;

/// The kind a result file names itself.
constexpr std::string_view kResultKind = "open-annihilation-benchmark-suite";
/// Room for a number's text.
constexpr std::size_t kNumberBytes = 64;
/// The largest whole number written as one.
constexpr double kLargestWhole = 1e15;

/// Writes a number: a whole number as one, any other to six places, the
/// zeros after its last digit left off.
void number(json::JsonWriter& out, double value) {
    if (!std::isfinite(value)) {
        out.null();
        return;
    }
    if (value == std::floor(value) && std::abs(value) < kLargestWhole) {
        out.integer(static_cast<int64_t>(value));
        return;
    }
    char text[kNumberBytes];
    std::snprintf(text, sizeof text, "%.6f", value);
    std::string written = text;
    while (written.ends_with('0'))
        written.pop_back();
    if (written.ends_with('.'))
        written.pop_back();
    out.raw(written);
}

/// Writes named texts as an object.
void texts(json::JsonWriter& out, const std::vector<std::pair<std::string, std::string>>& pairs) {
    out.begin_object();
    for (const auto& [name, value] : pairs) {
        out.key(name);
        out.string(value);
    }
    out.end_object();
}

/// Writes metrics as an object of numbers.
void metrics(json::JsonWriter& out, const std::vector<Metric>& list) {
    out.begin_object();
    for (const Metric& metric : list) {
        out.key(metric.name);
        number(out, metric.value);
    }
    out.end_object();
}

/// Writes an optional number, or null.
void optional_number(json::JsonWriter& out, const std::optional<double>& value) {
    if (value)
        number(out, *value);
    else
        out.null();
}

/// Writes a pre-flight.
void preflight(json::JsonWriter& out, const Quiet& quiet) {
    out.begin_object();
    out.key("checked");
    out.boolean(quiet.checked);
    out.key("quiet");
    out.boolean(quiet.quiet);
    out.key("waited_seconds");
    number(out, quiet.waited_seconds);
    out.key("load");
    optional_number(out, quiet.load);
    out.key("load_limit");
    number(out, quiet.load_limit);
    out.key("busy_percent");
    optional_number(out, quiet.busy_percent);
    out.key("busy");
    out.begin_array();
    for (const auto& [name, percent] : quiet.busy) {
        out.begin_object();
        out.key("name");
        out.string(name);
        out.key("percent");
        number(out, percent);
        out.end_object();
    }
    out.end_array();
    out.key("power");
    out.string(quiet.power);
    out.key("battery_percent");
    if (quiet.battery_percent)
        out.integer(*quiet.battery_percent);
    else
        out.null();
    out.key("thermal");
    out.string(quiet.thermal);
    out.key("thermal_detail");
    out.string(quiet.thermal_detail);
    out.key("low_power");
    if (quiet.low_power)
        out.boolean(*quiet.low_power);
    else
        out.null();
    out.end_object();
}

/// Reads a number of a JSON value.
std::optional<double> number_of(const json::Json* value) {
    if (value == nullptr || value->number_text() == nullptr)
        return std::nullopt;
    std::istringstream stream(*value->number_text());
    stream.imbue(std::locale::classic());
    double parsed{};
    if (!(stream >> parsed))
        return std::nullopt;
    return parsed;
}

/// Reads a result file, member by member, refusing the first that is
/// missing or of the wrong kind.
class Reader {
  public:

    explicit Reader(std::string& error) : error_(error) {}

    /// Returns an object's member of a kind, or null after naming it in the error.
    const json::Json* member(const json::Json& object, std::string_view name, json::JsonType type) {
        const auto* found = object.find(name);
        if (found == nullptr || found->type() != type) {
            if (error_.empty())
                error_ =
                    "the result's " + std::string(name) + " is missing or not " + type_name(type);
            return nullptr;
        }
        return found;
    }

    /// Returns a text member, or empty after naming it in the error.
    std::string text(const json::Json& object, std::string_view name) {
        const auto* found = member(object, name, json::JsonType::string);
        return found != nullptr ? *found->string() : std::string{};
    }

    /// Returns a number member, or 0 after naming it in the error.
    double number(const json::Json& object, std::string_view name) {
        const auto* found = member(object, name, json::JsonType::number);
        return number_of(found).value_or(0);
    }

    /// Returns a number member, or nothing when it is null.
    std::optional<double> optional_number(const json::Json& object, std::string_view name) {
        const auto* found = object.find(name);
        if (found == nullptr) {
            if (error_.empty())
                error_ = "the result's " + std::string(name) + " is missing";
            return std::nullopt;
        }
        if (found->type() == json::JsonType::null)
            return std::nullopt;
        return number_of(member(object, name, json::JsonType::number));
    }

    /// Returns a boolean member, or false after naming it in the error.
    bool boolean(const json::Json& object, std::string_view name) {
        const auto* found = member(object, name, json::JsonType::boolean);
        return found != nullptr && found->boolean().value_or(false);
    }

    /// Returns an object of texts as pairs.
    std::vector<std::pair<std::string, std::string>>
    texts(const json::Json& object, std::string_view name) {
        std::vector<std::pair<std::string, std::string>> pairs;
        const auto* found = member(object, name, json::JsonType::object);
        if (found == nullptr)
            return pairs;
        for (std::size_t index = 0; index < found->names().size(); ++index) {
            const auto* value = found->values()[index].string();
            if (value == nullptr) {
                if (error_.empty())
                    error_ =
                        "the result's " + std::string(name) + " holds a value that is not text";
                return pairs;
            }
            pairs.emplace_back(found->names()[index], *value);
        }
        return pairs;
    }

    /// Returns an object of numbers as metrics.
    std::vector<Metric> metrics(const json::Json& object, std::string_view name) {
        std::vector<Metric> list;
        const auto* found = member(object, name, json::JsonType::object);
        if (found == nullptr)
            return list;
        for (std::size_t index = 0; index < found->names().size(); ++index) {
            const auto value = number_of(&found->values()[index]);
            if (!value) {
                if (error_.empty())
                    error_ =
                        "the result's " + std::string(name) + " holds a value that is not a number";
                return list;
            }
            list.push_back({found->names()[index], *value});
        }
        return list;
    }

  private:

    /// Names a kind of JSON value.
    static std::string type_name(json::JsonType type) {
        switch (type) {
        case json::JsonType::null:
            return "null";
        case json::JsonType::boolean:
            return "true or false";
        case json::JsonType::number:
            return "a number";
        case json::JsonType::string:
            return "text";
        case json::JsonType::array:
            return "a list";
        case json::JsonType::object:
            return "an object";
        }
        return "a value";
    }

    std::string& error_;
};

} // namespace

std::string result_json(const Result& result) {
    json::JsonWriter out;
    out.begin_object();
    out.key("schema");
    out.integer(result_schema);
    out.key("kind");
    out.string(kResultKind);
    out.key("suite");
    out.string(result.suite);
    out.key("game");
    out.string(game_name(result.game));
    out.key("offscreen");
    out.boolean(result.offscreen);
    out.key("check");
    out.boolean(result.check);
    out.key("runs");
    out.integer(result.runs);
    out.key("started");
    out.string(result.started);
    out.key("finished");
    out.string(result.finished);
    out.key("engine");
    out.begin_object();
    out.key("version");
    out.string(result.engine_version);
    out.key("build");
    out.string(result.engine_build);
    out.key("version_line");
    out.string(result.version_line);
    out.end_object();
    const Machine& machine = result.machine;
    out.key("machine");
    out.begin_object();
    out.key("platform");
    out.string(machine.platform);
    out.key("os");
    out.string(machine.os);
    out.key("architecture");
    out.string(machine.architecture);
    out.key("model");
    out.string(machine.model);
    out.key("cpu");
    out.string(machine.cpu);
    out.key("logical_cores");
    out.integer(machine.logical_cores);
    out.key("physical_cores");
    out.integer(machine.physical_cores);
    out.key("performance_cores");
    out.integer(machine.performance_cores);
    out.key("efficiency_cores");
    out.integer(machine.efficiency_cores);
    out.key("memory_bytes");
    out.integer(static_cast<int64_t>(machine.memory_bytes));
    out.end_object();
    out.key("graphics");
    texts(out, result.graphics);
    out.key("settings");
    texts(out, result.settings);
    out.key("scenes");
    out.begin_array();
    for (const SceneResult& scene : result.scenes) {
        out.begin_object();
        out.key("name");
        out.string(scene.scene.name);
        out.key("kind");
        out.string(kind_name(scene.scene.kind));
        out.key("renderer");
        out.string(scene.scene.kind == SceneKind::ticks ? "none" : scene.scene.renderer);
        out.key("units");
        out.integer(scene.scene.units);
        out.key("rules");
        out.string(rules_name(scene.scene.rules));
        out.key("measured");
        out.boolean(scene.measured);
        out.key("reason");
        out.string(scene.reason);
        out.key("pinned");
        texts(out, pinned_preferences(scene.scene));
        out.key("median");
        out.begin_object();
        for (const Summary& summary : scene.summary) {
            out.key(summary.name);
            number(out, summary.median);
        }
        out.end_object();
        out.key("spread");
        out.begin_object();
        for (const Summary& summary : scene.summary) {
            out.key(summary.name);
            out.begin_array();
            number(out, summary.least);
            number(out, summary.most);
            out.end_array();
        }
        out.end_object();
        out.key("runs");
        out.begin_array();
        for (const Run& each : scene.runs) {
            out.begin_object();
            out.key("measured");
            out.boolean(each.measured);
            out.key("reason");
            out.string(each.reason);
            out.key("seconds");
            number(out, each.seconds);
            out.key("preflight");
            preflight(out, each.quiet);
            out.key("metrics");
            metrics(out, each.metrics);
            out.key("segments");
            out.begin_array();
            for (const Segment& segment : each.segments) {
                out.begin_object();
                out.key("from_tick");
                out.integer(segment.from_tick);
                out.key("to_tick");
                out.integer(segment.to_tick);
                out.key("metrics");
                metrics(out, segment.metrics);
                out.end_object();
            }
            out.end_array();
            out.key("device");
            texts(out, each.device);
            out.end_object();
        }
        out.end_array();
        out.end_object();
    }
    out.end_array();
    out.end_object();
    return out.text() + "\n";
}

bool read_result(std::string_view text, Result& result, std::string& error) {
    json::JsonError parse_error;
    const auto document = json::parse_json(text, parse_error);
    if (!document || document->type() != json::JsonType::object) {
        error = "the result is not a JSON object";
        return false;
    }
    const auto* schema = document->find("schema");
    if (schema == nullptr || schema->integer() != result_schema) {
        error = "the result is not of schema " + std::to_string(result_schema);
        return false;
    }
    std::string problem;
    Reader reader(problem);
    Result out;
    if (reader.text(*document, "kind") != kResultKind && problem.empty())
        problem = "the result is not a Benchmark Suite's";
    out.suite = reader.text(*document, "suite");
    // A file from before Kingdoms had the suite names neither.
    if (const auto* game = document->find("game"); game != nullptr && game->string() != nullptr) {
        if (*game->string() == game_name(Game::kingdoms))
            out.game = Game::kingdoms;
        else if (*game->string() != game_name(Game::totala))
            problem = "the result names a game this build does not know: " + *game->string();
    }
    if (const auto* offscreen = document->find("offscreen"); offscreen != nullptr)
        out.offscreen = offscreen->boolean().value_or(false);
    out.check = reader.boolean(*document, "check");
    out.runs = static_cast<uint32_t>(reader.number(*document, "runs"));
    out.started = reader.text(*document, "started");
    out.finished = reader.text(*document, "finished");
    if (const auto* engine = reader.member(*document, "engine", json::JsonType::object)) {
        out.engine_version = reader.text(*engine, "version");
        out.engine_build = reader.text(*engine, "build");
        out.version_line = reader.text(*engine, "version_line");
    }
    if (const auto* machine = reader.member(*document, "machine", json::JsonType::object)) {
        Machine& m = out.machine;
        m.platform = reader.text(*machine, "platform");
        m.os = reader.text(*machine, "os");
        m.architecture = reader.text(*machine, "architecture");
        m.model = reader.text(*machine, "model");
        m.cpu = reader.text(*machine, "cpu");
        m.logical_cores = static_cast<uint32_t>(reader.number(*machine, "logical_cores"));
        m.physical_cores = static_cast<uint32_t>(reader.number(*machine, "physical_cores"));
        m.performance_cores = static_cast<uint32_t>(reader.number(*machine, "performance_cores"));
        m.efficiency_cores = static_cast<uint32_t>(reader.number(*machine, "efficiency_cores"));
        m.memory_bytes = static_cast<uint64_t>(reader.number(*machine, "memory_bytes"));
    }
    out.graphics = reader.texts(*document, "graphics");
    out.settings = reader.texts(*document, "settings");
    const auto known = known_scenes(out.game);
    if (const auto* scenes = reader.member(*document, "scenes", json::JsonType::array))
        for (const json::Json& item : scenes->elements()) {
            if (item.type() != json::JsonType::object) {
                problem = "the result's scenes hold a value that is not an object";
                break;
            }
            SceneResult scene;
            scene.scene.name = reader.text(item, "name");
            const auto found = std::find_if(known.begin(), known.end(), [&](const Scene& entry) {
                return entry.name == scene.scene.name;
            });
            if (found != known.end())
                scene.scene = *found;
            else if (problem.empty())
                problem = "the result names a scene this build does not know: " + scene.scene.name;
            scene.measured = reader.boolean(item, "measured");
            scene.reason = reader.text(item, "reason");
            const auto medians = reader.metrics(item, "median");
            const auto* spread = reader.member(item, "spread", json::JsonType::object);
            for (const Metric& median : medians) {
                Summary summary{median.name, median.value, median.value, median.value};
                const auto* range = spread != nullptr ? spread->find(median.name) : nullptr;
                if (range != nullptr && range->elements().size() == 2) {
                    summary.least = number_of(&range->elements()[0]).value_or(median.value);
                    summary.most = number_of(&range->elements()[1]).value_or(median.value);
                }
                scene.summary.push_back(summary);
            }
            if (const auto* runs = reader.member(item, "runs", json::JsonType::array))
                for (const json::Json& entry : runs->elements()) {
                    if (entry.type() != json::JsonType::object) {
                        problem = "the result's runs hold a value that is not an object";
                        break;
                    }
                    Run played;
                    played.measured = reader.boolean(entry, "measured");
                    played.reason = reader.text(entry, "reason");
                    played.seconds = reader.number(entry, "seconds");
                    if (const auto* quiet =
                            reader.member(entry, "preflight", json::JsonType::object)) {
                        played.quiet.checked = reader.boolean(*quiet, "checked");
                        played.quiet.quiet = reader.boolean(*quiet, "quiet");
                        played.quiet.waited_seconds = reader.number(*quiet, "waited_seconds");
                        played.quiet.load = reader.optional_number(*quiet, "load");
                        played.quiet.load_limit = reader.number(*quiet, "load_limit");
                        played.quiet.busy_percent = reader.optional_number(*quiet, "busy_percent");
                        if (const auto* busy = reader.member(*quiet, "busy", json::JsonType::array))
                            for (const json::Json& process : busy->elements())
                                if (process.type() == json::JsonType::object)
                                    played.quiet.busy.emplace_back(
                                        reader.text(process, "name"),
                                        reader.number(process, "percent")
                                    );
                        played.quiet.power = reader.text(*quiet, "power");
                        if (const auto battery = reader.optional_number(*quiet, "battery_percent"))
                            played.quiet.battery_percent = static_cast<int64_t>(*battery);
                        played.quiet.thermal = reader.text(*quiet, "thermal");
                        played.quiet.thermal_detail = reader.text(*quiet, "thermal_detail");
                        if (const auto* low = quiet->find("low_power");
                            low != nullptr && low->boolean())
                            played.quiet.low_power = *low->boolean();
                    }
                    played.metrics = reader.metrics(entry, "metrics");
                    if (const auto* segments =
                            reader.member(entry, "segments", json::JsonType::array))
                        for (const json::Json& part : segments->elements()) {
                            if (part.type() != json::JsonType::object)
                                continue;
                            Segment segment;
                            segment.from_tick =
                                static_cast<uint32_t>(reader.number(part, "from_tick"));
                            segment.to_tick = static_cast<uint32_t>(reader.number(part, "to_tick"));
                            segment.metrics = reader.metrics(part, "metrics");
                            played.segments.push_back(std::move(segment));
                        }
                    played.device = reader.texts(entry, "device");
                    scene.runs.push_back(std::move(played));
                }
            out.scenes.push_back(std::move(scene));
        }
    if (!problem.empty()) {
        error = problem;
        return false;
    }
    result = std::move(out);
    return true;
}

} // namespace oa::app::benchmark_suite
