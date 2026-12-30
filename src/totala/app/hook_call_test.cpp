// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The guarded call of the extension tables' hooks (hook_call.hpp): a hook
// of each handling (raised, reported, must not throw) that throws is caught
// at the call, and the error is raised as a std::runtime_error or handed to
// the report; a null hook answers its zero value; a std::exception and
// anything else are both caught; and an error from an extension of the
// combined table (extension_list.hpp) is caught the same way.
#include "oa/app/hook_call.hpp"

#include "oa/app/command_line.hpp"
#include "oa/app/extension_list.hpp"
#include "oa/test/check.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace oa::app;

// A reference the hooks under test take and never use.
template <typename T>
T& opaque() {
    alignas(64) static unsigned char storage[64]{};
    return *reinterpret_cast<T*>(storage);
}

// The reports a test's report received, as "<hook>: <message>".
std::vector<std::string> reports;

void record_report(const char* hook, const char* message) {
    reports.push_back(std::string(hook) + ": " + message);
}

/// Returns the reports so far, and clears them.
///
/// @return the reports, in order
std::vector<std::string> take_reports() {
    return std::exchange(reports, {});
}

/// Returns the message of the std::runtime_error a call raises.
///
/// @param call the call
/// @return the message; "<nothing raised>" when the call returned, and
///         "<other exception>" for an exception of another type
template <typename Call>
std::string raised(Call&& call) {
    try {
        call();
    } catch (const std::runtime_error& error) {
        return error.what();
    } catch (...) {
        return "<other exception>";
    }
    return "<nothing raised>";
}

// A hook of each handling, throwing a std::runtime_error.
void check_options_throws(void*) {
    throw std::runtime_error("options refused");
}

bool take_option_throws(void*, const char*, const OptionValues&, uint32_t& effects) {
    effects = option_effect::skip_intro;
    throw std::runtime_error("bad option value");
}

void draw_match_hud_throws(void*, Runtime&) {
    throw std::runtime_error("no font");
}

bool player_gone_throws(void*, Runtime&, oa::World&, const oa::Player&) {
    throw std::runtime_error("no announcement");
}

bool simulation_step_throws(void*, Runtime&) {
    throw std::runtime_error("step failed");
}

void speed_changed_throws(void*, Runtime&, uint16_t) {
    throw std::runtime_error("speed not shared");
}

void release_runtime_throws(void*, ShellSession*) {
    throw std::runtime_error("state not freed");
}

bool replay_step_throws(void*) {
    throw std::runtime_error("tick failed");
}

void replay_status_throws(void*, RecordingStatus& status) {
    status.tick = 7;
    throw std::runtime_error("status unread");
}

int take_switch_throws(void*, char, const command_line::SwitchArguments*, uint32_t*) {
    throw std::runtime_error("bad switch");
}

// A hook that throws what is no std::exception.
void startup_throws_other(void*, ShellSession*) {
    throw 7;
}

// Hooks that answer.
bool take_option_takes(void*, const char*, const OptionValues&, uint32_t&) {
    return true;
}

uint32_t state_multiplayer(void*, const Runtime&) {
    return extension_state::multiplayer;
}

void check_raised() {
    ShellExtension shell{};
    shell.check_options = check_options_throws;
    OA_CHECK(raised([&] {
                 call_hook_or_raise<&ShellExtension::check_options>(shell);
             }) == "options refused");
    shell.take_option = take_option_throws;
    uint32_t effects = 0;
    const OptionValues values{};
    OA_CHECK(
        raised([&] {
            (void)call_hook_or_raise<&ShellExtension::take_option>(shell, "--x", values, effects);
        }) == "bad option value"
    );
    shell.startup = startup_throws_other;
    OA_CHECK(raised([&] {
                 call_hook_or_raise<&ShellExtension::startup>(shell, nullptr);
             }) == "an exception that is not a std::exception");
    // A hook that answers gives its answer; a null hook its zero value.
    shell.take_option = take_option_takes;
    OA_CHECK(call_hook_or_raise<&ShellExtension::take_option>(shell, "--x", values, effects));
    Extension table{};
    table.state = state_multiplayer;
    OA_CHECK(
        call_hook_or_raise<&Extension::state>(table, opaque<Runtime>()) ==
        extension_state::multiplayer
    );
    const ShellExtension no_shell{};
    const Extension none{};
    OA_CHECK(!call_hook_or_raise<&ShellExtension::take_option>(no_shell, "--x", values, effects));
    OA_CHECK(call_hook_or_raise<&Extension::state>(none, opaque<Runtime>()) == 0);
    OA_CHECK(call_hook_or_raise<&Extension::return_label>(none) == nullptr);
    OA_CHECK(raised([&] {
                 call_hook_or_raise<&ShellExtension::check_options>(no_shell);
             }) == "<nothing raised>");
}

void check_reported() {
    Extension table{};
    table.draw_match_hud = draw_match_hud_throws;
    call_hook_or_report<&Extension::draw_match_hud>(table, record_report, opaque<Runtime>());
    OA_CHECK(take_reports() == std::vector<std::string>{"draw_match_hud: no font"});
    // A hook that answers, and threw, answers as a null hook: the engine
    // posts its own elimination message.
    table.player_gone = player_gone_throws;
    OA_CHECK(!call_hook_or_report<&Extension::player_gone>(
        table, record_report, opaque<Runtime>(), opaque<oa::World>(), opaque<oa::Player>()
    ));
    OA_CHECK(take_reports() == std::vector<std::string>{"player_gone: no announcement"});
    // The guarded call alone tells the caller the hook threw, as the match
    // clock needs for simulation_step to drop the frame's remaining steps.
    table.simulation_step = simulation_step_throws;
    HookError error;
    OA_CHECK(!call_hook<&Extension::simulation_step>(table, error, opaque<Runtime>()));
    OA_CHECK(error.caught && error.message == "step failed");
    // A later call that does not throw clears the error.
    table.simulation_step = nullptr;
    OA_CHECK(!call_hook<&Extension::simulation_step>(table, error, opaque<Runtime>()));
    OA_CHECK(!error.caught && error.message.empty());
    // A report that throws does not stop the call.
    call_hook_or_report<&Extension::draw_match_hud>(
        table,
        [](const char*, const char*) { throw std::runtime_error("no report"); },
        opaque<Runtime>()
    );
    OA_CHECK(take_reports().empty());
}

void check_must_not_throw() {
    Extension table{};
    table.speed_changed = speed_changed_throws;
    call_hook_or_report<&Extension::speed_changed>(
        table, record_report, opaque<Runtime>(), uint16_t{12}
    );
    OA_CHECK(take_reports() == std::vector<std::string>{"speed_changed: speed not shared"});
    ShellExtension shell{};
    shell.release_runtime = release_runtime_throws;
    call_hook_or_report<&ShellExtension::release_runtime>(shell, record_report, nullptr);
    OA_CHECK(take_reports() == std::vector<std::string>{"release_runtime: state not freed"});
    ReplayHooks replay{};
    replay.step = replay_step_throws;
    replay.status = replay_status_throws;
    OA_CHECK(!call_hook_or_report<&ReplayHooks::step>(replay, record_report));
    RecordingStatus status{};
    call_hook_or_report<&ReplayHooks::status>(replay, record_report, status);
    OA_CHECK(
        take_reports() == (std::vector<std::string>{"step: tick failed", "status: status unread"})
    );
    // A null close is not called.
    call_hook_or_report<&ReplayHooks::close>(replay, record_report);
    OA_CHECK(take_reports().empty());
}

void check_switch_handler() {
    command_line::SwitchHandler handler{};
    handler.take = take_switch_throws;
    HookError error;
    uint32_t effects = 0;
    OA_CHECK(
        call_hook<&command_line::SwitchHandler::take>(handler, error, 'x', nullptr, &effects) == 0
    );
    OA_CHECK(error.caught && error.message == "bad switch");
}

// The combined table: the first extension's hook throws, so the second's is
// not called for that call, and the guarded call of the combined hook
// catches the error.
int second_hud_calls = 0;

void init_throwing(Extension* table) {
    table->draw_match_hud = draw_match_hud_throws;
}

void init_throwing_shell(ShellExtension* table) {
    table->check_options = check_options_throws;
}

void init_counting(Extension* table) {
    table->draw_match_hud = [](void*, Runtime&) { ++second_hud_calls; };
}

void check_combined_table() {
    const RegisteredExtension<Extension> extensions[] = {
        {"throwing", init_throwing},
        {"counting", init_counting},
    };
    const RegisteredExtension<ShellExtension> shell_extensions[] = {
        {"throwing", init_throwing_shell},
    };
    const ExtensionList<Extension> list(extensions, true);
    const ExtensionList<ShellExtension> shell_list(shell_extensions, true);
    call_hook_or_report<&Extension::draw_match_hud>(list.table(), record_report, opaque<Runtime>());
    OA_CHECK(take_reports() == std::vector<std::string>{"draw_match_hud: no font"});
    OA_CHECK(second_hud_calls == 0);
    OA_CHECK(raised([&] {
                 call_hook_or_raise<&ShellExtension::check_options>(shell_list.table());
             }) == "options refused");
}

// The guarded calls never let an exception out.
static_assert(noexcept(call_hook<&ShellExtension::frame>(
    std::declval<const ShellExtension&>(),
    std::declval<HookError&>(),
    std::declval<ShellSession*>(),
    FrameStage::pump
)));
static_assert(noexcept(call_hook_or_report<&Extension::app_mode_set>(
    std::declval<const Extension&>(), record_report, std::declval<Runtime&>(), 1
)));

} // namespace

// A table in another namespace proves HookTraits, call_hook and the
// extension list work over any game's table type.
namespace other_game {

enum class TakeAnswer : uint8_t {
    pass,
    taken,
};

struct Table {
    void* context{};
    TakeAnswer (*offer)(void* context, int value){};
    void (*notify)(void* context, int value){};
};

OA_HOOK_ENTRY(Table, offer, raise);
OA_HOOK_ENTRY(Table, notify, report);

struct ListState final : oa::app::ExtensionListState<Table> {
    void combine() override {
        combined.context = this;
        combine_hook(*this, &Table::offer, [](void* context, int value) {
            return first_extension_answer(
                *static_cast<ListState*>(context),
                &Table::offer,
                [](TakeAnswer answer) { return answer == TakeAnswer::taken; },
                TakeAnswer::pass,
                value
            );
        });
        combine_hook(*this, &Table::notify, [](void* context, int value) {
            call_every_extension(*static_cast<ListState*>(context), &Table::notify, value);
        });
    }
};

std::unique_ptr<oa::app::ExtensionListState<Table>> make_extension_list_state(const Table*) {
    return std::make_unique<ListState>();
}

} // namespace other_game

namespace {

struct CustomState {
    const char* label{};
    other_game::TakeAnswer answer{other_game::TakeAnswer::pass};
    int seen{};
};

CustomState first_state{"first", other_game::TakeAnswer::taken};
CustomState second_state{"second", other_game::TakeAnswer::pass};
std::vector<std::string> custom_calls;

/// Notes a call of an extension's hook.
///
/// @param context the extension's state
/// @param hook the hook's name
/// @return the state
CustomState& custom_call(void* context, const char* hook) {
    auto& state = *static_cast<CustomState*>(context);
    custom_calls.push_back(std::string(state.label) + " " + hook);
    return state;
}

void fill_custom(other_game::Table* table, CustomState& state) {
    table->context = &state;
    table->offer = [](void* context, int value) {
        auto& state = custom_call(context, "offer");
        state.seen = value;
        return state.answer;
    };
    table->notify = [](void* context, int value) { custom_call(context, "notify").seen = value; };
}

void check_custom_table() {
    const auto release = [](void* context) { custom_call(context, "release"); };
    const RegisteredExtension<other_game::Table> extensions[] = {
        {"first", [](other_game::Table* table) { fill_custom(table, first_state); }, release},
        {"second", [](other_game::Table* table) { fill_custom(table, second_state); }, release},
    };
    ExtensionList<other_game::Table> list(extensions, true);

    OA_CHECK(
        call_hook_or_raise<&other_game::Table::offer>(list.table(), 42) ==
        other_game::TakeAnswer::taken
    );
    OA_CHECK(first_state.seen == 42 && second_state.seen == 42);
    OA_CHECK(
        std::exchange(custom_calls, {}) == (std::vector<std::string>{"second offer", "first offer"})
    );

    call_hook_or_report<&other_game::Table::notify>(list.table(), record_report, 9);
    OA_CHECK(first_state.seen == 9 && second_state.seen == 9);
    OA_CHECK(
        std::exchange(custom_calls, {}) ==
        (std::vector<std::string>{"first notify", "second notify"})
    );

    list.deactivate();
    OA_CHECK(
        std::exchange(custom_calls, {}) ==
        (std::vector<std::string>{"second release", "first release"})
    );
    OA_CHECK(!list.running() && list.context_of("first") == nullptr);
    OA_CHECK(list.table().offer == nullptr && list.table().notify == nullptr);
}

} // namespace

int main() {
    check_raised();
    check_reported();
    check_must_not_throw();
    check_switch_handler();
    check_combined_table();
    check_custom_table();
    return oa::test::check_exit_status();
}
