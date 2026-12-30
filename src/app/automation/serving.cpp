// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The process's endpoint (serving.hpp).
#include "serving.hpp"

#include <string>

namespace oa::app::automation {

Serving& serving() {
    static Serving process;
    return process;
}

void open_serving(const std::filesystem::path& preferences_file) {
    Serving& process = serving();
    const EndpointOptions& asked = process.options;
    if (!asked.enabled || process.endpoint.listening())
        return;
    process.endpoint.open(
        asked.listen,
        asked.file ? *asked.file
                   : preferences_file.parent_path() / std::string(default_endpoint_file_name)
    );
}

bool serving_now() {
    return serving().endpoint.listening();
}

} // namespace oa::app::automation
