// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved-order codec takes the record shape as a parameter. This shape is
// not either game's: a stride of 20, the name away from the start, a one-byte
// skip flag, and an id that is not the record's index.
#include "oa/data/save_orders.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>

namespace {

using oa::data::save_bank::Bank;
using oa::data::save_bank::bank_blob_read;
using oa::data::save_bank::bank_blob_seek;
using oa::data::save_bank::bank_blob_size;
using oa::data::save_bank::bank_blob_write;
using oa::data::save_bank::bank_destroy;
using oa::data::save_bank::bank_find_blob_name;
using oa::data::save_bank::bank_get_text;
using oa::data::save_bank::bank_has_field;
using oa::data::save_bank::bank_open_account;
using oa::data::save_bank::bank_open_blob_name;
using oa::data::save_bank::bank_reset;
using oa::data::save_bank::bank_set_int;
using oa::data::save_bank::bank_set_text;
using oa::data::save_orders::GoalKind;
using oa::data::save_orders::OrderKeys;
using oa::data::save_orders::SavedOrderCall;
using oa::data::save_orders::TypeTable;
using oa::data::save_orders::TypeTableLayout;
using oa::data::save_orders::names_type;
using oa::data::save_orders::read_order;
using oa::data::save_orders::resolve_type;
using oa::data::save_orders::write_order;
using oa::data::save_orders::write_type_name;

constexpr uint32_t def_stride = 20;
constexpr uint32_t def_count = 4;
constexpr uint32_t name_at = 4;
constexpr uint32_t name_bytes = 8;
constexpr uint32_t skip_at = 14;
constexpr uint32_t id_at = 16;
constexpr uint32_t dropped_type = 1;

constexpr uint32_t record_bytes = 24;
constexpr uint32_t blob_bytes = 24;
constexpr uint32_t name_limit = 4;
constexpr uint32_t marker_at = 0;
constexpr uint32_t owner_at = 2;
constexpr uint32_t kind_at = 5;
constexpr uint32_t goal_kind_at = 8;
constexpr uint32_t type_parameter_at = 16;
constexpr uint32_t payload_at = 20;
constexpr uint8_t marker_value = 0x5a;
constexpr uint8_t payload_a = 0x3c;
constexpr uint8_t payload_b = 0x11;

constexpr int32_t goal_mark = 1;
constexpr int32_t goal_kept = 4;
constexpr int32_t goal_none = 0;
constexpr int32_t goal_unknown = 9;
constexpr int32_t goal_past = 7;
constexpr uint16_t kept_tag = 0x1234;
constexpr uint16_t poison_tag = 0xbeef;

const char* const mission_names[] = {"", "Go", "Brick", "Wait", "Wall", "Tower"};
constexpr uint32_t mission_count = 6;
const char* const build_names[] = {"Brick", "Wall", "Tower"};
constexpr uint32_t build_count = 3;

struct MadeGoal {
    int32_t kind{};
    uint16_t tag{};
};

struct Account {
    Bank bank{};

    Account() {
        bank_reset(&bank);
        bank_open_account(&bank, "Made");
    }

    ~Account() { bank_destroy(&bank); }

    Bank* get() { return &bank; }
};

struct Definitions {
    uint8_t bytes[def_stride * def_count]{};

    Definitions() {
        put(0, "aaa", 0, 1);
        put(1, "beta", 0, 5);
        put(2, "gamma", static_cast<uint8_t>(dropped_type), 6);
        put(3, "kappa", 0, 8);
    }

    void put(uint32_t index, const char* name, uint8_t skip, uint16_t id) {
        uint8_t* record = bytes + static_cast<std::size_t>(index) * def_stride;
        std::memcpy(record + name_at, name, std::strlen(name));
        record[skip_at] = skip;
        std::memcpy(record + id_at, &id, sizeof(id));
    }

    TypeTable table() const {
        TypeTable types{};
        types.records = bytes;
        types.count = def_count;
        return types;
    }
};

void store_u16(uint8_t* record, uint32_t at, uint16_t value) {
    std::memcpy(record + at, &value, sizeof(value));
}

void store_i32(uint8_t* record, uint32_t at, int32_t value) {
    std::memcpy(record + at, &value, sizeof(value));
}

uint16_t load_u16(const uint8_t* record, uint32_t at) {
    uint16_t value = 0;
    std::memcpy(&value, record + at, sizeof(value));
    return value;
}

int32_t load_i32(const uint8_t* record, uint32_t at) {
    int32_t value = 0;
    std::memcpy(&value, record + at, sizeof(value));
    return value;
}

void fill_order(
    uint8_t* order,
    uint32_t bytes,
    uint16_t owner,
    uint8_t kind,
    int32_t goal_kind,
    int32_t parameter
) {
    std::memset(order, 0, bytes);
    order[marker_at] = marker_value;
    store_u16(order, owner_at, owner);
    order[kind_at] = kind;
    store_i32(order, goal_kind_at, goal_kind);
    store_i32(order, type_parameter_at, parameter);
    if (bytes > payload_at + 1) {
        order[payload_at] = payload_a;
        order[payload_at + 1] = payload_b;
    }
}

void encode_record(const uint8_t* order, uint8_t* blob, void*) {
    std::memcpy(blob, order, blob_bytes);
}

void decode_record(const uint8_t* blob, uint8_t* order, void*) {
    std::memcpy(order, blob, blob_bytes);
}

void encode_biggest(const uint8_t* order, uint8_t* blob, void*) {
    std::memcpy(blob, order, 256);
}

void decode_biggest(const uint8_t* blob, uint8_t* order, void*) {
    std::memcpy(order, blob, 256);
}

int compare_exact(const char* left, const char* right) {
    return std::strcmp(left, right);
}

unsigned char fold_letter(unsigned char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<unsigned char>(c + ('a' - 'A')) : c;
}

bool same_letters(const char* left, const char* right) {
    while (*left != '\0' && *right != '\0') {
        if (fold_letter(static_cast<unsigned char>(*left)) !=
            fold_letter(static_cast<unsigned char>(*right)))
            return false;
        ++left;
        ++right;
    }
    return *left == '\0' && *right == '\0';
}

const char* mission_name(uint8_t kind, void*) {
    if (kind >= mission_count)
        return nullptr;
    return mission_names[kind];
}

uint8_t mission_index(const char* name, void*) {
    if (name == nullptr)
        return 0;
    for (uint8_t index = 0; index < mission_count; ++index) {
        if (same_letters(name, mission_names[index]))
            return index;
    }
    return 0;
}

uint8_t mission_at_position(uint8_t position, void*) {
    if (position == 0)
        return 1;
    if (position == 1)
        return 2;
    return 0;
}

bool owner_matches(uint16_t owner, const void* unit, void*) {
    return owner == *static_cast<const uint16_t*>(unit);
}

bool owner_accepted(uint16_t owner, const void* unit, void*) {
    return owner != 0 && owner == *static_cast<const uint16_t*>(unit);
}

void write_marker(const uint8_t*, Bank* bank, const char* name, void*) {
    const uint8_t mark = 0xab;
    bank_open_blob_name(bank, name);
    bank_blob_seek(bank, 0);
    bank_blob_write(bank, &mark, 1);
}

void write_tag(const uint8_t* goal, Bank* bank, const char* name, void*) {
    const auto* made = reinterpret_cast<const MadeGoal*>(goal);
    uint8_t bytes[sizeof(made->tag)];
    std::memcpy(bytes, &made->tag, sizeof(bytes));
    bank_open_blob_name(bank, name);
    bank_blob_seek(bank, 0);
    bank_blob_write(bank, bytes, sizeof(bytes));
}

bool read_tag(Bank* bank, const char* name, uint8_t* goal, void*) {
    auto* made = reinterpret_cast<MadeGoal*>(goal);
    made->tag = poison_tag;
    uint8_t bytes[sizeof(made->tag)];
    bank_open_blob_name(bank, name);
    bank_blob_seek(bank, 0);
    if (bank_blob_read(bank, bytes, sizeof(bytes)) != sizeof(bytes))
        return false;
    std::memcpy(&made->tag, bytes, sizeof(bytes));
    return true;
}

void clear_made_goal(uint8_t* goal, void*) {
    *reinterpret_cast<MadeGoal*>(goal) = {};
}

void set_made_goal_kind(uint8_t* goal, int32_t kind, void*) {
    reinterpret_cast<MadeGoal*>(goal)->kind = kind;
}

// Kind 1 is first so a walk that starts at the next entry misses its blob.
// Kind 0 would write a blob if an order with no goal looked it up. Kind 4 is
// last of the counted rows so a walk that stops one early misses the tag.
// Kind 7 sits past the count, so a walk that continues one step writes it.
const GoalKind goal_kinds[] = {
    {goal_mark, write_marker, nullptr},
    {goal_none, write_marker, nullptr},
    {goal_kept, write_tag, read_tag},
    {goal_past, write_marker, nullptr},
};

TypeTableLayout def_layout() {
    TypeTableLayout layout{};
    layout.stride = def_stride;
    layout.name_at = name_at;
    layout.name_bytes = name_bytes;
    layout.skip_at = skip_at;
    layout.skip_bytes = 1;
    layout.skip_mask = dropped_type;
    layout.id_at = id_at;
    return layout;
}

SavedOrderCall make_call(const TypeTable& types, bool numbered, bool clear_kind) {
    SavedOrderCall call{};
    call.types = types;
    call.type_layout = def_layout();
    call.record.record_bytes = record_bytes;
    call.record.owner_at = owner_at;
    call.record.kind_at = kind_at;
    call.record.goal_kind_at = goal_kind_at;
    call.record.type_parameter_at = type_parameter_at;
    call.keys.name_suffix = "!n";
    call.keys.goal_suffix = "#";
    call.keys.type_key_format = "TYPE%03d";
    call.keys.name_key_bytes = 32;
    call.keys.goal_key_bytes = 16;
    call.keys.blob_bytes = blob_bytes;
    call.keys.name_limit = name_limit;
    call.hooks.encode = encode_record;
    call.hooks.decode = decode_record;
    call.hooks.mission_name = mission_name;
    call.hooks.mission_index = mission_index;
    call.hooks.mission_at_position = numbered ? mission_at_position : nullptr;
    call.hooks.unknown_mission = 0;
    call.hooks.owner_matches = owner_matches;
    call.hooks.owner_accepted = owner_accepted;
    call.hooks.build_names = build_names;
    call.hooks.build_name_count = build_count;
    call.hooks.compare = compare_exact;
    call.hooks.clear_goal = clear_made_goal;
    call.hooks.set_goal_kind = set_made_goal_kind;
    call.hooks.goals = goal_kinds;
    call.hooks.goal_count = 3;
    call.hooks.clear_kind_on_unknown_goal = clear_kind;
    return call;
}

bool blob_is(Bank* bank, const char* name, const uint8_t* bytes, uint32_t size) {
    if (bank_find_blob_name(bank, name, false) < 0 || size > 256)
        return false;
    bank_open_blob_name(bank, name);
    if (bank_blob_size(bank) != static_cast<int32_t>(size))
        return false;
    uint8_t got[256];
    bank_blob_seek(bank, 0);
    return bank_blob_read(bank, got, size) == size && std::memcmp(got, bytes, size) == 0;
}

void put_bytes(Bank* bank, const char* name, const uint8_t* bytes, uint32_t size) {
    bank_open_blob_name(bank, name);
    bank_blob_seek(bank, 0);
    bank_blob_write(bank, bytes, size);
}

void type_names() {
    Definitions defs;
    Account account;
    const TypeTable types = defs.table();
    const TypeTableLayout layout = def_layout();
    OrderKeys keys{};
    keys.type_key_format = "TYPE%03d";
    keys.name_key_bytes = 32;
    OA_CHECK(!bank_has_field(account.get(), "TYPE000"));
    write_type_name(types, layout, keys, account.get(), 0);
    OA_CHECK(!bank_has_field(account.get(), "TYPE000"));
    write_type_name(types, layout, keys, account.get(), 4);
    OA_CHECK(!bank_has_field(account.get(), "TYPE004"));
    write_type_name(types, layout, keys, account.get(), 2);
    const char* skipped = bank_get_text(account.get(), "TYPE002", nullptr);
    OA_CHECK(skipped != nullptr && std::strcmp(skipped, "gamma") == 0);
    write_type_name(types, layout, keys, account.get(), 1);
    const char* beta = bank_get_text(account.get(), "TYPE001", nullptr);
    OA_CHECK(beta != nullptr && std::strcmp(beta, "beta") == 0);
    OA_CHECK(resolve_type(types, layout, keys, account.get(), 1, compare_exact) == 5);
    OA_CHECK(resolve_type(types, layout, keys, account.get(), 2, compare_exact) == 6);
    write_type_name(types, layout, keys, account.get(), 3);
    OA_CHECK(resolve_type(types, layout, keys, account.get(), 3, compare_exact) == 8);
    bank_set_text(account.get(), "TYPE001", "BETA");
    OA_CHECK(resolve_type(types, layout, keys, account.get(), 1, compare_exact) == 0);
    bank_set_text(account.get(), "TYPE001", "beta");
    bank_set_text(account.get(), "TYPE009", "aaa");
    OA_CHECK(resolve_type(types, layout, keys, account.get(), 9, compare_exact) == 0);

    Account numbered;
    OA_CHECK(resolve_type(types, layout, keys, numbered.get(), 0, compare_exact) == 0);
    OA_CHECK(resolve_type(types, layout, keys, numbered.get(), 1, compare_exact) == 2);
    OA_CHECK(resolve_type(types, layout, keys, numbered.get(), 2, compare_exact) == 0);

    defs.put(1, "zeta", 0, 5);
    write_type_name(types, layout, keys, account.get(), 1);
    beta = bank_get_text(account.get(), "TYPE001", nullptr);
    OA_CHECK(beta != nullptr && std::strcmp(beta, "beta") == 0);
}

void script_names() {
    OA_CHECK(names_type("Brick", build_names, build_count));
    OA_CHECK(names_type("Wall", build_names, build_count));
    OA_CHECK(names_type("Tower", build_names, build_count));
    OA_CHECK(!names_type("Go", build_names, build_count));
    OA_CHECK(!names_type("brick", build_names, build_count));
    OA_CHECK(!names_type(nullptr, build_names, build_count));
    OA_CHECK(!names_type("Brick", nullptr, build_count));
    OA_CHECK(!names_type("Tower", build_names, 2));
}

bool write_build(
    Bank* bank, const SavedOrderCall& call, const char* blob, uint8_t kind, int32_t parameter
) {
    uint8_t order[record_bytes];
    fill_order(order, record_bytes, 7, kind, goal_none, parameter);
    const uint16_t unit = 7;
    MadeGoal goal{};
    return write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &unit, bank, blob);
}

void orders_and_refusals() {
    Definitions defs;
    Account account;
    const SavedOrderCall call = make_call(defs.table(), true, false);
    Bank* bank = account.get();
    const uint16_t owner = 7;
    MadeGoal goal{};

    OA_CHECK(write_build(bank, call, "go1", 1, 1));
    OA_CHECK(std::strcmp(bank_get_text(bank, "go1!n", "x"), "Go") == 0);
    OA_CHECK(!bank_has_field(bank, "TYPE001"));

    OA_CHECK(write_build(bank, call, "brk", 2, 1));
    const char* brick = bank_get_text(bank, "TYPE001", nullptr);
    OA_CHECK(brick != nullptr && std::strcmp(brick, "beta") == 0);
    OA_CHECK(write_build(bank, call, "wal", 4, 2));
    const char* wall = bank_get_text(bank, "TYPE002", nullptr);
    OA_CHECK(wall != nullptr && std::strcmp(wall, "gamma") == 0);
    OA_CHECK(write_build(bank, call, "tow", 5, 3));
    const char* tower = bank_get_text(bank, "TYPE003", nullptr);
    OA_CHECK(tower != nullptr && std::strcmp(tower, "kappa") == 0);

    OA_CHECK(write_build(bank, call, "zro", 2, 0));
    OA_CHECK(!bank_has_field(bank, "TYPE000"));
    OA_CHECK(write_build(bank, call, "pst", 2, 4));
    OA_CHECK(!bank_has_field(bank, "TYPE004"));

    OA_CHECK(write_build(bank, call, "emp", 0, 1));
    OA_CHECK(std::strcmp(bank_get_text(bank, "emp!n", "x"), "") == 0);
    OA_CHECK(bank_find_blob_name(bank, "emp#", false) < 0);
    uint8_t loaded[record_bytes];
    std::memset(loaded, 0xff, sizeof(loaded));
    OA_CHECK(!read_order(call, loaded, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "emp"));
    OA_CHECK(loaded[marker_at] == 0);

    uint8_t order[record_bytes];
    fill_order(order, record_bytes, 7, 1, goal_none, 1);
    const uint16_t other = 8;
    OA_CHECK(!write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &other, bank, "bad"));
    OA_CHECK(bank_find_blob_name(bank, "bad", false) < 0);
    const uint16_t same = 0;
    fill_order(order, record_bytes, 0, 1, goal_none, 1);
    OA_CHECK(write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &same, bank, "nil"));
    OA_CHECK(bank_find_blob_name(bank, "nil", false) >= 0);
    std::memset(loaded, 0xff, sizeof(loaded));
    OA_CHECK(!read_order(call, loaded, reinterpret_cast<uint8_t*>(&goal), &same, bank, "nil"));
    OA_CHECK(loaded[marker_at] == 0);

    fill_order(order, record_bytes, 7, 1, goal_none, 1);
    OA_CHECK(write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "ord1"));
    OA_CHECK(bank_find_blob_name(bank, "ord1", false) >= 0);
    OA_CHECK(!write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "ord12"));
    OA_CHECK(bank_find_blob_name(bank, "ord12", false) < 0);

    const uint8_t short_blob[3] = {1, 2, 3};
    put_bytes(bank, "tiny", short_blob, sizeof(short_blob));
    std::memset(loaded, 0xff, sizeof(loaded));
    goal.tag = 0x1111;
    OA_CHECK(!read_order(call, loaded, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "tiny"));
    OA_CHECK(loaded[marker_at] == 0 && loaded[payload_at] == 0);
    OA_CHECK(goal.tag == 0);
}

void round_trip() {
    Definitions defs;
    Account account;
    const SavedOrderCall call = make_call(defs.table(), true, false);
    Bank* bank = account.get();
    uint8_t order[record_bytes];
    fill_order(order, record_bytes, 7, 2, goal_kept, 1);
    MadeGoal goal{};
    goal.tag = kept_tag;
    const uint16_t owner = 7;
    const bool wrote =
        write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "ord1");
    OA_CHECK(wrote);
    if (!wrote)
        return;
    OA_CHECK(blob_is(bank, "ord1", order, record_bytes));
    OA_CHECK(std::strcmp(bank_get_text(bank, "ord1!n", ""), "Brick") == 0);
    OA_CHECK(bank_find_blob_name(bank, "ord1#", false) >= 0);
    uint8_t loaded[record_bytes];
    std::memset(loaded, 0xff, sizeof(loaded));
    MadeGoal back{};
    back.tag = 0x1111;
    const bool read =
        read_order(call, loaded, reinterpret_cast<uint8_t*>(&back), &owner, bank, "ord1");
    OA_CHECK(read);
    if (!read)
        return;
    OA_CHECK(loaded[marker_at] == marker_value);
    OA_CHECK(loaded[payload_at] == payload_a && loaded[payload_at + 1] == payload_b);
    OA_CHECK(load_u16(loaded, owner_at) == 7);
    OA_CHECK(loaded[kind_at] == 2);
    OA_CHECK(load_i32(loaded, type_parameter_at) == 5);
    OA_CHECK(load_i32(loaded, goal_kind_at) == goal_kept);
    OA_CHECK(back.kind == goal_kept && back.tag == kept_tag);

    fill_order(order, record_bytes, 7, 1, goal_kept, 1);
    put_bytes(bank, "shrt", order, record_bytes);
    bank_set_text(bank, "shrt!n", "Go");
    const uint8_t one = 1;
    put_bytes(bank, "shrt#", &one, 1);
    std::memset(loaded, 0xff, sizeof(loaded));
    back.tag = 0x1111;
    OA_CHECK(read_order(call, loaded, reinterpret_cast<uint8_t*>(&back), &owner, bank, "shrt"));
    OA_CHECK(loaded[marker_at] == marker_value && loaded[payload_at] == payload_a);
    OA_CHECK(loaded[kind_at] == 1);
    OA_CHECK(back.kind == 0 && back.tag == 0);

    const uint16_t other = 9;
    std::memset(loaded, 0xff, sizeof(loaded));
    OA_CHECK(!read_order(call, loaded, reinterpret_cast<uint8_t*>(&back), &other, bank, "ord1"));
    OA_CHECK(loaded[marker_at] == 0);
}

void no_goal_and_unknown() {
    Definitions defs;
    Account account;
    SavedOrderCall call = make_call(defs.table(), true, false);
    Bank* bank = account.get();
    uint8_t order[record_bytes];
    fill_order(order, record_bytes, 7, 1, goal_none, 1);
    MadeGoal goal{};
    goal.tag = 0x1111;
    const uint16_t owner = 7;
    OA_CHECK(write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "none"));
    OA_CHECK(bank_find_blob_name(bank, "none#", false) < 0);
    uint8_t loaded[record_bytes];
    MadeGoal back{};
    back.tag = 0x1111;
    OA_CHECK(read_order(call, loaded, reinterpret_cast<uint8_t*>(&back), &owner, bank, "none"));
    OA_CHECK(loaded[kind_at] == 1 && back.tag == 0 && back.kind == 0);

    fill_order(order, record_bytes, 7, 1, goal_mark, 1);
    OA_CHECK(write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "mark"));
    OA_CHECK(bank_find_blob_name(bank, "mark#", false) >= 0);

    fill_order(order, record_bytes, 7, 1, goal_unknown, 1);
    OA_CHECK(write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "unk"));
    OA_CHECK(bank_find_blob_name(bank, "unk#", false) < 0);
    back.tag = 0x1111;
    OA_CHECK(read_order(call, loaded, reinterpret_cast<uint8_t*>(&back), &owner, bank, "unk"));
    OA_CHECK(loaded[kind_at] == 1 && back.tag == 0);

    call.hooks.clear_kind_on_unknown_goal = true;
    back.tag = 0x1111;
    OA_CHECK(read_order(call, loaded, reinterpret_cast<uint8_t*>(&back), &owner, bank, "unk"));
    OA_CHECK(loaded[kind_at] == 0 && back.tag == 0);
    OA_CHECK(load_i32(loaded, goal_kind_at) == goal_unknown);
}

void missing_names() {
    Definitions defs;
    Account account;
    Bank* bank = account.get();
    uint8_t order[record_bytes];
    fill_order(order, record_bytes, 7, 1, goal_none, 7);
    put_bytes(bank, "non", order, record_bytes);
    SavedOrderCall closed = make_call(defs.table(), false, false);
    const uint16_t owner = 7;
    uint8_t loaded[record_bytes];
    std::memset(loaded, 0xff, sizeof(loaded));
    MadeGoal goal{};
    OA_CHECK(!read_order(closed, loaded, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "non"));
    OA_CHECK(loaded[marker_at] == 0);

    fill_order(order, record_bytes, 7, 1, goal_none, 1);
    put_bytes(bank, "pos", order, record_bytes);
    const SavedOrderCall open = make_call(defs.table(), true, false);
    std::memset(loaded, 0xff, sizeof(loaded));
    const bool read =
        read_order(open, loaded, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "pos");
    OA_CHECK(read);
    if (read) {
        OA_CHECK(loaded[marker_at] == marker_value);
        OA_CHECK(loaded[kind_at] == 2);
        OA_CHECK(load_i32(loaded, type_parameter_at) == 2);
        OA_CHECK(loaded[payload_at] == payload_a);
    }

    fill_order(order, record_bytes, 7, 9, goal_none, 1);
    put_bytes(bank, "bad", order, record_bytes);
    std::memset(loaded, 0xff, sizeof(loaded));
    OA_CHECK(!read_order(open, loaded, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "bad"));
    OA_CHECK(loaded[marker_at] == 0);

    fill_order(order, record_bytes, 7, 1, goal_none, 1);
    put_bytes(bank, "low", order, record_bytes);
    bank_set_text(bank, "low!n", "brick");
    write_type_name(defs.table(), def_layout(), open.keys, bank, 1);
    std::memset(loaded, 0xff, sizeof(loaded));
    OA_CHECK(read_order(open, loaded, reinterpret_cast<uint8_t*>(&goal), &owner, bank, "low"));
    OA_CHECK(loaded[kind_at] == 2);
    OA_CHECK(load_i32(loaded, type_parameter_at) == 5);
}

const char* blank_mission(uint8_t, void*) {
    return "";
}

uint8_t blank_index(const char* name, void*) {
    if (name != nullptr && name[0] == '\0')
        return 4;
    return 0;
}

const char* long_mission(uint8_t, void*) {
    static char text[151];
    if (text[0] == '\0') {
        std::memset(text, 'Q', 150);
        text[150] = '\0';
    }
    return text;
}

void limits() {
    Definitions defs;
    Account account;
    SavedOrderCall call = make_call(defs.table(), false, false);
    call.keys.name_key_bytes = 400;
    call.hooks.mission_name = long_mission;
    uint8_t order[record_bytes];
    fill_order(order, record_bytes, 7, 1, goal_none, 1);
    MadeGoal goal{};
    const uint16_t owner = 7;
    OA_CHECK(
        write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, account.get(), "long")
    );
    const char* stored = bank_get_text(account.get(), "long!n", nullptr);
    OA_CHECK(stored != nullptr && std::strlen(stored) == 127);

    uint8_t wide[130 * 2];
    std::memset(wide, 'N', sizeof(wide));
    TypeTable types{};
    types.records = wide;
    types.count = 2;
    TypeTableLayout layout{};
    layout.stride = 130;
    layout.name_at = 0;
    layout.name_bytes = 129;
    layout.skip_bytes = 1;
    OrderKeys keys{};
    keys.type_key_format = "TYPE%03d";
    keys.name_key_bytes = 32;
    write_type_name(types, layout, keys, account.get(), 1);
    const char* name = bank_get_text(account.get(), "TYPE001", nullptr);
    OA_CHECK(name != nullptr && std::strlen(name) == 128);

    uint8_t big[256];
    fill_order(big, 256, 7, 1, goal_none, 1);
    SavedOrderCall wide_call = make_call(defs.table(), false, false);
    wide_call.record.record_bytes = 256;
    wide_call.keys.blob_bytes = 256;
    wide_call.hooks.encode = encode_biggest;
    wide_call.hooks.decode = decode_biggest;
    wide_call.hooks.mission_name = mission_name;
    OA_CHECK(
        write_order(wide_call, big, reinterpret_cast<uint8_t*>(&goal), &owner, account.get(), "big")
    );
    OA_CHECK(blob_is(account.get(), "big", big, 256));

    wide_call.record.record_bytes = 257;
    OA_CHECK(!write_order(
        wide_call, big, reinterpret_cast<uint8_t*>(&goal), &owner, account.get(), "rec"
    ));
    OA_CHECK(bank_find_blob_name(account.get(), "rec", false) < 0);
    wide_call.record.record_bytes = 256;
    wide_call.keys.blob_bytes = 257;
    OA_CHECK(!write_order(
        wide_call, big, reinterpret_cast<uint8_t*>(&goal), &owner, account.get(), "blob"
    ));
    OA_CHECK(bank_find_blob_name(account.get(), "blob", false) < 0);
}

uint16_t numbered_at(
    const uint8_t* bytes, uint32_t count, uint32_t stride, uint32_t skip_bytes, uint32_t mask
) {
    Account account;
    TypeTable types{};
    types.records = bytes;
    types.count = count;
    TypeTableLayout layout{};
    layout.stride = stride;
    layout.skip_at = 0;
    layout.skip_bytes = skip_bytes;
    layout.skip_mask = mask;
    OrderKeys keys{};
    keys.type_key_format = "TYPE%03d";
    keys.name_key_bytes = 32;
    return resolve_type(types, layout, keys, account.get(), 0, compare_exact);
}

void edges() {
    Definitions defs;
    const TypeTable types = defs.table();
    const TypeTableLayout layout = def_layout();
    const uint16_t owner = 7;
    MadeGoal goal{};

    Account zero_room;
    SavedOrderCall zero_call = make_call(types, false, false);
    zero_call.keys.name_key_bytes = 0;
    zero_call.hooks.mission_name = blank_mission;
    zero_call.hooks.mission_index = blank_index;
    uint8_t order[record_bytes];
    fill_order(order, record_bytes, owner, 1, goal_none, 1);
    OA_CHECK(write_order(
        zero_call, order, reinterpret_cast<uint8_t*>(&goal), &owner, zero_room.get(), "z"
    ));
    const char* held = bank_get_text(zero_room.get(), "x", nullptr);
    OA_CHECK(held != nullptr && held[0] == '\0');
    OA_CHECK(!bank_has_field(zero_room.get(), "z!n"));
    uint8_t loaded[record_bytes];
    OA_CHECK(read_order(
        zero_call, loaded, reinterpret_cast<uint8_t*>(&goal), &owner, zero_room.get(), "z"
    ));
    OA_CHECK(loaded[kind_at] == 4);

    Account one_room;
    SavedOrderCall one_call = make_call(types, false, false);
    one_call.keys.name_key_bytes = 1;
    one_call.hooks.mission_name = blank_mission;
    OA_CHECK(
        write_order(one_call, order, reinterpret_cast<uint8_t*>(&goal), &owner, one_room.get(), "z")
    );
    held = bank_get_text(one_room.get(), "", nullptr);
    OA_CHECK(held != nullptr && held[0] == '\0');
    OA_CHECK(!bank_has_field(one_room.get(), "x"));

    Account bare_format;
    OrderKeys keys{};
    keys.type_key_format = nullptr;
    keys.name_key_bytes = 32;
    write_type_name(types, layout, keys, bare_format.get(), 1);
    held = bank_get_text(bare_format.get(), "x", nullptr);
    OA_CHECK(held != nullptr && std::strcmp(held, "beta") == 0);
    OA_CHECK(!bank_has_field(bare_format.get(), "TYPE001"));

    Account short_key;
    keys.type_key_format = "TYPE%03d";
    keys.name_key_bytes = 2;
    write_type_name(types, layout, keys, short_key.get(), 1);
    held = bank_get_text(short_key.get(), "T", nullptr);
    OA_CHECK(held != nullptr && std::strcmp(held, "beta") == 0);

    Account stand_in;
    keys.name_key_bytes = 0;
    write_type_name(types, layout, keys, stand_in.get(), 3);
    held = bank_get_text(stand_in.get(), "x", nullptr);
    OA_CHECK(held != nullptr && std::strcmp(held, "kappa") == 0);

    Account one_key;
    keys.name_key_bytes = 1;
    write_type_name(types, layout, keys, one_key.get(), 1);
    held = bank_get_text(one_key.get(), "x", nullptr);
    OA_CHECK(held != nullptr && std::strcmp(held, "beta") == 0);
    OA_CHECK(!bank_has_field(one_key.get(), "TYPE001"));

    Account number_field;
    keys.name_key_bytes = 32;
    bank_set_int(number_field.get(), "TYPE001", 4);
    OA_CHECK(resolve_type(types, layout, keys, number_field.get(), 1, compare_exact) == 0);

    Account flat_account;
    uint8_t flat[20]{};
    std::memcpy(flat + name_at, "beta", 4);
    const uint16_t flat_id = 5;
    std::memcpy(flat + id_at, &flat_id, sizeof(flat_id));
    TypeTable flat_types{};
    flat_types.records = flat;
    flat_types.count = 4;
    TypeTableLayout flat_layout = layout;
    flat_layout.stride = 0;
    bank_set_text(flat_account.get(), "TYPE001", "beta");
    OA_CHECK(
        resolve_type(flat_types, flat_layout, keys, flat_account.get(), 1, compare_exact) == 0
    );

    Account empty_name;
    TypeTable no_records{};
    no_records.count = 2;
    TypeTableLayout no_layout{};
    no_layout.name_bytes = 8;
    write_type_name(no_records, no_layout, keys, empty_name.get(), 1);
    held = bank_get_text(empty_name.get(), "TYPE001", nullptr);
    OA_CHECK(held != nullptr && held[0] == '\0');

    constexpr uint32_t high_skip = 0x01000000;
    uint8_t wide[8 * 3]{};
    wide[8 + 3] = 1;
    OA_CHECK(numbered_at(wide, 3, 8, 4, high_skip) == 1);

    constexpr uint32_t wide_skip = 0x8000;
    uint8_t mid[4 * 3]{};
    mid[4 + 1] = 0x80;
    OA_CHECK(numbered_at(mid, 3, 4, 2, wide_skip) == 1);

    constexpr uint32_t odd_skip = 1;
    uint8_t odd[4 * 3]{};
    OA_CHECK(numbered_at(odd, 3, 4, 3, odd_skip) == 0);

    Account prefixed;
    SavedOrderCall call = make_call(types, true, false);
    const uint8_t junk[4] = {0xee, 0xee, 0xee, 0xee};
    put_bytes(prefixed.get(), "pre", junk, sizeof(junk));
    OA_CHECK(
        write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, prefixed.get(), "pre")
    );
    OA_CHECK(blob_is(prefixed.get(), "pre", order, record_bytes));

    Account past;
    fill_order(order, record_bytes, owner, 1, goal_past, 1);
    OA_CHECK(
        write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, past.get(), "past")
    );
    OA_CHECK(bank_find_blob_name(past.get(), "past#", false) < 0);

    // A missing comparer, a missing table, and a missing bank each refuse the call.
    Account no_compare;
    keys.name_key_bytes = 32;
    keys.type_key_format = "TYPE%03d";
    bank_set_text(no_compare.get(), "TYPE001", "beta");
    OA_CHECK(resolve_type(types, layout, keys, no_compare.get(), 1, nullptr) == 0);

    Account bare_walk;
    TypeTable absent{};
    absent.count = 4;
    TypeTableLayout walking = layout;
    walking.stride = def_stride;
    OA_CHECK(resolve_type(absent, walking, keys, bare_walk.get(), 0, compare_exact) == 0);

    OA_CHECK(!write_order(call, order, reinterpret_cast<uint8_t*>(&goal), &owner, nullptr, "z"));
}

} // namespace

int main() {
    type_names();
    script_names();
    orders_and_refusals();
    round_trip();
    no_goal_and_unknown();
    missing_names();
    limits();
    edges();
    return oa::test::check_exit_status();
}
