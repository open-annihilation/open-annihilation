// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A shell extension and two Total Annihilation extensions. While the list's
// active game is the shell, the Total Annihilation extensions are inactive
// and hold no state, and the combined table does not call them. Activating
// that game fills them. Shutting it down frees the one that registered a
// release function and stops calling both; the one that registered none
// keeps its context and is restored without another init.
#include "oa/app/extension_list.hpp"

#include "oa/test/check.hpp"

#include <cstdint>

namespace {

using namespace oa::app;

struct ShellState {
    int marker{1};
};

struct TaState {
    int marker{2};
};

int shell_takes = 0;
int ta_inits = 0;
int ta_takes = 0;
int ta_releases = 0;
int kept_inits = 0;
int kept_takes = 0;
TaState* kept_context = nullptr;

bool shell_take(void*, const char*, const OptionValues&, uint32_t&) {
    ++shell_takes;
    return false;
}

void ta_screens(void*, ScreenRegistry*) {
    ++ta_takes;
}

void kept_screens(void*, ScreenRegistry*) {
    ++kept_takes;
}

void init_shell(ShellExtension* table) {
    static ShellState state;
    table->context = &state;
    table->take_option = shell_take;
}

void init_ta(Extension* table) {
    ++ta_inits;
    table->context = new TaState;
    table->register_screens = ta_screens;
}

void release_ta(void* context) {
    ++ta_releases;
    delete static_cast<TaState*>(context);
}

void init_kept(Extension* table) {
    ++kept_inits;
    static TaState state;
    kept_context = &state;
    table->context = &state;
    table->register_screens = kept_screens;
}

const RegisteredExtension kExtensions[] = {
    {"shell-probe", nullptr, ExtensionGame::shell, init_shell, nullptr},
    {"ta-probe", init_ta, ExtensionGame::totala, nullptr, release_ta},
    {"ta-kept", init_kept, ExtensionGame::totala, nullptr, nullptr},
};

/// Calls the shell's take_option and, when a game table fills it, register_screens.
///
/// take_option stays on the shell table, so it runs whether or not Total
/// Annihilation is active. register_screens stays on the game table: it runs
/// only while that game is active.
///
/// @param list the list
void call_hooks(const ExtensionList& list) {
    const ShellExtension& shell = list.shell();
    OA_CHECK(shell.take_option != nullptr);
    OptionValues values{};
    uint32_t effects = 0;
    (void)shell.take_option(shell.context, "--probe", values, effects);
    const Extension& combined = list.combined();
    if (combined.register_screens != nullptr)
        combined.register_screens(combined.context, nullptr);
}

void run() {
    OA_CHECK(shell_extension_api_version == OA_SHELL_EXTENSION_API_VERSION);
    OA_CHECK(totala_extension_api_version == OA_TOTALA_EXTENSION_API_VERSION);
    OA_CHECK(OA_SHELL_EXTENSION_API_VERSION == 1);
    OA_CHECK(OA_TOTALA_EXTENSION_API_VERSION == 1);

    ExtensionList idle(kExtensions, ExtensionGame::shell);
    OA_CHECK(idle.active(ExtensionGame::shell));
    OA_CHECK(!idle.active(ExtensionGame::totala));
    OA_CHECK(idle.context_of("shell-probe") != nullptr);
    OA_CHECK(idle.context_of("ta-probe") == nullptr);
    OA_CHECK(idle.context_of("ta-kept") == nullptr);
    OA_CHECK(idle.context_of("missing") == nullptr);
    OA_CHECK(ta_inits == 0);
    OA_CHECK(kept_inits == 0);
    OA_CHECK(ta_releases == 0);
    call_hooks(idle);
    OA_CHECK(shell_takes == 1);
    OA_CHECK(ta_takes == 0);
    OA_CHECK(kept_takes == 0);

    idle.activate(ExtensionGame::totala);
    OA_CHECK(idle.active(ExtensionGame::totala));
    OA_CHECK(idle.context_of("ta-probe") != nullptr);
    OA_CHECK(idle.context_of("ta-kept") == kept_context);
    OA_CHECK(ta_inits == 1);
    OA_CHECK(kept_inits == 1);
    call_hooks(idle);
    OA_CHECK(shell_takes == 2);
    OA_CHECK(ta_takes == 1);
    OA_CHECK(kept_takes == 1);

    // Activating a game that is already active does not fill it again.
    idle.activate(ExtensionGame::totala);
    OA_CHECK(ta_inits == 1);
    OA_CHECK(kept_inits == 1);

    idle.deactivate(ExtensionGame::totala);
    OA_CHECK(idle.active(ExtensionGame::shell));
    OA_CHECK(!idle.active(ExtensionGame::totala));
    OA_CHECK(idle.context_of("shell-probe") != nullptr);
    OA_CHECK(idle.context_of("ta-probe") == nullptr);
    OA_CHECK(idle.context_of("ta-kept") == nullptr);
    OA_CHECK(ta_releases == 1);
    OA_CHECK(ta_inits == 1);
    OA_CHECK(kept_inits == 1);
    call_hooks(idle);
    OA_CHECK(shell_takes == 3);
    OA_CHECK(ta_takes == 1);
    OA_CHECK(kept_takes == 1);

    // The released extension is filled again. The one with no release
    // function is restored, with the same context, and its init is not called.
    idle.activate(ExtensionGame::totala);
    OA_CHECK(ta_inits == 2);
    OA_CHECK(kept_inits == 1);
    OA_CHECK(idle.context_of("ta-probe") != nullptr);
    OA_CHECK(idle.context_of("ta-kept") == kept_context);
    idle.deactivate(ExtensionGame::totala);
    OA_CHECK(ta_releases == 2);
    OA_CHECK(idle.context_of("ta-probe") == nullptr);

    // The shell stays active, and naming it changes nothing.
    idle.activate(ExtensionGame::shell);
    idle.deactivate(ExtensionGame::shell);
    OA_CHECK(idle.active(ExtensionGame::shell));
    OA_CHECK(shell_takes == 3);

    // The default active game is Total Annihilation, so its extensions are
    // filled as the list is built.
    const int inits_before = ta_inits;
    const int kept_before = kept_inits;
    ExtensionList usual(kExtensions);
    OA_CHECK(usual.active(ExtensionGame::shell));
    OA_CHECK(usual.active(ExtensionGame::totala));
    OA_CHECK(ta_inits == inits_before + 1);
    OA_CHECK(kept_inits == kept_before + 1);
    OA_CHECK(usual.context_of("ta-probe") != nullptr);
    OA_CHECK(usual.context_of("ta-kept") == kept_context);
    usual.deactivate(ExtensionGame::totala);
    OA_CHECK(!usual.active(ExtensionGame::totala));
    OA_CHECK(usual.context_of("ta-probe") == nullptr);
    OA_CHECK(ta_releases == 3);
}

} // namespace

int main() {
    run();
    return oa::test::check_exit_status();
}
