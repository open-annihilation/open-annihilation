// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Triggers, start placement and mission commands of the map script.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <span>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace script = oa::kingdoms::sim::scenario::map_script;

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using script::CommandWords;
using script::MapScript;
using script::MapScriptHolder;
using script::MapScriptHooks;
using script::OrderNote;
using script::ScriptValue;
using script::TriggerRect;
using script::WorldPoint;

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_armed = 0x80000000u;
constexpr int32_t k_snap_height = 9 << 16;

struct Invoke {
    char name[24]{};
    int32_t prefix_a{};
    int32_t prefix_b{};
    int32_t prefix_c{};
    int32_t arg0{};
    int32_t arg1{};
    int32_t arg2{};
    int32_t arg3{};
};

struct PlaceCall {
    uint8_t player{};
    uint16_t type_id{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t mark_a{};
    int32_t mark_b{};
    int32_t mark_c{};
    int32_t mark_d{};
    int32_t mark_e{};
};

struct MarkerRow {
    int32_t index{};
    WorldPoint point;
};

struct NumberNote {
    char key[24]{};
    int32_t value{};
};

struct Rig {
    MapScriptHooks hooks{};
    KingdomsGame* game = nullptr;
    KingdomsPlayerInfo info[11]{};
    KingdomsPlayer* seat = nullptr;
    bool null_seat = false;
    bool null_def = false;
    bool have_def = false;
    bool place_null = false;
    bool null_script = false;
    bool give_block = false;
    bool store_through_slot = false;
    bool trace_view = false;
    bool reverse_shuffle = false;
    KingdomsUnitDef def{};
    KingdomsUnit placed{};
    int32_t kind = 0;
    int kind_calls = 0;
    int marker_hit = 0;
    int marker_calls = 0;
    int32_t marker_indexes[12]{};
    WorldPoint marker_point{};
    MarkerRow marker_rows[8]{};
    int marker_rows_n = 0;
    int view_calls = 0;
    int32_t view_x = 0;
    int32_t view_y = 0;
    int32_t view_z = 0;
    int place_count = 0;
    PlaceCall places[12]{};
    int invoke_count = 0;
    Invoke invokes[8]{};
    int shuffle_calls = 0;
    int32_t shuffle_unused = -1;
    int32_t shuffle_length = 0;
    int finish_calls = 0;
    int32_t finish_a = 0;
    int32_t finish_b = 0;
    int refresh_calls = 0;
    int gap_calls = 0;
    int32_t gap = 0;
    int sound_calls = 0;
    int32_t sound_kind = 0;
    int32_t sound_zero = -1;
    int32_t sound_volume = 0;
    char sound_name[32]{};
    int kill_calls = 0;
    int find_calls = 0;
    int snap_calls = 0;
    int choose_calls = 0;
    int32_t choose_kind = 0;
    int32_t choose_zero_a = -1;
    int32_t choose_zero_b = -1;
    uint8_t choose_lead = 0;
    uint8_t script_byte = 0;
    int issue_calls = 0;
    uint8_t issued_lead = 0;
    int32_t issued_one = 0;
    int32_t issued_zero[6]{};
    int parse_calls = 0;
    uint8_t order_lead = 0;
    char order_text[32]{};
    int type_calls = 0;
    uint32_t type_value = 0x11;
    char type_name[32]{};
    uint8_t side = 0;
    int open_calls = 0;
    int32_t open_mode = -1;
    char open_name[32]{};
    int transfer_calls = 0;
    const char* transfer_token = nullptr;
    void* transfer_slot = nullptr;
    int32_t transfer_extra = -1;
    int32_t stored_bits = 0;
    int close_calls = 0;
    int blend_calls = 0;
    int32_t blend_first = 0;
    int32_t blend_frames = 0;
    int convert_calls = 0;
    uint32_t convert_result = 0;
    int32_t convert_zero = -1;
    int clamp_calls = 0;
    float clamp_value = 0;
    float clamp_limit = 0;
    int piece_saves = 0;
    int piece_loads = 0;
    int init_calls = 0;
    const char* init_title = nullptr;
    MapScript* init_script = nullptr;
    int alloc_calls = 0;
    void* alloc_registry = nullptr;
    MapScript* alloc_script = nullptr;
    int opened_count = 0;
    char opened[20][24]{};
    int present_count = 0;
    const char* present[8]{};
    int write_count = 0;
    NumberNote writes[8]{};
    int read_count = 0;
    int32_t read_values[8]{};
    char read_keys[8][24]{};
    const char* token_line = nullptr;
    const char* token_end = nullptr;
    int prepared_count = 0;
    const char* prepared[4]{};
    int oct_calls = 0;
    int32_t oct_x = 0;
    int32_t oct_z = 0;

    Rig() { bind(); }

    void bind();
};

Rig* rig_of(void* context) {
    return static_cast<Rig*>(context);
}

void remember(Rig* rig, const char* name) {
    if (rig->opened_count < 20 && name != nullptr)
        std::snprintf(rig->opened[rig->opened_count], 24, "%s", name);
    ++rig->opened_count;
}

int listed(const Rig* rig, const char* name) {
    for (int i = 0; i < rig->present_count; ++i) {
        if (rig->present[i] != nullptr && std::strcmp(rig->present[i], name) == 0)
            return 1;
    }
    return 0;
}

int32_t open_section(void* context, void* /*account*/, const char* name) {
    Rig* rig = rig_of(context);
    remember(rig, name);
    return listed(rig, name);
}

int32_t open_blob(void* context, void* /*account*/, const char* name) {
    Rig* rig = rig_of(context);
    remember(rig, name);
    return listed(rig, name);
}

void write_number(void* context, void* /*account*/, const char* key, int32_t value) {
    Rig* rig = rig_of(context);
    if (rig->write_count < 8) {
        std::snprintf(rig->writes[rig->write_count].key, 24, "%s", key);
        rig->writes[rig->write_count].value = value;
    }
    ++rig->write_count;
}

int32_t read_number(void* context, void* /*account*/, const char* key, int32_t /*fallback*/) {
    Rig* rig = rig_of(context);
    int32_t value = 0;
    if (rig->read_count < 8) {
        std::snprintf(rig->read_keys[rig->read_count], 24, "%s", key);
        value = rig->read_values[rig->read_count];
    }
    ++rig->read_count;
    return value;
}

void note_init(void* context, MapScript& map, const char* title) {
    Rig* rig = rig_of(context);
    ++rig->init_calls;
    rig->init_script = &map;
    rig->init_title = title;
}

void note_alloc(void* context, MapScript& map, void* registry) {
    Rig* rig = rig_of(context);
    ++rig->alloc_calls;
    rig->alloc_script = &map;
    rig->alloc_registry = registry;
}

void invoke_script(
    void* context,
    MapScript& /*map*/,
    const char* name,
    int32_t prefix_a,
    int32_t prefix_b,
    int32_t prefix_c,
    int32_t arg0,
    int32_t arg1,
    int32_t arg2,
    int32_t arg3
) {
    Rig* rig = rig_of(context);
    if (rig->invoke_count < 8) {
        Invoke& row = rig->invokes[rig->invoke_count];
        std::snprintf(row.name, sizeof row.name, "%s", name);
        row.prefix_a = prefix_a;
        row.prefix_b = prefix_b;
        row.prefix_c = prefix_c;
        row.arg0 = arg0;
        row.arg1 = arg1;
        row.arg2 = arg2;
        row.arg3 = arg3;
    }
    ++rig->invoke_count;
}

void save_pieces(void* context, MapScript& /*map*/, void* /*account*/) {
    ++rig_of(context)->piece_saves;
}

void load_pieces(void* context, MapScript& /*map*/, void* /*account*/) {
    ++rig_of(context)->piece_loads;
}

int32_t mission_kind(void* context, const KingdomsGame& /*game*/) {
    Rig* rig = rig_of(context);
    ++rig->kind_calls;
    return rig->kind;
}

int32_t note_marker(void* context, const KingdomsGame& /*game*/, WorldPoint& point, int32_t index) {
    Rig* rig = rig_of(context);
    if (rig->marker_calls < 12)
        rig->marker_indexes[rig->marker_calls] = index;
    ++rig->marker_calls;
    for (int i = 0; i < rig->marker_rows_n; ++i) {
        if (rig->marker_rows[i].index == index) {
            point = rig->marker_rows[i].point;
            return 1;
        }
    }
    if (rig->marker_hit == 0)
        return 0;
    point = rig->marker_point;
    return 1;
}

void set_view(void* context, int32_t x, int32_t y, int32_t z) {
    Rig* rig = rig_of(context);
    ++rig->view_calls;
    rig->view_x = x;
    rig->view_y = y;
    rig->view_z = z;
    if (rig->trace_view)
        std::fprintf(stderr, "VIEW\n");
}

int32_t octagon(void* context, int32_t step_x, int32_t step_z) {
    Rig* rig = rig_of(context);
    ++rig->oct_calls;
    rig->oct_x = step_x;
    rig->oct_z = step_z;
    const int32_t abs_x = step_x < 0 ? -step_x : step_x;
    const int32_t abs_z = step_z < 0 ? -step_z : step_z;
    if (abs_x > abs_z)
        return abs_x + (abs_z >> 2);
    return abs_z + (abs_x >> 2);
}

KingdomsPlayer* unit_seat(void* context, const KingdomsUnit& /*unit*/) {
    Rig* rig = rig_of(context);
    if (rig->null_seat)
        return nullptr;
    return rig->seat;
}

const KingdomsUnitDef* unit_def(void* context, const KingdomsUnit& /*unit*/) {
    Rig* rig = rig_of(context);
    if (rig->null_def)
        return nullptr;
    return &rig->def;
}

const KingdomsPlayerInfo* player_info(void* context, const KingdomsPlayer& player) {
    Rig* rig = rig_of(context);
    if (rig->game == nullptr)
        return nullptr;
    const KingdomsPlayer* begin = rig->game->players;
    const auto index = &player - begin;
    if (index < 0 || index >= 11)
        return nullptr;
    return &rig->info[index];
}

uint8_t side_index(void* context, const KingdomsPlayerInfo& /*info*/) {
    return rig_of(context)->side;
}

uint32_t type_id(void* context, const char* name) {
    Rig* rig = rig_of(context);
    ++rig->type_calls;
    if (name == nullptr)
        rig->type_name[0] = '\0';
    else
        std::snprintf(rig->type_name, sizeof rig->type_name, "%s", name);
    return rig->type_value;
}

const KingdomsUnitDef* find_def(void* context, const char* /*name*/) {
    Rig* rig = rig_of(context);
    ++rig->find_calls;
    if (!rig->have_def)
        return nullptr;
    return &rig->def;
}

KingdomsUnit* place_unit(
    void* context,
    uint8_t player,
    uint16_t type,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t mark_a,
    int32_t mark_b,
    int32_t mark_c,
    int32_t mark_d,
    int32_t mark_e
) {
    Rig* rig = rig_of(context);
    if (rig->place_count < 12) {
        PlaceCall& row = rig->places[rig->place_count];
        row.player = player;
        row.type_id = type;
        row.x = x;
        row.y = y;
        row.z = z;
        row.mark_a = mark_a;
        row.mark_b = mark_b;
        row.mark_c = mark_c;
        row.mark_d = mark_d;
        row.mark_e = mark_e;
    }
    ++rig->place_count;
    if (rig->place_null)
        return nullptr;
    return &rig->placed;
}

void show_start_error(void* /*context*/, const char* text) {
    std::fprintf(stderr, "%s\n", text);
}

void shuffle_starts(void* context, int32_t* begin, int32_t* end, int32_t unused) {
    Rig* rig = rig_of(context);
    ++rig->shuffle_calls;
    rig->shuffle_unused = unused;
    rig->shuffle_length = static_cast<int32_t>(end - begin);
    if (!rig->reverse_shuffle || begin == nullptr || end == nullptr)
        return;
    const int32_t count = static_cast<int32_t>(end - begin);
    for (int32_t i = 0; i < count / 2; ++i) {
        const int32_t tmp = begin[i];
        begin[i] = begin[count - 1 - i];
        begin[count - 1 - i] = tmp;
    }
}

int32_t sound_gap(void* context, const KingdomsGame& /*game*/) {
    Rig* rig = rig_of(context);
    ++rig->gap_calls;
    return rig->gap;
}

void play_named_sound(void* context, const char* name, int32_t kind, int32_t zero, int32_t volume) {
    Rig* rig = rig_of(context);
    ++rig->sound_calls;
    rig->sound_kind = kind;
    rig->sound_zero = zero;
    rig->sound_volume = volume;
    if (name == nullptr)
        rig->sound_name[0] = '\0';
    else
        std::snprintf(rig->sound_name, sizeof rig->sound_name, "%s", name);
}

void snap_immobile(void* context, const KingdomsUnitDef& def, WorldPoint& point) {
    Rig* rig = rig_of(context);
    ++rig->snap_calls;
    if (def.bmcode != 0)
        return;
    const int16_t footprints[2] = {def.footprint_x, def.footprint_z};
    int32_t* axes[2] = {&point.x, &point.z};
    for (int i = 0; i < 2; ++i) {
        const int32_t pulled = *axes[i] - (static_cast<int32_t>(footprints[i]) << 19);
        const int32_t cell = (pulled + 0x80000) >> 20;
        *axes[i] = (static_cast<int32_t>(footprints[i]) + cell * 2) << 19;
    }
    point.y = k_snap_height;
}

void kill_units(void* context) {
    ++rig_of(context)->kill_calls;
}

void parse_order(void* context, KingdomsUnit& /*unit*/, const char* text, OrderNote& note) {
    Rig* rig = rig_of(context);
    ++rig->parse_calls;
    rig->order_lead = note.lead;
    if (text == nullptr)
        rig->order_text[0] = '\0';
    else
        std::snprintf(rig->order_text, sizeof rig->order_text, "%s", text);
    if (rig->give_block)
        note.block = ::operator new(4);
}

const uint8_t* choose_order(
    void* context,
    uint8_t* lead,
    int32_t kind,
    KingdomsUnit* /*attacker*/,
    KingdomsUnit* /*target*/,
    int32_t zero_a,
    int32_t zero_b
) {
    Rig* rig = rig_of(context);
    ++rig->choose_calls;
    rig->choose_kind = kind;
    rig->choose_zero_a = zero_a;
    rig->choose_zero_b = zero_b;
    rig->choose_lead = lead == nullptr ? 0 : *lead;
    if (rig->null_script)
        return nullptr;
    return &rig->script_byte;
}

void issue_order(
    void* context,
    uint8_t lead,
    int32_t one,
    KingdomsUnit* /*attacker*/,
    KingdomsUnit* /*target*/,
    int32_t zero_a,
    int32_t zero_b,
    int32_t zero_c,
    int32_t zero_d,
    int32_t zero_e,
    int32_t zero_f
) {
    Rig* rig = rig_of(context);
    ++rig->issue_calls;
    rig->issued_lead = lead;
    rig->issued_one = one;
    rig->issued_zero[0] = zero_a;
    rig->issued_zero[1] = zero_b;
    rig->issued_zero[2] = zero_c;
    rig->issued_zero[3] = zero_d;
    rig->issued_zero[4] = zero_e;
    rig->issued_zero[5] = zero_f;
}

void open_value(void* context, ScriptValue& /*value*/, int32_t mode, const char* name) {
    Rig* rig = rig_of(context);
    ++rig->open_calls;
    rig->open_mode = mode;
    if (name == nullptr)
        rig->open_name[0] = '\0';
    else
        std::snprintf(rig->open_name, sizeof rig->open_name, "%s", name);
}

void transfer_value(
    void* context, ScriptValue& /*value*/, const char* token, void* slot, int32_t extra
) {
    Rig* rig = rig_of(context);
    ++rig->transfer_calls;
    rig->transfer_token = token;
    rig->transfer_slot = slot;
    rig->transfer_extra = extra;
    if (rig->store_through_slot && slot != nullptr)
        *static_cast<int32_t*>(slot) = rig->stored_bits;
}

void close_value(void* context, ScriptValue& /*value*/) {
    ++rig_of(context)->close_calls;
}

void blend_view(void* context, int32_t first, int32_t frames) {
    Rig* rig = rig_of(context);
    ++rig->blend_calls;
    rig->blend_first = first;
    rig->blend_frames = frames;
}

uint32_t
convert_unit(void* context, KingdomsUnit& /*unit*/, KingdomsPlayer& /*seat*/, int32_t zero) {
    Rig* rig = rig_of(context);
    ++rig->convert_calls;
    rig->convert_zero = zero;
    return rig->convert_result;
}

void clamp_current(void* context, float& current, float limit, float value) {
    Rig* rig = rig_of(context);
    ++rig->clamp_calls;
    rig->clamp_value = value;
    rig->clamp_limit = limit;
    current = value;
    if (value == value && value > limit)
        current = limit;
}

void refresh_sight(void* context) {
    ++rig_of(context)->refresh_calls;
}

void finish_starts(void* context, int32_t first, int32_t second) {
    Rig* rig = rig_of(context);
    ++rig->finish_calls;
    rig->finish_a = first;
    rig->finish_b = second;
}

void clear_tokens(void* /*context*/, CommandWords& words) {
    words.count = 0;
}

void tokenize(void* context, CommandWords& words, const char* line, const char* end) {
    Rig* rig = rig_of(context);
    rig->token_line = line;
    rig->token_end = end;
    words.count = rig->prepared_count;
    for (int32_t i = 0; i < rig->prepared_count && i < script::command_word_limit; ++i)
        words.words[static_cast<std::size_t>(i)] = rig->prepared[i];
}

const char*
token(void* /*context*/, const CommandWords& words, int32_t index, const char* fallback) {
    if (index < 0 || index >= words.count)
        return fallback;
    const char* word = words.words[static_cast<std::size_t>(index)];
    if (word == nullptr)
        return fallback;
    return word;
}

void Rig::bind() {
    hooks.context = this;
    hooks.open_section = open_section;
    hooks.open_blob = open_blob;
    hooks.write_number = write_number;
    hooks.read_number = read_number;
    hooks.init_script = note_init;
    hooks.alloc_script_state = note_alloc;
    hooks.invoke = invoke_script;
    hooks.save_pieces = save_pieces;
    hooks.load_pieces = load_pieces;
    hooks.mission_kind = mission_kind;
    hooks.marker_point = note_marker;
    hooks.set_view = set_view;
    hooks.octagon = octagon;
    hooks.unit_seat = unit_seat;
    hooks.unit_def = unit_def;
    hooks.player_info = player_info;
    hooks.side_index = side_index;
    hooks.type_id = type_id;
    hooks.find_def = find_def;
    hooks.place_unit = place_unit;
    hooks.show_start_error = show_start_error;
    hooks.shuffle_starts = shuffle_starts;
    hooks.sound_gap = sound_gap;
    hooks.play_named_sound = play_named_sound;
    hooks.snap_immobile = snap_immobile;
    hooks.kill_units = kill_units;
    hooks.parse_order = parse_order;
    hooks.choose_order = choose_order;
    hooks.issue_order = issue_order;
    hooks.open_value = open_value;
    hooks.transfer_value = transfer_value;
    hooks.close_value = close_value;
    hooks.blend_view = blend_view;
    hooks.convert_unit = convert_unit;
    hooks.clamp_current = clamp_current;
    hooks.refresh_sight = refresh_sight;
    hooks.finish_starts = finish_starts;
    hooks.clear_tokens = clear_tokens;
    hooks.tokenize = tokenize;
    hooks.token = token;
}

KingdomsGame& fresh(Rig& rig) {
    static KingdomsGame game;
    game = {};
    rig.game = &game;
    std::snprintf(game.sides[0].commander, sizeof game.sides[0].commander, "Lord");
    return game;
}

void words(Rig& rig, const char* first, const char* second = nullptr) {
    rig.prepared[0] = first;
    rig.prepared_count = 1;
    if (second != nullptr) {
        rig.prepared[1] = second;
        rig.prepared_count = 2;
    }
}

void occupy(KingdomsPlayer& player, uint8_t status, uint8_t index, uint8_t roster) {
    player.occupied = 1;
    player.status = status;
    player.index = index;
    player.roster_flag = roster;
}

void add_marker(Rig& rig, int32_t index, int32_t x, int32_t z) {
    MarkerRow& row = rig.marker_rows[rig.marker_rows_n++];
    row.index = index;
    row.point.x = x;
    row.point.z = z;
}

uint32_t float_bits(float value) {
    return std::bit_cast<uint32_t>(value);
}

float float_from(uint32_t bits) {
    return std::bit_cast<float>(bits);
}

void expect_marks(const PlaceCall& row) {
    OA_CHECK(row.mark_a == 1);
    OA_CHECK(row.mark_b == 1);
    OA_CHECK(row.mark_c == 0);
    OA_CHECK(row.mark_d == 0);
    OA_CHECK(row.mark_e == 1);
}

#ifndef _WIN32
void expect_child(void (*body)(), const char* expected, bool aborted, int exit_code) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        body();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    if (aborted)
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    else
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == exit_code);
}

void child_octagon() {
    Rig rig;
    rig.hooks.octagon = nullptr;
    TriggerRect rect{};
    rect.radius = 5;
    const KingdomsUnit unit{};
    const bool inside = script::unit_in_trigger(rect, unit, rig.hooks);
    OA_CHECK(!inside);
}

void child_missing_start() {
    Rig rig;
    rig.trace_view = true;
    KingdomsGame game{};
    script::sim_place_player_start(game, 0, 7, rig.hooks);
}

void child_side_index() {
    Rig rig;
    KingdomsGame game{};
    rig.game = &game;
    rig.marker_hit = 1;
    rig.side = 16;
    game.local_seat = 1;
    script::sim_place_player_start(game, 0, 1, rig.hooks);
}

void child_local_seat() {
    Rig rig;
    KingdomsGame game{};
    game.local_seat = 11;
    MapScriptHolder holder{};
    script::sim_script_map_start(holder, game, rig.hooks);
}

void child_trigger_list() {
    Rig rig;
    KingdomsGame game{};
    rig.game = &game;
    MapScript map{};
    words(rig, "SetTrigger");
    int32_t argc = 5;
    uint32_t argv[5] = {16, 0, 0, 0, 0};
    KingdomsUnit units[1]{};
    const uint32_t result =
        script::sim_exec_mission_command(map, game, units, "SetTrigger", argc, argv, rig.hooks);
    OA_CHECK(result == 0);
}

void child_order_script() {
    Rig rig;
    KingdomsGame game{};
    rig.game = &game;
    rig.null_script = true;
    rig.seat = &game.players[0];
    occupy(game.players[0], 1, 0, 0);
    KingdomsUnit units[3]{};
    units[1].flags = k_alive;
    units[2].flags = k_alive;
    MapScript map{};
    words(rig, "Attack");
    int32_t argc = 2;
    uint32_t argv[2] = {1, 2};
    const uint32_t result =
        script::sim_exec_mission_command(map, game, units, "Attack", argc, argv, rig.hooks);
    OA_CHECK(result == 0);
}

void child_unit_definition() {
    Rig rig;
    KingdomsGame game{};
    rig.game = &game;
    rig.null_def = true;
    KingdomsUnit units[2]{};
    units[1].flags = k_alive;
    MapScript map{};
    words(rig, "SetAttribute", "HealthPercentage");
    int32_t argc = 2;
    uint32_t argv[2] = {1, 50};
    const uint32_t result =
        script::sim_exec_mission_command(map, game, units, "SetAttribute", argc, argv, rig.hooks);
    OA_CHECK(result == 0);
}
#endif

void check_stored_triggers() {
    TriggerRect rect{};
    rect.radius = 9;
    script::store_trigger_rectangle(rect, 0x00020001u, 0xfffe0004u);
    OA_CHECK(rect.origin_x == 1);
    OA_CHECK(rect.origin_z == 2);
    OA_CHECK(rect.far_x == 4);
    OA_CHECK(rect.far_z == -2);
    OA_CHECK(rect.radius == 0);

    rect.far_x = 17476;
    rect.far_z = 13107;
    script::store_trigger_radius(rect, 0xfffe0003u, 0x19);
    OA_CHECK(rect.origin_x == 3);
    OA_CHECK(rect.origin_z == -2);
    OA_CHECK(rect.far_x == 17476);
    OA_CHECK(rect.far_z == 13107);
    OA_CHECK(rect.radius == 0x19);

    rect.far_x = 3;
    rect.far_z = 4;
    script::store_trigger_radius(rect, 0x80010002u, -1);
    OA_CHECK(rect.origin_x == 2);
    OA_CHECK(rect.origin_z == -32767);
    OA_CHECK(rect.far_x == 3);
    OA_CHECK(rect.far_z == 4);
    OA_CHECK(rect.radius == -1);
}

void check_trigger_geometry() {
    TriggerRect rect{};
    rect.origin_x = -2;
    rect.origin_z = -2;
    rect.far_x = 1;
    rect.far_z = 1;
    const MapScriptHooks quiet{};
    KingdomsUnit unit{};
    unit.cell[0] = -2;
    unit.cell[1] = -2;
    OA_CHECK(script::unit_in_trigger(rect, unit, quiet));
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    OA_CHECK(script::unit_in_trigger(rect, unit, quiet));
    unit.cell[0] = -3;
    OA_CHECK(!script::unit_in_trigger(rect, unit, quiet));
    unit.cell[0] = 1;
    unit.cell[1] = 2;
    OA_CHECK(!script::unit_in_trigger(rect, unit, quiet));
    unit.cell[1] = 1;
    unit.cell[0] = 2;
    OA_CHECK(!script::unit_in_trigger(rect, unit, quiet));

    Rig rig;
    rect = {};
    rect.radius = 5;
    unit.cell[0] = 4;
    unit.cell[1] = 4;
    OA_CHECK(script::unit_in_trigger(rect, unit, rig.hooks));
    OA_CHECK(rig.oct_x == 4 && rig.oct_z == 4);
    rect.radius = 4;
    unit.cell[0] = 4;
    unit.cell[1] = 0;
    OA_CHECK(script::unit_in_trigger(rect, unit, rig.hooks));
    rect.radius = 3;
    OA_CHECK(!script::unit_in_trigger(rect, unit, rig.hooks));
    rect.origin_x = 1;
    rect.origin_z = 2;
    rect.radius = 4;
    unit.cell[0] = 5;
    unit.cell[1] = 3;
    OA_CHECK(script::unit_in_trigger(rect, unit, rig.hooks));
    OA_CHECK(rig.oct_x == 4 && rig.oct_z == 1);
}

void check_trigger_bytes() {
    Rig rig;
    rig.read_values[0] = 0x1abcd;
    rig.read_values[1] = 2;
    rig.read_values[2] = 3;
    rig.read_values[3] = 4;
    rig.read_values[4] = 0x10001;
    TriggerRect rect{};
    int account = 0;
    script::sim_load_trigger_rect(rect, &account, rig.hooks);
    OA_CHECK(rect.origin_x == static_cast<int16_t>(0xabcd));
    OA_CHECK(rect.origin_z == 2);
    OA_CHECK(rect.far_x == 3);
    OA_CHECK(rect.far_z == 4);
    OA_CHECK(rect.radius == 0x10001);
    OA_CHECK(std::strcmp(rig.read_keys[0], "PosX") == 0);
    OA_CHECK(std::strcmp(rig.read_keys[1], "PosZ") == 0);
    OA_CHECK(std::strcmp(rig.read_keys[2], "FarCornerX") == 0);
    OA_CHECK(std::strcmp(rig.read_keys[3], "FarCornerZ") == 0);
    OA_CHECK(std::strcmp(rig.read_keys[4], "Radius") == 0);

    rect.origin_x = -2;
    rect.origin_z = 6;
    rect.far_x = -4;
    rect.far_z = 8;
    rect.radius = 12;
    script::sim_save_trigger_rect(rect, &account, rig.hooks);
    OA_CHECK(rig.write_count == 5);
    OA_CHECK(std::strcmp(rig.writes[0].key, "PosX") == 0 && rig.writes[0].value == -2);
    OA_CHECK(std::strcmp(rig.writes[1].key, "PosZ") == 0 && rig.writes[1].value == 6);
    OA_CHECK(std::strcmp(rig.writes[2].key, "FarCornerX") == 0 && rig.writes[2].value == -4);
    OA_CHECK(std::strcmp(rig.writes[3].key, "FarCornerZ") == 0 && rig.writes[3].value == 8);
    OA_CHECK(std::strcmp(rig.writes[4].key, "Radius") == 0 && rig.writes[4].value == 12);
}

void check_create_and_prepare() {
    Rig rig;
    MapScript map{};
    map.trigger_count = 4;
    map.trigger_filled[3] = 1;
    map.triggers[3].radius = 5;
    script::prepare_map_script(map, "Other", rig.hooks);
    OA_CHECK(rig.init_calls == 1);
    OA_CHECK(std::strcmp(rig.init_title, "Other") == 0);
    OA_CHECK(rig.init_script == &map);
    OA_CHECK(map.trigger_count == 0);
    OA_CHECK(map.trigger_filled[3] == 0);
    OA_CHECK(map.triggers[3].radius == 0);

    MapScriptHolder holder{};
    holder.loaded = 1;
    int registry = 0;
    script::sim_create_map_script(holder, &registry, rig.hooks);
    OA_CHECK(holder.loaded == 0);
    OA_CHECK(rig.init_calls == 2);
    OA_CHECK(std::strcmp(rig.init_title, "Map Script") == 0);
    OA_CHECK(rig.alloc_calls == 1);
    OA_CHECK(rig.alloc_registry == &registry);
    OA_CHECK(rig.alloc_script == &holder.script);
}

void check_script_io() {
    Rig rig;
    MapScriptHolder holder{};
    holder.script.trigger_filled[0] = 1;
    holder.script.triggers[0].origin_x = -2;
    int account = 0;
    script::sim_save_map_script(holder, &account, rig.hooks);
    OA_CHECK(rig.opened_count == 3);
    OA_CHECK(std::strcmp(rig.opened[0], "MapScript") == 0);
    OA_CHECK(std::strcmp(rig.opened[1], "MapScriptData") == 0);
    OA_CHECK(std::strcmp(rig.opened[2], "Trigger0") == 0);
    OA_CHECK(rig.piece_saves == 1);
    OA_CHECK(rig.writes[0].value == -2);

    holder.script.trigger_filled[15] = 1;
    rig.opened_count = 0;
    script::sim_save_map_triggers(holder.script, &account, rig.hooks);
    OA_CHECK(std::strcmp(rig.opened[0], "Trigger0") == 0);
    OA_CHECK(std::strcmp(rig.opened[1], "Trigger15") == 0);

    rig.opened_count = 0;
    rig.piece_loads = 0;
    holder.loaded = 0;
    script::sim_load_map_script(holder, &account, rig.hooks);
    OA_CHECK(holder.loaded == 1);
    OA_CHECK(rig.piece_loads == 0);

    rig.present[0] = "MapScript";
    rig.present_count = 1;
    rig.piece_loads = 0;
    script::sim_load_map_script(holder, &account, rig.hooks);
    OA_CHECK(holder.loaded == 1);
    OA_CHECK(rig.piece_loads == 0);

    rig.present[1] = "MapScriptData";
    rig.present[2] = "Trigger0";
    rig.present_count = 3;
    rig.read_values[0] = 8;
    rig.read_values[1] = 9;
    rig.read_values[2] = 10;
    rig.read_values[3] = 11;
    rig.read_values[4] = 12;
    holder.script.trigger_count = 7;
    holder.script.trigger_filled[1] = 1;
    holder.script.triggers[1].radius = 99;
    script::sim_load_map_script(holder, &account, rig.hooks);
    OA_CHECK(rig.piece_loads == 1);
    OA_CHECK(holder.script.trigger_count == 1);
    OA_CHECK(holder.script.trigger_filled[0] == 1);
    OA_CHECK(holder.script.triggers[0].origin_x == 8);
    OA_CHECK(holder.script.trigger_filled[1] == 1);
    OA_CHECK(holder.script.triggers[1].radius == 99);
}

void check_destroyed_and_start() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScriptHolder holder{};
    holder.loaded = 1;
    KingdomsUnit unit{};
    unit.slot_index = 9;
    script::sim_script_unit_destroyed(holder, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);
    OA_CHECK(std::strcmp(rig.invokes[0].name, "UnitDestroyed") == 0);
    OA_CHECK(rig.invokes[0].prefix_a == 0);
    OA_CHECK(rig.invokes[0].prefix_b == 1);
    OA_CHECK(rig.invokes[0].prefix_c == 1);
    OA_CHECK(rig.invokes[0].arg0 == 9);
    OA_CHECK(rig.invokes[0].arg1 == 0 && rig.invokes[0].arg2 == 0 && rig.invokes[0].arg3 == 0);

    rig.invoke_count = 0;
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);
    OA_CHECK(rig.view_calls == 0);

    holder.loaded = 0;
    game.local_seat = 10;
    game.players[10].roster_flag = 4;
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);
    OA_CHECK(std::strcmp(rig.invokes[0].name, "Start") == 0);
    OA_CHECK(rig.invokes[0].prefix_c == 1);
    OA_CHECK(rig.invokes[0].arg0 == 4);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 0 && rig.view_y == 0 && rig.view_z == 0);

    rig.marker_hit = 1;
    rig.marker_point.x = 10 << 16;
    rig.marker_point.z = 4 << 16;
    game.map_x = std::bit_cast<float>(int32_t{5});
    game.map_y = std::bit_cast<float>(int32_t{-3});
    rig.invoke_count = 0;
    rig.view_calls = 0;
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 8);
    OA_CHECK(rig.view_y == 5);
    OA_CHECK(rig.view_z == 0);

    rig.marker_point.x = static_cast<int32_t>(0xffff0000u);
    rig.marker_point.z = 0;
    game.map_x = std::bit_cast<float>(int32_t{0});
    game.map_y = std::bit_cast<float>(int32_t{0});
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.view_x == -1);
    OA_CHECK(rig.view_y == 0);
}

void check_one_start() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    rig.marker_hit = 1;
    rig.marker_point.x = 10 << 16;
    rig.marker_point.z = 4 << 16;
    rig.side = 15;
    rig.type_value = 0x22;
    rig.placed.slot_index = 3;
    std::snprintf(game.sides[15].commander, sizeof game.sides[15].commander, "Ada");
    game.local_seat = 2;
    game.map_x = std::bit_cast<float>(int32_t{0});
    game.map_y = std::bit_cast<float>(int32_t{0});
    script::sim_place_player_start(game, 2, 0x105, rig.hooks);
    OA_CHECK(rig.marker_calls == 1);
    OA_CHECK(rig.marker_indexes[0] == 0x105);
    OA_CHECK(game.players[2].roster_flag == 0x05);
    OA_CHECK(rig.place_count == 1);
    OA_CHECK(rig.places[0].player == 2);
    OA_CHECK(rig.places[0].type_id == 0x22);
    OA_CHECK(rig.places[0].x == 10 << 16);
    OA_CHECK(rig.places[0].z == 4 << 16);
    expect_marks(rig.places[0]);
    OA_CHECK(std::strcmp(rig.type_name, "Ada") == 0);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 10 && rig.view_y == 4 && rig.view_z == 0);

    rig.view_calls = 0;
    game.local_seat = 10;
    script::sim_place_player_start(game, 2, 4, rig.hooks);
    OA_CHECK(rig.view_calls == 0);
    OA_CHECK(game.players[2].roster_flag == 4);
}

void check_match_kinds() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    MapScriptHolder holder{};
    uint32_t state = 1;
    occupy(game.players[0], 1, 0, 0);
    rig.kind = 1;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    rig.kind = 4;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.kind_calls == 2);
    OA_CHECK(rig.place_count == 0);
    OA_CHECK(rig.finish_calls == 0);
    OA_CHECK(state == 1);

    holder.loaded = 1;
    rig.kind = 2;
    rig.marker_hit = 1;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.place_count == 0);
    OA_CHECK(rig.marker_calls == 0);
    OA_CHECK(rig.finish_calls == 0);
}

void check_multiplayer_view() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.mapping_on = 1;
    settings.los_on = 1;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 0;
    game.map_x = std::bit_cast<float>(int32_t{5});
    game.map_y = std::bit_cast<float>(int32_t{-3});
    game.map_pixels_x = 170;
    game.map_pixels_y = 170;
    rig.kind = 3;
    rig.type_value = 0x31;
    occupy(game.players[1], 1, 7, 4);
    occupy(game.players[2], 2, 8, 5);
    occupy(game.players[3], 1, 1, 6);
    rig.info[3].flags_hi = 1;
    occupy(game.players[5], 2, 3, 7);
    rig.info[5].flags_hi = 2;
    occupy(game.players[9], 2, 2, 8);
    add_marker(rig, 4, 10 << 16, 4 << 16);
    add_marker(rig, 5, 30 << 16, 9 << 16);
    add_marker(rig, 7, 1 << 16, 1 << 16);
    add_marker(rig, 8, 2 << 16, 2 << 16);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.place_count == 4);
    OA_CHECK(rig.places[0].player == 7);
    OA_CHECK(rig.places[1].player == 8);
    OA_CHECK(rig.places[2].player == 3);
    OA_CHECK(rig.places[3].player == 2);
    expect_marks(rig.places[0]);
    OA_CHECK(rig.places[0].type_id == 0x31);
    OA_CHECK(std::strcmp(rig.type_name, "Lord") == 0);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 8);
    OA_CHECK(rig.view_y == 5);
    OA_CHECK(rig.view_z == 0);
    OA_CHECK(settings.mapping_on == 1);
    OA_CHECK(settings.los_on == 1);
    OA_CHECK(rig.refresh_calls == 0);
    OA_CHECK(rig.finish_calls == 1);
    OA_CHECK(rig.finish_a == 6 && rig.finish_b == 3);
    OA_CHECK(state == 1);
}

void check_scattered_start() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.mapping_on = 1;
    settings.los_on = 1;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 0;
    game.map_pixels_x = 170;
    game.map_pixels_y = 170;
    rig.kind = 3;
    occupy(game.players[0], 1, 6, 1);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.place_count == 1);
    OA_CHECK(rig.places[0].player == 6);
    OA_CHECK(rig.places[0].x == (87 << 16));
    OA_CHECK(rig.places[0].y == 0);
    OA_CHECK(rig.places[0].z == (89 << 16));
    OA_CHECK(state == 282475249u);
    OA_CHECK(rig.view_x == 0x57);
    OA_CHECK(rig.view_y == 0x59);
    OA_CHECK(rig.finish_a == 6 && rig.finish_b == 3);
}

void check_open_local() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.mapping_on = 1;
    settings.los_on = 1;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 0;
    game.map_x = std::bit_cast<float>(int32_t{5});
    game.map_y = std::bit_cast<float>(int32_t{-3});
    rig.info[0].flags_hi = 1;
    rig.kind = 3;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(settings.mapping_on == 0);
    OA_CHECK(settings.los_on == 0);
    OA_CHECK(rig.refresh_calls == 1);
    OA_CHECK(rig.view_x == 2);
    OA_CHECK(rig.view_y == -1);
    OA_CHECK(rig.view_z == 0);
    OA_CHECK(rig.finish_calls == 1);

    settings.mapping_on = 1;
    settings.los_on = 1;
    rig.info[0].flags_hi = 0;
    rig.refresh_calls = 0;
    rig.view_calls = 0;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(settings.mapping_on == 1);
    OA_CHECK(rig.refresh_calls == 0);
    OA_CHECK(rig.view_x == -2);
    OA_CHECK(rig.view_y == 1);
}

void check_skirmish_order() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 10;
    rig.kind = 2;
    rig.marker_hit = 1;
    occupy(game.players[0], 1, 4, 0);
    occupy(game.players[2], 3, 5, 0);
    occupy(game.players[3], 4, 1, 0);
    occupy(game.players[4], 1, 10, 0);
    occupy(game.players[9], 2, 9, 0);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.marker_calls == 3);
    OA_CHECK(rig.marker_indexes[0] == 0);
    OA_CHECK(rig.marker_indexes[1] == 1);
    OA_CHECK(rig.marker_indexes[2] == 2);
    OA_CHECK(rig.place_count == 3);
    OA_CHECK(rig.places[0].player == 0);
    OA_CHECK(rig.places[1].player == 2);
    OA_CHECK(rig.places[2].player == 9);
    OA_CHECK(game.players[0].roster_flag == 0);
    OA_CHECK(game.players[2].roster_flag == 1);
    OA_CHECK(game.players[9].roster_flag == 2);
    OA_CHECK(rig.finish_calls == 0);
    OA_CHECK(rig.shuffle_calls == 0);
}

void check_skirmish_shuffle() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.random_start_locations = 1;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 10;
    rig.kind = 2;
    rig.marker_hit = 1;
    rig.reverse_shuffle = true;
    occupy(game.players[0], 1, 4, 0);
    occupy(game.players[2], 3, 5, 0);
    occupy(game.players[9], 2, 9, 0);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.shuffle_calls == 1);
    OA_CHECK(rig.shuffle_unused == 0);
    OA_CHECK(rig.shuffle_length == 3);
    OA_CHECK(rig.marker_indexes[0] == 2);
    OA_CHECK(rig.marker_indexes[1] == 1);
    OA_CHECK(rig.marker_indexes[2] == 0);
    OA_CHECK(rig.places[0].player == 0);
    OA_CHECK(rig.places[2].player == 9);

    Rig two;
    KingdomsGame& other = fresh(two);
    settings.random_start_locations = 1;
    two.kind = 2;
    two.marker_hit = 1;
    two.reverse_shuffle = true;
    other.local_seat = 10;
    occupy(other.players[0], 1, 4, 0);
    occupy(other.players[1], 2, 5, 0);
    script::place_match_starts(holder, other, settings, state, two.hooks);
    OA_CHECK(two.marker_calls == 2);
    OA_CHECK(two.places[0].player == 0);
    OA_CHECK(two.places[1].player == 1);
    const bool forward = two.marker_indexes[0] == 0 && two.marker_indexes[1] == 1;
    const bool reversed = two.marker_indexes[0] == 1 && two.marker_indexes[1] == 0;
    OA_CHECK(forward || reversed);
    if (two.shuffle_calls != 0) {
        OA_CHECK(two.shuffle_unused == 0);
        OA_CHECK(two.shuffle_length == 2);
    }
}

KingdomsUnit finished_unit() {
    KingdomsUnit unit{};
    unit.flags = k_alive;
    unit.slot_index = 9;
    unit.seat_byte = 6;
    return unit;
}

void check_unit_created() {
    Rig rig;
    MapScript map{};
    KingdomsUnit unit = finished_unit();
    unit.flags = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit = finished_unit();
    unit.flags = k_alive | 0x1000u;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit = finished_unit();
    unit.build_remaining = 1.0f;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit.build_remaining = float_from(0x7f800000u);
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit.build_remaining = float_from(0x80000000u);
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);
    OA_CHECK(std::strcmp(rig.invokes[0].name, "UnitCreated") == 0);
    OA_CHECK(rig.invokes[0].prefix_a == 0);
    OA_CHECK(rig.invokes[0].prefix_b == 1);
    OA_CHECK(rig.invokes[0].prefix_c == 2);
    OA_CHECK(rig.invokes[0].arg0 == 9);
    OA_CHECK(rig.invokes[0].arg1 == 6);
    OA_CHECK((unit.trigger_bits & k_armed) != 0);

    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit = finished_unit();
    unit.build_remaining = float_from(0x7fc00000u);
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);

    unit = finished_unit();
    map.trigger_count = 1;
    map.trigger_filled[2] = 1;
    map.triggers[2].far_x = 10;
    map.triggers[2].far_z = 10;
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 2);
    OA_CHECK(std::strcmp(rig.invokes[1].name, "TriggerHit") == 0);
    OA_CHECK(rig.invokes[1].prefix_c == 3);
    OA_CHECK(rig.invokes[1].arg0 == 2);
    OA_CHECK(rig.invokes[1].arg1 == 9);
    OA_CHECK(rig.invokes[1].arg2 == 6);
    OA_CHECK(rig.invokes[1].arg3 == 0);

    unit = finished_unit();
    map = {};
    map.trigger_count = 1;
    map.trigger_filled[15] = 1;
    map.triggers[15].far_x = 3;
    map.triggers[15].far_z = 3;
    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 2);
    OA_CHECK(rig.invokes[1].arg0 == 15);
}

void check_cue() {
    Rig rig;
    KingdomsGame game{};
    OA_CHECK(script::play_mission_cue(game, "Horn", 0, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 0);
    OA_CHECK(rig.gap_calls == 1);

    rig.gap_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 1, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 0);

    rig.gap = 4;
    OA_CHECK(script::play_mission_cue(game, "Horn", 1, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 1);
    OA_CHECK(rig.sound_kind == 1);
    OA_CHECK(rig.sound_zero == 0);
    OA_CHECK(rig.sound_volume == 0x7f);
    OA_CHECK(std::strcmp(rig.sound_name, "Horn") == 0);

    rig.gap = 0;
    rig.gap_calls = 0;
    rig.sound_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 2, rig.hooks) == 0);
    OA_CHECK(rig.gap_calls == 0);
    OA_CHECK(rig.sound_calls == 1);
    OA_CHECK(rig.sound_kind == 2);

    rig.gap_calls = 0;
    rig.sound_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 4, rig.hooks) == 0);
    OA_CHECK(rig.gap_calls == 0);
    OA_CHECK(rig.sound_kind == 4);
    OA_CHECK(rig.sound_volume == 0x7f);

    rig.sound_calls = 0;
    rig.gap_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 8, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 0);
    OA_CHECK(rig.gap_calls == 1);
}

uint32_t run_command(
    Rig& rig,
    MapScript& map,
    KingdomsGame& game,
    std::span<KingdomsUnit> units,
    const char* line,
    int32_t& argc,
    uint32_t* argv
) {
    return script::sim_exec_mission_command(map, game, units, line, argc, argv, rig.hooks);
}

void check_create_command() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[1]{};
    int32_t argc = 1;
    words(rig, "Create", "Knight");
    OA_CHECK(run_command(rig, map, game, units, "Create", argc, nullptr) == 0);
    OA_CHECK(rig.find_calls == 0);

    game.local_seat = 4;
    game.players[4].index = 9;
    rig.have_def = true;
    rig.def.id = 0xab;
    rig.def.footprint_x = 1;
    rig.def.footprint_z = 1;
    rig.def.bmcode = 1;
    rig.placed.slot_index = 42;
    argc = 2;
    uint32_t argv2[2] = {2, 0};
    words(rig, "Create", "Knight");
    OA_CHECK(run_command(rig, map, game, units, "Create", argc, argv2) == 42);
    OA_CHECK(rig.places[0].player == 4);
    OA_CHECK(rig.places[0].type_id == 0xab);
    OA_CHECK(rig.places[0].x == 0x280000);
    OA_CHECK(rig.places[0].y == 0);
    OA_CHECK(rig.places[0].z == 0x80000);
    expect_marks(rig.places[0]);
    OA_CHECK(rig.snap_calls == 1);
    OA_CHECK(rig.token_end == nullptr);

    rig.def.bmcode = 0;
    rig.def.footprint_z = 2;
    argc = 3;
    uint32_t argv3[3] = {0x105, 3, 5};
    rig.place_count = 0;
    words(rig, "create", "Knight");
    OA_CHECK(run_command(rig, map, game, units, "create", argc, argv3) == 42);
    OA_CHECK(rig.places[0].player == 5);
    OA_CHECK(rig.places[0].x == 0x380000);
    OA_CHECK(rig.places[0].y == k_snap_height);
    OA_CHECK(rig.places[0].z == 0x600000);

    words(rig, "CREATE", "Knight");
    rig.have_def = false;
    argc = 3;
    OA_CHECK(run_command(rig, map, game, units, "CREATE", argc, argv3) == 0);
    OA_CHECK(rig.find_calls == 3);

    words(rig, "Creatf", "Knight");
    rig.have_def = true;
    OA_CHECK(run_command(rig, map, game, units, "Creatf", argc, argv3) == 0);
}

void check_kill_and_mission() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[3]{};
    int32_t argc = 0;
    words(rig, "Kill");
    OA_CHECK(run_command(rig, map, game, units, "Kill", argc, nullptr) == 0);
    OA_CHECK(rig.kill_calls == 1);

    words(rig, "SetMission");
    argc = 2;
    uint32_t argv[1] = {1};
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 0);
    argc = 1;
    argv[0] = 0;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    units[1].flags = k_alive;
    argv[0] = 1;
    units[1].flags = 0;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    units[1].flags = k_alive | 0x1000u;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    units[1].flags = k_alive;
    rig.null_seat = true;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    rig.null_seat = false;
    rig.seat = &game.players[0];
    occupy(game.players[0], 3, 0, 0);
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 0);
    game.players[0].status = 1;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 1);
    OA_CHECK(std::strcmp(rig.order_text, "XYZ") == 0);
    const auto lead = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(argv) >> 24);
    OA_CHECK(rig.order_lead == lead);

    rig.give_block = true;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 2);
}

void check_attack_and_values() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[3]{};
    units[1].flags = k_alive;
    units[2].flags = k_alive;
    rig.seat = &game.players[0];
    occupy(game.players[0], 1, 0, 0);
    rig.script_byte = 9;
    int32_t argc = 2;
    uint32_t argv[2] = {1, 2};
    words(rig, "Attack");
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 1);
    OA_CHECK(rig.choose_kind == 3);
    OA_CHECK(rig.choose_zero_a == 0 && rig.choose_zero_b == 0);
    const auto lead = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(argv) >> 24);
    OA_CHECK(rig.choose_lead == lead);
    OA_CHECK(rig.issue_calls == 1);
    OA_CHECK(rig.issued_lead == 9);
    OA_CHECK(rig.issued_one == 1);
    for (int i = 0; i < 6; ++i)
        OA_CHECK(rig.issued_zero[i] == 0);

    rig.script_byte = 0;
    rig.issue_calls = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.issue_calls == 0);

    units[1].flags = k_alive | 0x1000u;
    rig.choose_calls = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);
    units[1].flags = k_alive;
    game.players[0].status = 3;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);

    words(rig, "WriteValue", "Gold");
    argc = 1;
    argv[0] = 40;
    OA_CHECK(run_command(rig, map, game, units, "WriteValue", argc, argv) == 0);
    OA_CHECK(rig.open_mode == 0);
    OA_CHECK(std::strcmp(rig.open_name, "Mission Scripts") == 0);
    OA_CHECK(std::strcmp(rig.transfer_token, "Gold") == 0);
    OA_CHECK(rig.transfer_slot == argv);
    OA_CHECK(rig.transfer_extra == 0);
    OA_CHECK(rig.close_calls == 1);

    words(rig, "ReadValue", "Gold");
    rig.store_through_slot = true;
    rig.stored_bits = 0x12345678;
    argc = 1;
    argv[0] = 40;
    OA_CHECK(run_command(rig, map, game, units, "ReadValue", argc, argv) == 0x12345678u);
    OA_CHECK(rig.open_mode == 1);
    OA_CHECK(rig.transfer_extra == 40);
    OA_CHECK(argc == 0x12345678);
}

void check_trigger_commands() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[3]{};
    map.trigger_count = 16;
    int32_t argc = 5;
    uint32_t argv[5] = {0, 1, 2, 3, 4};
    words(rig, "SetTrigger");
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_filled[0] == 0);

    map.trigger_count = 0;
    map.trigger_filled[2] = 1;
    argv[0] = 2;
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_count == 0);

    map.triggers[1].far_x = 17476;
    map.triggers[1].far_z = 13107;
    argc = 4;
    argv[0] = 1;
    argv[1] = 3;
    argv[2] = static_cast<uint32_t>(int32_t{-2});
    argv[3] = 0x19;
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 1);
    OA_CHECK(map.triggers[1].origin_x == 3);
    OA_CHECK(map.triggers[1].origin_z == -2);
    OA_CHECK(map.triggers[1].far_x == 17476);
    OA_CHECK(map.triggers[1].far_z == 13107);
    OA_CHECK(map.triggers[1].radius == 0x19);
    OA_CHECK(map.trigger_count == 1);

    map.triggers[0].radius = 99;
    argc = 5;
    argv[0] = 0;
    argv[1] = 1;
    argv[2] = 2;
    argv[3] = 4;
    argv[4] = 0xfffe;
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 0);
    OA_CHECK(map.triggers[0].origin_x == 1);
    OA_CHECK(map.triggers[0].origin_z == 2);
    OA_CHECK(map.triggers[0].far_x == 4);
    OA_CHECK(map.triggers[0].far_z == -2);
    OA_CHECK(map.triggers[0].radius == 0);
    OA_CHECK(map.trigger_count == 2);

    map.trigger_filled[3] = 1;
    map.trigger_count = 4;
    units[0].flags = 0;
    units[0].trigger_bits = 1u << 3;
    units[1].flags = k_alive;
    units[1].trigger_bits = 1u << 3;
    units[2].flags = k_alive;
    units[2].trigger_bits = 1u << 1;
    words(rig, "RemoveTrigger");
    argc = 1;
    argv[0] = 3;
    OA_CHECK(run_command(rig, map, game, units, "RemoveTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_filled[3] == 0);
    OA_CHECK(map.trigger_count == 3);
    OA_CHECK(units[0].trigger_bits == (1u << 3));
    OA_CHECK(units[1].trigger_bits == 0);
    OA_CHECK(units[2].trigger_bits == (1u << 1));

    argv[0] = 3;
    OA_CHECK(run_command(rig, map, game, units, "RemoveTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_count == 3);
}

void check_type_capture_shake() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[2]{};
    int32_t argc = 1;
    uint32_t argv[2] = {0, 0};
    words(rig, "GetUtype", "Knight");
    rig.type_value = 0x10001;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 1);
    rig.type_value = 0x10000;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 0);
    rig.type_value = 0xffff;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 0xffff);
    OA_CHECK(std::strcmp(rig.type_name, "Knight") == 0);

    units[1].flags = k_alive;
    words(rig, "Capture");
    argc = 2;
    argv[0] = 1;
    argv[1] = 10;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    OA_CHECK(rig.convert_calls == 0);
    argv[1] = 5;
    occupy(game.players[5], 3, 0, 0);
    game.players[5].unit_limit = 0;
    game.players[5].pos_d = 1;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    game.players[5].pos_d = 0;
    rig.info[5].flags_hi = 1;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    OA_CHECK(rig.convert_calls == 0);
    rig.info[5].flags_hi = 0;
    rig.convert_result = 0x1002a;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0x2a);
    OA_CHECK(rig.convert_calls == 1);
    OA_CHECK(rig.convert_zero == 0);

    words(rig, "ScreenShake");
    const int32_t samples[][2] = {
        {1000, 30},
        {-1000, -30},
        {0, 0},
        {33, 0},
        {34, 1},
        {50, 1},
        {100000000, -1294967},
        {-100000000, 1294967},
        {-1, 0},
    };
    for (const auto& sample : samples) {
        argv[0] = 0x222;
        argv[1] = static_cast<uint32_t>(sample[0]);
        OA_CHECK(run_command(rig, map, game, units, "ScreenShake", argc, argv) == 0);
        OA_CHECK(rig.blend_first == 0x222);
        OA_CHECK(rig.blend_frames == sample[1]);
    }

    words(rig, "Dance");
    OA_CHECK(run_command(rig, map, game, units, "Dance", argc, argv) == 0);
    OA_CHECK(rig.kill_calls == 0);
}

void check_attributes() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[2]{};
    units[1].flags = k_alive | 0x1000u;
    units[1].health = 0;
    rig.def.max_damage = 300;
    int32_t argc = 2;
    uint32_t argv[2] = {1, 50};
    words(rig, "SetAttribute", "HealthPercentage");
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 150);

    rig.def.max_damage = 0x10000;
    argv[1] = 0x10000;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 0);

    words(rig, "SetAttribute", "healthpercentage");
    rig.prepared_count = 1;
    units[1].health = 7;
    argv[1] = 50;
    rig.def.max_damage = 300;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 7);

    words(rig, "SetAttribute", "ManaPercentage");
    units[1].mana_max = 200.0f;
    units[1].mana_current = 1.0f;
    argv[1] = 50;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(rig.clamp_value) == 0x42c80000u);
    OA_CHECK(float_bits(units[1].mana_current) == 0x42c80000u);

    units[1].mana_max = 50.0f;
    argv[1] = 200;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].mana_current == 50.0f);

    units[1].mana_max = float_from(0x7fc00000u);
    units[1].mana_current = 3.0f;
    rig.clamp_calls = 0;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(rig.clamp_calls == 1);
    OA_CHECK(float_bits(units[1].mana_current) == 0x7fc00000u);

    words(rig, "SetAttribute", "AttackPercentage");
    argv[1] = 80;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].attack_scale) == 0x3f4cccccu);
    argv[1] = 100;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].attack_scale) == 0x3f800000u);

    words(rig, "SetAttribute", "ArmorPercentage");
    argv[1] = static_cast<uint32_t>(int32_t{-50});
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].armor_scale) == 0xbf000000u);

    words(rig, "SetAttribute", "SpeedPercentage");
    units[1].health = 4;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 4);

    units[1].flags = 0;
    words(rig, "SetAttribute", "HealthPercentage");
    argc = 2;
    argv[1] = 50;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 4);

    argc = 1;
    units[1].flags = k_alive;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 4);
}

void check_map_script_bodies() {
    OA_CHECK(script::not_implemented_routines().empty());
    check_stored_triggers();
    check_trigger_geometry();
    check_trigger_bytes();
    check_create_and_prepare();
    check_script_io();
    check_destroyed_and_start();
    check_one_start();
    check_match_kinds();
    check_multiplayer_view();
    check_scattered_start();
    check_open_local();
    check_skirmish_order();
    check_skirmish_shuffle();
    check_unit_created();
    check_cue();
    check_create_command();
    check_kill_and_mission();
    check_attack_and_values();
    check_trigger_commands();
    check_type_capture_shake();
    check_attributes();
#ifndef _WIN32
    expect_child(child_octagon, "not implemented: octagon distance\n", true, 0);
    expect_child(
        child_missing_start, "Error: Could not find start position number 7 on the map!\n", false, 1
    );
    expect_child(child_side_index, "not implemented: side index\n", true, 0);
    expect_child(child_local_seat, "not implemented: local seat\n", true, 0);
    expect_child(child_trigger_list, "not implemented: trigger list\n", true, 0);
    expect_child(child_order_script, "not implemented: order script\n", true, 0);
    expect_child(child_unit_definition, "not implemented: unit definition\n", true, 0);
#endif
}

} // namespace

void check_map_script() {
    check_map_script_bodies();
}
