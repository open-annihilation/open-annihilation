// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Message dialogs, search timing, saved settings and session browser actions.

#include "oa/kingdoms/ui/frontend.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"

#include <cstdio>
#include <cstring>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#ifdef __linux__
#include <pthread.h>
#include <sys/prctl.h>
#endif

namespace {

using std::string_view;

using namespace oa::kingdoms::ui::frontend::messages;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/frontend/tests/cases/messages_test.txt"
};

enum StartWaitBuffer : int8_t {
    start_wait_box,
    start_wait_label,
    start_wait_cancel,
    start_wait_ok
};

struct StartWaitCase {
    oa::test::Ref self{};
    uint32_t owner{};
    int32_t label_left{};
    int32_t label_top{};
    uint8_t ok_enabled{};
    oa::test::Ref result{};
    /// Index into start_wait_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_wait_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StartWaitCalled : uint8_t {
    start_wait_calls_open,
    start_wait_calls_find,
    start_wait_calls_caption
};

inline const auto& start_wait_cases = reference_file.cases<StartWaitCase, 1>("start_wait");
inline const auto& start_wait_changes = reference_file.changes<6>("start_wait");
inline const auto& start_wait_calls = reference_file.calls<StartWaitCalled, 5, 5>("start_wait");

enum EndWaitBuffer : int8_t { end_wait_box };

struct EndWaitCase {
    oa::test::Ref self{};
    bool active_written{};
    uint32_t active_after{};
    /// Index into end_wait_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EndWaitCalled : uint8_t { end_wait_calls_release };

inline const auto& end_wait_cases = reference_file.cases<EndWaitCase, 1>("end_wait");
inline const auto& end_wait_calls = reference_file.calls<EndWaitCalled, 1, 1>("end_wait");

enum TickWaitBuffer : int8_t { tick_wait_box };

struct TickWaitCase {
    oa::test::Ref self{};
    int32_t box_counter{};
    int32_t box_stride{};
    uint8_t box_enabled{};
    /// Index into tick_wait_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into tick_wait_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TickWaitCalled : uint8_t { tick_wait_calls_caption };

inline const auto& tick_wait_cases = reference_file.cases<TickWaitCase, 9>("tick_wait");
inline const auto& tick_wait_changes = reference_file.changes<8>("tick_wait");
inline const auto& tick_wait_calls = reference_file.calls<TickWaitCalled, 1, 6>("tick_wait");

enum ClickWaitBuffer : int8_t {
    click_wait_box,
    click_wait_event,
    click_wait_button,
    click_wait_ok
};

struct ClickWaitCase {
    oa::test::Ref self{};
    oa::test::Ref event_ptr{};
    oa::test::Ref box_cancel{};
    oa::test::Ref event_source{};
    int32_t button_state{};
    /// Index into click_wait_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& click_wait_cases = reference_file.cases<ClickWaitCase, 4>("click_wait");
inline const auto& click_wait_changes = reference_file.changes<2>("click_wait");

enum WaitTextBuffer : int8_t { wait_text_box, wait_text_label, wait_text_methods, wait_text_text };

struct WaitTextCase {
    oa::test::Ref self{};
    oa::test::Ref box_label{};
    int32_t box_counter{};
    int32_t box_stride{};
    int32_t box_average{};
    oa::test::Ref label_methods{};
    /// Index into wait_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wait_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WaitTextCalled : uint8_t {
    wait_text_calls_allocate,
    wait_text_calls_release,
    wait_text_calls_set
};

inline const auto& wait_text_cases = reference_file.cases<WaitTextCase, 1>("wait_text");
inline const auto& wait_text_changes = reference_file.changes<46>("wait_text");
inline const auto& wait_text_calls = reference_file.calls<WaitTextCalled, 3, 3>("wait_text");

struct WaitProbe {
    BYQuickPlay dialog{};
    Matchmaking search{};
    oa::kingdoms::KingdomsWindow message{}, cancel{}, ok{};
    oa::boneyards::Window root{}, parent{}, label{}, cancel_button{}, ok_button{};
    oa::boneyards::Window* children[3]{&label, &cancel_button, &ok_button};
    char message_name[8]{"Message"};
    char cancel_name[7]{"Cancel"};
    char ok_name[3]{"Ok"};
    std::string calls{};
    std::string caption{};

    WaitProbe() {
        label.name = message_name;
        label.ops = &oa::boneyards::k_static_ops;
        cancel_button.name = cancel_name;
        cancel_button.ops = &oa::boneyards::k_button_ops;
        ok_button.name = ok_name;
        ok_button.ops = &oa::boneyards::k_button_ops;
        root.children = {children, 3, 3};
        root.parent = &parent;
        parent.visible = 1;
        message.left = -20;
        message.top = 7;
        ok.enabled = 1;
        search.methods = 71;

        auto& hooks = search.hooks;
        hooks.context = this;
        hooks.open = [](void* context,
                        BYQuickPlay& target,
                        const char* file,
                        int32_t modal,
                        uint8_t centre,
                        uint8_t restore) {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&target == &probe.dialog);
            OA_CHECK(probe.search.active == nullptr);
            OA_CHECK(std::string_view(file) == "Okcancel.gui");
            OA_CHECK(modal == 1 && centre == 1 && restore == 1);
            target.window.enabled = 1;
            probe.calls += "open ";
        };
        hooks.release = [](void* context, BYQuickPlay& target) {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&target == &probe.dialog);
            OA_CHECK(target.window.calls == 71);
            OA_CHECK(probe.search.active == nullptr);
            target.window.calls = 72;
            probe.calls += "release ";
        };
        hooks.find = [](void* context,
                        const BYQuickPlay& target,
                        const char* name,
                        const char* kind) -> uint32_t {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&target == &probe.dialog && probe.search.active == &target);
            OA_CHECK(target.window.calls == 71 && target.owner == 1234);
            OA_CHECK(target.counter == 0 && target.average_minutes == 0 && target.stride == 50);
            probe.calls += std::string(name) + "/" + kind + " ";
            auto* found = oa::boneyards::window_find_named(&probe.root, name, kind);
            if (found == &probe.label)
                return 8;
            if (found == &probe.cancel_button)
                return 19;
            OA_CHECK(found == &probe.ok_button);
            return 23;
        };
        hooks.control = [](void* context, uint32_t ref) -> oa::kingdoms::KingdomsWindow& {
            auto& probe = *static_cast<WaitProbe*>(context);
            if (ref == 8)
                return probe.message;
            if (ref == 19)
                return probe.cancel;
            OA_CHECK(ref == 23);
            return probe.ok;
        };
        hooks.shown = [](void* context, const oa::kingdoms::KingdomsWindow& window) -> uint8_t {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&window == &probe.dialog.window);
            probe.root.visible = window.enabled;
            return oa::boneyards::window_is_shown(&probe.root);
        };
        hooks.set_caption = [](void* context,
                               oa::kingdoms::KingdomsWindow& target,
                               const char* line,
                               int32_t style) {
            auto& probe = *static_cast<WaitProbe*>(context);
            OA_CHECK(&target == &probe.message);
            OA_CHECK(target.left == 90 && target.top == 17);
            OA_CHECK(style == 17);
            probe.calls += "caption ";
            probe.caption = line;
        };
    }
};

void check_wait() {
    WaitProbe probe;
    auto& dialog = probe.dialog;
    auto& search = probe.search;
    dialog.counter = -1;
    dialog.stride = -1;
    dialog.average_minutes = -1;
    const auto& start = start_wait_cases[0];
    probe.message.left = start.label_left;
    probe.message.top = start.label_top;
    probe.ok.enabled = start.ok_enabled;
    auto expected_message = probe.message;
    auto expected_ok = probe.ok;
    for (const auto& byte :
         std::span(start_wait_changes).subspan(start.first_change, start.change_count)) {
        auto& control = byte.buffer == start_wait_label ? expected_message : expected_ok;
        reinterpret_cast<unsigned char*>(&control)[byte.offset] = byte.value;
    }
    OA_CHECK(start.result.buffer == start.self.buffer);
    OA_CHECK(&ui_open_ok_cancel(dialog, search, start.owner) == &dialog);
    OA_CHECK(
        probe.message.left == expected_message.left && probe.message.top == expected_message.top
    );
    OA_CHECK(probe.ok.enabled == expected_ok.enabled);
    OA_CHECK(start_wait_calls[start.first_call].called == start_wait_calls_open);
    OA_CHECK(start_wait_calls[start.first_call + 2].called == start_wait_calls_caption);
    OA_CHECK(dialog.message == 8 && dialog.cancel == 19 && dialog.ok == 23);
    OA_CHECK(probe.message.left == 90 && probe.message.top == 17 && probe.ok.enabled == 0);
    OA_CHECK(probe.calls == "open Message/Static caption Cancel/Button Ok/Button ");
    OA_CHECK(probe.caption == "Searching for game.\n\nAverage wait: Unknown");

    for (const auto& item : tick_wait_cases) {
        probe.calls.clear();
        dialog.counter = item.box_counter;
        dialog.stride = item.box_stride;
        dialog.window.enabled = item.box_enabled;
        auto expected = dialog;
        for (const auto& byte :
             std::span(tick_wait_changes).subspan(item.first_change, item.change_count))
            reinterpret_cast<unsigned char*>(&expected)[byte.offset] = byte.value;
        ui_advance_matchmaking_wait(dialog, search);
        OA_CHECK(std::memcmp(&dialog, &expected, sizeof dialog) == 0);
        std::string calls;
        for (const auto& call :
             std::span(tick_wait_calls).subspan(item.first_call, item.call_count))
            if (call.called == tick_wait_calls_caption)
                calls += "caption ";
        OA_CHECK(probe.calls == calls);
    }
    dialog.stride = 50;
    for (const auto& item : wait_text_cases) {
        dialog.counter = item.box_counter;
        dialog.stride = item.box_stride;
        dialog.average_minutes = item.box_average;
        probe.calls.clear();
        ui_show_matchmaking_wait(dialog, search);
        char expected[128]{};
        for (const auto& byte :
             std::span(wait_text_changes).subspan(item.first_change, item.change_count))
            expected[byte.offset] = static_cast<char>(byte.value);
        const auto& set = wait_text_calls[item.first_call + 1];
        OA_CHECK(set.called == wait_text_calls_set && set.arguments[2].offset == 17);
        OA_CHECK(probe.calls == "caption " && probe.caption == expected + set.arguments[1].offset);
    }
    auto step = [&](int32_t start, int32_t end, std::string_view line) {
        probe.calls.clear();
        probe.caption.clear();
        dialog.counter = start;
        ui_advance_matchmaking_wait(dialog, search);
        OA_CHECK(dialog.counter == end);
        OA_CHECK(probe.calls == (line.empty() ? "" : "caption "));
        OA_CHECK(probe.caption == line);
    };
    dialog.average_minutes = 2;
    dialog.window.enabled = 0;
    step(49, 49, "");
    dialog.window.enabled = 1;
    probe.parent.visible = 0;
    step(49, 49, "");
    probe.parent.visible = 1;
    step(0, 1, "");
    step(48, 49, "");
    step(49, 50, "Searching for game..\n\nAverage wait: 2 minutes.");
    step(99, 100, "Searching for game...\n\nAverage wait: 2 minutes.");
    step(148, 149, "");
    step(149, 0, "Searching for game.\n\nAverage wait: 2 minutes.");
    step(150, 0, "Searching for game.\n\nAverage wait: 2 minutes.");
    dialog.stride = 3;
    step(2, 3, "Searching for game..\n\nAverage wait: 2 minutes.");
    step(8, 0, "Searching for game.\n\nAverage wait: 2 minutes.");

    BYQuickPlay other{};
    other.stride = 50;
    other.counter = 49;
    other.average_minutes = -1;
    ui_show_matchmaking_wait(other, search);
    OA_CHECK(probe.caption == "Searching for game.\n\nAverage wait: Unknown");
    other.counter = 50;
    other.average_minutes = 1;
    ui_show_matchmaking_wait(other, search);
    OA_CHECK(probe.caption == "Searching for game..\n\nAverage wait: 1 minutes.");
    other.counter = 100;
    other.average_minutes = 2147483647;
    ui_show_matchmaking_wait(other, search);
    OA_CHECK(probe.caption == "Searching for game...\n\nAverage wait: 2147483647 minutes.");

    for (const auto& item : click_wait_cases) {
        dialog.window.close = 0;
        probe.cancel.state_index = item.button_state;
        const auto source =
            item.event_source.buffer == item.box_cancel.buffer ? dialog.cancel : dialog.ok;
        ui_handle_matchmaking_click(dialog, search, {0, source});
        OA_CHECK(
            dialog.window.close ==
            (item.change_count ? click_wait_changes[item.first_change].value : 0)
        );
    }

    probe.calls.clear();
    dialog.window.calls = 0;
    dialog.destroy(search);
    const auto& finish = end_wait_cases[0];
    OA_CHECK(finish.active_written && bool(search.active) == bool(finish.active_after));
    OA_CHECK(
        end_wait_calls[finish.first_call].called == end_wait_calls_release &&
        probe.calls == "release "
    );
    OA_CHECK(dialog.window.calls == 72);
}

enum SameOptionsBuffer : int8_t { same_options_box };

struct SameOptionsCase {
    oa::test::Ref self{};
    oa::test::Ref source{};
    oa::test::Ref result{};
};

inline const auto& same_options_cases = reference_file.cases<SameOptionsCase, 1>("same_options");

enum LoadNameBuffer : int8_t { load_name_box, load_name_edit, load_name_text };

struct LoadNameCase {
    oa::test::Ref self{};
    uint8_t read{};
    oa::test::Ref box_edit{};
    /// Index into load_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadNameCalled : uint8_t {
    load_name_calls_open,
    load_name_calls_option,
    load_name_calls_close,
    load_name_calls_assign,
    load_name_calls_allocate
};

inline const auto& load_name_cases = reference_file.cases<LoadNameCase, 1>("load_name");
inline const auto& load_name_changes = reference_file.changes<3>("load_name");
inline const auto& load_name_calls = reference_file.calls<LoadNameCalled, 5, 5>("load_name");

enum CopyOptionsBuffer : int8_t {
    copy_options_dest,
    copy_options_source,
    copy_options_old_console,
    copy_options_old_extra_game,
    copy_options_old_match,
    copy_options_old_interface_options,
    copy_options_old_music,
    copy_options_old_sound,
    copy_options_old_visual,
    copy_options_src_console,
    copy_options_src_extra_game,
    copy_options_src_match,
    copy_options_src_interface_options,
    copy_options_src_music,
    copy_options_src_sound,
    copy_options_src_visual,
    copy_options_new_console,
    copy_options_new_extra_game,
    copy_options_new_match,
    copy_options_new_interface_options,
    copy_options_new_music,
    copy_options_new_sound,
    copy_options_new_visual
};

struct CopyOptionsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref other{};
    oa::test::Ref dest_blocks[7]{};
    oa::test::Ref source_blocks[7]{};
    oa::test::Ref result{};
    /// Index into copy_options_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_options_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CopyOptionsCalled : uint8_t { copy_options_calls_allocate, copy_options_calls_release };

using CopyOptionsCall = oa::test::Call<CopyOptionsCalled, 1>;

inline const auto& copy_options_cases = reference_file.cases<CopyOptionsCase, 1>("copy_options");
inline const auto& copy_options_changes = reference_file.changes<150>("copy_options");
inline const auto& copy_options_calls =
    reference_file.calls<CopyOptionsCalled, 1, 14>("copy_options");

/// The game's blocks for the settings copy: a reference is a buffer of the
/// recorded case plus one, and every call is logged as the case logs it.
struct OptionBlocks {
    std::vector<std::vector<uint8_t>> buffers{};
    std::vector<CopyOptionsCall> calls{};
    std::size_t next_new{};

    static OptionBlocks& get(void* context) { return *static_cast<OptionBlocks*>(context); }

    OptionStore store() {
        OptionStore result{};
        result.context = this;
        result.allocate = [](void* c, uint32_t bytes) -> oa::kingdoms::oa_ref32 {
            auto& blocks = get(c);
            const auto index = copy_options_new_console + blocks.next_new++;
            OA_CHECK(blocks.buffers[index].size() == bytes);
            blocks.calls.push_back(
                {copy_options_calls_allocate, 1, {{-1, bytes}}, {static_cast<int8_t>(index), 0}}
            );
            return static_cast<oa::kingdoms::oa_ref32>(index + 1);
        };
        result.release = [](void* c, oa::kingdoms::oa_ref32 block) {
            get(c).calls.push_back(
                {copy_options_calls_release, 1, {{static_cast<int8_t>(block - 1), 0}}, {-1, 0}}
            );
        };
        result.bytes = [](void* c, oa::kingdoms::oa_ref32 block) {
            OA_CHECK(block >= 1 && block <= get(c).buffers.size());
            return get(c).buffers[block - 1].data();
        };
        return result;
    }
};

void check_option_copy() {
    // The sizes and fills the recorded case gave its buffers, and its source bytes.
    constexpr uint32_t sizes[] = {14, 12, 37, 28, 9, 10, 33};
    OptionBlocks blocks{};
    blocks.buffers.resize(copy_options_new_visual + 1);
    blocks.buffers[copy_options_dest].resize(28);
    blocks.buffers[copy_options_source].resize(28);
    for (std::size_t i = 0; i < std::size(sizes); ++i) {
        blocks.buffers[copy_options_old_console + i].assign(sizes[i], 0x5a);
        auto& source = blocks.buffers[copy_options_src_console + i];
        source.resize(sizes[i]);
        for (std::size_t k = 0; k < sizes[i]; ++k)
            source[k] = static_cast<uint8_t>(0x10 * (i + 1) + 3 * k + 1);
        blocks.buffers[copy_options_new_console + i].assign(sizes[i], 0xee);
    }
    const auto& item = copy_options_cases[0];
    SavedOptionBlocks destination{};
    SavedOptionBlocks source{};
    oa::kingdoms::oa_ref32* targets[] = {
        &destination.console,
        &destination.extra_game,
        &destination.match,
        &destination.interface_options,
        &destination.music,
        &destination.sound,
        &destination.visual
    };
    oa::kingdoms::oa_ref32* sources[] = {
        &source.console,
        &source.extra_game,
        &source.match,
        &source.interface_options,
        &source.music,
        &source.sound,
        &source.visual
    };
    for (std::size_t i = 0; i < 7; ++i) {
        *targets[i] = static_cast<uint32_t>(item.dest_blocks[i].buffer + 1);
        *sources[i] = static_cast<uint32_t>(item.source_blocks[i].buffer + 1);
    }
    // The expected blocks: the fill, then every byte the program changed. The
    // first word of each new block is the program's operation table, which
    // the engine is given as the tables argument.
    auto expected = blocks.buffers;
    for (const auto& byte :
         std::span(copy_options_changes).subspan(item.first_change, item.change_count))
        expected[byte.buffer][byte.offset] = byte.value;
    uint32_t words[7]{};
    for (std::size_t i = 0; i < 7; ++i)
        std::memcpy(&words[i], expected[copy_options_new_console + i].data(), sizeof words[i]);
    const OptionTables tables{words[0], words[1], words[2], words[3], words[4], words[5], words[6]};
    OA_CHECK(&ui_copy_saved_options(destination, source, tables, blocks.store()) == &destination);
    OA_CHECK(blocks.calls.size() == item.call_count);
    for (std::size_t i = 0; i < blocks.calls.size() && i < item.call_count; ++i) {
        const auto& want = copy_options_calls[item.first_call + i];
        const auto& got = blocks.calls[i];
        OA_CHECK(got.called == want.called);
        OA_CHECK(got.arguments[0].buffer == want.arguments[0].buffer);
        OA_CHECK(got.arguments[0].offset == want.arguments[0].offset);
        OA_CHECK(got.result.buffer == want.result.buffer);
    }
    for (std::size_t i = 0; i < 7; ++i) {
        OA_CHECK(*targets[i] == copy_options_new_console + i + 1);
        OA_CHECK(*sources[i] == static_cast<uint32_t>(item.source_blocks[i].buffer + 1));
        OA_CHECK(
            blocks.buffers[copy_options_new_console + i] == expected[copy_options_new_console + i]
        );
        OA_CHECK(
            blocks.buffers[copy_options_src_console + i] == expected[copy_options_src_console + i]
        );
        OA_CHECK(
            blocks.buffers[copy_options_old_console + i] == expected[copy_options_old_console + i]
        );
    }
    OA_CHECK(item.result.buffer == copy_options_dest);

    // Assigning a set to itself makes no call at all.
    const auto& same = same_options_cases[0];
    OA_CHECK(same.self.buffer == same.source.buffer && same.self.buffer == same.result.buffer);
    blocks.calls.clear();
    const SavedOptionBlocks before = destination;
    OA_CHECK(
        &ui_copy_saved_options(destination, destination, tables, blocks.store()) == &destination
    );
    OA_CHECK(blocks.calls.empty());
    OA_CHECK(std::memcmp(&before, &destination, sizeof before) == 0);
}

void check_player_options() {
    check_option_copy();

    oa::kingdoms::platform::Options options;
    auto* edit = oa::boneyards::single_edit_create();
    const PlayerNameHooks hooks{
        edit,
        [](void* context) {
            return oa::boneyards::single_edit_text(
                static_cast<oa::boneyards::SingleEdit*>(context)
            );
        },
        [](void* context, const char* text) {
            oa::boneyards::single_edit_set_text(
                static_cast<oa::boneyards::SingleEdit*>(context), text
            );
        }
    };
    oa::boneyards::window_create(&edit->base, "Name", 0, 0, 320, 20, nullptr, true);
    oa::boneyards::single_edit_set_text(edit, "abcdefghijklmnopq");
    ui_read_player_options(options, hooks, {}, 0);
    OA_CHECK(options.text("GameOptions", "PlayerName") == "abcdefghijklmnop");
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "abcdefghijklmnopq");
    ui_read_player_options(options, hooks, {}, 1);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "abcdefghijklmnop");

    oa::boneyards::single_edit_set_text(edit, "");
    ui_read_player_options(options, hooks, "foo", 0);
    OA_CHECK(options.text("GameOptions", "PlayerName") == "");
    oa::boneyards::single_edit_set_text(edit, "Zed");
    ui_read_player_options(options, hooks, {}, 1);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)).empty());

    oa::boneyards::single_edit_set_text(edit, "Zed");
    ui_read_player_options(options, hooks, "June", 0);
    OA_CHECK(options.text("GameOptions", "PlayerName") == "Zed");
    ui_read_player_options(options, hooks, "June", 2);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "June");
    ui_read_player_options(options, hooks, "12345678901234567", 255);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "1234567890123456");
    OA_CHECK(options.text("GameOptions", "PlayerName") == "Zed");
    ui_read_player_options(options, hooks, std::string_view("\0unused", 7), 1);
    OA_CHECK(std::string_view(oa::boneyards::single_edit_text(edit)) == "Zed");
    for (const auto& item : load_name_cases) {
        oa::boneyards::single_edit_set_text(edit, "");
        ui_read_player_options(options, hooks, {}, item.read);
        char expected[64]{};
        for (const auto& byte :
             std::span(load_name_changes).subspan(item.first_change, item.change_count))
            expected[byte.offset] = static_cast<char>(byte.value);
        const auto& assign = load_name_calls[item.first_call + 3];
        OA_CHECK(assign.called == load_name_calls_assign);
        OA_CHECK(
            std::string_view(oa::boneyards::single_edit_text(edit)) ==
            std::string_view(
                expected + assign.arguments[2].offset,
                static_cast<std::size_t>(assign.arguments[3].offset)
            )
        );
    }
    oa::boneyards::window_destroy(&edit->base);
}

namespace browser_tests {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::frontend;

/// The published words of a listed game, by the core's names.
GameRules rules(
    uint8_t stored_mark, uint8_t players, uint8_t flags, uint8_t flags_hi, uint16_t version = 17
) {
    GameRules result{};
    result.version = version;
    result.stored_mark = stored_mark;
    std::memcpy(result.stored_text, "3.2AA", 6);
    result.block_after_stored_text[0] = 0x42;
    result.block_after_stored_text[1] = 0x18;
    result.unit_modulus_low = 0xabcd;
    result.session_flags = players;
    result.flags = flags;
    result.flags_hi = flags_hi;
    return result;
}

ListedGame example() {
    ListedGame game{};
    std::memcpy(game.game, "Game0", sizeof "Game0");
    std::memcpy(game.host, "Host!", sizeof "Host!");
    std::memcpy(game.map, "Coast", sizeof "Coast");
    game.description = rules(21, 7, 0, 0);
    game.instance = {{9, 8, 7, 6}};
    return game;
}

/// One call the game list made: which service, the control's name and
/// class or the caption's text and style. `copied` keeps a caption's
/// characters, since the text may sit in the routine's own frame.
struct Event {
    std::string service{};
    std::string name{};
    const char* kind{};
    const char* text{};
    int32_t style{};
    std::string copied{};
};

/// The game's English text for a listed game of another version.
constexpr const char* english_version_text =
    "You do not have a compatible version for this game.\\nYour version = %s (%i).\\nCreator "
    "version = %s (%i).";

struct Browser {
    static constexpr oa_ref32 rows_ref = 31;
    static constexpr oa_ref32 first_table_ref = 40;

    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    GameListScreen screen{};
    KingdomsListBox rows{};
    std::unique_ptr<GameDescriptions> table = std::make_unique<GameDescriptions>();
    KingdomsWindow control{};
    KingdomsPlayerInfo info{};
    FrontendBootState frontend{};
    FrontendBootHooks menus{};
    GameListHooks hooks{};
    platform::Options options{};
    PlayerNameHooks name{};
    oa::netgame::WireRules wire{};
    GameList list{screen, *game, frontend, menus, options, name, hooks, wire};
    std::string calls{};
    std::string memory{};
    std::string asked{};
    std::string join_classes{};
    std::vector<Event> trace{};
    std::string label{};
    const char* source{};
    const char* edit{"ABCDEFGHIJKLMNOPQR"};
    const char* version_format{english_version_text};
    std::vector<ListedGame> listed{};
    int32_t count{4};
    int32_t result{};
    uint8_t online{};
    uint8_t available{};
    uint8_t disc{};
    int32_t last_kind{};
    GameListReply reply{};
    bool reject_first{};
    bool hide_creon{};
    bool hide_join{};
    int32_t launch_reads{};
    std::vector<std::unique_ptr<KingdomsGroupBox>> items{};

    static Browser& get(void* context) { return *static_cast<Browser*>(context); }

    Browser() {
        wire.join_version_word = 17;
        game->local_seat = 3;
        game->players[3].player_info = 51;
        info.flags_hi = 0xd3;
        screen.rows = rows_ref;
        screen.descriptions = first_table_ref;
        (*table)[0] = example();
        rows.item_count = 1;
        control.left = 39;
        control.top = 51;
        control.state_count = 3;
        name.context = this;
        name.text = [](void* c) { return get(c).edit; };
        hooks.context = this;
        hooks.list_box = [](void* c, oa_ref32 ref) -> KingdomsListBox& {
            OA_CHECK(ref == rows_ref);
            return get(c).rows;
        };
        hooks.descriptions = [](void* c, oa_ref32 ref) -> GameDescriptions& {
            OA_CHECK(ref == get(c).screen.descriptions && ref != 0);
            return *get(c).table;
        };
        hooks.allocate_descriptions = [](void* c) {
            auto& b = get(c);
            b.table = std::make_unique<GameDescriptions>();
            b.memory += "allocate ";
            b.trace.push_back({"allocate"});
            return static_cast<oa_ref32>(b.screen.descriptions + 1);
        };
        hooks.release_descriptions = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == get(c).screen.descriptions);
            get(c).memory += "release ";
            get(c).trace.push_back({"release"});
        };
        hooks.online = [](void* c) {
            ++get(c).launch_reads;
            return get(c).online;
        };
        hooks.search = [](void* c, const char* address) {
            OA_CHECK(address == get(c).screen.address);
            get(c).calls += "search ";
            get(c).trace.push_back({"search"});
        };
        hooks.enumerate =
            [](void* c, KingdomsGame& current, GameDescriptions& found, int32_t mode) {
                auto& b = get(c);
                OA_CHECK(b.game.get() == &current && mode == 0);
                OA_CHECK(&found == b.table.get() && sizeof(found) == 100352);
                b.calls += "enumerate ";
                b.trace.push_back({"enumerate"});
                if (!b.listed.empty()) {
                    for (std::size_t i = 0; i < b.listed.size(); ++i)
                        found[i] = b.listed[i];
                    return static_cast<int32_t>(b.listed.size());
                }
                for (int32_t i = 0; i < b.count; ++i) {
                    found[i] = example();
                    found[i].game[4] = static_cast<char>('0' + i);
                }
                found[b.reject_first ? 0 : 1].description.version = 18;
                found[2].description.stored_mark = 22;
                return b.count;
            };
        hooks.clear = [](void* c, KingdomsListBox& box) {
            auto& b = get(c);
            OA_CHECK(&box == &b.rows);
            b.items.clear();
            box.item_count = 0;
            box.selection = 0;
            b.calls += "clear ";
            b.trace.push_back({"clear"});
        };
        hooks.load_row = [](void*) { return std::make_unique<KingdomsGroupBox>(); };
        hooks.name_row = [](void* c, KingdomsGroupBox&, const char* row) {
            get(c).calls += std::string(row) + " ";
        };
        hooks.find = [](
                         void* c, KingdomsWindow& owner, const char* key, const char* kind
                     ) -> KingdomsWindow* {
            auto& b = get(c);
            b.label = key;
            b.trace.push_back({"find", key, kind});
            if (b.label == "Join") {
                OA_CHECK(&owner == &b.screen.window);
                b.join_classes += kind ? string_view(kind) : string_view("none");
                b.join_classes += " ";
                if (b.hide_join)
                    return nullptr;
            } else if (b.label == "Name") {
                OA_CHECK(!kind);
            } else {
                OA_CHECK(kind && string_view(kind) == "Static");
                OA_CHECK(
                    (&owner != &b.screen.window) == (b.label == "GameName" || b.label == "HostName")
                );
            }
            if (b.hide_creon && b.label == "CreonAllowed")
                return nullptr;
            return &b.control;
        };
        hooks.state_text =
            [](void* c, KingdomsStatic& target, int32_t state, const char* text, int32_t style) {
                OA_CHECK(&target == &get(c).control && state == 1 && style == 1);
                get(c).calls += get(c).label + "=" + text + " ";
            };
        hooks.append = [](void* c, KingdomsListBox& box, std::unique_ptr<KingdomsGroupBox> item) {
            ++box.item_count;
            get(c).items.push_back(std::move(item));
            get(c).calls += "add ";
        };
        hooks.select = [](void* c, KingdomsListBox& box, int32_t index) {
            OA_CHECK(index == 0 && box.item_count > 0);
            box.selection = index;
            get(c).calls += "select ";
        };
        hooks.set_state = [](void* c, KingdomsButton& button, int32_t state) {
            auto& b = get(c);
            OA_CHECK(&b.control == &button && b.label == "Join");
            if (state >= 0 && state < button.state_count)
                button.state_index = state;
            b.calls += "Join=" + std::to_string(state) + " ";
            b.trace.push_back({"state", "Join", nullptr, nullptr, state});
        };
        hooks.caption = [](void* c, KingdomsStatic& target, const char* text, int32_t style) {
            auto& b = get(c);
            OA_CHECK(&target == &b.control);
            b.calls += b.label + "=" + text + " ";
            b.trace.push_back({"caption", b.label, nullptr, text, style, text});
        };
        hooks.lookup = [](void* c, const char* key) {
            get(c).trace.push_back({"lookup", key, nullptr, key});
            if (string_view(key) == "NOT_A_COMPATIBLE_VERSION")
                return get(c).version_format;
            return key;
        };
        hooks.named = [](void* c, oa_ref32 ref, const char* key) {
            OA_CHECK(ref == 27);
            get(c).asked += std::string(key) + " ";
            return string_view(get(c).source) == key;
        };
        hooks.player = [](void* c, oa_ref32 ref) -> KingdomsPlayerInfo& {
            OA_CHECK(ref == 51);
            return get(c).info;
        };
        hooks.focus = [](void* c, KingdomsWindow* edit_box) {
            OA_CHECK(get(c).label == "Name" && edit_box == &get(c).control);
            get(c).calls += "focus ";
        };
        hooks.notice = [](void* c, const char* text, int32_t kind, GameListReply action) {
            auto& b = get(c);
            b.last_kind = kind;
            b.reply = action;
            b.calls += text;
        };
        hooks.ask_address = [](void* c) { get(c).calls += "address"; };
        hooks.expansion = [](void* c) {
            get(c).calls += "expansion ";
            return get(c).available;
        };
        hooks.ask_password = [](void* c, uint16_t password) {
            OA_CHECK(password == 0x1842);
            get(c).calls += "password";
        };
        hooks.clear_launch = [](void* c) { get(c).calls += "reset "; };
        hooks.check_media = [](void* c) {
            get(c).calls += "media ";
            return get(c).available;
        };
        hooks.base_disc = [](void* c) {
            get(c).calls += "base ";
            return get(c).disc;
        };
        hooks.expansion_disc = [](void* c) -> uint8_t {
            get(c).calls += "disc ";
            return 0;
        };
        hooks.host = [](void* c) {
            OA_CHECK(get(c).options.text("GameOptions", "PlayerName") == "ABCDEFGHIJKLMNOP");
            get(c).calls += "host";
        };
        hooks.press = [](void* c, KingdomsButton& button, uint32_t kind, int32_t x, int32_t y) {
            OA_CHECK(&button == &get(c).control && x == 39 && y == 51);
            get(c).calls += std::to_string(kind) + " ";
        };
        hooks.connected = [](void* c) { return get(c).available; };
        hooks.connect = [](void* c, int32_t mode) {
            OA_CHECK(mode == 0);
            get(c).calls += "connect";
        };
        menus.context = this;
        menus.explain_join = [](void* c,
                                uint32_t a,
                                uint32_t b,
                                uint32_t d,
                                uint32_t e,
                                uint32_t seat,
                                int32_t expansion) {
            OA_CHECK(a == 9 && b == 8 && d == 7 && e == 6 && seat == 3);
            get(c).calls += "join " + std::to_string(expansion) + " ";
            return get(c).result;
        };
        menus.open_battle = [](void* c, BattleMenu* menu, int32_t kind, int32_t flag) {
            OA_CHECK(menu == get(c).frontend.battle_menu.get() && kind == 1 && flag == 0);
            OA_CHECK(!get(c).options.text("GameOptions", "PlayerName"));
            get(c).calls += "battle";
        };
        menus.construct_menu = [](void* c, MainMenu*, const char* file, int32_t mode) {
            OA_CHECK(string_view(file) == "MainMenu1.gui" && mode == 1);
            get(c).calls += "menu ";
        };
        menus.choose_skirmish = [](void* c, MainMenu* menu) {
            OA_CHECK(menu->methods == &main_menu_methods());
            get(c).calls += "choose";
        };
    }

    void click(const char* key, uint32_t kind = 1) {
        calls.clear();
        asked.clear();
        join_classes.clear();
        trace.clear();
        source = key;
        ui_handle_game_list_clicks(list, {kind, 27});
    }

    GameRules& description() { return (*table)[rows.selection].description; }
};

enum CopyRulesBuffer : int8_t { copy_rules_target, copy_rules_row };

struct CopyRulesCase {
    oa::test::Ref out{};
    oa::test::Ref source{};
    /// Index into copy_rules_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& copy_rules_cases = reference_file.cases<CopyRulesCase, 1>("copy_rules");
inline const auto& copy_rules_changes = reference_file.changes<14>("copy_rules");

enum JoinModeBuffer : int8_t { join_mode_info, join_mode_online };

struct JoinModeCase {
    oa::test::Ref rule{};
    uint8_t info_bytes_per_player{};
    uint8_t info_players{};
    uint8_t online_mode{};
    uint8_t result{};
};

inline const auto& join_mode_cases = reference_file.cases<JoinModeCase, 5>("join_mode");

enum NoListBuffer : int8_t { no_list_box };

struct NoListCase {
    oa::test::Ref self{};
    oa::test::Ref box_rows{};
};

inline const auto& no_list_cases = reference_file.cases<NoListCase, 1>("no_list");

enum NoItemsBuffer : int8_t { no_items_box, no_items_rows };

struct NoItemsCase {
    oa::test::Ref self{};
    oa::test::Ref box_rows{};
    int32_t rows_count{};
};

inline const auto& no_items_cases = reference_file.cases<NoItemsCase, 1>("no_items");

enum JoinRoomBuffer : int8_t {
    join_room_box,
    join_room_rows,
    join_room_games,
    join_room_game,
    join_room_room
};

struct JoinRoomCase {
    oa::test::Ref self{};
    oa::test::Ref box_rows{};
    oa::test::Ref box_games{};
    uint8_t game_seat{};
    /// Index into join_room_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into join_room_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum JoinRoomCalled : uint8_t {
    join_room_calls_join,
    join_room_calls_allocate,
    join_room_calls_battle,
    join_room_calls_save
};

inline const auto& join_room_cases = reference_file.cases<JoinRoomCase, 1>("join_room");
inline const auto& join_room_changes = reference_file.changes<1>("join_room");
inline const auto& join_room_calls = reference_file.calls<JoinRoomCalled, 6, 4>("join_room");

enum AddressClickBuffer : int8_t {
    address_click_box,
    address_click_event,
    address_click_button,
    address_click_text,
    address_click_address
};

struct AddressClickCase {
    oa::test::Ref self{};
    oa::test::Ref click{};
    int32_t event_kind{};
    oa::test::Ref event_source{};
    oa::test::Ref button_name{};
    /// Index into address_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AddressClickCalled : uint8_t { address_click_calls_allocate, address_click_calls_address };

inline const auto& address_click_cases = reference_file.cases<AddressClickCase, 1>("address_click");
inline const auto& address_click_calls =
    reference_file.calls<AddressClickCalled, 1, 2>("address_click");

void check_description() {
    Browser b;
    b.description() = rules(21, 7, 78, 8);
    KingdomsPlayerInfo copy{};
    std::memset(&copy, 0x77, sizeof copy);
    ui_copy_game_rules(copy, (*b.table)[0]);
    OA_CHECK(copy.version == 17 && copy.stored_mark == 21);
    OA_CHECK(string_view(copy.stored_text) == "3.2AA");
    OA_CHECK(copy.block_after_stored_text[0] == 0x42 && copy.block_after_stored_text[1] == 0x18);
    OA_CHECK(copy.unit_modulus_low == 0xabcd && copy.session_flags == 7);
    OA_CHECK(copy.flags == 78 && copy.flags_hi == 8);
    OA_CHECK(copy.colour == 0x77 && copy.block_after_copied_word[1] == 0x77);
    for (const auto& item : copy_rules_cases) {
        // The recorded target is a whole player information block of zeros.
        KingdomsPlayerInfo expected{};
        static_assert(sizeof expected == 156);
        auto* bytes = reinterpret_cast<unsigned char*>(&expected);
        for (const auto& byte :
             std::span(copy_rules_changes).subspan(item.first_change, item.change_count)) {
            OA_CHECK(byte.buffer == item.out.buffer);
            bytes[byte.offset] = byte.value;
        }
        KingdomsPlayerInfo target{};
        ui_copy_game_rules(target, (*b.table)[0]);
        OA_CHECK(std::memcmp(&target, &expected, sizeof expected) == 0);
    }
    for (const auto& item : join_mode_cases) {
        KingdomsPlayerInfo info{};
        info.stored_mark = item.info_bytes_per_player;
        info.session_flags = item.info_players;
        b.online = item.online_mode;
        OA_CHECK(static_cast<int>(ui_can_join_game(info, b.hooks)) == item.result);
    }
    OA_CHECK(b.launch_reads == 4);
}

void check_rows() {
    Browser b;
    b.click("Update");
    const std::string summary =
        "Game=Game0 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=7 GameStatus=Open ScriptedStatus=Yes CreonAllowed=Not Allowed ";
    OA_CHECK(
        b.calls == "search enumerate clear Line0 GameName=Game0 HostName=Host! add Line1 "
                   "GameName=Game3 HostName=Host! add select " +
                       summary + "Join=2 "
    );
    OA_CHECK(b.rows.item_count == 2 && b.rows.selection == 0 && b.control.state_index == 2);
    OA_CHECK(b.join_classes == "Button " && b.memory == "release allocate ");
    OA_CHECK(b.screen.descriptions == Browser::first_table_ref + 1);
    OA_CHECK(string_view((*b.table)[1].game) == "Game3");
    OA_CHECK(string_view((*b.table)[2].game) == "Game3");
    b.click("GameList", 1);
    OA_CHECK(b.calls == summary);
    b.click("GameList", 2);
    OA_CHECK(b.calls == summary + "1 200 " && b.join_classes == "none ");
    b.hide_join = true;
    b.click("GameList", 2);
    OA_CHECK(b.calls == summary);
    b.hide_join = false;
    b.click("GameList", 3);
    OA_CHECK(b.calls.empty());
    b.rows.selection = 1;
    b.description() = rules(21, 15, 78, 10);
    ui_describe_game_rules(b.list);
    OA_CHECK(
        b.calls == "Game=Game3 Host=Host! MapName=Coast MonarchDeath=Game Ends LOS=On Mapping=On "
                   "NumPlayers=15 GameStatus=Closed ScriptedStatus=No CreonAllowed=Allowed "
    );
    b.rows.selection = 0;
    b.description() = rules(22, 3, 2, 0);
    b.click("GameList");
    OA_CHECK(
        b.calls ==
        "Game=Game0 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=On "
        "NumPlayers=3 GameStatus=3.2AA ScriptedStatus=Yes CreonAllowed=Not Allowed "
    );
    b.description() = rules(21, 16, 4, 8);
    b.click("GameList");
    OA_CHECK(
        b.calls ==
        "Game=Game0 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=On Mapping=Off "
        "NumPlayers=0 GameStatus=Boneyards ScriptedStatus=Yes CreonAllowed=Allowed "
    );
    b.description() = rules(21, 1, 1, 1);
    b.hide_creon = true;
    b.click("GameList");
    OA_CHECK(
        b.calls == "Game=Game0 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off "
                   "Mapping=Off NumPlayers=1 GameStatus=Open ScriptedStatus=Yes "
    );
    b.hide_creon = false;
    b.count = 1;
    b.click("Update");
    OA_CHECK(
        b.calls == "search enumerate clear Line0 GameName=Game0 HostName=Host! add select " +
                       summary + "Join=2 "
    );
    b.reject_first = true;
    b.count = 2;
    b.click("Update");
    OA_CHECK(b.rows.item_count == 1 && string_view((*b.table)[0].game) == "Game1");
    OA_CHECK(
        b.calls ==
        "search enumerate clear Line0 GameName=Game1 HostName=Host! add select Game=Game1 "
        "Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off NumPlayers=7 "
        "GameStatus=Open ScriptedStatus=Yes CreonAllowed=Not Allowed Join=2 "
    );
    b.count = 1;
    b.click("Update");
    OA_CHECK(
        b.calls == "search enumerate clear Join=0 Game= Host= MapName= MonarchDeath= LOS= Mapping= "
                   "NumPlayers= GameStatus= ScriptedStatus= CreonAllowed= "
    );
    OA_CHECK(b.join_classes == "none ");
    b.count = 0;
    b.click("Update");
    OA_CHECK(
        b.calls == "search enumerate clear Join=0 Game= Host= MapName= MonarchDeath= LOS= Mapping= "
                   "NumPlayers= GameStatus= ScriptedStatus= CreonAllowed= "
    );
    OA_CHECK(b.rows.item_count == 0 && b.control.state_index == 0);
    b.click("GameList");
    OA_CHECK(b.calls.empty());
    for (const auto& item : no_items_cases) {
        b.rows.item_count = item.rows_count;
        ui_describe_game_rules(b.list);
        OA_CHECK(b.calls.empty());
    }
    for (const auto& item : no_list_cases) {
        OA_CHECK(item.box_rows.buffer == -1 && item.box_rows.offset == 0);
        b.screen.rows = 0;
        const auto descriptions = b.screen.descriptions;
        b.memory.clear();
        ui_fill_game_summary(b.list);
        OA_CHECK(b.screen.descriptions == descriptions && b.calls.empty() && b.memory.empty());
    }
    b.screen.rows = 0;
    b.click("Update");
    OA_CHECK(b.calls.empty());
}

void check_join() {
    Browser b;
    for (const auto& item : join_room_cases) {
        Browser room;
        room.game->local_seat = item.game_seat;
        room.description().flags = 78;
        room.description().flags_hi = 8;
        const auto& join = join_room_calls[item.first_call];
        OA_CHECK(join.called == join_room_calls_join);
        room.result = static_cast<int32_t>(join.result.offset);
        ui_show_join_error(room.list);
        OA_CHECK(room.calls == "join 1 battle");
        OA_CHECK(room.screen.window.close == join_room_changes[item.first_change].value);
        OA_CHECK(room.options.text("GameOptions", "PlayerName") == "ABCDEFGHIJKLMNOP");
    }
    b.click("Watch");
    OA_CHECK(b.calls.empty() && b.info.flags_hi == 0xd3);
    b.click("join");
    OA_CHECK(b.calls.empty());
    b.edit = "";
    b.click("Join");
    OA_CHECK(
        b.calls == "focus YOU_MUST_ENTER_YOUR_NAME" && b.last_kind == 1 &&
        b.reply == GameListReply::none
    );
    OA_CHECK(b.info.flags_hi == 0xd3);
    b.edit = "Z";
    b.click("Join");
    OA_CHECK(b.calls == "join 0 ERROR_JOINING_GAME" && string_view(b.frontend.player_name) == "Z");
    b.info.flags_hi = 0xd3;
    b.edit = "ABCDEFGHIJKLMNOPQR";
    b.description().stored_mark = 3;
    b.click("Join");
    // The program's notice for the game's English text and a listed game
    // that publishes 3.2AA and 3.
    OA_CHECK(
        b.calls ==
        "You do not have a compatible version for this game.\\nYour version = 4.0BB (21).\\n"
        "Creator version = 3.2AA (3)."
    );
    OA_CHECK(b.last_kind == 1 && b.reply == GameListReply::none);
    OA_CHECK(string_view(b.frontend.player_name) == "ABCDEFGHIJKLMNOP" && b.info.flags_hi == 0xd2);
    OA_CHECK(b.asked == "Update EnterTCPIPAddress Join Watch ");
    b.source = "Watch";
    b.calls.clear();
    // Only an exact name passes the test, so Watch is never the clicked
    // control inside the Join arm; a test that answers it still sets the bit.
    b.hooks.named = [](void* c, oa_ref32, const char* key) {
        Browser::get(c).asked += std::string(key) + " ";
        return string_view(key) == "Join" || string_view(key) == "Watch";
    };
    b.info.flags_hi = 0xd2;
    b.click("Join");
    OA_CHECK(b.info.flags_hi == 0xd3);
    b.hooks.named = [](void* c, oa_ref32 ref, const char* key) {
        OA_CHECK(ref == 27);
        Browser::get(c).asked += std::string(key) + " ";
        return string_view(Browser::get(c).source) == key;
    };
    b.info.flags_hi = 0xd3;
    b.click("Join");
    OA_CHECK(b.info.flags_hi == 0xd2);
    b.version_format = "%s %u / %s %d 100%%! %q %i";
    b.click("Join");
    OA_CHECK(b.calls == "4.0BB 21 / 3.2AA 3 100%! %q %i");
    b.version_format = "%s %x %i";
    b.click("Join");
    OA_CHECK(b.calls == "4.0BB %x 21");
    b.version_format = "plain";
    b.click("Join");
    OA_CHECK(b.calls == "plain");
    b.description().stored_text[5] = 'Z';
    b.description().block_after_stored_text[0] = 0;
    b.version_format = "%s %d %s.";
    b.click("Join");
    OA_CHECK(b.calls == "4.0BB 21 3.2AAZ.");
    b.description() = rules(3, 7, 0, 0);
    b.description().stored_mark = 21;
    b.description().flags_hi = 1;
    b.click("Join");
    OA_CHECK(b.calls == "join 0 ERROR_JOINING_GAME");
    b.description().flags_hi = 5;
    b.click("Join");
    OA_CHECK(b.calls == "password");
    b.description().flags_hi = 9;
    b.click("Join");
    OA_CHECK(b.calls == "expansion NEED_EXPANSION_TO_PLAY");
    b.description().flags_hi = 2;
    b.click("Join");
    OA_CHECK(b.calls == "GAME_LOCKED_OR_IN_PROGRESS");
    b.description().flags_hi = 0;
    b.description().session_flags = 128;
    b.click("Join");
    OA_CHECK(b.calls == "GAME_LOCKED_OR_IN_PROGRESS");
    b.description().session_flags = 7;
    b.description().flags_hi = 4;
    b.click("Join");
    OA_CHECK(b.calls == "password");
    b.description().flags_hi = 8;
    b.click("Join");
    OA_CHECK(b.calls == "expansion NEED_EXPANSION_TO_PLAY");
    b.calls.clear();
    ui_show_join_error(b.list);
    OA_CHECK(
        b.calls == "join 1 ERROR_JOINING_GAME" && b.last_kind == 1 &&
        b.reply == GameListReply::refresh
    );
    OA_CHECK(!b.frontend.battle_menu && !b.screen.window.close);
    b.description().flags_hi = 0;
    b.click("Join");
    OA_CHECK(b.calls == "join 0 ERROR_JOINING_GAME");
    b.description().flags_hi = 8;
    b.available = 1;
    b.result = 256;
    b.click("Join");
    OA_CHECK(b.calls == "expansion join 1 battle" && b.screen.window.close == 1);
    OA_CHECK(b.options.text("GameOptions", "PlayerName") == "ABCDEFGHIJKLMNOP");
}

void check_routes() {
    Browser b;
    for (const auto& item : address_click_cases) {
        b.click("EnterTCPIPAddress", static_cast<uint32_t>(item.event_kind));
        const auto& last = address_click_calls[item.first_call + item.call_count - 1];
        OA_CHECK(last.called == address_click_calls_address && b.calls == "address");
    }
    b.click("Mplayer");
    OA_CHECK(b.calls == "LAUNCH_MPLAYER" && b.last_kind == 4 && b.reply == GameListReply::launch);
    b.click("Boneyards");
    OA_CHECK(
        b.calls == "NOT_CONNECTED_TO_INTERNET" && b.last_kind == 4 &&
        b.reply == GameListReply::connect
    );
    OA_CHECK(!b.screen.window.close);
    b.click("HostGame");
    OA_CHECK(b.calls == "media host");
    b.available = 1;
    b.click("HostGame");
    OA_CHECK(b.calls == "media base disc host");
    b.disc = 1;
    b.click("HostGame");
    OA_CHECK(b.calls == "media base host");
    b.click("Boneyards");
    OA_CHECK(b.calls == "connect" && b.screen.window.close == 1);
    Browser back;
    back.click("MainMenu");
    OA_CHECK(back.calls == "reset menu choose" && back.screen.window.close == 1);
    OA_CHECK(back.options.text("GameOptions", "PlayerName") == "ABCDEFGHIJKLMNOP");
}

enum FillNoneBuffer : int8_t {
    fill_none_screen,
    fill_none_rows,
    fill_none_old,
    fill_none_games,
    fill_none_join,
    fill_none_label,
    fill_none_methods
};

struct FillNoneCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref screen_rows{};
    oa::test::Ref screen_descriptions{};
    oa::test::Ref label_methods{};
    uint32_t methods_set{};
    bool current_written{};
    uint32_t current_after{};
    /// Index into fill_none_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_none_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FillNoneCalled : uint8_t {
    fill_none_calls_search,
    fill_none_calls_release_named,
    fill_none_calls_allocate_named,
    fill_none_calls_enumerate,
    fill_none_calls_clear,
    fill_none_calls_join_version,
    fill_none_calls_find,
    fill_none_calls_set_state,
    fill_none_calls_set_caption
};

inline const auto& fill_none_cases = reference_file.cases<FillNoneCase, 1>("fill_none");
inline const auto& fill_none_changes = reference_file.changes<37>("fill_none");
inline const auto& fill_none_calls = reference_file.calls<FillNoneCalled, 3, 30>("fill_none");

enum DescribeOneBuffer : int8_t {
    describe_one_screen,
    describe_one_rows,
    describe_one_games,
    describe_one_online,
    describe_one_label,
    describe_one_methods,
    describe_one_text
};

struct DescribeOneCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref screen_rows{};
    oa::test::Ref screen_descriptions{};
    int32_t rows_count{};
    uint8_t online_mode{};
    oa::test::Ref label_methods{};
    uint32_t methods_set{};
    /// Index into describe_one_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DescribeOneCalled : uint8_t {
    describe_one_calls_selection,
    describe_one_calls_find,
    describe_one_calls_lookup,
    describe_one_calls_set_caption
};

inline const auto& describe_one_cases = reference_file.cases<DescribeOneCase, 5>("describe_one");
inline const auto& describe_one_calls =
    reference_file.calls<DescribeOneCalled, 3, 133>("describe_one");

enum HostClickBuffer : int8_t {
    host_click_screen,
    host_click_event,
    host_click_button,
    host_click_form
};

struct HostClickCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref click{};
    int32_t event_kind{};
    oa::test::Ref event_source{};
    /// Index into host_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HostClickCalled : uint8_t {
    host_click_calls_named,
    host_click_calls_media,
    host_click_calls_base_disc,
    host_click_calls_expansion_disc,
    host_click_calls_save_name,
    host_click_calls_allocate,
    host_click_calls_host_form
};

inline const auto& host_click_cases = reference_file.cases<HostClickCase, 3>("host_click");
inline const auto& host_click_calls = reference_file.calls<HostClickCalled, 2, 30>("host_click");

/// A listed game as the recorded enumeration wrote it.
ListedGame listed_row(uint16_t version, uint8_t mark, const char* name) {
    ListedGame row{};
    std::memcpy(row.game, name, std::strlen(name) + 1);
    std::memcpy(row.host, "Host!", sizeof "Host!");
    row.description.version = version;
    row.description.stored_mark = mark;
    return row;
}

// Three listed games, all rejected: the table closes up over each one and
// the ten summary labels are blanked.
void check_fill_replay() {
    constexpr const char* blanked[] = {
        "Game",
        "Host",
        "MapName",
        "MonarchDeath",
        "LOS",
        "Mapping",
        "NumPlayers",
        "GameStatus",
        "ScriptedStatus",
        "CreonAllowed"
    };
    for (const auto& item : fill_none_cases) {
        Browser b;
        b.listed = {
            listed_row(18, 21, "Game0"), listed_row(17, 22, "Game1"), listed_row(18, 21, "Game2")
        };
        b.trace.clear();
        ui_fill_game_summary(b.list);
        std::vector<uint8_t> expected(4 * sizeof(ListedGame));
        bool descriptions_written = false;
        for (const auto& byte :
             std::span(fill_none_changes).subspan(item.first_change, item.change_count)) {
            if (byte.buffer == fill_none_games)
                expected[byte.offset] = byte.value;
            descriptions_written |= byte.buffer == fill_none_screen && byte.offset >= 0x149;
        }
        OA_CHECK(std::memcmp(b.table->data(), expected.data(), expected.size()) == 0);
        OA_CHECK(descriptions_written && b.screen.descriptions == Browser::first_table_ref + 1);
        std::size_t next = 0;
        std::size_t label = 0;
        for (const auto& call :
             std::span(fill_none_calls).subspan(item.first_call, item.call_count)) {
            if (call.called == fill_none_calls_join_version)
                continue;
            OA_CHECK(next < b.trace.size());
            if (next >= b.trace.size())
                break;
            const auto& seen = b.trace[next++];
            switch (call.called) {
            case fill_none_calls_search:
                OA_CHECK(seen.service == "search");
                break;
            case fill_none_calls_release_named:
                OA_CHECK(seen.service == "release");
                break;
            case fill_none_calls_allocate_named:
                OA_CHECK(seen.service == "allocate");
                OA_CHECK(call.arguments[1].offset == sizeof(GameDescriptions));
                break;
            case fill_none_calls_enumerate:
                OA_CHECK(seen.service == "enumerate" && call.arguments[2].offset == 0);
                break;
            case fill_none_calls_clear:
                OA_CHECK(seen.service == "clear");
                break;
            case fill_none_calls_find:
                OA_CHECK(seen.service == "find");
                if (call.arguments[2].buffer == -1) {
                    OA_CHECK(seen.name == "Join" && seen.kind == nullptr);
                } else {
                    OA_CHECK(label < std::size(blanked) && seen.name == blanked[label++]);
                    OA_CHECK(seen.kind && string_view(seen.kind) == "Static");
                }
                break;
            case fill_none_calls_set_state:
                OA_CHECK(seen.service == "state" && seen.style == call.arguments[1].offset);
                break;
            case fill_none_calls_set_caption:
                OA_CHECK(seen.service == "caption" && string_view(seen.text).empty());
                OA_CHECK(seen.style == call.arguments[2].offset);
                break;
            case fill_none_calls_join_version:
                break;
            }
        }
        OA_CHECK(next == b.trace.size() && label == std::size(blanked));
    }
}

// One selected game: the order of the controls, the text each gets and the
// style. The texts the program wrote on its own stack are stated as it
// wrote them for each case.
void check_describe_replay() {
    const GameRules published[] = {
        rules(21, 0x07, 0x4e, 0x08),
        rules(21, 0x13, 0x00, 0x02),
        rules(22, 0x0f, 0x40, 0x06),
        rules(21, 0x05, 0x30, 0x02),
        rules(21, 0x05, 0x30, 0x02)
    };
    const std::vector<string_view> stack_texts[] = {
        {"7"}, {"3"}, {"15", "3.2AA"}, {"5"}, {"5", "3.2AA"}
    };
    const char* summaries[] = {
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Ends LOS=On Mapping=On "
        "NumPlayers=7 GameStatus=Open ScriptedStatus=No CreonAllowed=Allowed ",
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=3 GameStatus=Boneyards ScriptedStatus=Yes CreonAllowed=Not Allowed ",
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=15 GameStatus=3.2AA ScriptedStatus=No CreonAllowed=Not Allowed ",
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=5 GameStatus=Closed ScriptedStatus=Yes CreonAllowed=Not Allowed ",
        "Game=Game1 Host=Host! MapName=Coast MonarchDeath=Game Continues LOS=Off Mapping=Off "
        "NumPlayers=5 GameStatus=3.2AA ScriptedStatus=Yes CreonAllowed=Not Allowed "
    };
    for (std::size_t i = 0; i < std::size(describe_one_cases); ++i) {
        const auto& item = describe_one_cases[i];
        Browser b;
        b.rows.item_count = item.rows_count;
        b.rows.selection = 1;
        auto& row = (*b.table)[1];
        row = example();
        std::memcpy(row.game, "Game1", sizeof "Game1");
        row.description = published[i];
        b.online = item.online_mode;
        b.calls.clear();
        b.trace.clear();
        ui_describe_game_rules(b.list);
        OA_CHECK(b.calls == summaries[i]);
        std::size_t next = 0;
        std::size_t stack = 0;
        const char* looked_up = nullptr;
        for (const auto& call :
             std::span(describe_one_calls).subspan(item.first_call, item.call_count)) {
            if (call.called == describe_one_calls_selection) {
                OA_CHECK(call.result.offset == b.rows.selection);
                continue;
            }
            OA_CHECK(next < b.trace.size());
            if (next >= b.trace.size())
                break;
            const auto& seen = b.trace[next++];
            switch (call.called) {
            case describe_one_calls_find:
                OA_CHECK(seen.service == "find" && seen.kind && string_view(seen.kind) == "Static");
                break;
            case describe_one_calls_lookup:
                OA_CHECK(seen.service == "lookup");
                looked_up = seen.text;
                break;
            case describe_one_calls_set_caption: {
                OA_CHECK(seen.service == "caption" && seen.style == call.arguments[2].offset);
                const auto& text = call.arguments[1];
                if (text.buffer == describe_one_games) {
                    const auto* table = reinterpret_cast<const char*>(b.table->data());
                    OA_CHECK(seen.text == table + text.offset);
                } else if (text.buffer == describe_one_text) {
                    OA_CHECK(seen.text == looked_up);
                } else {
                    OA_CHECK(text.buffer == -2 && stack < stack_texts[i].size());
                    if (stack < stack_texts[i].size())
                        OA_CHECK(seen.copied == stack_texts[i][stack]);
                    ++stack;
                }
                break;
            }
            case describe_one_calls_selection:
                break;
            }
        }
        OA_CHECK(next == b.trace.size() && stack == stack_texts[i].size());
    }
}

// The host button: the disc checks in the program's order and conditions,
// then the name saved and the form opened.
void check_host_replay() {
    for (const auto& item : host_click_cases) {
        Browser b;
        std::string expected;
        std::size_t asked = 0;
        for (const auto& call :
             std::span(host_click_calls).subspan(item.first_call, item.call_count)) {
            switch (call.called) {
            case host_click_calls_named:
                ++asked;
                break;
            case host_click_calls_media:
                b.available = static_cast<uint8_t>(call.result.offset);
                expected += "media ";
                break;
            case host_click_calls_base_disc:
                b.disc = static_cast<uint8_t>(call.result.offset);
                expected += "base ";
                break;
            case host_click_calls_expansion_disc:
                expected += "disc ";
                break;
            case host_click_calls_save_name:
                OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == 0);
                break;
            case host_click_calls_host_form:
                expected += "host";
                break;
            case host_click_calls_allocate:
                break;
            }
        }
        b.click("HostGame", static_cast<uint32_t>(item.event_kind));
        OA_CHECK(b.calls == expected);
        OA_CHECK(asked == 5 && b.asked == "Update EnterTCPIPAddress Join MainMenu HostGame ");
    }
}

// The game's own English text, read from the installed game when there is one.
void check_installed_version_text() {
    const auto folder = oa::test::kingdoms_game_directory();
    if (folder.empty()) {
        std::puts("skip: the installed version notice needs OA_KINGDOMS_GAME_DIR");
        return;
    }
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const auto file = store.read_if_present("translate/messages.tdf");
    OA_CHECK(file.has_value());
    if (!file)
        return;
    const std::string text(file->bytes.begin(), file->bytes.end());
    const std::string key = "NOT_A_COMPATIBLE_VERSION";
    const auto at = text.find(key);
    OA_CHECK(at != std::string::npos);
    if (at == std::string::npos)
        return;
    auto start = text.find('=', at + key.size());
    const auto end = text.find(';', start);
    OA_CHECK(start != std::string::npos && end != std::string::npos);
    if (start == std::string::npos || end == std::string::npos)
        return;
    ++start;
    while (start < end && (text[start] == ' ' || text[start] == '\t'))
        ++start;
    const std::string format = text.substr(start, end - start);
    OA_CHECK(format == english_version_text);
    Browser b;
    b.version_format = format.c_str();
    b.description().stored_mark = 3;
    b.click("Join");
    OA_CHECK(
        b.calls ==
        "You do not have a compatible version for this game.\\nYour version = 4.0BB (21).\\n"
        "Creator version = 3.2AA (3)."
    );
}

} // namespace browser_tests

void expect_named_end(
    string_view name, std::source_location where = std::source_location::current()
) {
    oa::test::expect_not_implemented(
        name, [&] { oa::kingdoms::ui::frontend::not_implemented(name); }, where
    );
}

} // namespace

void check_profiles();
void check_screens();
void check_options();
void check_startup();

int main() {
    check_wait();
    check_player_options();
    browser_tests::check_description();
    browser_tests::check_rows();
    browser_tests::check_join();
    browser_tests::check_routes();
    browser_tests::check_fill_replay();
    browser_tests::check_describe_replay();
    browser_tests::check_host_replay();
    browser_tests::check_installed_version_text();
    check_profiles();
    check_screens();
    check_options();
#ifdef __linux__
    // The remaining cases deliberately abort child processes. Keep the
    // kernel from sending their core images to the desktop crash reporter.
    pthread_atfork(nullptr, nullptr, [] { prctl(PR_SET_DUMPABLE, 0); });
#endif
    check_startup();
    expect_named_end("ui_open_map_chooser");
    expect_named_end("ui_submit_help_line");
    expect_named_end("ui_bind_visual_options");
    return oa::test::check_exit_status();
}
