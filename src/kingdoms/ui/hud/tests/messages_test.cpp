// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recent messages, their display order and the selection of death notices.
#include "oa/kingdoms/ui/hud/messages.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/hud/tests/cases/messages_test.txt"
};

enum DeathBuffer : int8_t { death_player, death_thread_state, death_labels };

struct DeathCase {
    const char* name{};
    oa::test::Ref seat{};
    uint8_t player_index{};
    uint32_t thread_state_seed{};
    /// Index into death_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into death_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DeathCalled : uint8_t { death_calls_lookup, death_calls_thread, death_calls_post };

using DeathCall = oa::test::Call<DeathCalled, 4>;

inline const auto& death_cases = reference_file.cases<DeathCase, 9>("death");
inline const auto& death_changes = reference_file.changes<31>("death");
inline const auto& death_calls = reference_file.calls<DeathCalled, 4, 56>("death");

enum MessagesBuffer : int8_t {
    messages_game,
    messages_root,
    messages_options,
    messages_screen,
    messages_lock,
    messages_ui,
    messages_font,
    messages_thread_state
};

struct MessagesCase {
    const char* name{};
    uint16_t game_write{};
    uint16_t game_read{};
    oa::test::Ref root_settings{};
    oa::test::Ref root_view{};
    uint8_t options_all{};
    int32_t options_limit{};
    int32_t screen_width{};
    oa::test::Ref ui_handler{};
    int32_t font_users{};
    int32_t font_advance{};
    oa::test::Ref display{};
    oa::test::Ref match_ptr{};
    oa::test::Ref copy_text{};
    /// Index into messages_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MessagesCalled : uint8_t {
    messages_calls_lock,
    messages_calls_acquire,
    messages_calls_measure,
    messages_calls_logo,
    messages_calls_copy,
    messages_calls_font_slot,
    messages_calls_thread,
    messages_calls_draw,
    messages_calls_release
};

using MessagesCall = oa::test::Call<MessagesCalled, 6>;

inline const auto& messages_cases = reference_file.cases<MessagesCase, 14>("messages");
inline const auto& messages_calls = reference_file.calls<MessagesCalled, 6, 154>("messages");

// Names, message text and the strings passed to the display and console.
struct RingCase {
    std::string text;

    struct Sender {
        int8_t seat{};
        uint8_t tag{};
    };

    std::vector<Sender> entries;
    std::vector<std::string> lines;
};

const RingCase rings[] = {
    {"A", {{1, 8}}, {}},
    {"A", {{2, 8}}, {}},
    {"", {}, {}},
    {"\nA\n\nB\n", {{9, 2}, {10, 4}}, {"A", "B", "A", "B"}},
    {"A", {{10, 8}, {1, 4}}, {"A", "A"}},
    {"AB", {{2, 8}, {8, 184}, {0, 9}}, {"AB"}},
    {"B", {{1, 8}, {10, 8}}, {"B"}},
    {"B", {{2, 4}}, {}},
    {"\n\n", {{0, 7}}, {}},
    {"A A", {{10, 8}}, {"A A"}},
    {"A A", {{10, 8}}, {"A", "A"}},
    {"A A", {{7, 8}}, {"A", "A"}},
    {"A A", {{10, 8}}, {"A", "A"}},
    {std::string(298, 'B'), {{10, 8}}, {std::string(297, 'B')}},
};

struct NoticeCase {
    const char* name{};
    std::vector<std::string> labels;
    std::vector<std::string> keys;
    std::string line;
};

const NoticeCase notices[] = {
    {"Sky", {"DEATH1"}, {"DEATH1", "DEATH1"}, "DEATH1"},
    {"Red", {"%s lost", "DEATH2"}, {"DEATH1", "DEATH2", "DEATH1"}, "Red lost"},
    {"Ve%ra",
     {"%s lost", "%s fell (100%%)", "DEATH3"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH1"},
     "Ve%ra lost"},
    {"Moss",
     {"%s lost", "%s fell (100%%)", "DEATH3"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH2"},
     "Moss fell (100%)"},
    {"Pine",
     {"%s lost", "%s fell (100%%)", "Out: %s", "DEATH4"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH4", "DEATH3"},
     "Out: Pine"},
    {"Nix",
     {"%s lost", "%s fell (100%%)", "Out: %s", "DEATH4"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH4", "DEATH2"},
     "Nix fell (100%)"},
    {"Elm",
     {"%s lost",
      "%s fell (100%%)",
      "Out: %s",
      "Four %s",
      "Five %s",
      "Six %s",
      "Seven %s",
      "DEATH8"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH4", "DEATH5", "DEATH6", "DEATH7", "DEATH8", "DEATH1"},
     "Elm lost"},
    {"Fox",
     {"%s" + std::string(252, '!'), "DEATH2"},
     {"DEATH1", "DEATH2", "DEATH1"},
     "Fox" + std::string(252, '!')},
    {"Cherry", {"[%-5.3s]", "DEATH2"}, {"DEATH1", "DEATH2", "DEATH1"}, "[Che  ]"},
};

struct Display {
    KingdomsGame game{};
    KingdomsUi ui{};
    KingdomsFontHandler font{};
    KingdomsTextHandler texts{};
    ui::gui::TextHooks text_hooks{};
    ui::text::fonts::FontHostStore store{};
    ui::text::startup::StartupHooks glyphs{};
    std::span<const MessagesCall> calls{};
    std::vector<std::string> lines;

    const MessagesCall& take(MessagesCalled expected) {
        // Copying and tokenizing happen locally. Check the copy through the
        // drawn lines and the unchanged ring, including a full text field.
        while (!calls.empty() && (calls.front().called == messages_calls_copy ||
                                  calls.front().called == messages_calls_thread))
            calls = calls.subspan(1);
        if (calls.empty()) {
            OA_CHECK(false);
            std::exit(EXIT_FAILURE);
        }
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == expected);
        return call;
    }
};

oa_ref32 get_lock(void* context) {
    const auto& call = static_cast<Display*>(context)->take(messages_calls_lock);
    return static_cast<oa_ref32>(call.result.buffer);
}

MessageDisplay acquire(void* context, oa_ref32 lock) {
    auto& d = *static_cast<Display*>(context);
    const auto& call = d.take(messages_calls_acquire);
    OA_CHECK(lock == static_cast<oa_ref32>(call.arguments[0].buffer));
    OA_CHECK(call.result.buffer == messages_ui);
    return {d.ui, d.font, d.store, d.glyphs, d.text_hooks, &d.texts};
}

void release(void* context, oa_ref32 lock) {
    const auto& call = static_cast<Display*>(context)->take(messages_calls_release);
    OA_CHECK(lock == static_cast<oa_ref32>(call.arguments[0].buffer));
}

const KingdomsFontHandler* resolve_font(void* context, const KingdomsTextHandler& handler) {
    auto& display = *static_cast<Display*>(context);
    OA_CHECK(&handler == &display.texts);
    return &display.font;
}

void measure(
    void* context,
    const KingdomsFontHandler* handler,
    int32_t* width,
    int32_t* height,
    int32_t font,
    const char* text
) {
    OA_CHECK(handler == &static_cast<Display*>(context)->font);
    const auto& call = static_cast<Display*>(context)->take(messages_calls_measure);
    OA_CHECK(static_cast<uint32_t>(font) == call.arguments[0].offset);
    OA_CHECK(std::string(text) == "Ig");
    *width = 11;
    *height = 15;
}

void logo(void* context, const KingdomsPlayer& player, int32_t x, int32_t y) {
    auto& d = *static_cast<Display*>(context);
    const auto& call = d.take(messages_calls_logo);
    const auto seat = &player - d.game.players;
    OA_CHECK(call.arguments[0].buffer == messages_game);
    OA_CHECK(
        static_cast<int64_t>(offsetof(KingdomsGame, players)) +
            seat * static_cast<int64_t>(sizeof(KingdomsPlayer)) ==
        call.arguments[0].offset
    );
    OA_CHECK(x == call.arguments[1].offset);
    OA_CHECK(y == call.arguments[2].offset);
}

int32_t font_slot(void* context) {
    auto& d = *static_cast<Display*>(context);
    return static_cast<int32_t>(d.take(messages_calls_font_slot).result.offset);
}

void draw(
    void* context,
    uint32_t font,
    int32_t x,
    int32_t y,
    int32_t slot,
    const char* text,
    int32_t limit
) {
    auto& d = *static_cast<Display*>(context);
    const auto& call = d.take(messages_calls_draw);
    OA_CHECK(call.arguments[0].buffer == messages_ui);
    OA_CHECK(font == messages_font);
    OA_CHECK(x == call.arguments[1].offset);
    OA_CHECK(y == call.arguments[2].offset);
    OA_CHECK(slot == call.arguments[4].offset);
    OA_CHECK(limit == call.arguments[5].offset);
    d.lines.emplace_back(text);
}

void check_display(const MessagesCase& c, const RingCase& ring) {
    Display d{};
    d.calls = std::span(messages_calls).subspan(c.first_call, c.call_count);
    d.ui.font_handler = static_cast<oa_ref32>(c.ui_handler.buffer);
    d.glyphs.context = &d;
    d.glyphs.draw_glyphs = draw;
    auto& slot = ui::text::fonts::font_words(d.font).slots[2];
    slot.references = c.font_users;
    slot.glyphs['A'].width = c.font_advance;
    d.game.ring_read = c.game_read;
    d.game.ring_write = c.game_write;
    size_t index = c.game_read;
    for (const auto& sender : ring.entries) {
        auto& entry = d.game.messages[index];
        entry.seat = sender.seat;
        entry.tag = sender.tag;
        std::memcpy(entry.text, ring.text.data(), ring.text.size());
        index = (index + 1) % 30;
    }
    const auto before = d.game;
    d.text_hooks.context = &d;
    d.text_hooks.font_handler = resolve_font;
    d.text_hooks.measure_text = measure;
    ui_hud_draw_messages(
        d.game,
        c.options_limit,
        c.options_all != 0,
        c.screen_width,
        {&d, get_lock, acquire, release, logo, font_slot}
    );
    OA_CHECK(d.calls.empty());
    OA_CHECK(d.lines == ring.lines);
    OA_CHECK(std::memcmp(&d.game, &before, sizeof before) == 0);
}

struct Notices {
    const NoticeCase& notice;
    std::span<const DeathCall> calls;
    uint32_t seed{};
    uint32_t after{};
    uint8_t sender{};
    std::vector<std::string> keys;
    std::string line;
};

const char* lookup(void* context, const char* key) {
    auto& state = *static_cast<Notices*>(context);
    if (!state.calls.empty() && state.calls.front().called == death_calls_thread) {
        OA_CHECK(state.seed == state.after);
        state.calls = state.calls.subspan(1);
    }
    state.keys.emplace_back(key);
    if (state.calls.empty() || state.calls.front().called != death_calls_lookup) {
        OA_CHECK(false);
        std::exit(EXIT_FAILURE);
    }
    const auto result = state.calls.front().result;
    state.calls = state.calls.subspan(1);
    OA_CHECK(result.buffer == death_labels);
    return state.notice.labels.at(static_cast<size_t>(result.offset) / 256).c_str();
}

void post(void* context, const char* line, uint8_t kind, uint16_t code, uint8_t seat) {
    auto& state = *static_cast<Notices*>(context);
    if (state.calls.empty()) {
        OA_CHECK(false);
        return;
    }
    const auto& call = state.calls.front();
    state.calls = state.calls.subspan(1);
    OA_CHECK(call.called == death_calls_post);
    OA_CHECK(kind == call.arguments[1].offset);
    OA_CHECK(code == call.arguments[2].offset);
    OA_CHECK(seat == state.sender);
    state.line = line;
}

void check_notice(const DeathCase& c, const NoticeCase& notice) {
    KingdomsPlayer player{};
    std::memcpy(player.name, notice.name, std::strlen(notice.name));
    player.index = c.player_index;
    Notices state{
        notice,
        std::span(death_calls).subspan(c.first_call, c.call_count),
        c.thread_state_seed,
        c.thread_state_seed,
        c.player_index,
        {},
        {}
    };
    for (const auto& change : std::span(death_changes).subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == death_thread_state);
        const uint32_t shift = (change.offset - 20) * 8;
        state.after = (state.after & ~(0xffu << shift)) | (uint32_t{change.value} << shift);
    }
    ui_hud_post_death_text(player, state.seed, {&state, lookup, post});
    OA_CHECK(state.seed == state.after);
    OA_CHECK(state.calls.empty());
    OA_CHECK(state.keys == notice.keys);
    OA_CHECK(state.line == notice.line);
}

// A malformed language entry must never read a second argument.
void check_extra_placeholder() {
    KingdomsPlayer player{};
    std::memcpy(player.name, "Bee", 4);
    std::string posted;
    DeathTextHooks hooks{};
    hooks.context = &posted;
    hooks.lookup = [](void*, const char* key) {
        return std::string_view(key) == "DEATH1" ? "%s and %s" : key;
    };
    hooks.post = [](void* context, const char* text, uint8_t, uint16_t, uint8_t) {
        *static_cast<std::string*>(context) = text;
    };
    uint32_t seed = 1;
    ui_hud_post_death_text(player, seed, hooks);
    OA_CHECK(posted == "%s and %s");
}

} // namespace

int main() {
    static_assert(std::size(rings) == oa::test::row_count<decltype(messages_cases)>);
    for (size_t i = 0; i < std::size(rings); ++i)
        check_display(messages_cases[i], rings[i]);
    static_assert(std::size(notices) == oa::test::row_count<decltype(death_cases)>);
    for (size_t i = 0; i < std::size(notices); ++i)
        check_notice(death_cases[i], notices[i]);
    check_extra_placeholder();
    return oa::test::check_exit_status();
}
