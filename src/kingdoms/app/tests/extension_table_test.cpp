// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' extension table. A build with no extension leaves the War Room
// entry on the connection screen. A test extension is called only while the
// list is running, the last extension answers for an option first, and a
// second extension with a War Room is refused.

#include "oa/kingdoms/app/extension_list.hpp"
#include "oa/kingdoms/app/hook_call.hpp"

#include "oa/platform/allocator.hpp"
#include "oa/test/check.hpp"

#include <cstring>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using oa::kingdoms::app::Extension;
using oa::kingdoms::app::ExtensionList;
using oa::kingdoms::app::OnlineEntry;
using oa::kingdoms::app::RegisteredExtension;
using oa::kingdoms::app::RunPaths;
using oa::kingdoms::app::WarRoomDisconnect;
using oa::kingdoms::app::WarRoomLaunch;
using oa::kingdoms::app::WarRoomLaunchEnd;
using oa::kingdoms::app::WarRoomHooks;
using oa::kingdoms::app::HookError;
using oa::kingdoms::app::call_hook;
using oa::kingdoms::app::call_hook_or_raise;
using oa::kingdoms::app::offer_war_room;
using oa::kingdoms::app::registered_extensions;

struct Probe {
    const char* label{};
    int inits{0};
    int releases{0};
    bool honours_answer{false};
    const char* seen_option{};
    const char* refusal{};
    OnlineEntry entry_answer{OnlineEntry::unavailable};
    bool throws{false};
    uint32_t seen_clock{0};
    WarRoomHooks war_room{};
};

std::vector<std::string> calls;

void note(void* context, const char* what) {
    calls.push_back(std::string(static_cast<Probe*>(context)->label) + " " + what);
}

/// Tells whether the calls since the last question were these, in this order.
bool called(const std::vector<std::string>& expected) {
    const bool same = calls == expected;
    calls.clear();
    return same;
}

bool probe_honours_option(void* context, const char* option) {
    note(context, "option");
    auto& probe = *static_cast<Probe*>(context);
    probe.seen_option = option;
    return probe.honours_answer;
}

OnlineEntry probe_enter(void* context, const char** reason) {
    note(context, "enter");
    auto& probe = *static_cast<Probe*>(context);
    if (probe.entry_answer == OnlineEntry::refused)
        *reason = probe.refusal;
    if (probe.throws)
        throw std::runtime_error("online entry refused");
    return probe.entry_answer;
}

void probe_pump(void* context, uint32_t clock_ms) {
    note(context, "pump");
    static_cast<Probe*>(context)->seen_clock = clock_ms;
}

void init_probe(Extension* table, Probe& probe) {
    ++probe.inits;
    table->context = &probe;
    table->honours_option = probe_honours_option;
    probe.war_room = {.context = &probe, .enter = probe_enter, .pump = probe_pump};
    table->war_room = &probe.war_room;
}

Probe early_probe;
Probe later_probe;
Probe plain_probe;

/// The first extension of the list, which has no War Room.
void init_early(Extension* table) {
    init_probe(table, early_probe);
    table->war_room = nullptr;
}

void init_later(Extension* table) {
    init_probe(table, later_probe);
}

/// The last extension of the list, which has no War Room.
void init_plain(Extension* table) {
    init_probe(table, plain_probe);
    table->war_room = nullptr;
}

void release_probe(void* context) {
    ++static_cast<Probe*>(context)->releases;
    note(context, "release");
}

const RegisteredExtension kExtensions[] = {
    {"early", init_early, release_probe},
    {"later", init_later, release_probe},
    {"plain", init_plain, nullptr},
};

/// The War Room of a list's table; one without hooks when it has none.
WarRoomHooks war_room_of(const ExtensionList& list) {
    return list.table().war_room != nullptr ? *list.table().war_room : WarRoomHooks{};
}

/// Without a War Room every call of the game answers as if nobody were there.
void check_absent() {
    OA_CHECK(!call_hook_or_raise<&Extension::honours_option>(Extension{}, "--example"));
    const WarRoomHooks none{};
    const auto stayed = offer_war_room(none);
    OA_CHECK(!stayed.opened && stayed.notice != nullptr);
    OA_CHECK(std::strcmp(stayed.notice, "The War Room is not in this build.") == 0);
    OA_CHECK(!call_hook_or_raise<&WarRoomHooks::network_available>(none));
    OA_CHECK(call_hook_or_raise<&WarRoomHooks::dialogue>(none) == nullptr);
    OA_CHECK(!call_hook_or_raise<&WarRoomHooks::session_named>(none));
    OA_CHECK(call_hook_or_raise<&WarRoomHooks::launch_notice>(none) == nullptr);
    WarRoomLaunch launch{};
    OA_CHECK(!call_hook_or_raise<&WarRoomHooks::take_launch>(none, &launch));
    WarRoomDisconnect drop{};
    OA_CHECK(!call_hook_or_raise<&WarRoomHooks::take_disconnect>(none, &drop));
    call_hook_or_raise<&WarRoomHooks::pump>(none, 42);
    call_hook_or_raise<&WarRoomHooks::battle_scores>(none, WarRoomLaunchEnd{});
    call_hook_or_raise<&WarRoomHooks::battle_left>(none);
    call_hook_or_raise<&WarRoomHooks::leave>(none);

    const ExtensionList idle(registered_extensions(), false);
    OA_CHECK(!idle.running());
    OA_CHECK(idle.table().war_room == nullptr && idle.table().honours_option == nullptr);
}

/// A session of another game is not read as a run of Kingdoms.
void check_session() {
    RunPaths paths{"/game", "/user"};
    const oa::app::ShellSession own{&oa::platform::kingdoms(), &paths};
    OA_CHECK(&oa::kingdoms::app::session_paths(&own) == &paths);
    const oa::app::ShellSession other{&oa::platform::total_annihilation(), &paths};
    bool threw = false;
    try {
        (void)oa::kingdoms::app::session_paths(&other);
    } catch (const std::logic_error&) {
        threw = true;
    }
    OA_CHECK(threw);
}

void check_only_while_running() {
    early_probe = {.label = "early"};
    later_probe = {.label = "later"};
    plain_probe = {.label = "plain"};

    ExtensionList list(kExtensions, false);
    OA_CHECK(!list.running());
    OA_CHECK(early_probe.inits == 0);
    OA_CHECK(list.context_of("early") == nullptr);
    OA_CHECK(!offer_war_room(war_room_of(list)).opened);
    OA_CHECK(called({}));

    list.activate();
    OA_CHECK(list.running());
    OA_CHECK(early_probe.inits == 1 && later_probe.inits == 1 && plain_probe.inits == 1);
    OA_CHECK(list.context_of("early") == &early_probe);
    OA_CHECK(list.context_of("plain") == &plain_probe);
    OA_CHECK(list.context_of("missing") == nullptr);
    OA_CHECK(list.context_of(nullptr) == nullptr);
    list.activate();
    OA_CHECK(early_probe.inits == 1);

    // The one War Room of the list is had whole.
    const WarRoomHooks war_room = war_room_of(list);
    OA_CHECK(war_room == later_probe.war_room);
    later_probe.entry_answer = OnlineEntry::taken;
    const auto opened = offer_war_room(war_room);
    OA_CHECK(opened.opened && opened.notice == nullptr);
    OA_CHECK(called({"later enter"}));
    later_probe.entry_answer = OnlineEntry::unavailable;
    const auto stayed = offer_war_room(war_room);
    OA_CHECK(!stayed.opened);
    OA_CHECK(std::strcmp(stayed.notice, "The War Room is not in this build.") == 0);
    OA_CHECK(called({"later enter"}));

    // A refusal gives its own reason.
    later_probe.entry_answer = OnlineEntry::refused;
    later_probe.refusal = "The yard is closed.";
    const auto closed = offer_war_room(war_room);
    OA_CHECK(!closed.opened);
    OA_CHECK(std::strcmp(closed.notice, "The yard is closed.") == 0);
    later_probe.refusal = nullptr;
    const auto unexplained = offer_war_room(war_room);
    OA_CHECK(!unexplained.opened);
    OA_CHECK(std::strcmp(unexplained.notice, "The War Room could not open.") == 0);
    calls.clear();

    call_hook_or_raise<&WarRoomHooks::pump>(war_room, 123);
    OA_CHECK(later_probe.seen_clock == 123);
    OA_CHECK(called({"later pump"}));

    later_probe.honours_answer = true;
    OA_CHECK(call_hook_or_raise<&Extension::honours_option>(list.table(), "--example"));
    OA_CHECK(std::strcmp(later_probe.seen_option, "--example") == 0);
    OA_CHECK(called({"plain option", "later option"}));
    later_probe.honours_answer = false;
    OA_CHECK(!call_hook_or_raise<&Extension::honours_option>(list.table(), "--example"));
    OA_CHECK(called({"plain option", "later option", "early option"}));

    later_probe.throws = true;
    bool threw = false;
    try {
        (void)offer_war_room(war_room);
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::strcmp(error.what(), "online entry refused") == 0);
    }
    OA_CHECK(threw);
    calls.clear();

    list.deactivate();
    OA_CHECK(!list.running());
    OA_CHECK(called({"later release", "early release"}));
    OA_CHECK(early_probe.releases == 1 && later_probe.releases == 1);
    OA_CHECK(plain_probe.releases == 0);
    OA_CHECK(list.table().war_room == nullptr && list.table().honours_option == nullptr);
    OA_CHECK(list.context_of("early") == nullptr);
    OA_CHECK(list.context_of("plain") == nullptr);
    OA_CHECK(!offer_war_room(war_room_of(list)).opened);
    OA_CHECK(called({}));

    list.activate();
    OA_CHECK(early_probe.inits == 2 && later_probe.inits == 2);
    OA_CHECK(plain_probe.inits == 1);
    OA_CHECK(list.context_of("plain") == &plain_probe);
    list.deactivate();
    OA_CHECK(early_probe.releases == 2);
    OA_CHECK(plain_probe.inits == 1);
}

/// Two extensions that both hand over a War Room are named, and neither runs.
void check_second_war_room() {
    early_probe = {.label = "early"};
    later_probe = {.label = "later"};
    const RegisteredExtension rows[] = {
        {"first", [](Extension* table) { init_probe(table, early_probe); }, release_probe},
        {"between", init_plain},
        {"second", init_later, release_probe},
    };
    calls.clear();
    ExtensionList list(rows, false);
    std::string refusal;
    try {
        list.activate();
    } catch (const std::runtime_error& error) {
        refusal = error.what();
    }
    OA_CHECK(
        refusal ==
        "the extensions first and second both fill war_room, which one extension at most may fill"
    );
    OA_CHECK(!list.running() && list.table().war_room == nullptr);
    OA_CHECK(called({"later release", "early release"}));
}

Probe owned_probe;
int partial_calls{0};
bool partial_saw_dirty{false};

void init_owned(Extension* table) {
    ++owned_probe.inits;
    table->context = &owned_probe;
}

void init_throws(Extension*) {
    throw std::runtime_error("second init failed");
}

void release_owned_probe(void* context) {
    ++static_cast<Probe*>(context)->releases;
}

void init_partial(Extension* table) {
    ++partial_calls;
    if (partial_calls == 1) {
        table->honours_option = probe_honours_option;
        table->war_room = &owned_probe.war_room;
        table->context = &owned_probe;
        throw std::runtime_error("init stopped");
    }
    partial_saw_dirty =
        table->honours_option != nullptr || table->war_room != nullptr || table->context != nullptr;
    init_probe(table, owned_probe);
}

OnlineEntry throw_online_message(void*, const char**) {
    throw std::runtime_error("online entry refused");
}

OnlineEntry throw_other(void*, const char**) {
    throw 1;
}

void check_destructor_releases() {
    owned_probe = {.label = "owned"};
    const RegisteredExtension row{"owned", init_owned, release_owned_probe};
    {
        ExtensionList list(std::span(&row, 1), true);
        OA_CHECK(list.running());
        OA_CHECK(owned_probe.inits == 1);
        OA_CHECK(owned_probe.releases == 0);
    }
    OA_CHECK(owned_probe.releases == 1);
}

void check_constructor_releases() {
    owned_probe = {.label = "owned"};
    const RegisteredExtension rows[] = {
        {"owned", init_owned, release_owned_probe},
        {"second", init_throws, release_owned_probe},
    };
    bool threw = false;
    try {
        ExtensionList list(std::span(rows, 2), true);
        (void)list;
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::strcmp(error.what(), "second init failed") == 0);
    }
    OA_CHECK(threw);
    OA_CHECK(owned_probe.inits == 1);
    OA_CHECK(owned_probe.releases == 1);
}

void check_retry_after_stopped_init() {
    owned_probe = {.label = "owned"};
    partial_calls = 0;
    partial_saw_dirty = false;
    const RegisteredExtension row{"partial", init_partial, release_owned_probe};
    ExtensionList list(std::span(&row, 1), false);
    bool threw = false;
    try {
        list.activate();
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::strcmp(error.what(), "init stopped") == 0);
    }
    OA_CHECK(threw);
    OA_CHECK(!list.running());
    list.activate();
    OA_CHECK(list.running());
    OA_CHECK(!partial_saw_dirty);
    OA_CHECK(owned_probe.inits == 1);
    OA_CHECK(list.context_of("partial") == &owned_probe);
}

void check_call_hook_resets() {
    HookError error;
    WarRoomHooks war_room{};
    war_room.enter = throw_online_message;
    const char* reason = nullptr;
    const OnlineEntry refused = call_hook<&WarRoomHooks::enter>(war_room, error, &reason);
    OA_CHECK(refused == OnlineEntry::unavailable);
    OA_CHECK(error.caught);
    OA_CHECK(error.message == "online entry refused");

    war_room.enter = nullptr;
    const OnlineEntry quiet = call_hook<&WarRoomHooks::enter>(war_room, error, &reason);
    OA_CHECK(quiet == OnlineEntry::unavailable);
    OA_CHECK(!error.caught);
    OA_CHECK(error.message.empty());
}

void check_other_exception() {
    WarRoomHooks war_room{};
    war_room.enter = throw_other;
    bool threw = false;
    try {
        (void)offer_war_room(war_room);
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::strcmp(error.what(), "an exception that is not a std::exception") == 0);
    }
    OA_CHECK(threw);
}

void check_missing_init() {
    const RegisteredExtension broken{"broken", nullptr, nullptr};
    bool threw = false;
    try {
        ExtensionList list(std::span(&broken, 1), true);
        (void)list;
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::string(error.what()) == "the extension broken registers no init");
    }
    OA_CHECK(threw);

    const RegisteredExtension unnamed{nullptr, nullptr, nullptr};
    threw = false;
    try {
        ExtensionList list(std::span(&unnamed, 1), true);
        (void)list;
    } catch (const std::runtime_error& error) {
        threw = true;
        OA_CHECK(std::string(error.what()) == "the extension (unnamed) registers no init");
    }
    OA_CHECK(threw);
}

void check_table_storage() {
    const auto before = oa::platform::heap_stats();
    {
        const ExtensionList empty({}, true);
        const auto live = oa::platform::heap_stats();
        OA_CHECK(live.live_blocks == before.live_blocks + 1);
        OA_CHECK(live.live_bytes > before.live_bytes);
    }
    const auto after = oa::platform::heap_stats();
    OA_CHECK(after.live_blocks == before.live_blocks);
    OA_CHECK(after.live_bytes == before.live_bytes);
}

/// The extensions this build registers start, and stop again.
void check_this_build_starts() {
    const ExtensionList list(registered_extensions(), true);
    OA_CHECK(list.running());
    const WarRoomHooks war_room = war_room_of(list);
    const auto entry = offer_war_room(war_room);
    if (list.table().war_room == nullptr) {
        OA_CHECK(!entry.opened);
        OA_CHECK(std::strcmp(entry.notice, "The War Room is not in this build.") == 0);
    } else if (entry.opened)
        call_hook_or_raise<&WarRoomHooks::leave>(war_room);
}

} // namespace

int main() {
    OA_CHECK(oa::kingdoms::app::kingdoms_extension_api_version == 13);
    OA_CHECK(OA_KINGDOMS_EXTENSION_API_VERSION == 13);
    check_absent();
    check_session();
    check_only_while_running();
    check_second_war_room();
    check_destructor_releases();
    check_constructor_releases();
    check_retry_after_stopped_init();
    check_call_hook_resets();
    check_other_exception();
    check_missing_init();
    check_table_storage();
    check_this_build_starts();
    return oa::test::check_exit_status();
}
