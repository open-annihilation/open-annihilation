// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle menu, session descriptions and player colours.
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/netgame/lobby.hpp"
#include "oa/netgame/transport/session.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::lobby;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/netgame/lobby/tests/cases/battle_room_test.txt"};

enum AddressClickBuffer : int8_t { address_click_form, address_click_click, address_click_edit, address_click_data };

struct AddressClickCase {
    const char* name{};
    oa::test::Ref in_form{};
    oa::test::Ref in_click{};
    oa::test::Ref form_edit{};
    oa::test::Ref click_source{};
    oa::test::Ref edit_chars{};
    uint32_t edit_length{};
    uint32_t edit_capacity{};
    uint8_t data_bytes_in[64]{};
    /// Index into address_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into address_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AddressClickCalled : uint8_t { address_click_calls_named, address_click_calls_find, address_click_calls_copy, address_click_calls_save, address_click_calls_open };

inline const auto& address_click_cases = reference_file.cases<AddressClickCase, 3>("address_click");
inline const auto& address_click_changes = reference_file.changes<2>("address_click");
inline const auto& address_click_calls = reference_file.calls<AddressClickCalled, 3, 9>("address_click");

enum AddressValueBuffer : int8_t { address_value_form, address_value_edit, address_value_data, address_value_scratch };

struct AddressValueCase {
    const char* name{};
    oa::test::Ref in_form{};
    uint32_t load{};
    oa::test::Ref form_edit{};
    oa::test::Ref edit_chars{};
    uint32_t edit_length{};
    uint32_t edit_capacity{};
    uint8_t data_bytes_in[64]{};
    /// Index into address_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into address_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AddressValueCalled : uint8_t { address_value_calls_begin, address_value_calls_option, address_value_calls_copy, address_value_calls_reserve, address_value_calls_display, address_value_calls_end };

inline const auto& address_value_cases = reference_file.cases<AddressValueCase, 4>("address_value");
inline const auto& address_value_changes = reference_file.changes<24>("address_value");
inline const auto& address_value_calls = reference_file.calls<AddressValueCalled, 5, 19>("address_value");

enum HostOptionsBuffer : int8_t { host_options_form, host_options_player, host_options_game, host_options_password, host_options_side, host_options_data, host_options_scratch };

struct HostOptionsCase {
    const char* name{};
    oa::test::Ref in_form{};
    uint32_t load{};
    oa::test::Ref form_player{};
    oa::test::Ref form_game{};
    oa::test::Ref form_password{};
    oa::test::Ref form_side{};
    oa::test::Ref player_chars{};
    uint32_t player_length{};
    uint32_t player_capacity{};
    oa::test::Ref game_chars{};
    uint32_t game_length{};
    uint32_t game_capacity{};
    oa::test::Ref password_chars{};
    uint32_t password_length{};
    uint32_t password_capacity{};
    uint32_t side_state{};
    uint8_t data_bytes_in[64]{};
    uint32_t mode{};
    uint32_t launch_player{};
    uint32_t launch_game{};
    uint32_t launch_password{};
    bool mode_written{};
    uint32_t mode_after{};
    bool launch_player_written{};
    uint32_t launch_player_after{};
    bool launch_game_written{};
    uint32_t launch_game_after{};
    bool launch_password_written{};
    uint32_t launch_password_after{};
    /// Index into host_options_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into host_options_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HostOptionsCalled : uint8_t { host_options_calls_begin, host_options_calls_option, host_options_calls_copy, host_options_calls_reserve, host_options_calls_assign, host_options_calls_display, host_options_calls_available, host_options_calls_allow, host_options_calls_state, host_options_calls_end };

inline const auto& host_options_cases = reference_file.cases<HostOptionsCase, 8>("host_options");
inline const auto& host_options_changes = reference_file.changes<18>("host_options");
inline const auto& host_options_calls = reference_file.calls<HostOptionsCalled, 5, 101>("host_options");

enum SelectGameBuffer : int8_t { select_game_screen };

struct SelectGameCase {
    /// Index into select_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectGameCalled : uint8_t { select_game_calls_lock, select_game_calls_acquire, select_game_calls_lookup, select_game_calls_address, select_game_calls_summary, select_game_calls_release };

inline const auto& select_game_cases = reference_file.cases<SelectGameCase, 2>("select_game");
inline const auto& select_game_calls = reference_file.calls<SelectGameCalled, 2, 12>("select_game");

// clang-format on

namespace dialogs {
namespace front = ui::frontend;
namespace messages = front::messages;
namespace screens = front::screens;

struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    screens::ScreenMenuState menu{};
    screens::ScreenHooks screens{};
    ui::gui::DesktopRecords desktop{};
    platform::Options options{};
    BattleRoomHooks hooks{};
    BattleRoom room{*game, menu, screens, desktop, options, hooks, {51, 52, 53, 54, 55}};
    KingdomsSingleEdit edits[3]{};
    KingdomsCheckBox box{};
    KingdomsWindow sender{};
    std::array<oa_ref32, 4> children{};
    std::array<std::string, 4> names{};
    std::string clicked{};
    std::string path{};
    std::string events{};
    std::string classes{};
    std::array<std::string, 3> shown{};
    std::string edit_order{};
    std::array<uint8_t, 64> text{};
    uint32_t child_count{};
    unsigned moves{};
    uint8_t installed{};
    unsigned checks{};
    bool visible{};
    std::string search{};
    std::string launcher{};
    std::string argument{};
    int32_t launch_mode{};
    messages::GameListScreen screen{};
    KingdomsListBox rows{};
    std::unique_ptr<messages::GameDescriptions> table =
        std::make_unique<messages::GameDescriptions>();
    front::FrontendBootState boot{};
    front::FrontendBootHooks menus{};
    messages::PlayerNameHooks player{};
    messages::GameListHooks browser{};
    oa::netgame::WireRules wire{};
    messages::GameList list{screen, *game, boot, menus, options, player, browser, wire};
    KingdomsUi interface{};
    KingdomsDrawPrefix draw{};
    std::array<oa_ref32, 21> cursors{};

    static Fixture& get(void* ptr) { return *static_cast<Fixture*>(ptr); }

    void attach(KingdomsWindow& window) {
        window.children_begin = 100;
        window.children_end = 100 + child_count * 4;
        window.children_cap = 116;
    }

    explicit Fixture(std::array<std::string, 4> labels = {}) : names(std::move(labels)) {
        for (uint32_t i = 0; i < 4; ++i) {
            if (!names[i].empty())
                children[child_count++] = 21 + i;
            if (i < 3)
                edits[i].window.name = i + 1;
        }
        box.window.name = 4;
        box.window.state_count = 5;
        sender.name = 5;
        auto& store = desktop.store;
        store.context = this;
        store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& f = get(p);
            if (ref >= 100 && ref < 116)
                return reinterpret_cast<uint8_t*>(f.children.data()) + (ref - 100);
            if (ref >= 200 && ref < 264)
                return f.text.data() + (ref - 200);
            if (ref >= 21 && ref <= 23)
                return reinterpret_cast<uint8_t*>(&f.edits[ref - 21]);
            if (ref == 24)
                return reinterpret_cast<uint8_t*>(&f.box);
            OA_CHECK(ref == 42);
            return reinterpret_cast<uint8_t*>(&f.sender);
        };
        store.reference_of = [](void* p, const void* ptr) -> oa_ref32 {
            auto& f = get(p);
            for (uint32_t i = 0; i < 3; ++i)
                if (ptr == &f.edits[i].window)
                    return i + 21;
            OA_CHECK(ptr == &f.box.window);
            return 24;
        };
        store.name_text = [](void* p, oa_ref32 name) -> char* {
            auto& f = get(p);
            return name == 5 ? f.clicked.data() : f.names.at(name - 1).data();
        };
        desktop.hooks.context = this;
        desktop.hooks.is_class = [](void* p, oa_ref32 ref, const char* kind) {
            auto& f = get(p);
            const auto& name = f.names.at(ref - 21);
            f.classes += name + " ";
            if (name == "Cancel" || name == "Ok")
                return std::string_view(kind) == "Button";
            return std::string_view(kind) == (ref == 24 ? "CheckBox" : "SingleEdit");
        };
        bind_screens();
        bind_list();
        hooks.context = this;
        hooks.has_iron_plague = [](void* p) {
            ++get(p).checks;
            return get(p).installed;
        };
        hooks.set_edit = [](void* p, KingdomsSingleEdit& edit, const char* value) {
            auto& f = get(p);
            const auto slot = &edit - f.edits;
            f.shown.at(slot) = value;
            f.edit_order += static_cast<char>('1' + slot);
            edit.text_length = static_cast<int32_t>(std::strlen(value));
            edit.caret = edit.visible_end = edit.text_length;
            edit.selection_start = edit.selection_end = edit.visible_start = 0;
        };
        hooks.start_program = [](void* p, int32_t mode, const char* file, const char* arg) {
            auto& f = get(p);
            f.launch_mode = mode;
            f.launcher = file;
            f.argument = arg;
            f.events += 'P';
        };
    }

    void bind_screens() {
        auto& s = screens;
        s.context = this;
        s.construct_dialog = [](void*, KingdomsWindow& w) { w = {}; };
        s.file_size = [](void* p, const char* file) -> uint32_t {
            get(p).path = file;
            return 24;
        };
        s.take_bytes = [](void*, uint32_t) -> oa_ref32 { return 8; };
        s.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
        s.make_stream = [](void*, uint32_t) -> oa_ref32 { return 11; };
        s.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
        s.prepare_load = [](void*, oa_ref32, int32_t*) {};
        s.load_dialog = [](void* p, KingdomsWindow& w, oa_ref32) { get(p).attach(w); };
        s.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        s.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        s.finish_stream = [](void*, oa_ref32) {};
        s.destroy_stream = [](void*, oa_ref32, int32_t) {};
        s.release_bytes = [](void*, oa_ref32) {};
        s.text_lock = [](void* p) -> oa_ref32 {
            get(p).events += 'L';
            return 77;
        };
        s.text_acquire = [](void* p, oa_ref32 lock) {
            OA_CHECK(lock == 77);
            get(p).events += 'A';
        };
        s.text_release = [](void* p, oa_ref32 lock) {
            OA_CHECK(lock == 77);
            get(p).events += 'R';
        };
        s.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) { return ""; };
        s.release_caption = [](void*, const char*) {};
        s.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return false; };
        s.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        s.create_brush = [](void*, int32_t, int32_t, int32_t, int32_t) -> oa_ref32 { return 7; };
        s.parent_enabled = [](void*, const KingdomsWindow&) -> uint8_t { return 1; };
        s.view_size = [](void*) { return front::profiles::ViewSize{640, 480}; };
        s.windows.context = this;
        s.windows.move = [](void* p, KingdomsWindow& w, int32_t x, int32_t y) {
            ++get(p).moves;
            w.left = x;
            w.top = y;
        };
        s.cursors = [](void* p) -> std::span<const oa_ref32> { return get(p).cursors; };
        s.apply_cursor = [](void*, oa_ref32) {};
        auto& c = s.cursor;
        c.interface.context = this;
        c.interface.acquire = [](void* p) -> KingdomsUi& { return get(p).interface; };
        c.interface.release = [](void*) {};
        c.context = this;
        c.acquire = [](void* p) -> KingdomsDrawPrefix& { return get(p).draw; };
        c.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        c.cursor = [](void*, KingdomsUi&) -> int32_t { return 0; };
        c.select = [](void*, oa_ref32) {};
        c.release = [](void*) {};
    }

    void bind_list() {
        screen.rows = 31;
        browser.context = this;
        browser.search = [](void* p, const char* address) {
            get(p).events += 'S';
            get(p).search = address;
        };
        browser.allocate_descriptions = [](void*) -> oa_ref32 { return 10; };
        browser.descriptions = [](void* p, oa_ref32) -> messages::GameDescriptions& {
            return *get(p).table;
        };
        browser.enumerate = [](void*, KingdomsGame&, messages::GameDescriptions&, int32_t) {
            return 0;
        };
        browser.list_box = [](void* p, oa_ref32) -> KingdomsListBox& { return get(p).rows; };
        browser.clear = [](void*, KingdomsListBox& rows) { rows = {}; };
        browser.find = [](void*, KingdomsWindow&, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        hooks.find_list = [](void* p, const char* name, const char* kind) -> messages::GameList* {
            OA_CHECK(std::string_view(name) == "SelectGame");
            OA_CHECK(std::string_view(kind) == "Dialog");
            get(p).events += 'F';
            return get(p).visible ? &get(p).list : nullptr;
        };
        hooks.set_search_address = [](void* p, messages::GameListScreen& target, const char* src) {
            get(p).events += 'T';
            OA_CHECK(&target == &get(p).screen);
            std::snprintf(target.address, sizeof target.address, "%s", src);
        };
    }
};

template <class Sample>
void prepare_address(Fixture& f, AddressDialog& form, const Sample& item) {
    form.edit = 23;
    f.attach(form.dialog.help.window);
    std::memcpy(f.text.data(), item.data_bytes_in, 64);
    f.edits[2].text.characters = 200 + static_cast<uint32_t>(item.edit_chars.offset);
    f.edits[2].text.length = item.edit_length;
    f.edits[2].text.capacity = item.edit_capacity;
}

void test_address() {
    for (const auto& item : address_value_cases) {
        Fixture f;
        AddressDialog form{};
        prepare_address(f, form, item);
        f.options.set_text(
            "GameOptions", "IPAddress", std::string_view(item.name) == "empty" ? "" : item.name
        );
        net_store_game_address(form, item.load != 0, f.room);
        char expected[32]{};
        for (auto change :
             std::span(address_value_changes).subspan(item.first_change, item.change_count)) {
            OA_CHECK(change.buffer == address_value_scratch);
            expected[change.offset] = static_cast<char>(change.value);
        }
        const auto calls = std::span(address_value_calls).subspan(item.first_call, item.call_count);
        if (item.load) {
            OA_CHECK(f.edit_order == "3");
            OA_CHECK(f.shown[2] == expected);
            OA_CHECK(std::string_view(f.room.address) == expected);
            OA_CHECK(calls[3].arguments[3].offset == f.edits[2].text_length);
        } else {
            OA_CHECK(f.edit_order.empty());
            OA_CHECK(calls[1].arguments[2].offset == 16);
            OA_CHECK(std::string_view(f.room.address) == "abcdefghijklmno");
            OA_CHECK(f.options.text("GameOptions", "IPAddress") == "abcdefghijklmno");
        }
    }
    for (const auto& item : address_click_cases) {
        Fixture f({"", "", "TCPIPAddress", ""});
        f.clicked = item.name;
        f.visible = true;
        AddressDialog form{};
        prepare_address(f, form, item);
        auto expected = form;
        for (auto change :
             std::span(address_click_changes).subspan(item.first_change, item.change_count))
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        net_store_tcpip_address(form, {0, static_cast<oa_ref32>(item.click_source.offset)}, f.room);
        OA_CHECK(std::memcmp(&form, &expected, sizeof form) == 0);
        auto calls = std::span(address_click_calls).subspan(item.first_call, item.call_count);
        if (calls.back().called == address_click_calls_open) {
            OA_CHECK(f.classes == "TCPIPAddress ");
            OA_CHECK(f.events == "LAFTSLR");
            OA_CHECK(f.search == "abcdefghijklmno");
            OA_CHECK(f.options.text("GameOptions", "IPAddress") == f.search);
        } else {
            OA_CHECK(f.events.empty() && f.classes.empty());
            OA_CHECK(!f.options.text("GameOptions", "IPAddress"));
        }
    }
}

void test_options() {
    for (const auto& item : host_options_cases) {
        Fixture f;
        front::HostForm form{};
        form.player_name = 21;
        form.game_name = 22;
        form.third_line = 23;
        form.side = item.form_side.buffer == host_options_side ? 24 : 0;
        f.box.window.state_index = static_cast<int32_t>(item.side_state);
        std::memcpy(f.text.data(), item.data_bytes_in, 64);
        const auto set_line =
            [&](unsigned slot, oa::test::Ref where, uint32_t length, uint32_t capacity) {
                auto& text = f.edits[slot].text;
                text.characters = 200 + static_cast<uint32_t>(where.offset);
                text.length = length;
                text.capacity = capacity;
            };
        set_line(0, item.player_chars, item.player_length, item.player_capacity);
        set_line(1, item.game_chars, item.game_length, item.game_capacity);
        set_line(2, item.password_chars, item.password_length, item.password_capacity);
        f.room.launch = {item.mode, "Sue", "Axe", "J"};
        const std::string_view name(item.name);
        if (item.load) {
            for (auto key : {"PlayerName", "GameName", "GamePassword"})
                f.options.set_text("GameOptions", key, "Lane");
            if (name != "checked")
                f.options.set_flag("GameOptions", "AllowCreon", false);
        }
        unsigned checks = 0;
        auto state = static_cast<int32_t>(item.side_state);
        std::string order;
        const auto calls = std::span(host_options_calls).subspan(item.first_call, item.call_count);
        for (auto call : calls) {
            if (call.called == host_options_calls_available) {
                f.installed = static_cast<uint8_t>(call.result.offset);
                ++checks;
            } else if (call.called == host_options_calls_state)
                state = static_cast<int32_t>(call.arguments[1].offset);
            else if (call.called == host_options_calls_display)
                order += static_cast<char>('0' + call.arguments[0].buffer);
            else if (call.called == host_options_calls_copy)
                OA_CHECK(call.arguments[2].offset == 16);
        }
        net_read_hosted_options(form, item.load != 0, f.room);
        OA_CHECK(f.edit_order == order);
        OA_CHECK(f.checks == checks);
        OA_CHECK(f.box.window.state_index == state);
        if (item.load) {
            if (name == "launch") {
                OA_CHECK(f.shown[0] == "Sue");
                OA_CHECK(f.shown[1] == "Axe");
                OA_CHECK(f.shown[2] == "J");
            } else {
                OA_CHECK(f.shown[0] == "Lane" && f.shown[1] == "Lane" && f.shown[2] == "Lane");
            }
            char scratch[32]{};
            for (const auto& line : f.shown)
                std::memcpy(scratch, line.c_str(), line.size() + 1);
            char expected[32]{};
            for (auto change :
                 std::span(host_options_changes).subspan(item.first_change, item.change_count)) {
                OA_CHECK(change.buffer == host_options_scratch);
                expected[change.offset] = static_cast<char>(change.value);
            }
            OA_CHECK(std::memcmp(scratch, expected, sizeof scratch) == 0);
        } else {
            OA_CHECK(f.options.text("GameOptions", "PlayerName") == "abcdefghijklmnop");
            OA_CHECK(f.options.text("GameOptions", "GameName") == "ABCDEFGHIJKLMNO");
            OA_CHECK(f.options.text("GameOptions", "GamePassword") == "012345678901234");
            const auto allowed = f.options.stored_dword("GameOptions", "AllowCreon");
            if (name == "save unavailable")
                OA_CHECK(!allowed);
            else
                OA_CHECK(allowed == (name == "save checked" ? 1u : 0u));
        }
    }
}

void test_selection() {
    for (const auto& item : select_game_cases) {
        Fixture f;
        const auto calls = std::span(select_game_calls).subspan(item.first_call, item.call_count);
        f.visible = calls[2].result.buffer == select_game_screen;
        std::memcpy(f.room.address, "127.0.0.1", sizeof("127.0.0.1"));
        net_open_select_game(f.room);
        std::string expected;
        for (auto call : calls)
            expected += "LAFTSR"[call.called];
        OA_CHECK(f.events == expected);
        OA_CHECK(f.search == (f.visible ? "127.0.0.1" : ""));
    }
}
} // namespace dialogs

// Each case's name is also its input text.
// clang-format off
enum EnumerateSessionBuffer : int8_t { enumerate_session_desc, enumerate_session_session, enumerate_session_rows, enumerate_session_text, enumerate_session_loc, enumerate_session_ctype_data, enumerate_session_num_data, enumerate_session_classes, enumerate_session_thread, enumerate_session_punct, enumerate_session_empty, enumerate_session_digits };

struct EnumerateSessionCase {
    const char* name{};
    oa::test::Ref desc_ptr{};
    uint32_t timeout{};
    uint32_t flags{};
    oa::test::Ref session_ptr{};
    uint32_t desc_limit{};
    uint32_t desc_guid[4]{};
    uint32_t desc_words[4]{};
    oa::test::Ref desc_text{};
    oa::test::Ref session_table{};
    uint32_t session_index{};
    uint32_t loc_refcount{};
    oa::test::Ref ctype_data_classes{};
    oa::test::Ref punct_grouping{};
    oa::test::Ref copy_routine{};
    uint32_t lock_state{};
    oa::test::Ref locale{};
    oa::test::Ref default_locale{};
    oa::test::Ref ctype{};
    oa::test::Ref numbers{};
    oa::test::Ref punctuation{};
    int32_t result{};
    bool lock_state_written{};
    uint32_t lock_state_after{};
    /// Index into enumerate_session_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enumerate_session_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EnumerateSessionCalled : uint8_t { enumerate_session_calls_copy, enumerate_session_calls_thread_local_data, enumerate_session_calls_alloc, enumerate_session_calls_free };

inline const auto& enumerate_session_cases = reference_file.cases<EnumerateSessionCase, 14>("enumerate_session");
inline const auto& enumerate_session_changes = reference_file.changes<1230>("enumerate_session");
inline const auto& enumerate_session_calls = reference_file.calls<EnumerateSessionCalled, 3, 133>("enumerate_session");

// clang-format on

void test_enumeration() {
    using oa::kingdoms::KingdomsNetSession;
    using oa::kingdoms::ui::frontend::messages::ListedGame;
    for (const auto& sample : enumerate_session_cases) {
        oa::netgame::SessionDesc description{};
        description.max_players = sample.desc_limit;
        std::memcpy(description.instance_guid, sample.desc_guid, sizeof(sample.desc_guid));
        std::memcpy(description.user, sample.desc_words, sizeof(sample.desc_words));
        description.name_pointer = static_cast<uint32_t>(sample.desc_text.buffer);

        KingdomsNetSession session{};
        session.name_table = static_cast<uint32_t>(sample.session_table.buffer);
        session.name_count = sample.session_index;
        std::array<ListedGame, 2> rows{};
        std::memset(static_cast<void*>(rows.data()), 0xa5, sizeof(rows));
        auto expected_session = session;
        auto expected_rows = rows;
        auto session_bytes = std::as_writable_bytes(std::span(&expected_session, 1));
        auto row_bytes = std::as_writable_bytes(std::span(expected_rows));
        for (const auto& change : std::span(enumerate_session_changes)
                                      .subspan(sample.first_change, sample.change_count)) {
            if (change.buffer == enumerate_session_session)
                session_bytes[change.offset] = std::byte{change.value};
            else {
                OA_CHECK(change.buffer == enumerate_session_rows);
                row_bytes[change.offset] = std::byte{change.value};
            }
        }

        const auto result =
            net_on_enumerate_sessions(session, rows, description, sample.name, sample.flags);
        OA_CHECK(result == sample.result);
        OA_CHECK(std::memcmp(&expected_session, &session, sizeof(session)) == 0);
        OA_CHECK(std::memcmp(rows.data(), expected_rows.data(), sizeof(rows)) == 0);

        // The first call copies the advertised name. The remaining calls
        // are private to the number reader's temporary storage.
        if (sample.call_count != 0) {
            const auto& copy = enumerate_session_calls[sample.first_call];
            OA_CHECK(copy.called == enumerate_session_calls_copy);
            OA_CHECK(copy.arguments[0].buffer == sample.session_table.buffer);
            OA_CHECK(copy.arguments[0].offset == int64_t(sample.session_index) * 392);
            OA_CHECK(copy.arguments[1].buffer == sample.desc_text.buffer);
            OA_CHECK(copy.arguments[2].offset == 180);
        }
    }
}

namespace menu_tests {
using namespace oa::kingdoms;

enum OpenMenuBuffer : int8_t { open_menu_menu, open_menu_list, open_menu_nil, open_menu_head };

struct OpenMenuCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t mode{};
    uint32_t service{};
    oa::test::Ref current{};
    oa::test::Ref active_tree{};
    oa::test::Ref result{};
    /// Index into open_menu_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_menu_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenMenuCalled : uint8_t {
    open_menu_calls_panel,
    open_menu_calls_input,
    open_menu_calls_output,
    open_menu_calls_buffer,
    open_menu_calls_init,
    open_menu_calls_load,
    open_menu_calls_allocate,
    open_menu_calls_strings,
    open_menu_calls_named,
    open_menu_calls_people,
    open_menu_calls_copy,
    open_menu_calls_parent,
    open_menu_calls_selection,
    open_menu_calls_rows,
    open_menu_calls_options
};

using OpenMenuCall = oa::test::Call<OpenMenuCalled, 5>;

inline const auto& open_menu_cases = reference_file.cases<OpenMenuCase, 5>("open_menu");
inline const auto& open_menu_changes = reference_file.changes<390>("open_menu");
inline const auto& open_menu_calls = reference_file.calls<OpenMenuCalled, 5, 84>("open_menu");

struct MenuFixture {
    bool out_of_list_storage{};
    BattleRoomMenu menu{};
    BattleMenuState state{};
    KingdomsListBox people{};
    KingdomsWindow controls[4]{};
    oa_ref32 children[5]{101, 102, 103, 104, 0};
    BattleListNode nil{};
    BattleListNode head{};
    BattleRoomMenu expected{};
    BattleListNode expected_nil{};
    BattleListNode expected_head{};
    KingdomsListBox expected_people{};
    uint32_t next_call{};
    uint32_t end_call{};
    std::string path{};

    explicit MenuFixture(const OpenMenuCase& item)
        : next_call(item.first_call), end_call(item.first_call + item.call_count) {
        state.chat << "old";
        const std::string_view name(item.name);
        if (name == "skirmish")
            std::memset(static_cast<void*>(&menu), 0xa5, sizeof menu);
        if (name == "network")
            menu.strings = 0xffffffffu;
        if (name == "chat")
            menu.gathering = 0xff;
        std::memset(static_cast<void*>(&nil), 0xa5, sizeof nil);
        std::memset(static_cast<void*>(&head), 0xa5, sizeof head);
        expected = menu;
        expected_nil = nil;
        expected_head = head;
        uint8_t* buffers[] = {
            reinterpret_cast<uint8_t*>(&expected),
            reinterpret_cast<uint8_t*>(&expected_people),
            reinterpret_cast<uint8_t*>(&expected_nil),
            reinterpret_cast<uint8_t*>(&expected_head)
        };
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto change = open_menu_changes[item.first_change + i];
            buffers[change.buffer][change.offset] = change.value;
        }
        for (uint32_t i = 0; i < 4; ++i)
            controls[i].name = i + 1;
        if (name == "chat without controls")
            children[0] = children[1] = children[2] = 0;
    }

    static MenuFixture& at(void* context) { return *static_cast<MenuFixture*>(context); }

    const OpenMenuCall& next(OpenMenuCalled called) {
        OA_CHECK(next_call < end_call);
        if (next_call >= end_call)
            return open_menu_calls[0];
        const auto& call = open_menu_calls[next_call++];
        OA_CHECK(call.called == called);
        return call;
    }

    ui::frontend::screens::ScreenHooks screen_hooks() {
        ui::frontend::screens::ScreenHooks s{};
        s.context = this;
        s.construct_panel = [](void* p, KingdomsWindow& window) {
            auto& f = at(p);
            OA_CHECK(&window == &f.menu.panel.window);
            OA_CHECK(f.next(open_menu_calls_panel).arguments[0].buffer == open_menu_menu);
            window = {};
        };
        s.take_bytes = [](void* p, uint32_t size) -> oa_ref32 {
            if (size == 4) {
                auto& f = at(p);
                OA_CHECK(f.state.active_lists == &f.menu.lists);
                OA_CHECK(f.state.chat.str().empty());
                OA_CHECK(f.state.chat.good());
                OA_CHECK(f.state.current == nullptr);
                // Input and output share the same empty chat stream.
                const auto& input = f.next(open_menu_calls_input);
                const auto& output = f.next(open_menu_calls_output);
                const auto& buffer = f.next(open_menu_calls_buffer);
                const auto& init = f.next(open_menu_calls_init);
                OA_CHECK(input.arguments[1].offset == buffer.arguments[0].offset);
                OA_CHECK(output.arguments[1].offset == init.arguments[0].offset);
                OA_CHECK(f.next(open_menu_calls_load).arguments[2].offset == 1);
                return 0;
            }
            return 7;
        };
        s.file_size = [](void* p, const char* file) -> uint32_t {
            at(p).path = file;
            return 24;
        };
        s.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
        s.make_stream = [](void*, uint32_t) -> oa_ref32 { return 8; };
        s.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
        s.prepare_load = [](void*, oa_ref32, int32_t*) {};
        s.load_panel = [](void* p, KingdomsWindow& window, oa_ref32) {
            OA_CHECK(window.calls == at(p).expected.panel.window.calls);
            window.children_begin = 200;
            window.children_end = 216;
            window.children_cap = 220;
        };
        s.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        s.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        s.finish_stream = [](void*, oa_ref32) {};
        s.destroy_stream = [](void*, oa_ref32, int32_t) {};
        s.release_bytes = [](void*, oa_ref32) {};
        s.text_lock = [](void*) -> oa_ref32 { return 1; };
        s.text_acquire = [](void*, oa_ref32) {};
        s.text_release = [](void*, oa_ref32) {};
        s.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) { return ""; };
        s.release_caption = [](void*, const char*) {};
        s.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return false; };
        s.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        return s;
    }

    ui::gui::DesktopRecords desktop_records() {
        ui::gui::DesktopRecords desktop{};
        auto& store = desktop.store;
        store.context = this;
        store.allocate = [](void* p, uint32_t size) -> oa_ref32 {
            auto& f = at(p);
            const auto& call = f.next(open_menu_calls_allocate);
            OA_CHECK(size == call.arguments[0].offset);
            if (call.result.buffer == open_menu_nil)
                return f.expected.lists.nil;
            if (call.result.buffer == open_menu_head)
                return f.expected.lists.head;
            OA_CHECK(f.state.current == &f.menu);
            if (call.result.buffer == open_menu_list)
                return f.out_of_list_storage ? 0 : f.expected.people;
            return static_cast<oa_ref32>(call.result.offset);
        };
        store.bytes = [](void* p, oa_ref32 id) -> uint8_t* {
            auto& f = at(p);
            if (id == f.expected.lists.nil)
                return reinterpret_cast<uint8_t*>(&f.nil);
            if (id == f.expected.lists.head)
                return reinterpret_cast<uint8_t*>(&f.head);
            if (id == f.expected.people)
                return reinterpret_cast<uint8_t*>(&f.people);
            if (id >= 200 && id < 220)
                return reinterpret_cast<uint8_t*>(f.children) + (id - 200);
            if (id < 101 || id > 104) {
                std::fputs("Invalid menu control reference\n", stderr);
                std::abort();
            }
            return reinterpret_cast<uint8_t*>(&f.controls[id - 101]);
        };
        store.reference_of = [](void* p, const void* address) -> oa_ref32 {
            auto& f = at(p);
            if (address == &f.menu.lists)
                return (oa_ref32{56} << 24) + 247;
            if (address == &f.menu.panel.window)
                return 23;
            if (address == &f.people.window)
                return f.expected.people;
            for (uint32_t i = 0; i < 4; ++i)
                if (address == &f.controls[i])
                    return i + 101;
            OA_CHECK(false);
            return 0;
        };
        store.name_text = [](void* p, oa_ref32 name) -> char* {
            static char names[][16] = {"UserChat", "slider", "PrivateChat", "PeopleList"};
            if (name == 4) {
                const auto& call = at(p).next(open_menu_calls_named);
                OA_CHECK(call.arguments[2].offset == 0);
                OA_CHECK(call.result.offset == (call.arguments[2].buffer == -3 ? 0 : 104));
            }
            return names[name - 1];
        };
        desktop.hooks.context = this;
        desktop.hooks.is_class = [](void* p, oa_ref32 id, const char* kind) {
            const char* classes[] = {"ListBox", "Slider", "CheckBox"};
            OA_CHECK(id >= 101 && id <= 103);
            const auto& call = at(p).next(open_menu_calls_named);
            OA_CHECK(call.result.offset == id);
            OA_CHECK(call.arguments[2].buffer == -3);
            return id >= 101 && id <= 103 && std::string_view(kind) == classes[id - 101];
        };
        desktop.hooks.desktop_remove = [](void* p, oa_ref32 id) {
            auto& f = at(p);
            const auto& call = f.next(open_menu_calls_parent);
            OA_CHECK(call.arguments[0].buffer == open_menu_list);
            OA_CHECK(call.arguments[1].buffer == open_menu_menu);
            OA_CHECK(id == f.expected.people);
        };
        return desktop;
    }

    void check_brush(OpenMenuCalled called, KingdomsListBox& list, ui::gui::ListColour colour) {
        const auto& call = next(called);
        OA_CHECK(&list == &people);
        OA_CHECK(list.window.parent == 23);
        OA_CHECK(call.arguments[0].buffer == open_menu_list);
        OA_CHECK(colour.red == call.arguments[1].offset);
        OA_CHECK(colour.green == call.arguments[2].offset);
        OA_CHECK(colour.blue == call.arguments[3].offset);
        OA_CHECK(colour.alpha == call.arguments[4].offset);
    }

    BattleMenuHooks hooks() {
        BattleMenuHooks h{};
        h.context = this;
        h.menu_calls = expected.panel.window.calls;
        h.screens = screen_hooks();
        h.desktop = desktop_records();
        h.init_strings = [](void* p, oa_ref32 storage) {
            const auto& call = at(p).next(open_menu_calls_strings);
            OA_CHECK(storage == call.arguments[0].offset);
            return static_cast<oa_ref32>(call.result.offset);
        };
        h.init_people = [](void* p, oa_ref32 storage, uint8_t mode) {
            auto& f = at(p);
            const auto& call = f.next(open_menu_calls_people);
            OA_CHECK(storage == f.expected.people);
            OA_CHECK(mode == call.arguments[1].offset);
            f.people.item_limit = 500;
            return storage;
        };
        h.controls.context = this;
        h.controls.type_code = [](void* p, const KingdomsWindow& source) -> int32_t {
            auto& f = at(p);
            const auto& call = f.next(open_menu_calls_copy);
            OA_CHECK(call.arguments[1].offset == 104);
            OA_CHECK(&source == &f.controls[3]);
            return 1;
        };
        h.controls.write_record = [](void*, const KingdomsWindow&, ui::gui::ControlText& text) {
            ui::gui::append_control_byte(text, 'x');
        };
        h.controls.load_record =
            [](void* p, KingdomsWindow& destination, ui::gui::ControlText& text) {
                OA_CHECK(&destination == &at(p).people.window);
                OA_CHECK(text.bytes[text.position + 1] == 'x');
            };
        h.brushes.context = this;
        h.brushes.set_highlight = [](void* p, KingdomsListBox& list, ui::gui::ListColour colour) {
            at(p).check_brush(open_menu_calls_selection, list, colour);
            list.selected_brush = 4;
        };
        h.brushes.set_focused_highlight =
            [](void* p, KingdomsListBox& list, ui::gui::ListColour colour) {
                at(p).check_brush(open_menu_calls_rows, list, colour);
                list.row_brush = 5;
            };
        h.fill_options = [](void* p, BattleRoomMenu& room, std::iostream& chat) {
            auto& f = at(p);
            OA_CHECK(f.next(open_menu_calls_options).arguments[0].buffer == open_menu_menu);
            OA_CHECK(&room == &f.menu);
            OA_CHECK(f.people.hide_selection == f.expected_people.hide_selection);
            chat << "template";
        };
        return h;
    }
};

void check_menu(const OpenMenuCase& item) {
    MenuFixture f(item);
    auto& result =
        boneyards_open_battlemenumulti(f.menu, item.mode, item.service, f.state, f.hooks());
    OA_CHECK(item.result.buffer == open_menu_menu);
    OA_CHECK(&result == &f.menu);
    OA_CHECK(f.state.current == &f.menu);
    OA_CHECK(f.state.active_lists == &f.menu.lists);
    OA_CHECK(f.state.chat.str() == "template");
    OA_CHECK(f.next_call == f.end_call);
    OA_CHECK(f.menu.panel.window.enabled == 1);
    OA_CHECK(f.menu.panel.window.calls == f.expected.panel.window.calls);
    const std::string_view name(item.name);
    const char* expected_path = name == "network"          ? "guis\\BattleMenuMulti.gui"
                                : name.starts_with("chat") ? "guis\\BYBattleMenuMulti.gui"
                                                           : "guis\\BattleMenuSingle.gui";
    OA_CHECK(f.path == expected_path);
    // Screen loading updates the panel and the chat template has its own
    // stream. Compare the battle fields on both sides of the stream.
    constexpr auto first = offsetof(BattleRoomMenu, strings);
    constexpr auto last = offsetof(BattleRoomMenu, reserved_for_stream);
    OA_CHECK(
        std::memcmp(
            reinterpret_cast<const uint8_t*>(&f.menu) + first,
            reinterpret_cast<const uint8_t*>(&f.expected) + first,
            last - first
        ) == 0
    );
    OA_CHECK(f.menu.selected_player == f.expected.selected_player);
    OA_CHECK(f.menu.private_recipient == f.expected.private_recipient);
    OA_CHECK(std::memcmp(&f.nil, &f.expected_nil, sizeof f.nil) == 0);
    OA_CHECK(std::memcmp(&f.head, &f.expected_head, sizeof f.head) == 0);
    OA_CHECK(f.people.hide_selection == f.expected_people.hide_selection);
    if (f.expected.list_live != 0) {
        OA_CHECK(f.menu.panel.window.children_end == 220);
        OA_CHECK(f.children[4] == f.expected.people);
        OA_CHECK(f.people.selected_brush == 4);
        OA_CHECK(f.people.row_brush == 5);
    } else {
        OA_CHECK(f.menu.panel.window.children_end == 216);
    }
}
} // namespace menu_tests

void test_battle_menu() {
    for (const auto& item : menu_tests::open_menu_cases)
        menu_tests::check_menu(item);
}

enum NetInitSessionDefaultsBuffer : int8_t { net_init_session_defaults_session };

struct NetInitSessionDefaultsCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t session_limit{};
    uint32_t session_timeout{};
    /// Index into net_init_session_defaults_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& net_init_session_defaults_cases =
    reference_file.cases<NetInitSessionDefaultsCase, 1>("net_init_session_defaults");
inline const auto& net_init_session_defaults_changes =
    reference_file.changes<8>("net_init_session_defaults");

enum NetShutdownMultiplayerBuffer : int8_t {
    net_shutdown_multiplayer_session,
    net_shutdown_multiplayer_engine,
    net_shutdown_multiplayer_methods
};

struct NetShutdownMultiplayerCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref session_connection{};
    oa::test::Ref engine_methods{};
    /// Index into net_shutdown_multiplayer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_shutdown_multiplayer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetShutdownMultiplayerCalled : uint8_t {
    net_shutdown_multiplayer_calls_close,
    net_shutdown_multiplayer_calls_release
};

inline const auto& net_shutdown_multiplayer_cases =
    reference_file.cases<NetShutdownMultiplayerCase, 2>("net_shutdown_multiplayer");
inline const auto& net_shutdown_multiplayer_changes =
    reference_file.changes<2>("net_shutdown_multiplayer");
inline const auto& net_shutdown_multiplayer_calls =
    reference_file.calls<NetShutdownMultiplayerCalled, 1, 2>("net_shutdown_multiplayer");

enum NetCreateSessionBuffer : int8_t {
    net_create_session_session,
    net_create_session_text,
    net_create_session_engine,
    net_create_session_methods
};

struct NetCreateSessionCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref title{};
    uint32_t password{};
    uint32_t word1{};
    uint32_t word2{};
    uint32_t word3{};
    uint32_t word4{};
    oa::test::Ref session_connection{};
    uint32_t session_limit{};
    uint8_t session_app[16]{};
    uint8_t text_chars[20]{};
    oa::test::Ref engine_methods{};
    uint32_t result{};
    /// Index into net_create_session_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_create_session_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetCreateSessionCalled : uint8_t {
    net_create_session_calls_host,
    net_create_session_calls_describe,
    net_create_session_calls_copy_name,
    net_create_session_calls_trace
};

inline const auto& net_create_session_cases =
    reference_file.cases<NetCreateSessionCase, 2>("net_create_session");
inline const auto& net_create_session_changes = reference_file.changes<47>("net_create_session");
inline const auto& net_create_session_calls =
    reference_file.calls<NetCreateSessionCalled, 3, 5>("net_create_session");

enum NetEnumerateSessionsBuffer : int8_t {
    net_enumerate_sessions_session,
    net_enumerate_sessions_rows,
    net_enumerate_sessions_engine,
    net_enumerate_sessions_methods
};

struct NetEnumerateSessionsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref destination{};
    uint32_t unused{};
    oa::test::Ref session_connection{};
    uint32_t session_count{};
    uint32_t session_timeout{};
    uint8_t session_app[16]{};
    uint8_t session_instance[16]{};
    oa::test::Ref engine_methods{};
    uint32_t status{};
    int32_t result{};
    bool status_written{};
    uint32_t status_after{};
    /// Index into net_enumerate_sessions_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_enumerate_sessions_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NetEnumerateSessionsCalled : uint8_t {
    net_enumerate_sessions_calls_trace,
    net_enumerate_sessions_calls_enumerate,
    net_enumerate_sessions_calls_peek,
    net_enumerate_sessions_calls_input,
    net_enumerate_sessions_calls_key
};

inline const auto& net_enumerate_sessions_cases =
    reference_file.cases<NetEnumerateSessionsCase, 5>("net_enumerate_sessions");
inline const auto& net_enumerate_sessions_changes =
    reference_file.changes<13>("net_enumerate_sessions");
inline const auto& net_enumerate_sessions_calls =
    reference_file.calls<NetEnumerateSessionsCalled, 6, 21>("net_enumerate_sessions");

namespace sessions = oa::netgame::session;
namespace dp = oa::netgame::dplay;

template <class Case, class Change, size_t Count>
oa::kingdoms::KingdomsNetSession expected_session(const Case& tc, const Change (&changes)[Count]) {
    oa::kingdoms::KingdomsNetSession expected{};
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (const auto& change : std::span(changes).subspan(tc.first_change, tc.change_count)) {
        OA_CHECK(change.buffer == tc.self.buffer);
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    return expected;
}

void test_session_lifetime() {
    for (const auto& tc : net_init_session_defaults_cases) {
        const auto expected = expected_session(tc, net_init_session_defaults_changes);
        sessions::Session state{};
        state.max_players = tc.session_limit;
        state.enum_timeout_ms = tc.session_timeout;
        sessions::session_init_defaults(&state);
        OA_CHECK(state.max_players == expected.max_players);
        OA_CHECK(state.enum_timeout_ms == expected.enumerate_timeout);
    }

    // Shared shutdown covers the active engine. Other connections and settings remain pending.
    for (const auto& tc : net_shutdown_multiplayer_cases) {
        const auto expected = expected_session(tc, net_shutdown_multiplayer_changes);
        const bool live = tc.session_connection.buffer == net_shutdown_multiplayer_engine;
        auto engine = std::make_unique<dp::Engine>();
        dp::engine_init(engine.get(), {}, {});
        sessions::Session state{};
        sessions::Backend backend{};
        backend.engine = live ? engine.get() : nullptr;
        sessions::session_init_multiplay(&state, backend, {});
        if (live) {
            OA_CHECK(dp::engine_host(engine.get(), {}, "Darien", nullptr, 0) == dp::result::ok);
            OA_CHECK(engine->state == dp::EngineState::open_host);
        }
        sessions::session_uninit(&state);
        OA_CHECK(state.initialized == (expected.directplay != 0));
        OA_CHECK(engine->state == dp::EngineState::idle);
        for (const auto& call :
             std::span(net_shutdown_multiplayer_calls).subspan(tc.first_call, tc.call_count)) {
            OA_CHECK(call.arguments[0].buffer == tc.session_connection.buffer);
            if (call.called == net_shutdown_multiplayer_calls_close)
                OA_CHECK(engine->system_id == 0);
            else {
                uint32_t size{};
                OA_CHECK(
                    sessions::session_receive(&state, nullptr, &size) ==
                    oa::netgame::transport_result::no_connection
                );
            }
        }
    }
}

void test_host_description() {
    for (const auto& tc : net_create_session_cases) {
        const auto expected = expected_session(tc, net_create_session_changes);
        auto engine = std::make_unique<dp::Engine>();
        dp::engine_init(engine.get(), {}, {});
        sessions::Session state{};
        sessions::Backend backend{};
        if (tc.session_connection.buffer == net_create_session_engine)
            backend.engine = engine.get();
        sessions::session_init_multiplay(&state, backend, {});
        oa::netgame::WireRules rules{};
        rules.session_flags = OA_KINGDOMS_NET_DESC_FLAGS;
        rules.max_players = tc.session_limit;
        std::memcpy(rules.application_guid.data(), tc.session_app, sizeof tc.session_app);
        sessions::session_use_rules(&state, rules);
        char title[sizeof tc.text_chars + 1]{};
        std::memcpy(title, tc.text_chars, sizeof tc.text_chars);
        const bool hosted = sessions::session_create_game(
            &state, title, nullptr, tc.word1, tc.word2, tc.word3, tc.word4
        );
        OA_CHECK(hosted == (tc.result != 0));
        if (!hosted) {
            OA_CHECK(engine->state == dp::EngineState::idle);
            continue;
        }

        OA_CHECK(engine->state == dp::EngineState::open_host);
        OA_CHECK(state.desc.size == expected.desc_size);
        OA_CHECK(state.desc.flags == expected.desc_flags);
        const auto application = expected.desc_application;
        OA_CHECK(std::memcmp(state.desc.application_guid, &application, sizeof application) == 0);
        OA_CHECK(state.desc.max_players == expected.desc_max_players);
        OA_CHECK(state.desc.user[0] == expected.desc_user1);
        OA_CHECK(state.desc.user[1] == expected.desc_user2);
        OA_CHECK(state.desc.user[2] == expected.desc_user3);
        OA_CHECK(state.desc.user[3] == expected.desc_user4);
        OA_CHECK(std::memcmp(state.desc.instance_guid, engine->desc.instance_guid, 16) == 0);
        const std::string_view published = expected.session_name;
        OA_CHECK(engine->session_name == published);
        // The shared session's local copy is still limited to sixteen characters.
        OA_CHECK(std::string_view(state.session_name) == published.substr(0, 16));
        for (const auto& call :
             std::span(net_create_session_calls).subspan(tc.first_call, tc.call_count)) {
            if (call.called == net_create_session_calls_copy_name)
                OA_CHECK(
                    call.arguments[2].offset == static_cast<int64_t>(sizeof expected.session_name)
                );
        }
        sessions::session_uninit(&state);
    }
}

struct Discovery {
    uint32_t now{};
    bool deliver{};
    dp::Message message{};
};

void test_session_discovery() {
    for (const auto& tc : net_enumerate_sessions_cases) {
        const auto expected = expected_session(tc, net_enumerate_sessions_changes);
        const bool connected = tc.session_connection.buffer == net_enumerate_sessions_engine;
        Discovery discovery{};
        dp::EngineIo io{};
        io.context = &discovery;
        io.send_datagram = [](void* context, const dp::Address&, const uint8_t* data, size_t size) {
            auto& probe = *static_cast<Discovery*>(context);
            OA_CHECK(dp::decode_message(data, size, &probe.message) == dp::ParseError::ok);
            return probe.deliver;
        };
        auto engine = std::make_unique<dp::Engine>();
        dp::engine_init(engine.get(), {}, io);
        sessions::Backend backend{};
        backend.engine = connected ? engine.get() : nullptr;
        backend.context = &discovery;
        backend.pump = [](void* context, uint32_t wait) {
            static_cast<Discovery*>(context)->now += wait;
        };
        backend.now_ms = [](void* context) { return static_cast<Discovery*>(context)->now; };
        sessions::Session state{};
        dp::Guid app{};
        std::memcpy(app.bytes, tc.session_app, sizeof app.bytes);
        sessions::session_init_multiplay(&state, backend, app);
        state.session_count = tc.session_count;
        state.enum_timeout_ms = tc.session_timeout;
        std::memcpy(state.desc.instance_guid, tc.session_instance, sizeof tc.session_instance);
        const auto calls =
            std::span(net_enumerate_sessions_calls).subspan(tc.first_call, tc.call_count);
        for (const auto& call : calls) {
            if (call.called == net_enumerate_sessions_calls_enumerate)
                discovery.deliver = call.result.offset == 0;
        }
        sessions::GameEntry found{};
        const int32_t count = sessions::session_get_games(&state, &found, 1);
        OA_CHECK(state.session_count == expected.name_count);
        if (!connected) {
            // With no connection the shared API reports an error instead of an empty list.
            OA_CHECK(count == -1 && tc.result == 0);
            continue;
        }
        OA_CHECK(count == tc.result);
        OA_CHECK(discovery.message.command == dp::command::enum_sessions);
        OA_CHECK(
            std::memcmp(
                discovery.message.application.bytes, tc.session_app, sizeof tc.session_app
            ) == 0
        );
        for (const auto& call : calls) {
            if (call.called == net_enumerate_sessions_calls_enumerate) {
                OA_CHECK(discovery.message.flags == call.arguments[5].offset);
                if (discovery.deliver)
                    OA_CHECK(discovery.now == call.arguments[2].offset);
            }
        }
    }
}

void test_shared() {
    test_session_lifetime();
    test_host_description();
    test_session_discovery();
}

void check_colour_mark() {
    using namespace oa::kingdoms::netgame::lobby;
    OA_CHECK(colour_free_mark == 10);
}

} // namespace

int main() {
    dialogs::test_address();
    dialogs::test_options();
    dialogs::test_selection();
    test_battle_menu();
    test_enumeration();
    test_shared();
    check_colour_mark();
    oa::test::expect_abort_with("not implemented: find game list", [] {
        dialogs::Fixture f;
        f.hooks.find_list = nullptr;
        net_open_select_game(f.room);
    });
    oa::test::expect_abort_with("Session name table full", [] {
        KingdomsNetSession session{};
        std::array<ui::frontend::messages::ListedGame, 1> rows{};
        session.name_count = 1;
        (void)net_on_enumerate_sessions(session, rows, {}, "", 0);
    });
    oa::test::expect_abort_with("battle list node", [] {
        const auto& item = menu_tests::open_menu_cases[0];
        menu_tests::MenuFixture f(item);
        auto hooks = f.hooks();
        hooks.desktop.store.allocate = [](void*, uint32_t) -> oa_ref32 { return 0; };
        hooks.desktop.store.bytes = nullptr;
        boneyards_open_battlemenumulti(f.menu, item.mode, item.service, f.state, hooks);
    });
    oa::test::expect_abort_with("not implemented: people list", [] {
        const auto& item = menu_tests::open_menu_cases[2];
        menu_tests::MenuFixture f(item);
        auto hooks = f.hooks();
        f.out_of_list_storage = true;
        hooks.init_people = nullptr;
        boneyards_open_battlemenumulti(f.menu, item.mode, item.service, f.state, hooks);
    });
    return oa::test::check_exit_status();
}
