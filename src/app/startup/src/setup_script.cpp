// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/setup_script.hpp"

#include "oa/app/game_files/game_directory.hpp"

#include <cstddef>
#include <fstream>
#include <ios>
#include <stdexcept>
#include <string>

namespace oa::app {

namespace fs = std::filesystem;

namespace {

/// Decodes a script's events, and refuses a list that cannot be read.
///
/// @param events the list; null for none
/// @return the events
std::vector<automation::InputEvent> scripted_events(const oa::formats::json::Json* events) {
    automation::InputError problem;
    const auto decoded = automation::decode_input_events(events, problem);
    if (!decoded)
        throw std::runtime_error(problem.message);
    return *decoded;
}

} // namespace

std::optional<oa::formats::json::Json> events_member(const fs::path& path, std::string_view name) {
    if (path.empty())
        return std::nullopt;
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return std::nullopt;
    constexpr std::size_t limit = 4 * 1024 * 1024;
    std::string bytes(limit, '\0');
    input.read(bytes.data(), limit);
    bytes.resize(static_cast<std::size_t>(input.gcount()));
    automation::JsonError error;
    const auto root = automation::parse_json(bytes, error);
    const oa::formats::json::Json* member = root ? root->find(name) : nullptr;
    if (member == nullptr)
        return std::nullopt;
    return *member;
}

std::vector<automation::InputEvent> choice_events(const fs::path& path) {
    const auto choice = events_member(path, "choose");
    return choice ? scripted_events(&*choice) : std::vector<automation::InputEvent>{};
}

SetupScript setup_script(const fs::path& path) {
    SetupScript script;
    const auto setup = events_member(path, "setup");
    if (!setup)
        return script;
    script.events = scripted_events(setup->find("events"));
    if (const oa::formats::json::Json* copying = setup->find("copying"))
        script.copying = scripted_events(copying);
    if (const oa::formats::json::Json* places = setup->find("locate"))
        for (const oa::formats::json::Json& place : places->elements())
            if (const std::string* folder = place.string())
                script.locate.push_back(path_from_utf8(*folder));
    if (const oa::formats::json::Json* snapshot = setup->find("snapshot"))
        if (const std::string* file = snapshot->string())
            script.snapshot = path_from_utf8(*file);
    return script;
}

} // namespace oa::app
