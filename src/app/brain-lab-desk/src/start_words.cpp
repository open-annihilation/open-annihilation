// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/brain_lab_desk/start_words.hpp"

#include "oa/app/brain_lab_desk.hpp"
#include "oa/platform/files.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <vector>

namespace oa::app::brain_lab_start {

std::optional<BrainLabSetup> read_setup_file(const std::string& name, std::string& error) {
    const std::filesystem::path file = oa::platform::path_from_utf8(name);
    std::error_code size_error;
    const auto size = std::filesystem::file_size(file, size_error);
    if (size_error) {
        error = brain_lab_word(cannot_read, {{"file", name}});
        return std::nullopt;
    }
    if (size > brain_lab_setup_most_bytes) {
        error = brain_lab_word(
            setup_too_long,
            {{"file", name}, {"size", std::to_string(brain_lab_setup_most_bytes >> 10)}}
        );
        return std::nullopt;
    }
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        error = brain_lab_word(cannot_read, {{"file", name}});
        return std::nullopt;
    }
    const std::vector<uint8_t> bytes(
        (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()
    );
    std::optional<BrainLabSetup> setup =
        read_brain_lab_setup(bytes, oa::platform::path_to_utf8(file.parent_path()), error);
    if (!setup)
        error = brain_lab_word(setup_mistake, {{"file", name}, {"reason", error}});
    return setup;
}

} // namespace oa::app::brain_lab_start
