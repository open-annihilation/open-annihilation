// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/unit_commands.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {

namespace ui = oa::kingdoms::ui::console;
namespace misc = oa::kingdoms::data::defs_misc;
namespace fs = std::filesystem;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/console/tests/cases/unit_commands_test.txt"};

struct UnitTableCase {
    /// Index into unit_table_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitTableCalled : uint8_t { unit_table_calls_command, unit_table_calls_keys };

inline const auto& unit_table_cases = reference_file.cases<UnitTableCase, 1>("unit_table");
inline const auto& unit_table_calls = reference_file.calls<UnitTableCalled, 3, 45>("unit_table");

enum UnitKeysBuffer : int8_t { unit_keys_source, unit_keys_file_text, unit_keys_missing, unit_keys_found, unit_keys_key_entry };

struct UnitKeysCase {
    uint8_t source_loose{};
    uint8_t source_mounted{};
    uint8_t source_length{};
    uint16_t source_bits{};
    uint8_t source_letter{};
    int32_t last_code{};
    /// Index into unit_keys_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitKeysCalled : uint8_t { unit_keys_calls_clear_keys, unit_keys_calls_begin_file, unit_keys_calls_open_loose, unit_keys_calls_seek, unit_keys_calls_size, unit_keys_calls_acquire, unit_keys_calls_read, unit_keys_calls_close, unit_keys_calls_parse, unit_keys_calls_section, unit_keys_calls_release, unit_keys_calls_path, unit_keys_calls_game_data, unit_keys_calls_command_text, unit_keys_calls_end_key, unit_keys_calls_find_key, unit_keys_calls_insert, unit_keys_calls_assign, unit_keys_calls_finish };

inline const auto& unit_keys_cases = reference_file.cases<UnitKeysCase, 10>("unit_keys");
inline const auto& unit_keys_calls = reference_file.calls<UnitKeysCalled, 5, 201>("unit_keys");

enum BoundKeyBuffer : int8_t { bound_key_missing, bound_key_found, bound_key_binding, bound_key_text, bound_key_work };

struct BoundKeyCase {
    const char* name{};
    int32_t code{};
    uint32_t found_slot{};
    oa::test::Ref binding_data{};
    uint32_t binding_length{};
    uint32_t binding_room{};
    uint8_t text_chars[36]{};
    /// Index into bound_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bound_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BoundKeyCalled : uint8_t { bound_key_calls_last, bound_key_calls_lookup, bound_key_calls_get, bound_key_calls_allocate, bound_key_calls_release, bound_key_calls_execute };

inline const auto& bound_key_cases = reference_file.cases<BoundKeyCase, 9>("bound_key");
inline const auto& bound_key_changes = reference_file.changes<120>("bound_key");
inline const auto& bound_key_calls = reference_file.calls<BoundKeyCalled, 3, 82>("bound_key");

enum EffectiveCheatsBuffer : int8_t { effective_cheats_game, effective_cheats_settings, effective_cheats_mission };

struct EffectiveCheatsCase {
    const char* name{};
    oa::test::Ref rules{};
    oa::test::Ref game_mission{};
    uint8_t settings_enabled{};
    int32_t mission_kind{};
    oa::test::Ref match{};
    uint8_t result{};
};

inline const auto& effective_cheats_cases = reference_file.cases<EffectiveCheatsCase, 7>("effective_cheats");

enum AllCommandBuffer : int8_t { all_command_match, all_command_pool, all_command_tokens };

struct AllCommandCase {
    const char* name{};
    oa::test::Ref line{};
    uint8_t match_seat{};
    oa::test::Ref match_begin{};
    oa::test::Ref match_last{};
    uint8_t match_mode{};
    uint32_t match_commands{};
    uint32_t pool_flags{};
    int32_t tokens_count{};
    oa::test::Ref game{};
    /// Index into all_command_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into all_command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AllCommandCalled : uint8_t { all_command_calls_refresh };

inline const auto& all_command_cases = reference_file.cases<AllCommandCase, 2>("all_command");
inline const auto& all_command_changes = reference_file.changes<5>("all_command");
inline const auto& all_command_calls = reference_file.calls<AllCommandCalled, 1, 2>("all_command");

enum DesktopSummaryBuffer : int8_t { desktop_summary_panel };

struct DesktopSummaryCase {
    const char* name{};
    int32_t panel_count{};
    oa::test::Ref result{};
    /// Index into desktop_summary_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DesktopSummaryCalled : uint8_t { desktop_summary_calls_enter, desktop_summary_calls_find, desktop_summary_calls_cast, desktop_summary_calls_leave };

inline const auto& desktop_summary_cases = reference_file.cases<DesktopSummaryCase, 2>("desktop_summary");
inline const auto& desktop_summary_calls = reference_file.calls<DesktopSummaryCalled, 5, 8>("desktop_summary");

enum ApplyCommandBuffer : int8_t { apply_command_panel, apply_command_tokens, apply_command_word };

struct ApplyCommandCase {
    const char* name{};
    oa::test::Ref line{};
    int32_t panel_count{};
    oa::test::Ref tokens_command{};
    int32_t tokens_count{};
    uint8_t word_chars[12]{};
    /// Index into apply_command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ApplyCommandCalled : uint8_t { apply_command_calls_enter, apply_command_calls_find, apply_command_calls_cast, apply_command_calls_leave, apply_command_calls_copy, apply_command_calls_click, apply_command_calls_drop };

inline const auto& apply_command_cases = reference_file.cases<ApplyCommandCase, 6>("apply_command");
inline const auto& apply_command_calls = reference_file.calls<ApplyCommandCalled, 5, 28>("apply_command");

enum SelectUnitsBuffer : int8_t { select_units_tokens };

struct SelectUnitsCase {
    const char* name{};
    oa::test::Ref line{};
    int32_t tokens_count{};
    /// Index into select_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectUnitsCalled : uint8_t { select_units_calls_mask };

inline const auto& select_units_cases = reference_file.cases<SelectUnitsCase, 4>("select_units");
inline const auto& select_units_calls = reference_file.calls<SelectUnitsCalled, 3, 4>("select_units");


enum SelectUnitsAddBuffer : int8_t { select_units_add_tokens };

struct SelectUnitsAddCase {
    const char* name{};
    oa::test::Ref line{};
    int32_t tokens_count{};
    /// Index into select_units_add_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectUnitsAddCalled : uint8_t { select_units_add_calls_mask };

inline const auto& select_units_add_cases = reference_file.cases<SelectUnitsAddCase, 4>("select_units_add");
inline const auto& select_units_add_calls = reference_file.calls<SelectUnitsAddCalled, 3, 4>("select_units_add");


enum SelectUnitsOnScreenBuffer : int8_t { select_units_on_screen_tokens };

struct SelectUnitsOnScreenCase {
    const char* name{};
    oa::test::Ref line{};
    int32_t tokens_count{};
    /// Index into select_units_on_screen_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectUnitsOnScreenCalled : uint8_t { select_units_on_screen_calls_mask, select_units_on_screen_calls_visible };

inline const auto& select_units_on_screen_cases = reference_file.cases<SelectUnitsOnScreenCase, 4>("select_units_on_screen");
inline const auto& select_units_on_screen_calls = reference_file.calls<SelectUnitsOnScreenCalled, 3, 4>("select_units_on_screen");


enum SelectUnitsOnScreenAddBuffer : int8_t { select_units_on_screen_add_tokens };

struct SelectUnitsOnScreenAddCase {
    const char* name{};
    oa::test::Ref line{};
    int32_t tokens_count{};
    /// Index into select_units_on_screen_add_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelectUnitsOnScreenAddCalled : uint8_t { select_units_on_screen_add_calls_mask, select_units_on_screen_add_calls_visible };

inline const auto& select_units_on_screen_add_cases = reference_file.cases<SelectUnitsOnScreenAddCase, 4>("select_units_on_screen_add");
inline const auto& select_units_on_screen_add_calls = reference_file.calls<SelectUnitsOnScreenAddCalled, 3, 4>("select_units_on_screen_add");


enum AllSelectedTypesBuffer : int8_t { all_selected_types_tokens };

struct AllSelectedTypesCase {
    const char* name{};
    oa::test::Ref line{};
    int32_t tokens_count{};
    /// Index into all_selected_types_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AllSelectedTypesCalled : uint8_t { all_selected_types_calls_matching };

inline const auto& all_selected_types_cases = reference_file.cases<AllSelectedTypesCase, 2>("all_selected_types");
inline const auto& all_selected_types_calls = reference_file.calls<AllSelectedTypesCalled, 1, 2>("all_selected_types");


enum VisibleSelectedTypesBuffer : int8_t { visible_selected_types_tokens };

struct VisibleSelectedTypesCase {
    const char* name{};
    oa::test::Ref line{};
    int32_t tokens_count{};
    /// Index into visible_selected_types_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VisibleSelectedTypesCalled : uint8_t { visible_selected_types_calls_matching };

inline const auto& visible_selected_types_cases = reference_file.cases<VisibleSelectedTypesCase, 2>("visible_selected_types");
inline const auto& visible_selected_types_calls = reference_file.calls<VisibleSelectedTypesCalled, 1, 2>("visible_selected_types");


enum ClearChatBuffer : int8_t { clear_chat_game, clear_chat_tokens };

struct ClearChatCase {
    oa::test::Ref line{};
    uint16_t game_write{};
    uint16_t game_read{};
    int32_t tokens_count{};
    oa::test::Ref world{};
    /// Index into clear_chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_chat_cases = reference_file.cases<ClearChatCase, 6>("clear_chat");
inline const auto& clear_chat_changes = reference_file.changes<9>("clear_chat");


enum ToggleDamageBarsBuffer : int8_t { toggle_damage_bars_tokens, toggle_damage_bars_root, toggle_damage_bars_view };

struct ToggleDamageBarsCase {
    oa::test::Ref line{};
    int32_t tokens_count{};
    oa::test::Ref root_visual{};
    uint8_t view_bars{};
    oa::test::Ref settings{};
    /// Index into toggle_damage_bars_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& toggle_damage_bars_cases = reference_file.cases<ToggleDamageBarsCase, 4>("toggle_damage_bars");
inline const auto& toggle_damage_bars_changes = reference_file.changes<4>("toggle_damage_bars");


// clang-format on

struct Files {
    fs::path root;

    Files() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        root = fs::temp_directory_path() / ("oa-unit-keys-" + std::to_string(stamp));
        OA_CHECK(fs::create_directory(root));
        OA_CHECK(fs::create_directory(root / "GameData"));
    }

    ~Files() {
        std::error_code error;
        fs::remove_all(root, error);
    }

    void put(const char* path, const std::string& text) const {
        std::ofstream file(root / path, std::ios::binary);
        file << text;
        OA_CHECK(file.good());
    }
};

void check_registration(const oa::AssetStore& store) {
    std::array<ui::CommandBinding, 44> rows{};
    std::array<ui::CommandHandler, 43> handlers{};
    ui::CommandTable table{ui::unit_command_names(), handlers, rows};
    ui::UnitKeys keys{};
    ui::register_unit_commands(table, keys, store);
    const auto& c = unit_table_cases[0];
    const auto calls = std::span{unit_table_calls}.subspan(c.first_call, c.call_count);
    OA_CHECK(calls.size() == 45 && calls.back().called == unit_table_calls_keys);
    OA_CHECK(table.names.size() == 44 && table.count == 44);
    OA_CHECK(ui::unit_handler_count == 43 && ui::unit_command_count == 44);
    if (table.count != 44 || table.names.size() != 44)
        return;
    constexpr unsigned order[]{24, 28, 42, 3,  43, 36, 39, 40, 41, 37, 38, 34, 35, 30, 23,
                               22, 32, 33, 31, 29, 26, 17, 16, 18, 19, 27, 44, 4,  5,  25,
                               9,  10, 7,  8,  11, 12, 13, 6,  20, 2,  14, 15, 1,  21};
    for (size_t i = 0; i < 44; ++i) {
        const auto index = order[i] - 1;
        const auto& call = calls[index];
        OA_CHECK(call.called == unit_table_calls_command && call.argument_count == 3);
        OA_CHECK(call.arguments[0].buffer == -3 && call.arguments[1].buffer == -3);
        OA_CHECK(rows[i].name == order[i]);
        OA_CHECK(rows[i].mask == call.arguments[2].offset);
        OA_CHECK(rows[i].handler == (index < 32 ? index + 1 : index));
    }
    OA_CHECK(std::string_view(table.names[0]) == "UnitCommand");
    OA_CHECK(std::string_view(table.names[31]) == "Facing");
    OA_CHECK(std::string_view(table.names[32]) == "FacingQueue");
    OA_CHECK(std::string_view(table.names[33]) == "DebugToggleMovie");
    OA_CHECK(std::string_view(table.names[43]) == "PasteUnitFromClipboard");
    OA_CHECK(keys.count == 1 && keys.find(97) == "UnitCommand Move");
    for (auto& row : rows)
        row.mask = 0;
    ui::register_unit_commands(table, keys, store);
    OA_CHECK(table.count == 44 && rows[0].mask == 16 && rows[2].mask == 4);
}

void check_other_commands(const oa::AssetStore& store) {
    std::array<const char*, 46> names{"Previous", "unitcommand"};
    const auto catalogue = ui::unit_command_names();
    std::copy(catalogue.begin(), catalogue.end(), names.begin() + 2);
    std::array<ui::CommandHandler, 45> handlers{};
    std::array<ui::CommandBinding, 46> rows{};
    ui::CommandTable table{names, handlers, rows};
    constexpr ui::CommandBinding prior[]{{1, 1, 8}, {2, 2, 2}, {}, {1, 2, 1}};
    ui::console_register_command_list(table, prior);
    OA_CHECK(table.count == 2 && rows[0].mask == 8);
    ui::UnitKeys keys{};
    ui::register_unit_commands(table, keys, store, 3, 3);
    OA_CHECK(table.count == 46);
    OA_CHECK(rows[43].name == 3 && rows[43].handler == 3 && rows[43].mask == 16);
    OA_CHECK(rows[44].name == 2 && rows[44].handler == 2 && rows[44].mask == 2);
    OA_CHECK(rows[45].name == 23 && rows[45].handler == 23 && rows[45].mask == 16);
    ui::console_register_command(table, {1, 2, 7});
    const auto earlier =
        std::find_if(rows.begin(), rows.end(), [](auto& row) { return row.name == 1; });
    OA_CHECK(earlier != rows.end() && earlier->handler == 2 && earlier->mask == 7);
}

void write_commands(const Files& files, const UnitKeysCase& c, uint8_t source, const char* path) {
    if (!source)
        return;
    std::string text = source == 1 ? "[OTHER]{" : "[CUSTOMKEYS]{";
    for (unsigned i = 0; i < c.source_length; ++i) {
        if (!(c.source_bits & (1u << i)))
            continue;
        text += "LOWER_";
        text += static_cast<char>('A' + i);
        text += "=";
        if (c.source_letter)
            text += static_cast<char>(c.source_letter);
        text += ";";
    }
    files.put(path, text + "}");
}

void compare(const UnitKeysCase& c) {
    Files files;
    write_commands(files, c, c.source_loose, "Keys.TDF");
    write_commands(files, c, c.source_mounted, "GameData/keys.tdf");
    oa::AssetStore store(files.root);
    ui::UnitKeys keys{};
    keys.rows[0].code = 501;
    keys.count = 1;
    ui::tdf_load_keys(keys, store);
    OA_CHECK(keys.find(501).empty());
    const auto calls = std::span{unit_keys_calls}.subspan(c.first_call, c.call_count);
    OA_CHECK(calls.front().called == unit_keys_calls_clear_keys);
    OA_CHECK(calls.back().called == unit_keys_calls_finish);
    int32_t code = 96;
    size_t assigned = 0;
    for (const auto& call : calls) {
        if (call.called == unit_keys_calls_command_text) {
            OA_CHECK(call.arguments[3].offset == 500);
            ++code;
        }
        if (call.called == unit_keys_calls_assign) {
            OA_CHECK(assigned < keys.count && keys.rows[assigned].code == code);
            OA_CHECK(keys.find(code) == std::string(1, static_cast<char>(c.source_letter)));
            ++assigned;
        }
    }
    OA_CHECK(keys.count == assigned);
}

void check_selection() {
    Files files;
    files.put("Keys.tdf", "[CUSTOMKEYS]{}");
    files.put("GameData/keys.tdf", "[CUSTOMKEYS]{UPPER_A=TogglePause;}");
    ui::UnitKeys keys{};
    ui::tdf_load_keys(keys, oa::AssetStore(files.root));
    OA_CHECK(keys.count == 0);
    files.put(
        "Keys.tdf",
        "[CUSTOMKEYS]{XCHAR_A6=FacingQueue;XCHAR_FF=Facing;LOWER_A=" + std::string(520, 'a') + ";}"
    );
    ui::tdf_load_keys(keys, oa::AssetStore(files.root));
    OA_CHECK(keys.count == 4 && keys.find(65).empty());
    OA_CHECK(keys.find(166) == "FacingQueue" && keys.find(167) == "FacingQueue");
    OA_CHECK(keys.find(255) == "Facing");
    OA_CHECK(keys.find(97) == std::string(499, 'a'));
    files.put("Keys.tdf", "[OTHER]{}");
    ui::tdf_load_keys(keys, oa::AssetStore(files.root));
    OA_CHECK(keys.count == 1 && keys.find(65) == "TogglePause" && keys.find(97).empty());
    misc::KeyCommands schema;
    OA_CHECK(misc::read_key_commands({}, &schema));
    std::string all = "[CUSTOMKEYS]{";
    for (const auto& binding : schema.bindings) {
        all += binding.name;
        all += "=MoveToNextUnit;";
    }
    files.put("Keys.tdf", all + "}");
    ui::tdf_load_keys(keys, oa::AssetStore(files.root));
    OA_CHECK(keys.count == 335 && keys.rows.size() == 335);
    for (size_t i = 1; i < keys.count; ++i)
        OA_CHECK(keys.rows[i - 1].code < keys.rows[i].code);
    for (const auto& binding : schema.bindings)
        OA_CHECK(keys.find(binding.code) == "MoveToNextUnit");
}

using Words = std::vector<std::string>;
using Commands = std::vector<Words>;

Words words(const ui::CommandLine& line) {
    Words result;
    for (int32_t i = 0; i < line.tokens.count; ++i)
        result.emplace_back(ui::console_get_token(line, i, ""));
    return result;
}

void compare(const BoundKeyCase& c) {
    auto keys = std::make_unique<ui::UnitKeys>();
    keys->count = c.found_slot;
    keys->rows[0].code = c.code;
    std::memcpy(keys->rows[0].command, c.text_chars, sizeof c.text_chars);

    // Each temporary string has its own slot. Reconstruct the arguments in call order.
    std::array<char, 512> work{};
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = bound_key_changes[c.first_change + i];
        OA_CHECK(change.buffer == bound_key_work);
        work.at(change.offset) = static_cast<char>(change.value);
    }
    Commands expected;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = bound_key_calls[c.first_call + i];
        if (call.called != bound_key_calls_execute)
            continue;
        OA_CHECK(call.arguments[1].offset == 0);
        const auto arg = call.arguments[0];
        const char* text = "";
        if (arg.buffer == bound_key_text)
            text = keys->rows[0].command;
        else if (arg.buffer == bound_key_work)
            text = &work.at(static_cast<size_t>(arg.offset));
        else
            OA_CHECK(arg.buffer == -3);
        ui::CommandLine line{};
        ui::console_tokenize_line(line, text);
        expected.push_back(words(line));
    }

    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::KingdomsMatchSettings settings{};
    ui::CommandContext state{*game};
    state.match = &settings;
    state.developer = 1;
    state.previous[0] = 'Z';
    Commands actual;
    state.hooks.context = &actual;
    // The switch is read once for every command, even when the line is empty.
    state.hooks.cheats = [](void* context, const oa::kingdoms::KingdomsMatchSettings&) -> uint8_t {
        static_cast<Commands*>(context)->emplace_back();
        return 0;
    };
    const ui::CommandHandler handlers[]{[](ui::CommandContext& ctx, const ui::CommandLine& line) {
        static_cast<Commands*>(ctx.hooks.context)->back() = words(line);
    }};
    state.table.handlers = handlers;
    ui::console_set_fallback_handler(state.table, 1, 16);
    ui::console_exec_key_binding(state, *keys, c.code);
    OA_CHECK(actual == expected);
    OA_CHECK(std::string_view(state.previous) == "Z");
}

void compare(const EffectiveCheatsCase& c) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->mission = c.game_mission.buffer == effective_cheats_mission ? 1 : 0;
    oa::kingdoms::KingdomsMatchSettings settings{};
    settings.allow_cheating = c.settings_enabled;
    const oa::kingdoms::sim::core::units::MissionHeader header{c.mission_kind};
    OA_CHECK(ui::console_effective_cheats(*game, settings, header) == c.result);
}

namespace hud = oa::kingdoms::ui::hud;

/// Follow each recorded dispatch through the mask reader or the visible-unit walk.
template <class Cases, class Calls, class Kind>
void check_filters(
    const Cases& cases, const Calls& calls, Kind mask_call, ui::CommandHandler select
) {
    namespace walk = oa::kingdoms::sim::core::walk;
    for (const auto& c : cases) {
        auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
        std::array<oa::kingdoms::KingdomsUnit, 2> pool{};
        game->unit_array_begin = 1;
        game->unit_array_end = 313;
        pool[0].flags = 0x1000010;
        pool[1].flags = 0x1000020;
        game->hot_index = 1;
        const uint16_t visible[]{1};
        hud::Desktop desktop{*game, pool, visible};
        walk::WalkHooks hooks{};
        hooks.context = pool.data();
        hooks.record_at =
            [](void* base, walk::RecordKind kind, oa::kingdoms::oa_ref32 ref) -> void* {
            OA_CHECK(kind == walk::RecordKind::unit_position);
            OA_CHECK(ref == 1 || ref == 313);
            return static_cast<oa::kingdoms::KingdomsUnit*>(base) + (ref == 313);
        };
        desktop.walk = &hooks;
        int refreshes = 0;
        desktop.hooks.context = &refreshes;
        desktop.hooks.refresh_selection = [](void* context) { ++*static_cast<int*>(context); };
        ui::CommandLine line{};
        line.tokens.count = c.tokens_count;
        ui::CommandContext state{*game};
        state.desktop = &desktop;

        struct Filter {
            const void* source{};
            int count{};
            int add{};
            int shown{};
        } filter;

        auto& h = state.unit_filters;
        h.context = &filter;
        h.token_count = [](void* context, const void* source) {
            static_cast<Filter*>(context)->source = source;
            return static_cast<const ui::CommandLine*>(source)->tokens.count;
        };
        h.token_word = [](void*, const void*, int32_t, const void* fallback) {
            return static_cast<const char*>(fallback);
        };
        h.has_operator = h.is_definition = h.is_category = [](void*, const char*) { return 0; };
        h.apply_mask = [](void* context, const ui::UnitMask&, int32_t add, int32_t shown) {
            auto& result = *static_cast<Filter*>(context);
            ++result.count;
            result.add = add;
            result.shown = shown;
        };
        select(state, line);
        OA_CHECK(c.call_count == 1);
        const auto& call = calls[c.first_call];
        if (call.called == mask_call) {
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(filter.count == 1 && refreshes == 0);
            OA_CHECK(filter.source == &line && call.arguments[0].buffer == c.line.buffer);
            OA_CHECK(call.arguments[0].offset == c.line.offset);
            OA_CHECK(filter.add == call.arguments[1].offset);
            OA_CHECK(filter.shown == call.arguments[2].offset);
        } else {
            OA_CHECK(call.argument_count == 1);
            OA_CHECK(filter.count == 0 && refreshes == 1);
            OA_CHECK(((pool[0].flags & 16) != 0) == (call.arguments[0].offset != 0));
            OA_CHECK((pool[1].flags & 16) != 0);
        }
    }
}

/// The first unit is selected. Only one of the two matching peers is visible.
template <class Cases, class Calls>
void check_matching_types(const Cases& cases, const Calls& calls, ui::CommandHandler select) {
    for (const auto& c : cases) {
        auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
        std::array<oa::kingdoms::KingdomsUnit, 4> units{};
        game->players[0].units_begin = 0;
        game->players[0].units_end = 3;
        for (uint16_t i = 0; i < units.size(); ++i) {
            units[i].flags = 0x1000020;
            units[i].slot_index = i;
            units[i].type_index = 511;
        }
        units[0].flags |= 16;
        units[3].type_index = 31;
        const uint16_t visible[]{1, 3};
        game->hot_index = 2;
        hud::Desktop desktop{*game, units, visible};
        desktop.seat_slots = true;
        int refreshes = 0;
        desktop.hooks.context = &refreshes;
        desktop.hooks.refresh_selection = [](void* context) { ++*static_cast<int*>(context); };
        ui::CommandContext state{*game};
        state.desktop = &desktop;
        ui::CommandLine line{};
        line.tokens.count = c.tokens_count;
        select(state, line);
        OA_CHECK(c.call_count == 1 && refreshes == 1);
        const auto& call = calls[c.first_call];
        OA_CHECK(call.argument_count == 1);
        OA_CHECK((units[0].flags & 16) != 0);
        OA_CHECK((units[1].flags & 16) != 0);
        OA_CHECK(((units[2].flags & 16) != 0) == (call.arguments[0].offset == 0));
        OA_CHECK((units[3].flags & 16) == 0);
    }
}

void compare(const ClearChatCase& c) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->ring_write = c.game_write;
    game->ring_read = c.game_read;
    auto expected = std::make_unique<oa::kingdoms::KingdomsGame>(*game);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = clear_chat_changes[c.first_change + i];
        OA_CHECK(change.buffer == clear_chat_game);
        reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
    }
    ui::CommandContext state{*game};
    ui::CommandLine line{};
    line.tokens.count = c.tokens_count;
    ui::console_clear_chat(state, line);
    OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(*game)) == 0);
}

void compare(const ToggleDamageBarsCase& c) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    oa::kingdoms::ui::frontend::messages::VisualSettings visual{};
    visual.damage_bars = c.view_bars;
    auto expected = visual;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = toggle_damage_bars_changes[c.first_change + i];
        OA_CHECK(change.buffer == toggle_damage_bars_view);
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    ui::CommandContext state{*game};
    state.visual = &visual;
    ui::CommandLine line{};
    line.tokens.count = c.tokens_count;
    ui::console_toggle_damage_bars(state, line);
    OA_CHECK(std::memcmp(&visual, &expected, sizeof(visual)) == 0);
}

void compare(const AllCommandCase& c) {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    game->local_seat = c.match_seat;
    game->order_mode = c.match_mode;
    game->command_flags = c.match_commands;
    game->unit_array_begin = 1;
    game->unit_array_end = 1;
    auto& seat = game->players[game->local_seat];
    seat.units_begin = 1 + static_cast<uint32_t>(c.match_begin.offset);
    seat.units_end = 1 + static_cast<uint32_t>(c.match_last.offset);
    oa::kingdoms::KingdomsUnit unit{};
    unit.flags = c.pool_flags;
    auto expected = std::make_unique<oa::kingdoms::KingdomsGame>(*game);
    auto expected_unit = unit;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = all_command_changes[c.first_change + i];
        OA_CHECK(change.buffer == all_command_match || change.buffer == all_command_pool);
        auto* bytes = change.buffer == all_command_match
                          ? reinterpret_cast<uint8_t*>(expected.get())
                          : reinterpret_cast<uint8_t*>(&expected_unit);
        bytes[change.offset] = change.value;
    }

    std::vector<AllCommandCalled> calls;
    hud::Desktop desktop{*game, std::span(&unit, 1)};
    desktop.hooks.context = &calls;
    desktop.hooks.refresh_selection = [](void* p) {
        static_cast<std::vector<AllCommandCalled>*>(p)->push_back(all_command_calls_refresh);
    };
    ui::CommandContext state{*game};
    state.desktop = &desktop;
    ui::CommandLine line{};
    line.tokens.count = c.tokens_count;
    ui::console_select_all_units(state, line);
    OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(*game)) == 0);
    OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof(unit)) == 0);
    OA_CHECK(calls.size() == c.call_count);
    for (uint32_t i = 0; i < c.call_count; ++i)
        OA_CHECK(calls.at(i) == all_command_calls[c.first_call + i].called);
}

/// A desktop with a unit menu and three distinct named buttons.
struct ShortcutMenu {
    hud::SelectionDesktop selection{};
    hud::CommandUi controls{};
    std::array<oa::kingdoms::KingdomsWindow, 4> windows{};
    std::array<std::string, 4> names{"UnitMenu", "ATTACK", "MOVE", "GUARD"};
    std::array<uint32_t, 4> children{101, 102, 103, 104};
    std::vector<DesktopSummaryCalled> calls;
    std::vector<int32_t> messages;
    std::string button;

    static ShortcutMenu& from(void* p) { return *static_cast<ShortcutMenu*>(p); }

    ShortcutMenu() {
        selection.panel.children_begin = 4;
        selection.panel.children_end = 8;
        windows[0].children_begin = 8;
        windows[0].children_end = 20;
        for (uint32_t i = 0; i < windows.size(); ++i)
            windows[i].name = i + 1;
        controls.context = this;
        controls.lock = [](void* p) -> uint32_t {
            from(p).calls.push_back(desktop_summary_calls_enter);
            return 1;
        };
        controls.desktop = [](void* p) {
            auto& menu = from(p);
            menu.calls.push_back(desktop_summary_calls_find);
            menu.calls.push_back(desktop_summary_calls_cast);
            return &menu.selection.panel;
        };
        controls.unlock = [](void* p) { from(p).calls.push_back(desktop_summary_calls_leave); };
        controls.store.context = this;
        controls.store.bytes = [](void* p, uint32_t ref) {
            auto& menu = from(p);
            if (ref >= 101)
                return reinterpret_cast<uint8_t*>(&menu.windows.at(ref - 101));
            return reinterpret_cast<uint8_t*>(&menu.children.at(ref / 4 - 1));
        };
        controls.store.reference_of = [](void* p, const void* target) -> uint32_t {
            auto& menu = from(p);
            for (uint32_t i = 0; i < menu.windows.size(); ++i)
                if (&menu.windows[i] == target)
                    return menu.children[i];
            OA_CHECK(false);
            return 0;
        };
        controls.store.name_text = [](void* p, uint32_t ref) {
            return from(p).names.at(ref - 1).data();
        };
        controls.hooks.context = this;
        controls.hooks.handle = [](void* p,
                                   uint32_t ref,
                                   int32_t code,
                                   const oa::kingdoms::ui::gui::WindowMessage* message) {
            auto& menu = from(p);
            OA_CHECK(code == message->code);
            menu.messages.push_back(code);
            menu.button = menu.names.at(ref - 101);
            return false;
        };
    }
};

void compare(const DesktopSummaryCase& c) {
    ShortcutMenu menu;
    menu.selection.commands.count = static_cast<uint32_t>(c.panel_count);
    const auto& result = hud::ui_hud_query_desktop_page(menu.controls, menu.selection);
    OA_CHECK(c.result.buffer == desktop_summary_panel);
    OA_CHECK(c.result.offset == static_cast<int64_t>(offsetof(hud::SelectionDesktop, commands)));
    OA_CHECK(&result == &menu.selection.commands);
    OA_CHECK(result.count == static_cast<uint32_t>(c.panel_count));
    OA_CHECK(menu.calls.size() == c.call_count);
    for (uint32_t i = 0; i < c.call_count; ++i)
        OA_CHECK(menu.calls.at(i) == desktop_summary_calls[c.first_call + i].called);
}

void compare(const ApplyCommandCase& c) {
    ShortcutMenu menu;
    menu.selection.commands.count = static_cast<uint32_t>(c.panel_count);
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    ui::CommandContext state{*game};
    state.selection = &menu.selection;
    state.command_ui = &menu.controls;
    ui::CommandLine line{};
    line.tokens.count = c.tokens_count;
    line.tokens.words[1] = 1;
    std::memcpy(line.tokens.text, c.word_chars, sizeof c.word_chars);
    ui::console_apply_unit_command(state, line);

    std::vector<DesktopSummaryCalled> expected;
    std::string button;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = apply_command_calls[c.first_call + i];
        switch (call.called) {
        case apply_command_calls_enter:
            expected.push_back(desktop_summary_calls_enter);
            break;
        case apply_command_calls_find:
            expected.push_back(desktop_summary_calls_find);
            break;
        case apply_command_calls_cast:
            expected.push_back(desktop_summary_calls_cast);
            break;
        case apply_command_calls_leave:
            expected.push_back(desktop_summary_calls_leave);
            break;
        case apply_command_calls_copy:
            OA_CHECK(call.arguments[1].buffer == apply_command_panel);
            OA_CHECK(
                call.arguments[1].offset ==
                static_cast<int64_t>(offsetof(hud::SelectionDesktop, commands))
            );
            break;
        case apply_command_calls_click: {
            OA_CHECK(call.arguments[1].buffer == apply_command_word);
            OA_CHECK(call.arguments[1].offset == 0);
            // Looking up the shortcut takes the lock again.
            for (const auto action :
                 {desktop_summary_calls_enter,
                  desktop_summary_calls_find,
                  desktop_summary_calls_cast,
                  desktop_summary_calls_leave})
                expected.push_back(action);
            std::string name = line.tokens.text;
            for (auto& ch : name)
                if (ch >= 'a' && ch <= 'z')
                    ch = static_cast<char>(ch - 'a' + 'A');
            if (std::find(menu.names.begin(), menu.names.end(), name) != menu.names.end())
                button = name;
            break;
        }
        case apply_command_calls_drop:
            break;
        }
    }
    OA_CHECK(menu.calls == expected);
    OA_CHECK(menu.button == button);
    if (button.empty())
        OA_CHECK(menu.messages.empty());
    else
        OA_CHECK((menu.messages == std::vector<int32_t>{513, 514}));
}

void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("unit command keys"));
    store.discover(oa::kingdoms_discovery_plan());
    ui::UnitKeys keys{};
    ui::tdf_load_keys(keys, store);
    OA_CHECK(keys.count == 152);
    OA_CHECK(keys.find(97) == "UnitCommand Attack");
    OA_CHECK(keys.find(305) == "SelectAllUnits");
    OA_CHECK(keys.find(317) == "SelectUnits Monarch, TrackUnit");
    OA_CHECK(keys.find(280).empty());
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        installed();
    } else {
        Files files;
        files.put("Keys.tdf", "[CUSTOMKEYS]{LOWER_A=UnitCommand Move;}");
        oa::AssetStore store(files.root);
        check_registration(store);
        check_other_commands(store);
        check_selection();
        for (const auto& c : clear_chat_cases)
            compare(c);
        for (const auto& c : toggle_damage_bars_cases)
            compare(c);
        check_matching_types(
            all_selected_types_cases,
            all_selected_types_calls,
            ui::console_select_all_units_selected_type
        );
        check_matching_types(
            visible_selected_types_cases,
            visible_selected_types_calls,
            ui::console_select_units_on_screen_selected_type
        );
        check_filters(
            select_units_cases,
            select_units_calls,
            select_units_calls_mask,
            ui::console_select_units
        );
        check_filters(
            select_units_add_cases,
            select_units_add_calls,
            select_units_add_calls_mask,
            ui::console_select_units_add
        );
        check_filters(
            select_units_on_screen_cases,
            select_units_on_screen_calls,
            select_units_on_screen_calls_mask,
            ui::console_select_units_on_screen
        );
        check_filters(
            select_units_on_screen_add_cases,
            select_units_on_screen_add_calls,
            select_units_on_screen_add_calls_mask,
            ui::console_select_units_on_screen_add
        );
        for (const auto& c : all_command_cases)
            compare(c);
        for (const auto& c : desktop_summary_cases)
            compare(c);
        for (const auto& c : apply_command_cases)
            compare(c);
        for (const auto& c : bound_key_cases)
            compare(c);
        for (const auto& c : effective_cheats_cases)
            compare(c);
        for (const auto& c : unit_keys_cases)
            compare(c);
    }
    return oa::test::check_exit_status();
}
