// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The brain's units, weapons and features. Names are a registry table built
// once here, so a later lookup does not walk the match's records.
#include "oa/sim/brains/detail/definitions.hpp"

#include "oa/sim/brains/detail/handles_internal.hpp"
#include "oa/sim/brains/detail/internal.hpp"

#include "oa/data/field_schema.hpp"
#include "oa/data/script_host/f32.hpp"
#include "oa/data/script_host/fixed.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/brains/handles.hpp"

#include "lua.hpp"

#include <cstdio>
#include <cstring>

namespace oa::sim::brains {
namespace {

constexpr std::size_t name_room = 128;
constexpr int field_charge = 2;
constexpr int name_charge = 4;

constexpr const char* unit_meta = "oa.brain.unit_def";
constexpr const char* weapon_meta = "oa.brain.weapon_def";
constexpr const char* feature_meta = "oa.brain.feature_def";
constexpr const char* units_meta = "oa.brain.units";
constexpr const char* weapons_meta = "oa.brain.weapons";
constexpr const char* features_meta = "oa.brain.features";
constexpr const char* unit_names = "oa.brain.unit_names";
constexpr const char* weapon_names = "oa.brain.weapon_names";
constexpr const char* feature_names = "oa.brain.feature_names";

using Kind = DefinitionKind;

struct CollectionBox {
    uint8_t kind{};
};

struct RecordBox {
    uint8_t kind{};
    uint16_t index{};
};

RecordBox* record_of(lua_State* lua, int index);

bool fold_name(char* dest, std::size_t room, const char* text, std::size_t length) noexcept {
    if (dest == nullptr || text == nullptr || length + 1 > room)
        return false;
    for (std::size_t i = 0; i < length; ++i) {
        const auto letter = static_cast<unsigned char>(text[i]);
        const auto lower = letter >= 'A' && letter <= 'Z' ? letter - 'A' + 'a' : letter;
        dest[i] = static_cast<char>(lower);
    }
    dest[length] = '\0';
    return true;
}

bool same_text(const char* text, std::size_t length, const char* literal) noexcept {
    if (text == nullptr || literal == nullptr)
        return false;
    const std::size_t literal_length = std::strlen(literal);
    return length == literal_length && std::memcmp(text, literal, length) == 0;
}

const char* record_meta(uint8_t kind) noexcept {
    if (kind == static_cast<uint8_t>(Kind::weapon))
        return weapon_meta;
    if (kind == static_cast<uint8_t>(Kind::feature))
        return feature_meta;
    return unit_meta;
}

const char* name_registry(uint8_t kind) noexcept {
    if (kind == static_cast<uint8_t>(Kind::weapon))
        return weapon_names;
    if (kind == static_cast<uint8_t>(Kind::feature))
        return feature_names;
    return unit_names;
}

RecordBox* test_record(lua_State* lua, int index) {
    return record_of(lua, index);
}

RecordBox* record_of(lua_State* lua, int index) {
    const char* metas[] = {unit_meta, weapon_meta, feature_meta};
    for (const char* meta : metas) {
        auto* box = static_cast<RecordBox*>(luaL_testudata(lua, index, meta));
        if (box != nullptr)
            return box;
    }
    return nullptr;
}

CollectionBox* test_collection(lua_State* lua, int index) {
    auto* box = static_cast<CollectionBox*>(luaL_testudata(lua, index, units_meta));
    if (box == nullptr)
        box = static_cast<CollectionBox*>(luaL_testudata(lua, index, weapons_meta));
    if (box == nullptr)
        box = static_cast<CollectionBox*>(luaL_checkudata(lua, index, features_meta));
    return box;
}

void push_record(lua_State* lua, uint8_t kind, uint16_t index) {
    auto* box = static_cast<RecordBox*>(lua_newuserdatauv(lua, sizeof(RecordBox), 0));
    box->kind = kind;
    box->index = index;
    luaL_setmetatable(lua, record_meta(kind));
}

bool read_box(
    lua_State* lua, const RecordBox& box, std::string_view key, FieldValue& out
) noexcept {
    Seat* seat = seat_of(lua);
    if (!seat)
        return false;
    const auto& hooks = seat->hooks;
    const auto kind = static_cast<Kind>(box.kind);
    if (hooks.live_tables)
        return hooks.definition_field(hooks.context, kind, box.index, key, out);
    return kind == Kind::unit && box.index < hooks.types.size() &&
           read_plain_field(hooks.types[box.index], key, out);
}

void push_categories(lua_State* lua, const FieldValue& value) {
    lua_newtable(lua);
    for (std::size_t row = 0; row < value.category_count; ++row) {
        const auto item = value.category(value.categories, row);
        script_host::charge_work(
            lua, script_host::element_charge + script_host::units_for_bytes(item.size())
        );
        lua_pushlstring(lua, item.data(), item.size());
        lua_rawseti(lua, -2, static_cast<lua_Integer>(row + 1));
    }
}

void push_value(lua_State* lua, const FieldValue& value) {
    switch (value.kind) {
    case FieldValue::Kind::integer:
        lua_pushinteger(lua, static_cast<lua_Integer>(value.integer));
        break;
    case FieldValue::Kind::fixed:
        script_host::push_fixed(lua, value.integer);
        break;
    case FieldValue::Kind::real:
        script_host::push_f32(lua, value.real);
        break;
    case FieldValue::Kind::boolean:
        lua_pushboolean(lua, value.boolean ? 1 : 0);
        break;
    case FieldValue::Kind::text:
        script_host::charge_work(lua, script_host::units_for_bytes(value.text.size()));
        lua_pushlstring(
            lua, value.text.data() == nullptr ? "" : value.text.data(), value.text.size()
        );
        break;
    case FieldValue::Kind::list:
        push_categories(lua, value);
        break;
    case FieldValue::Kind::nil:
        lua_pushnil(lua);
        break;
    }
}

void push_as_fixed(lua_State* lua, const FieldValue& value) {
    if (value.kind == FieldValue::Kind::fixed) {
        script_host::push_fixed(lua, value.integer);
        return;
    }
    if (value.kind == FieldValue::Kind::integer) {
        script_host::push_fixed(lua, value.integer * static_cast<int64_t>(65536));
        return;
    }
    if (value.kind == FieldValue::Kind::real) {
        const auto count = script_host::fixed_from_number(static_cast<double>(value.real));
        if (!count) {
            lua_pushnil(lua);
            return;
        }
        script_host::push_fixed(lua, *count);
        return;
    }
    lua_pushnil(lua);
}

int method_get(lua_State* lua) {
    const RecordBox* box = test_record(lua, 1);
    if (box == nullptr || lua_type(lua, 2) != LUA_TSTRING)
        return luaL_error(lua, "get expects a field name");
    std::size_t length = 0;
    const char* text = lua_tolstring(lua, 2, &length);
    script_host::charge_work(lua, field_charge);
    FieldValue value;
    if (text == nullptr || !read_box(lua, *box, std::string_view(text, length), value)) {
        lua_pushnil(lua);
        return 1;
    }
    push_value(lua, value);
    return 1;
}

int method_fixed(lua_State* lua) {
    const RecordBox* box = test_record(lua, 1);
    if (box == nullptr || lua_type(lua, 2) != LUA_TSTRING)
        return luaL_error(lua, "fixed expects a field name");
    std::size_t length = 0;
    const char* text = lua_tolstring(lua, 2, &length);
    script_host::charge_work(lua, field_charge);
    FieldValue value;
    if (text == nullptr || !read_box(lua, *box, std::string_view(text, length), value)) {
        lua_pushnil(lua);
        return 1;
    }
    push_as_fixed(lua, value);
    return 1;
}

void push_key_row(lua_State* lua, std::string_view key, lua_Integer row) {
    script_host::charge_work(lua, script_host::element_charge);
    lua_pushlstring(lua, key.data(), key.size());
    lua_rawseti(lua, -2, row);
}

int method_keys(lua_State* lua) {
    const RecordBox* box = test_record(lua, 1);
    if (box == nullptr)
        return luaL_error(lua, "keys expects a record");
    lua_newtable(lua);
    lua_Integer row = 1;
    if (box->kind == static_cast<uint8_t>(Kind::weapon)) {
        for (const auto& spec :
             data::field_schema::fields(data::field_schema::RecordKind::weapon)) {
            if (omitted_weapon_reason(spec.key) != nullptr)
                continue;
            push_key_row(lua, spec.key, row);
            ++row;
        }
        return 1;
    }
    if (box->kind == static_cast<uint8_t>(Kind::feature)) {
        for (const std::string_view key : feature_field_keys()) {
            push_key_row(lua, key, row);
            ++row;
        }
        return 1;
    }
    for (const auto& spec : data::field_schema::fields(data::field_schema::RecordKind::unit)) {
        if (omitted_unit_reason(spec.key) != nullptr)
            continue;
        push_key_row(lua, spec.key, row);
        ++row;
    }
    return 1;
}

int method_index(lua_State* lua) {
    const RecordBox* box = test_record(lua, 1);
    if (box == nullptr)
        return luaL_error(lua, "index expects a record");
    lua_pushinteger(lua, static_cast<lua_Integer>(box->index));
    return 1;
}

int method_damage(lua_State* lua) {
    const RecordBox* box = record_of(lua, 1);
    if (box == nullptr || box->kind != static_cast<uint8_t>(Kind::weapon))
        return luaL_error(lua, "damage expects a weapon");
    const bool none = lua_gettop(lua) < 2 || lua_isnil(lua, 2);
    uint16_t type = 0;
    if (!none) {
        const bool unit_record = luaL_testudata(lua, 2, unit_meta) != nullptr;
        const bool named = lua_type(lua, 2) == LUA_TSTRING || lua_isinteger(lua, 2);
        if (!unit_record && !named)
            return luaL_error(lua, "damage expects a unit type or nothing");
        if (!resolve_unit_type(lua, 2, "damage", &type))
            return 0;
    }
    Seat* seat = seat_of(lua);
    int32_t amount{};
    if (!seat || !seat->hooks.weapon_damage(seat->hooks.context, box->index, type, amount))
        return 0;
    lua_pushinteger(lua, static_cast<lua_Integer>(amount));
    return 1;
}

int record_index(lua_State* lua) {
    const RecordBox* box = record_of(lua, 1);
    if (box == nullptr || lua_type(lua, 2) != LUA_TSTRING)
        return 0;
    std::size_t length = 0;
    const char* text = lua_tolstring(lua, 2, &length);
    if (text == nullptr)
        return 0;
    if (same_text(text, length, "get")) {
        lua_pushcfunction(lua, method_get);
        return 1;
    }
    if (same_text(text, length, "fixed")) {
        lua_pushcfunction(lua, method_fixed);
        return 1;
    }
    if (same_text(text, length, "keys")) {
        lua_pushcfunction(lua, method_keys);
        return 1;
    }
    if (same_text(text, length, "index")) {
        lua_pushcfunction(lua, method_index);
        return 1;
    }
    if (box->kind == static_cast<uint8_t>(Kind::weapon) && same_text(text, length, "damage")) {
        lua_pushcfunction(lua, method_damage);
        return 1;
    }
    script_host::charge_work(lua, field_charge);
    FieldValue value;
    if (!read_box(lua, *box, std::string_view(text, length), value)) {
        lua_pushnil(lua);
        return 1;
    }
    push_value(lua, value);
    return 1;
}

int record_newindex(lua_State* lua) {
    return luaL_error(lua, "a record cannot be assigned");
}

bool lookup_name(
    lua_State* lua, uint8_t kind, const char* text, std::size_t length, uint16_t* index
) {
    char folded[name_room];
    if (index == nullptr || !fold_name(folded, sizeof folded, text, length) || folded[0] == '\0')
        return false;
    lua_getfield(lua, LUA_REGISTRYINDEX, name_registry(kind));
    if (!lua_istable(lua, -1)) {
        lua_pop(lua, 1);
        return false;
    }
    lua_pushlstring(lua, folded, length);
    lua_rawget(lua, -2);
    const bool found = lua_isinteger(lua, -1);
    if (found)
        *index = static_cast<uint16_t>(lua_tointeger(lua, -1));
    lua_pop(lua, 2);
    return found;
}

uint32_t slots(const SeatHooks& hooks, Kind kind) noexcept {
    if (hooks.live_tables)
        return hooks.definition_count(hooks.context, kind);
    return kind == Kind::unit ? static_cast<uint32_t>(hooks.types.size()) : 0;
}

bool record_at(lua_State* lua, uint8_t tag, lua_Integer number, uint16_t* index) noexcept {
    const Seat* seat = seat_of(lua);
    if (!seat || !index)
        return false;
    const auto& hooks = seat->hooks;
    const auto kind = static_cast<Kind>(tag);
    const uint32_t count = slots(hooks, kind);
    if (kind == Kind::weapon) {
        if (number < 0 || number > 0xffff || number >= count ||
            hooks.definition_name(hooks.context, kind, static_cast<uint32_t>(number)).empty())
            return false;
    } else {
        if (number < 1)
            return false;
        if (kind == Kind::feature)
            --number;
        if (hooks.live_tables ? static_cast<uint32_t>(number) >= count
                              : static_cast<std::size_t>(number) >= count)
            return false;
    }
    *index = static_cast<uint16_t>(number);
    return true;
}

bool next_record(
    lua_State* lua, uint8_t tag, lua_Integer cursor, lua_Integer* key, uint16_t* index
) {
    const auto* seat = seat_of(lua);
    if (!seat || !seat->hooks.live_tables || !key || !index)
        return false;
    const auto& hooks = seat->hooks;
    if (tag == static_cast<uint8_t>(Kind::weapon)) {
        const auto count = slots(hooks, Kind::weapon);
        if (cursor >= count)
            return false;
        for (lua_Integer i = cursor < 0 ? 0 : cursor + 1; i < count; ++i) {
            if (hooks.definition_name(hooks.context, Kind::weapon, static_cast<uint32_t>(i))
                    .empty())
                continue;
            *key = i;
            *index = static_cast<uint16_t>(i);
            return true;
        }
        return false;
    }
    if (!record_at(lua, tag, cursor + 1, index))
        return false;
    *key = cursor + 1;
    return true;
}

int collection_each(lua_State* lua);

lua_Integer collection_length(lua_State* lua, uint8_t tag) noexcept {
    const auto* seat = seat_of(lua);
    if (!seat)
        return 0;
    const auto kind = static_cast<Kind>(tag);
    const auto& hooks = seat->hooks;
    const auto count = slots(hooks, kind);
    if (kind == Kind::unit)
        return count ? count - 1 : 0;
    if (kind == Kind::feature)
        return count;
    lua_Integer used = 0;
    for (uint32_t i = 0; i < count; ++i)
        if (!hooks.definition_name(hooks.context, kind, i).empty())
            ++used;
    return used;
}

int collection_index(lua_State* lua) {
    const CollectionBox* box = test_collection(lua, 1);
    if (box == nullptr)
        return 0;
    if (lua_type(lua, 2) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(lua, 2, &length);
        if (text != nullptr && same_text(text, length, "each")) {
            lua_pushcfunction(lua, collection_each);
            return 1;
        }
        script_host::charge_work(lua, script_host::units_for_bytes(length) + name_charge);
        uint16_t index = 0;
        if (text == nullptr || !lookup_name(lua, box->kind, text, length, &index))
            return 0;
        push_record(lua, box->kind, index);
        return 1;
    }
    if (!lua_isinteger(lua, 2))
        return 0;
    uint16_t index = 0;
    if (!record_at(lua, box->kind, lua_tointeger(lua, 2), &index))
        return 0;
    push_record(lua, box->kind, index);
    return 1;
}

int collection_newindex(lua_State* lua) {
    return luaL_error(lua, "a collection cannot be assigned");
}

int collection_len(lua_State* lua) {
    const CollectionBox* box = test_collection(lua, 1);
    if (box == nullptr) {
        lua_pushinteger(lua, 0);
        return 1;
    }
    lua_pushinteger(lua, collection_length(lua, box->kind));
    return 1;
}

int collection_each(lua_State* lua) {
    const CollectionBox* box = test_collection(lua, 1);
    if (box == nullptr || lua_type(lua, 2) != LUA_TFUNCTION)
        return luaL_error(lua, "each expects a function");
    const uint8_t kind = box->kind;
    lua_Integer cursor =
        kind == static_cast<uint8_t>(Kind::weapon) ? lua_Integer{-1} : lua_Integer{0};
    for (;;) {
        lua_Integer key = 0;
        uint16_t index = 0;
        if (!next_record(lua, kind, cursor, &key, &index))
            break;
        cursor = key;
        script_host::charge_work(lua, script_host::element_charge);
        lua_pushvalue(lua, 2);
        push_record(lua, kind, index);
        lua_call(lua, 1, 0);
    }
    return 0;
}

int pairs_next(lua_State* lua) {
    const auto kind = static_cast<uint8_t>(lua_tointeger(lua, lua_upvalueindex(1)));
    const lua_Integer cursor = lua_tointeger(lua, lua_upvalueindex(2));
    lua_Integer key = 0;
    uint16_t index = 0;
    if (!next_record(lua, kind, cursor, &key, &index))
        return 0;
    lua_pushinteger(lua, key);
    lua_replace(lua, lua_upvalueindex(2));
    script_host::charge_work(lua, script_host::element_charge);
    lua_pushinteger(lua, key);
    push_record(lua, kind, index);
    return 2;
}

int collection_pairs(lua_State* lua) {
    const CollectionBox* box = test_collection(lua, 1);
    if (box == nullptr)
        return luaL_error(lua, "pairs expects a collection");
    lua_pushinteger(lua, box->kind);
    const lua_Integer start =
        box->kind == static_cast<uint8_t>(Kind::weapon) ? lua_Integer{-1} : lua_Integer{0};
    lua_pushinteger(lua, start);
    lua_pushcclosure(lua, pairs_next, 2);
    lua_pushvalue(lua, 1);
    lua_pushnil(lua);
    return 3;
}

void set_meta(
    lua_State* lua,
    const char* name,
    lua_CFunction index,
    lua_CFunction newindex,
    lua_CFunction length,
    lua_CFunction pairs
) {
    if (luaL_newmetatable(lua, name) == 0) {
        lua_pop(lua, 1);
        return;
    }
    lua_pushcfunction(lua, index);
    lua_setfield(lua, -2, "__index");
    lua_pushcfunction(lua, newindex);
    lua_setfield(lua, -2, "__newindex");
    if (length != nullptr) {
        lua_pushcfunction(lua, length);
        lua_setfield(lua, -2, "__len");
    }
    if (pairs != nullptr) {
        lua_pushcfunction(lua, pairs);
        lua_setfield(lua, -2, "__pairs");
    }
    lua_pushboolean(lua, 0);
    lua_setfield(lua, -2, "__metatable");
    lua_pop(lua, 1);
}

void remember_name(lua_State* lua, int table, std::string_view name, lua_Integer index) {
    char folded[name_room];
    if (!fold_name(folded, sizeof folded, name.data(), name.size()) || folded[0] == '\0')
        return;
    const int absolute = lua_absindex(lua, table);
    lua_pushlstring(lua, folded, name.size());
    lua_rawget(lua, absolute);
    if (!lua_isnil(lua, -1)) {
        lua_pop(lua, 1);
        return;
    }
    lua_pop(lua, 1);
    script_host::charge_work(lua, script_host::units_for_bytes(name.size()) + name_charge);
    lua_pushlstring(lua, folded, name.size());
    lua_pushinteger(lua, index);
    lua_rawset(lua, absolute);
}

void build_names(lua_State* lua, Seat& seat) {
    lua_newtable(lua);
    lua_newtable(lua);
    lua_newtable(lua);
    const auto& hooks = seat.hooks;
    if (!seat.match) {
        for (std::size_t type = 1; type < hooks.types.size(); ++type)
            remember_name(lua, -3, hooks.types[type].unit_name, static_cast<lua_Integer>(type));
    } else {
        for (auto kind : {Kind::unit, Kind::weapon, Kind::feature}) {
            const uint32_t count = slots(hooks, kind);
            const int table = static_cast<int>(kind) - 4;
            for (uint32_t i = kind == Kind::unit ? 1u : 0u; i < count; ++i) {
                const auto name = hooks.definition_name(hooks.context, kind, i);
                if (kind != Kind::weapon || !name.empty())
                    remember_name(lua, table, name, i);
            }
        }
    }
    lua_setfield(lua, LUA_REGISTRYINDEX, feature_names);
    lua_setfield(lua, LUA_REGISTRYINDEX, weapon_names);
    lua_setfield(lua, LUA_REGISTRYINDEX, unit_names);
}

void push_collection(lua_State* lua, uint8_t kind, const char* meta, const char* global_name) {
    auto* box = static_cast<CollectionBox*>(lua_newuserdatauv(lua, sizeof(CollectionBox), 0));
    box->kind = kind;
    luaL_setmetatable(lua, meta);
    lua_setglobal(lua, global_name);
}

bool unit_record(lua_State* lua, int index, uint16_t* type) noexcept {
    auto* box = static_cast<RecordBox*>(luaL_testudata(lua, index, unit_meta));
    if (box == nullptr || type == nullptr)
        return false;
    *type = box->index;
    return true;
}

bool type_in_table(lua_State* lua, uint16_t type) noexcept {
    const auto* seat = seat_of(lua);
    return seat && type >= 1 && type < slots(seat->hooks, Kind::unit);
}

int getter_type(lua_State* lua) {
    UnitRef ref{};
    if (check_unit(lua, 1, "type", &ref) != 0)
        return 0;
    Seat* seat = seat_of(lua);
    if (seat == nullptr)
        return 0;
    UnitValue type;
    if (unit_current_for_seat(*seat, ref))
        seat->hooks.unit_field(seat->hooks.context, ref.slot, UnitField::type_index, &type);
    const auto index = static_cast<uint16_t>(type.whole);
    if (index == 0 || !type_in_table(lua, index))
        return 0;
    push_record(lua, static_cast<uint8_t>(Kind::unit), index);
    return 1;
}

} // namespace

bool resolve_unit_type(lua_State* lua, int index, const char* function, uint16_t* type) {
    const char* name = function == nullptr ? "type" : function;
    uint16_t found = 0;
    if (unit_record(lua, index, &found)) {
        if (type_in_table(lua, found)) {
            if (type != nullptr)
                *type = found;
            return true;
        }
        char text[32];
        std::snprintf(text, sizeof text, "%u", static_cast<unsigned>(found));
        luaL_error(lua, "%s: unknown unit type %s", name, text);
    }
    if (lua_type(lua, index) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(lua, index, &length);
        if (text != nullptr &&
            lookup_name(lua, static_cast<uint8_t>(Kind::unit), text, length, &found) &&
            type_in_table(lua, found)) {
            if (type != nullptr)
                *type = found;
            return true;
        }
        luaL_error(lua, "%s: unknown unit type %s", name, text == nullptr ? "" : text);
    }
    if (lua_isinteger(lua, index)) {
        const lua_Integer number = lua_tointeger(lua, index);
        if (number >= 1 && number <= 0xffff && type_in_table(lua, static_cast<uint16_t>(number))) {
            if (type != nullptr)
                *type = static_cast<uint16_t>(number);
            return true;
        }
        char text[32];
        std::snprintf(text, sizeof text, "%lld", static_cast<long long>(number));
        luaL_error(lua, "%s: unknown unit type %s", name, text);
    }
    return luaL_error(lua, "%s expects a unit type: a record, a name or an index", name) != 0;
}

UnitLookup find_unit_type(lua_State* lua, int index, uint16_t* type) {
    uint16_t found = 0;
    bool named = false;
    if (unit_record(lua, index, &found)) {
        named = true;
    } else if (lua_type(lua, index) == LUA_TSTRING) {
        std::size_t length = 0;
        const char* text = lua_tolstring(lua, index, &length);
        named = text != nullptr &&
                lookup_name(lua, static_cast<uint8_t>(Kind::unit), text, length, &found);
        if (!named)
            return UnitLookup::unknown;
    } else if (lua_isinteger(lua, index)) {
        const lua_Integer number = lua_tointeger(lua, index);
        if (number < 1 || number > 0xffff)
            return UnitLookup::unknown;
        found = static_cast<uint16_t>(number);
        named = true;
    }
    if (!named)
        return UnitLookup::not_a_type;
    if (!type_in_table(lua, found))
        return UnitLookup::unknown;
    if (type != nullptr)
        *type = found;
    return UnitLookup::found;
}

void install_definitions(lua_State* lua, Seat& seat) {
    store_seat(lua, seat);
    set_meta(lua, unit_meta, record_index, record_newindex, nullptr, nullptr);
    set_meta(lua, weapon_meta, record_index, record_newindex, nullptr, nullptr);
    set_meta(lua, feature_meta, record_index, record_newindex, nullptr, nullptr);
    set_meta(
        lua, units_meta, collection_index, collection_newindex, collection_len, collection_pairs
    );
    set_meta(
        lua, weapons_meta, collection_index, collection_newindex, collection_len, collection_pairs
    );
    set_meta(
        lua, features_meta, collection_index, collection_newindex, collection_len, collection_pairs
    );
    build_names(lua, seat);
    push_collection(lua, static_cast<uint8_t>(Kind::unit), units_meta, "units");
    push_collection(lua, static_cast<uint8_t>(Kind::weapon), weapons_meta, "weapons");
    push_collection(lua, static_cast<uint8_t>(Kind::feature), features_meta, "features");
    add_unit_getter(lua, "type", Access::seen, getter_type);
}

} // namespace oa::sim::brains
