// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A shell-only test extension. The recorder build registers it with
// GAME shell, after the Kit fixture, and its library links that fixture and
// the recorder, so the list places it last. It records each shell hook as
// "shell.<hook>" and takes nothing: a false option, a null switch handler
// and a null text. The recorder and the follower, asked after it, still see
// the options, the switches and the usage texts. It does not consume
// --record-hooks.
#include "recorder.hpp"

namespace {

const char* stage_name(oa::app::FrameStage stage) {
    switch (stage) {
    case oa::app::FrameStage::pump:
        return "pump";
    case oa::app::FrameStage::after_pump:
        return "after_pump";
    case oa::app::FrameStage::presented:
        return "presented";
    }
    return "unknown";
}

bool take_option(
    void* /*context*/,
    const char* /*name*/,
    const oa::app::OptionValues& /*values*/,
    uint32_t& /*effects*/
) {
    oa::app::hook_recorder::record("shell.take_option");
    return false;
}

void check_options(void* /*context*/) {
    oa::app::hook_recorder::record("shell.check_options");
}

const oa::app::ShellSwitchHandler* switch_handler(void* /*context*/) {
    oa::app::hook_recorder::record("shell.switch_handler");
    return nullptr;
}

const char* text(void* /*context*/, oa::app::ExtensionText /*which*/) {
    oa::app::hook_recorder::record("shell.text");
    return nullptr;
}

void startup(void* /*context*/, oa::app::ShellSession* /*session*/) {
    oa::app::hook_recorder::record("shell.startup");
}

void ready(void* /*context*/, oa::app::ShellSession* /*session*/) {
    oa::app::hook_recorder::record("shell.ready");
}

void shutdown(void* /*context*/, oa::app::ShellSession* /*session*/) {
    oa::app::hook_recorder::record("shell.shutdown");
}

void frame(void* /*context*/, oa::app::ShellSession* /*session*/, oa::app::FrameStage stage) {
    oa::app::hook_recorder::record("shell.frame", stage_name(stage));
}

void release_runtime(void* /*context*/, oa::app::ShellSession* /*session*/) noexcept {
    oa::app::hook_recorder::record("shell.release_runtime");
}

} // namespace

void oa_extension_init_shell_probe(oa::app::ShellExtension* table) {
    table->take_option = take_option;
    table->check_options = check_options;
    table->switch_handler = switch_handler;
    table->text = text;
    table->startup = startup;
    table->ready = ready;
    table->shutdown = shutdown;
    table->frame = frame;
    table->release_runtime = release_runtime;
}
