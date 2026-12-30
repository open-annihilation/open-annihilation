// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Two Total Annihilation extensions beside a shell extension. While Total
// Annihilation's list is stopped its extensions hold no state, and the
// combined table does not call them. Activating the list fills them. Stopping
// it frees the one that registered a release function and stops calling both;
// the one that registered none keeps its context and is restored without
// another init.
//
// Then three extensions fill every hook of the shell's table: one for both
// games, one for Total Annihilation and one for Kingdoms. The hooks of a
// session are called for the extensions of that session's game alone, and
// the others for all three.
#include "oa/app/extension_list.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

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

const RegisteredExtension<ShellExtension> kShellExtensions[] = {{"shell-probe", init_shell}};

const RegisteredExtension<Extension> kTotalaExtensions[] = {
    {"ta-probe", init_ta, release_ta},
    {"ta-kept", init_kept},
};

/// Calls the shell's take_option and, when the game table fills it, register_screens.
///
/// @param shell the shell's list, which runs whether or not Total Annihilation's does
/// @param totala Total Annihilation's list
void call_hooks(
    const ExtensionList<ShellExtension>& shell, const ExtensionList<Extension>& totala
) {
    OA_CHECK(shell.table().take_option != nullptr);
    OptionValues values{};
    uint32_t effects = 0;
    (void)shell.table().take_option(shell.table().context, "--probe", values, effects);
    if (totala.table().register_screens != nullptr)
        totala.table().register_screens(totala.table().context, nullptr);
}

void check_activation() {
    OA_CHECK(shell_extension_api_version == OA_SHELL_EXTENSION_API_VERSION);
    OA_CHECK(totala_extension_api_version == OA_TOTALA_EXTENSION_API_VERSION);
    OA_CHECK(OA_SHELL_EXTENSION_API_VERSION == 2);
    OA_CHECK(OA_TOTALA_EXTENSION_API_VERSION == 1);

    const ExtensionList<ShellExtension> shell(kShellExtensions, true);
    ExtensionList<Extension> totala(kTotalaExtensions, false);
    OA_CHECK(shell.running());
    OA_CHECK(!totala.running());
    OA_CHECK(shell.context_of("shell-probe") != nullptr);
    OA_CHECK(totala.context_of("ta-probe") == nullptr);
    OA_CHECK(totala.context_of("ta-kept") == nullptr);
    OA_CHECK(totala.context_of("missing") == nullptr);
    OA_CHECK(ta_inits == 0);
    OA_CHECK(kept_inits == 0);
    OA_CHECK(ta_releases == 0);
    call_hooks(shell, totala);
    OA_CHECK(shell_takes == 1);
    OA_CHECK(ta_takes == 0);
    OA_CHECK(kept_takes == 0);

    totala.activate();
    OA_CHECK(totala.running());
    OA_CHECK(totala.context_of("ta-probe") != nullptr);
    OA_CHECK(totala.context_of("ta-kept") == kept_context);
    OA_CHECK(ta_inits == 1);
    OA_CHECK(kept_inits == 1);
    call_hooks(shell, totala);
    OA_CHECK(shell_takes == 2);
    OA_CHECK(ta_takes == 1);
    OA_CHECK(kept_takes == 1);

    // Activating a list that already runs does not fill it again.
    totala.activate();
    OA_CHECK(ta_inits == 1);
    OA_CHECK(kept_inits == 1);

    totala.deactivate();
    OA_CHECK(shell.running());
    OA_CHECK(!totala.running());
    OA_CHECK(shell.context_of("shell-probe") != nullptr);
    OA_CHECK(totala.context_of("ta-probe") == nullptr);
    OA_CHECK(totala.context_of("ta-kept") == nullptr);
    OA_CHECK(ta_releases == 1);
    OA_CHECK(ta_inits == 1);
    OA_CHECK(kept_inits == 1);
    call_hooks(shell, totala);
    OA_CHECK(shell_takes == 3);
    OA_CHECK(ta_takes == 1);
    OA_CHECK(kept_takes == 1);

    // The released extension is filled again. The one with no release
    // function is restored, with the same context, and its init is not called.
    totala.activate();
    OA_CHECK(ta_inits == 2);
    OA_CHECK(kept_inits == 1);
    OA_CHECK(totala.context_of("ta-probe") != nullptr);
    OA_CHECK(totala.context_of("ta-kept") == kept_context);
    totala.deactivate();
    OA_CHECK(ta_releases == 2);
    OA_CHECK(totala.context_of("ta-probe") == nullptr);

    // A list built to run fills its extensions at once, and releases them
    // when it is destroyed.
    {
        const ExtensionList<Extension> usual(kTotalaExtensions, true);
        OA_CHECK(usual.running());
        OA_CHECK(ta_inits == 3);
        OA_CHECK(kept_inits == 2);
        OA_CHECK(usual.context_of("ta-probe") != nullptr);
        OA_CHECK(usual.context_of("ta-kept") == kept_context);
        OA_CHECK(ta_releases == 2);
    }
    OA_CHECK(ta_releases == 3);
}

std::vector<std::string> session_calls;

/// Fills every hook of the shell's table; each notes its name after the extension's.
///
/// @param table the table to fill
/// @param name the extension's name, which is its context
void init_session_probe(ShellExtension* table, const char* name) {
    static const auto note = [](void* context, const char* hook) {
        session_calls.push_back(std::string(static_cast<const char*>(context)) + " " + hook);
    };
    table->context = const_cast<char*>(name);
    table->take_option = [](void* context, const char*, const OptionValues&, uint32_t&) {
        note(context, "take_option");
        return false;
    };
    table->check_options = [](void* context) { note(context, "check_options"); };
    table->startup = [](void* context, ShellSession*) { note(context, "startup"); };
    table->ready = [](void* context, ShellSession*) { note(context, "ready"); };
    table->frame = [](void* context, ShellSession*, FrameStage) { note(context, "frame"); };
    table->release_runtime = [](void* context, ShellSession*) { note(context, "release_runtime"); };
    table->shutdown = [](void* context, ShellSession*) { note(context, "shutdown"); };
}

const RegisteredExtension<ShellExtension> kSessionExtensions[] = {
    {"both", [](ShellExtension* table) { init_session_probe(table, "both"); }},
    {"totala",
     [](ShellExtension* table) { init_session_probe(table, "totala"); },
     nullptr,
     &oa::platform::total_annihilation()},
    {"kingdoms",
     [](ShellExtension* table) { init_session_probe(table, "kingdoms"); },
     nullptr,
     &oa::platform::kingdoms()},
};

/// Runs one session's hooks in the order a run calls them.
///
/// @param shell the combined table
/// @param game the game that plays
/// @return the calls the extensions had
std::vector<std::string>
play_session(const ShellExtension& shell, const oa::platform::GameIdentity& game) {
    ShellSession session{&game, nullptr};
    shell.startup(shell.context, &session);
    shell.ready(shell.context, &session);
    shell.frame(shell.context, &session, FrameStage::pump);
    shell.release_runtime(shell.context, &session);
    shell.shutdown(shell.context, &session);
    return std::exchange(session_calls, {});
}

void check_sessions() {
    const ExtensionList<ShellExtension> list(kSessionExtensions, true);
    const ShellExtension& shell = list.table();
    const OptionValues values{};
    uint32_t effects = 0;
    OA_CHECK(!shell.take_option(shell.context, "--probe", values, effects));
    shell.check_options(shell.context);
    OA_CHECK(
        std::exchange(session_calls, {}) == (std::vector<std::string>{
                                                "kingdoms take_option",
                                                "totala take_option",
                                                "both take_option",
                                                "both check_options",
                                                "totala check_options",
                                                "kingdoms check_options",
                                            })
    );

    // One process that plays the two games in turn and goes back.
    const auto expected = [](const std::string& game) {
        return std::vector<std::string>{
            "both startup",
            game + " startup",
            "both ready",
            game + " ready",
            "both frame",
            game + " frame",
            game + " release_runtime",
            "both release_runtime",
            game + " shutdown",
            "both shutdown",
        };
    };
    OA_CHECK(play_session(shell, oa::platform::total_annihilation()) == expected("totala"));
    OA_CHECK(play_session(shell, oa::platform::kingdoms()) == expected("kingdoms"));
    OA_CHECK(play_session(shell, oa::platform::total_annihilation()) == expected("totala"));
}

} // namespace

int main() {
    check_activation();
    check_sessions();
    return oa::test::check_exit_status();
}
