// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ctx.kingdoms edits the weapons that sit beside a unit's UNITINFO, the
// unit's damage category, and one grant file under canbuild/. The match
// loaders read those files. Nothing here runs during the match.
#include "kingdoms_data.hpp"
#include "oa/base/text.hpp"

#include "oa/data/mutators/collections.hpp"
#include "oa/data/mutators/menus.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/formats/tdf/edit.hpp"
#include "oa/formats/tdf/number.hpp"

#include "lua.hpp"

#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace oa::data::mutators {

using base::text::iequals;

namespace rules = oa::data::mutation_rules;
namespace tdf = oa::formats::tdf;
namespace defs = oa::data::defs;
namespace host = oa::data::script_host;

/// The Kingdoms bindings reach the journal through here.
struct KingdomsAccess {
    static rules::DocumentSet& documents(Collections& self) noexcept { return *self.documents_; }

    static const defs::DataLayout* layout_ptr(const Collections& self) noexcept {
        return self.layout_;
    }

    static bool active(const Collections& self) noexcept { return self.active_; }

    static const std::string& mutator(const Collections& self) noexcept { return self.mutator_; }

    static const WriteGrant& grant(const Collections& self) noexcept { return self.grant_; }

    static bool accept_write(Collections& self, rules::FieldWrite write, std::string& reason) {
        return self.accept_write(std::move(write), reason);
    }

    static void hold_error(Collections& self, std::string message) {
        self.hold_error(std::move(message));
    }

    static int raise(Collections& self, lua_State* state) { return self.raise_held(state); }
};

namespace {

constexpr const char* k_root_meta = "oa.mutators.kingdoms";
constexpr const char* k_piece_meta = "oa.mutators.kingdoms.piece";
constexpr const char* k_weapon_names[] = {"WEAPON1", "WEAPON2", "WEAPON3"};
constexpr const char* k_held = "";
constexpr std::size_t k_none = std::numeric_limits<std::size_t>::max();

struct Root {
    Collections* collections{};
    Menus* menus{};
};

struct Piece {
    Collections* collections{};
    uint32_t document{};
    uint8_t slot{};
    uint8_t damage{};
};

static_assert(std::is_trivially_destructible_v<Root>);
static_assert(std::is_trivially_destructible_v<Piece>);

const defs::DataLayout& layout_of(const Collections& collections) noexcept {
    const defs::DataLayout* layout = KingdomsAccess::layout_ptr(collections);
    if (layout != nullptr)
        return *layout;
    return defs::data_layout();
}

bool plain_name(std::string_view name) noexcept {
    if (name.empty() || name.size() > 64)
        return false;
    for (const char byte : name) {
        const bool letter = (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
        const bool digit = byte >= '0' && byte <= '9';
        if (!letter && !digit && byte != '_')
            return false;
    }
    return true;
}

std::string_view stem_of(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    std::string_view file = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const auto dot = file.find_last_of('.');
    if (dot != std::string_view::npos)
        file = file.substr(0, dot);
    return file;
}

std::size_t find_unit(Collections& collections, std::string_view name) {
    rules::DocumentSet& documents = KingdomsAccess::documents(collections);
    const defs::DataLayout& layout = layout_of(collections);
    const std::size_t folder = static_cast<std::size_t>(defs::DataDirectory::units);
    const std::vector<std::size_t> found =
        documents.documents_in(layout.directories[folder], layout.unit_extension, false);
    std::size_t by_stem = k_none;
    for (const std::size_t index : found) {
        rules::LoadedDocument& loaded = documents.at(index);
        if (loaded.document.root() == nullptr)
            continue;
        if (by_stem == k_none && iequals(stem_of(loaded.path), name))
            by_stem = index;
        const tdf::Block* info = tdf::find_child(loaded.document.root(), "UNITINFO");
        const char* unit_name = info == nullptr ? nullptr : tdf::find_value(info, "UnitName");
        if (unit_name != nullptr && iequals(unit_name, name))
            return index;
    }
    return by_stem;
}

std::string unit_label(const rules::LoadedDocument& loaded, std::string_view sought) {
    if (loaded.document.root() != nullptr) {
        const tdf::Block* info = tdf::find_child(loaded.document.root(), "UNITINFO");
        const char* unit_name = info == nullptr ? nullptr : tdf::find_value(info, "UnitName");
        if (unit_name != nullptr && unit_name[0] != '\0')
            return unit_name;
    }
    return std::string{sought};
}

tdf::Block* ensure_child(tdf::Document* document, tdf::Block* parent, const char* name) {
    tdf::Block* child = tdf::editable_child(parent, name);
    if (child != nullptr)
        return child;
    tdf::EditStatus status = tdf::EditStatus::ok;
    return tdf::add_child(document, parent, name, &status);
}

const char* units_grant(const Collections& collections) noexcept {
    if (!KingdomsAccess::active(collections))
        return "no mutator has begun";
    if (!KingdomsAccess::grant(collections).units)
        return "this mutator does not declare the units layer";
    return nullptr;
}

const char* wild_grant(const Collections& collections) noexcept {
    if (!KingdomsAccess::active(collections))
        return "no mutator has begun";
    if (!KingdomsAccess::grant(collections).wild)
        return "this mutator does not declare the wild layer";
    return nullptr;
}

const char* menus_grant(const Collections& collections, const Menus* menus) noexcept {
    if (!KingdomsAccess::active(collections))
        return "no mutator has begun";
    if (menus == nullptr || !menus->menus_open())
        return "this mutator does not declare the menus layer";
    return nullptr;
}

/// Empty text means the error is already held.
const char* journal_value(
    Collections& collections,
    rules::LoadedDocument& loaded,
    std::string_view record,
    std::string_view block_name,
    std::string_view key,
    const char* previous,
    std::string_view next
) {
    rules::FieldWrite write;
    write.mutators.push_back(KingdomsAccess::mutator(collections));
    write.path = loaded.path;
    write.record.assign(record.begin(), record.end());
    write.block.assign(block_name.begin(), block_name.end());
    write.key.assign(key.begin(), key.end());
    if (previous != nullptr)
        write.old_text = previous;
    write.new_text = std::string{next};
    std::string reason;
    if (!KingdomsAccess::accept_write(collections, std::move(write), reason))
        return (
            KingdomsAccess::hold_error(
                collections,
                reason.empty() ? std::string{"this mutator has changed too many fields"}
                               : std::move(reason)
            ),
            k_held
        );
    return nullptr;
}

const char* write_key(
    Collections& collections,
    rules::LoadedDocument& loaded,
    tdf::Block* block,
    std::string_view record,
    std::string_view block_name,
    std::string_view key,
    std::string_view next
) {
    tdf::Document* document = loaded.document.get();
    if (document == nullptr)
        return "the unit file has no section to edit";
    if (block == nullptr)
        return "the unit file has no section to edit";
    const std::string key_text{key};
    const char* stored = tdf::find_value(block, key_text.c_str());
    const std::string previous = stored == nullptr ? std::string{} : std::string{stored};
    const tdf::EditStatus status = tdf::set_value(document, block, key, next);
    if (status != tdf::EditStatus::ok)
        return tdf::edit_status_message(status);
    return journal_value(
        collections,
        loaded,
        record,
        block_name,
        key,
        stored == nullptr ? nullptr : previous.c_str(),
        next
    );
}

std::string_view lua_text(lua_State* state, int index) {
    if (lua_type(state, index) != LUA_TSTRING)
        return {};
    std::size_t length{};
    const char* text = lua_tolstring(state, index, &length);
    if (text == nullptr)
        return {};
    return std::string_view{text, length};
}

const char* take_name(lua_State* state, int index, std::string_view& name, const char* what) {
    if (lua_type(state, index) != LUA_TSTRING)
        return what;
    name = lua_text(state, index);
    if (!plain_name(name))
        return "a name is letters, digits and underscores";
    return nullptr;
}

const char* missing_unit(Collections& collections, std::string_view name) {
    std::string message = "no unit named ";
    message.append(name.begin(), name.end());
    KingdomsAccess::hold_error(collections, std::move(message));
    return k_held;
}

tdf::Block* weapon_section(rules::LoadedDocument& loaded, uint8_t slot) {
    tdf::Document* document = loaded.document.get();
    if (document == nullptr)
        return nullptr;
    tdf::Block* root = tdf::editable_root(document);
    if (root == nullptr)
        return nullptr;
    if (slot > 2)
        return nullptr;
    return ensure_child(document, root, k_weapon_names[slot]);
}

const char* prepare_weapon(lua_State* state, Root& root, Piece& piece) {
    std::string_view name;
    const char* problem = take_name(state, 2, name, "a unit name is text");
    if (problem != nullptr)
        return problem;
    if (lua_type(state, 3) != LUA_TNUMBER || lua_isinteger(state, 3) == 0)
        return "a weapon slot is 1, 2 or 3";
    const lua_Integer slot = lua_tointeger(state, 3);
    if (slot < 1 || slot > 3)
        return "a weapon slot is 1, 2 or 3";
    problem = units_grant(*root.collections);
    if (problem != nullptr)
        return problem;
    const std::size_t index = find_unit(*root.collections, name);
    if (index == k_none)
        return missing_unit(*root.collections, name);
    piece.collections = root.collections;
    piece.document = static_cast<uint32_t>(index);
    piece.slot = static_cast<uint8_t>(slot - 1);
    piece.damage = 0;
    return nullptr;
}

/// Writes one key of a unit's own section, UNITINFO.
const char*
write_unit_key(Root& root, std::string_view unit, std::string_view key, std::string_view value) {
    const std::size_t index = find_unit(*root.collections, unit);
    if (index == k_none)
        return missing_unit(*root.collections, unit);
    rules::LoadedDocument& loaded = KingdomsAccess::documents(*root.collections).at(index);
    tdf::Document* document = loaded.document.get();
    tdf::Block* root_block = document == nullptr ? nullptr : tdf::editable_root(document);
    tdf::Block* info =
        root_block == nullptr ? nullptr : ensure_child(document, root_block, "UNITINFO");
    if (info == nullptr)
        return "the unit file has no unit section";
    const std::string record = unit_label(loaded, unit);
    return write_key(*root.collections, loaded, info, record, {}, key, value);
}

const char* prepare_category(lua_State* state, Root& root) {
    std::string_view unit;
    std::string_view category;
    const char* problem = take_name(state, 2, unit, "a unit name is text");
    if (problem != nullptr)
        return problem;
    problem = take_name(state, 3, category, "a category name is text");
    if (problem != nullptr)
        return problem;
    problem = units_grant(*root.collections);
    if (problem != nullptr)
        return problem;
    return write_unit_key(root, unit, "DamageCategory", category);
}

const char* prepare_wild(lua_State* state, Root& root) {
    std::string_view unit;
    const char* problem = take_name(state, 2, unit, "a unit name is text");
    if (problem != nullptr)
        return problem;
    constexpr const char* wrong_count = "a wild count is a whole number from 0 to 20";
    if (lua_type(state, 3) != LUA_TNUMBER || lua_isinteger(state, 3) == 0)
        return wrong_count;
    const lua_Integer count = lua_tointeger(state, 3);
    if (count < 0 || count > 20)
        return wrong_count;
    problem = wild_grant(*root.collections);
    if (problem != nullptr)
        return problem;
    return write_unit_key(root, unit, "WildCount", std::to_string(count));
}

const char* prepare_menu(lua_State* state, Root& root) {
    std::string_view builder;
    std::string_view product;
    const char* problem = take_name(state, 2, builder, "a unit name is text");
    if (problem != nullptr)
        return problem;
    problem = take_name(state, 3, product, "a unit name is text");
    if (problem != nullptr)
        return problem;
    if (lua_type(state, 4) != LUA_TNUMBER)
        return "a menu priority is a number";
    const double priority = lua_tonumber(state, 4);
    const std::optional<std::string> spelled = tdf::format_number(priority);
    if (!spelled)
        return "the value is not a finite number";
    problem = menus_grant(*root.collections, root.menus);
    if (problem != nullptr)
        return problem;
    const std::size_t builder_index = find_unit(*root.collections, builder);
    if (builder_index == k_none)
        return missing_unit(*root.collections, builder);
    const std::size_t product_index = find_unit(*root.collections, product);
    if (product_index == k_none)
        return missing_unit(*root.collections, product);
    rules::DocumentSet& documents = KingdomsAccess::documents(*root.collections);
    const std::string builder_name = unit_label(documents.at(builder_index), builder);
    const std::string product_name = unit_label(documents.at(product_index), product);
    std::string path = "canbuild/";
    path += builder_name;
    path += '/';
    path += product_name;
    path += ".tdf";
    if (documents.find(path) == nullptr) {
        std::string error;
        if (!documents.add(path, "[Menu]\n{\nPriority=0;\n}\n", &error)) {
            KingdomsAccess::hold_error(
                *root.collections,
                error.empty() ? std::string{"the menu file cannot be added"} : error
            );
            return k_held;
        }
        rules::LoadedDocument* created = documents.find(path);
        if (created == nullptr)
            return "the menu file cannot be added";
        created->added = true;
    }
    rules::LoadedDocument* loaded = documents.find(path);
    if (loaded == nullptr)
        return "the menu file cannot be added";
    tdf::Document* document = loaded->document.get();
    tdf::Block* root_block = document == nullptr ? nullptr : tdf::editable_root(document);
    tdf::Block* menu = root_block == nullptr ? nullptr : ensure_child(document, root_block, "Menu");
    if (menu == nullptr)
        return "the menu file has no menu section";
    return write_key(*root.collections, *loaded, menu, builder_name, "Menu", "Priority", *spelled);
}

rules::LoadedDocument* piece_document(const Piece& piece) {
    if (piece.collections == nullptr)
        return nullptr;
    // The weapon call stores slot 0, 1 or 2.
    if (piece.slot == 3)
        return nullptr;
    rules::DocumentSet& documents = KingdomsAccess::documents(*piece.collections);
    // document is an index that call stored.
    if (piece.document + 1 > documents.size())
        return nullptr;
    return &documents.at(piece.document);
}

tdf::Block* piece_block(const Piece& piece, rules::LoadedDocument& loaded) {
    tdf::Block* weapon = weapon_section(loaded, piece.slot);
    if (weapon == nullptr || piece.damage == 0)
        return weapon;
    return ensure_child(loaded.document.get(), weapon, "DAMAGE");
}

const char* assign_piece(lua_State* state, const Piece& piece) {
    if (piece.collections == nullptr)
        return "no mutator has begun";
    const char* problem = units_grant(*piece.collections);
    if (problem != nullptr)
        return problem;
    if (lua_type(state, 2) != LUA_TSTRING)
        return "a field name is text";
    const std::string_view key = lua_text(state, 2);
    if (!plain_name(key))
        return "a field name is letters, digits and underscores";
    if (piece.damage == 0 && iequals(key, "damage"))
        return "a damage block is not assigned";
    const int value_type = lua_type(state, 3);
    std::optional<std::string> spelled;
    std::string_view next;
    if (value_type == LUA_TNUMBER) {
        spelled = tdf::format_number(lua_tonumber(state, 3));
        if (!spelled)
            return "the value is not a finite number";
        next = *spelled;
    } else if (value_type == LUA_TSTRING) {
        next = lua_text(state, 3);
        if (piece.damage != 0)
            return "a damage value is a number";
    } else {
        return piece.damage == 0 ? "a field is text or a number" : "a damage value is a number";
    }
    rules::LoadedDocument* loaded = piece_document(piece);
    if (loaded == nullptr)
        return "no unit named ";
    tdf::Block* block = piece_block(piece, *loaded);
    if (block == nullptr)
        return "the unit file has no section to edit";
    const std::string record = unit_label(*loaded, stem_of(loaded->path));
    const char* block_name = piece.damage == 0 ? k_weapon_names[piece.slot] : "DAMAGE";
    return write_key(*piece.collections, *loaded, block, record, block_name, key, next);
}

const char* read_piece(const Piece& piece, std::string_view key) {
    rules::LoadedDocument* loaded = piece_document(piece);
    if (loaded == nullptr)
        return nullptr;
    if (loaded->document.get() == nullptr)
        return nullptr;
    tdf::Block* root = tdf::editable_root(loaded->document.get());
    tdf::Block* weapon =
        root == nullptr ? nullptr : tdf::editable_child(root, k_weapon_names[piece.slot]);
    if (weapon == nullptr)
        return nullptr;
    tdf::Block* block = weapon;
    if (piece.damage != 0)
        block = tdf::editable_child(weapon, "DAMAGE");
    if (block == nullptr)
        return nullptr;
    return tdf::find_value(block, std::string{key}.c_str());
}

template <typename T>
T* box_at(lua_State* state, int index, const char* meta) {
    void* data = lua_touserdata(state, index);
    if (data == nullptr)
        return nullptr;
    if (lua_getmetatable(state, index) == 0)
        return nullptr;
    luaL_getmetatable(state, meta);
    const int match = lua_rawequal(state, -1, -2);
    lua_pop(state, 2);
    if (match == 0)
        return nullptr;
    return static_cast<T*>(data);
}

void push_piece(lua_State* state, const Piece& piece) {
    auto* box = static_cast<Piece*>(lua_newuserdata(state, sizeof(Piece)));
    *box = piece;
    luaL_setmetatable(state, k_piece_meta);
}

const char* held_alloc(Collections& collections) {
    return (KingdomsAccess::hold_error(collections, "out of memory"), k_held);
}

const char* held_exception(Collections& collections, const std::exception& ex) {
    return (KingdomsAccess::hold_error(collections, ex.what()), k_held);
}

int finish(lua_State* state, Collections& collections, const char* problem) {
    if (problem == nullptr)
        return 0;
    if (*problem != '\0')
        KingdomsAccess::hold_error(collections, problem);
    return KingdomsAccess::raise(collections, state);
}

int call_prepared(lua_State* state, Collections& collections, const char* (*prepare)(lua_State*)) {
    try {
        return finish(state, collections, prepare(state));
    } catch (const std::bad_alloc&) {
        return finish(state, collections, held_alloc(collections));
    } catch (const std::exception& ex) {
        return finish(state, collections, held_exception(collections, ex));
    }
}

void ensure_meta(lua_State* state, const char* name, lua_CFunction index, lua_CFunction newindex) {
    if (luaL_newmetatable(state, name) == 0) {
        lua_pop(state, 1);
        return;
    }
    lua_pushcfunction(state, index);
    lua_setfield(state, -2, "__index");
    if (newindex != nullptr) {
        lua_pushcfunction(state, newindex);
        lua_setfield(state, -2, "__newindex");
    }
    lua_pushboolean(state, 0);
    lua_setfield(state, -2, "__metatable");
    lua_pop(state, 1);
}

extern "C" {

static int kingdoms_weapon(lua_State* state);
static int kingdoms_category(lua_State* state);
static int kingdoms_menu(lua_State* state);
static int kingdoms_wild(lua_State* state);
static int root_index(lua_State* state);
static int root_newindex(lua_State* state);
static int piece_index(lua_State* state);
static int piece_newindex(lua_State* state);

static int kingdoms_weapon(lua_State* state) {
    Root* root = box_at<Root>(state, 1, k_root_meta);
    if (root == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    if (root->collections == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    // One method costs the same as one table walk.
    host::charge_work(state, host::table_walk_charge);
    Piece piece{};
    const char* problem = nullptr;
    try {
        problem = prepare_weapon(state, *root, piece);
    } catch (const std::bad_alloc&) {
        return finish(state, *root->collections, held_alloc(*root->collections));
    } catch (const std::exception& ex) {
        return finish(state, *root->collections, held_exception(*root->collections, ex));
    }
    if (problem != nullptr)
        return finish(state, *root->collections, problem);
    push_piece(state, piece);
    // One result, the userdata just pushed. A failed type check returns none.
    return lua_type(state, lua_gettop(state)) == LUA_TUSERDATA;
}

static int kingdoms_category(lua_State* state) {
    Root* root = box_at<Root>(state, 1, k_root_meta);
    if (root == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    if (root->collections == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    host::charge_work(state, host::table_walk_charge);
    return call_prepared(state, *root->collections, [](lua_State* lua) {
        Root* owner = box_at<Root>(lua, 1, k_root_meta);
        return prepare_category(lua, *owner);
    });
}

static int kingdoms_menu(lua_State* state) {
    Root* root = box_at<Root>(state, 1, k_root_meta);
    if (root == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    if (root->collections == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    host::charge_work(state, host::table_walk_charge);
    return call_prepared(state, *root->collections, [](lua_State* lua) {
        Root* owner = box_at<Root>(lua, 1, k_root_meta);
        return prepare_menu(lua, *owner);
    });
}

static int kingdoms_wild(lua_State* state) {
    Root* root = box_at<Root>(state, 1, k_root_meta);
    if (root == nullptr || root->collections == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    host::charge_work(state, host::table_walk_charge);
    return call_prepared(state, *root->collections, [](lua_State* lua) {
        Root* owner = box_at<Root>(lua, 1, k_root_meta);
        return prepare_wild(lua, *owner);
    });
}

static int root_index(lua_State* state) {
    if (box_at<Root>(state, 1, k_root_meta) == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    if (lua_type(state, 2) != LUA_TSTRING)
        return 0;
    const char* key = lua_tostring(state, 2);
    if (std::strcmp(key, "weapon") == 0)
        lua_pushcfunction(state, kingdoms_weapon);
    else if (std::strcmp(key, "category") == 0)
        lua_pushcfunction(state, kingdoms_category);
    else if (std::strcmp(key, "menu") == 0)
        lua_pushcfunction(state, kingdoms_menu);
    else if (std::strcmp(key, "wild") == 0)
        lua_pushcfunction(state, kingdoms_wild);
    else
        return 0;
    // One result, the function just pushed. A failed type check returns none.
    return lua_type(state, lua_gettop(state)) == LUA_TFUNCTION;
}

static int root_newindex(lua_State* state) {
    Root* root = box_at<Root>(state, 1, k_root_meta);
    if (root == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    if (root->collections == nullptr) {
        lua_pushliteral(state, "expected the kingdoms collection");
        return lua_error(state);
    }
    KingdomsAccess::hold_error(*root->collections, "kingdoms is not assigned");
    return KingdomsAccess::raise(*root->collections, state);
}

static int piece_index(lua_State* state) {
    Piece* piece = box_at<Piece>(state, 1, k_piece_meta);
    if (piece == nullptr) {
        lua_pushliteral(state, "expected a kingdoms weapon");
        return lua_error(state);
    }
    if (piece->collections == nullptr) {
        lua_pushliteral(state, "expected a kingdoms weapon");
        return lua_error(state);
    }
    host::charge_work(state, host::table_walk_charge);
    if (lua_type(state, 2) != LUA_TSTRING)
        return 0;
    const char* key = lua_tostring(state, 2);
    if (piece->damage == 0 && std::strcmp(key, "damage") == 0) {
        Piece nested = *piece;
        nested.damage = 1;
        push_piece(state, nested);
        // One result, the userdata just pushed. A failed type check returns none.
        return lua_type(state, lua_gettop(state)) == LUA_TUSERDATA;
    }
    const char* value = nullptr;
    try {
        value = read_piece(*piece, key);
    } catch (const std::bad_alloc&) {
        return finish(state, *piece->collections, held_alloc(*piece->collections));
    }
    if (value == nullptr)
        return 0;
    lua_pushstring(state, value);
    // One result, the text just pushed. A failed type check returns none.
    return lua_type(state, lua_gettop(state)) == LUA_TSTRING;
}

static int piece_newindex(lua_State* state) {
    Piece* piece = box_at<Piece>(state, 1, k_piece_meta);
    if (piece == nullptr) {
        lua_pushliteral(state, "expected a kingdoms weapon");
        return lua_error(state);
    }
    if (piece->collections == nullptr) {
        lua_pushliteral(state, "expected a kingdoms weapon");
        return lua_error(state);
    }
    host::charge_work(state, host::table_walk_charge);
    return call_prepared(state, *piece->collections, [](lua_State* lua) {
        Piece* owner = box_at<Piece>(lua, 1, k_piece_meta);
        return assign_piece(lua, *owner);
    });
}

} // extern "C"

} // namespace

void set_context_kingdoms(lua_State* state, int ctx_index, Collections& collections, Menus& menus) {
    ensure_meta(state, k_root_meta, root_index, root_newindex);
    ensure_meta(state, k_piece_meta, piece_index, piece_newindex);
    const int ctx = lua_absindex(state, ctx_index);
    auto* box = static_cast<Root*>(lua_newuserdata(state, sizeof(Root)));
    box->collections = &collections;
    box->menus = &menus;
    luaL_setmetatable(state, k_root_meta);
    lua_setfield(state, ctx, "kingdoms");
}

} // namespace oa::data::mutators
