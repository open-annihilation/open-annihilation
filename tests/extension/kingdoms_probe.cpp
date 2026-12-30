// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms test extension, built only when OA_KINGDOMS_EXTENSION_PROBE is
// on. Its init appends one line to the file OA_KINGDOMS_EXTENSION_PROBE
// names, and writes nothing when that variable is unset, so a menu run that
// does not set it keeps an empty standard error. It takes no option, and it
// leaves the War Room to the online client, since one extension at most may
// have it.

#include "oa/kingdoms/app/extension.hpp"
#include "oa/platform/system.hpp"

#include <fstream>

namespace {

void note_init() {
    const auto path = oa::platform::environment_value("OA_KINGDOMS_EXTENSION_PROBE");
    if (!path || path->empty())
        return;
    std::ofstream file(*path, std::ios::binary | std::ios::app);
    file << "kingdoms extension: init\n";
}

bool honours_option(void*, const char*) {
    return false;
}

} // namespace

static_assert(oa::kingdoms::app::kingdoms_extension_api_version == 13);

void oa_kingdoms_extension_probe_init(oa::kingdoms::app::Extension* table) {
    table->honours_option = honours_option;
    note_init();
}
