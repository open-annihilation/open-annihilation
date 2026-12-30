// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What an extension finds in its shell init, which runs before every Total
// Annihilation init: the launch it writes there through network play's API is
// the one the game reads. It links the game's own list of extensions, and
// needs no game data and no window.
#include "oa/app/extension_list.hpp"
#include "oa/app/netgame/extension_api.hpp"
#include "oa/app/shell/extension_list.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace {

namespace api = oa::app::netgame::extension_api;

constexpr int32_t kConnectionType = 3;

/// The shell init of an extension that comes after network play.
void init_shell(oa::app::ShellExtension*) {
    api::launch_block().connection_type = kConnectionType;
}

} // namespace

int main() {
    const auto registered = oa::app::registered_shell_extensions();
    // Network play is first, so its shell init has run when any other does.
    OA_CHECK(!registered.empty());
    OA_CHECK(!registered.empty() && std::string_view(registered.front().name) == "oa-app-netgame");
    std::vector<oa::app::RegisteredExtension<oa::app::ShellExtension>> rows(
        registered.begin(), registered.end()
    );
    rows.push_back({"later", init_shell});
    (void)oa::app::start_shell_extensions(rows);
    OA_CHECK(api::connection_type() == kConnectionType);

    // Total Annihilation's own inits keep what the shell init wrote.
    const oa::app::ExtensionList<oa::app::Extension> totala(oa::app::registered_extensions(), true);
    OA_CHECK(totala.running());
    OA_CHECK(api::connection_type() == kConnectionType);
    OA_CHECK(api::launch_block().connection_type == kConnectionType);
    return oa::test::check_exit_status();
}
