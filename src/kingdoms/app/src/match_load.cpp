// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reading what a match plays with: the chapter, the definition tables, the
// room's seats, the computer players' names, the unit pool, and the types and
// movement classes published to the simulation.

#include "match_setup.hpp"

namespace oa::kingdoms::app {

namespace {

constexpr int32_t start_marker = 1;

/// Bytes of one definition opened from the mounted game data.
struct OpenedDefinition {
    const AssetStore* store{};
    std::optional<AssetData> data{};
    /// Filled when the opener describes a roster file. The loader passes this
    /// object, not the roster that owns it.
    formats::tdf::Document* document{};
    const formats::tdf::Block** section{};

    OpenedDefinition() = default;

    explicit OpenedDefinition(const AssetStore& files) : store(&files) {}
};

/// Opens, sizes and reads one archived definition. The description is supplied by the caller.
void bind_archived_read(data::tdf::reader::OpenPathHooks& hooks, OpenedDefinition& opened) {
    hooks.context = &opened;
    hooks.open_archived = [](void* context, const char* path) -> void* {
        auto& file = *static_cast<OpenedDefinition*>(context);
        file.data = file.store->read_if_present(path);
        if (!file.data || file.data->bytes.empty() ||
            file.data->bytes.size() > formats::tdf::max_input_bytes ||
            file.data->bytes.size() > static_cast<size_t>(std::numeric_limits<int32_t>::max()))
            return nullptr;
        return &file;
    };
    hooks.file_size = [](void* context, void*) -> int32_t {
        const auto& file = *static_cast<OpenedDefinition*>(context);
        return static_cast<int32_t>(file.data->bytes.size());
    };
    hooks.seek = [](void*, void*, int32_t) {};
    hooks.read = [](void* context, void*, void* dest, int32_t size) -> int32_t {
        const auto& file = *static_cast<OpenedDefinition*>(context);
        std::memcpy(dest, file.data->bytes.data(), static_cast<size_t>(size));
        return size;
    };
    hooks.file_flag = [](void*, void*) -> int32_t { return 0; };
    hooks.close = [](void* context, void*) {
        static_cast<OpenedDefinition*>(context)->data.reset();
    };
}

/// Writes a variant path with the base directory when no variant is selected.
void write_definition_path(
    void*,
    const char* variant,
    std::span<char> dest,
    const char* directory,
    const char* stem,
    const char* extension
) {
    oa::base::text::build_variant_path(dest, directory, stem, extension, variant, [](const char*) {
        return false;
    });
}

/// Shuffles the menu playlist on a private copy of the match's fifteen-bit stream.
void shuffle_menu_playlist(const AssetStore& store, uint32_t& stream) {
    OpenedDefinition opened(store);
    music::InterfaceHooks hooks{};
    hooks.variant = [](void*) -> const char* { return nullptr; };
    hooks.build_path = write_definition_path;
    bind_archived_read(hooks.file, opened);
    std::array<uint8_t, OA_KINGDOMS_MUSIC_TRACK_COUNT> tracks{};
    music::music_load_interface_tracks(tracks, hooks);
    music::MusicPlayer playlist{};
    music::music_shuffle_numbers(playlist, tracks.data(), stream);
}

/// Names held while the roster is shuffled. The list reads them back through the same section.
struct RosterNames {
    Setup* setup{};
    OpenedDefinition opened{};
    formats::tdf::Document document{};
    const formats::tdf::Block* section{};

    explicit RosterNames(Setup& match) : setup(&match), opened(match.artwork) {
        formats::tdf::document_init(&document);
    }

    ~RosterNames() { formats::tdf::document_free(&document); }
};

/// How many numbered names the roster keeps: each nonempty NameN before the first missing key.
uint32_t count_roster_names(const formats::tdf::Block* section) {
    uint32_t count = 0;
    if (!section)
        return count;
    for (uint32_t index = 0;; ++index) {
        char key[32]{};
        std::snprintf(key, sizeof key, "Name%d", static_cast<int32_t>(index));
        const char* value = formats::tdf::find_value(section, key);
        if (!value)
            break;
        if (value[0] != '\0')
            ++count;
    }
    return count;
}

/// Reads the roster once so the name list can be reserved before the shuffle fills it.
uint32_t reserve_roster_names(const AssetStore& store) {
    const auto file = store.read_if_present("gamedata/ainames.tdf");
    if (!file || file->bytes.empty() || file->bytes.size() > formats::tdf::max_input_bytes)
        return 0;
    formats::tdf::Document document{};
    formats::tdf::document_init(&document);
    formats::tdf::ParseError error{};
    const bool parsed = formats::tdf::parse_text(
        &document,
        reinterpret_cast<const char*>(file->bytes.data()),
        static_cast<uint32_t>(file->bytes.size()),
        true,
        &error
    );
    const uint32_t count =
        parsed ? count_roster_names(formats::tdf::find_child(document.root, "AI_NAMES")) : 0;
    formats::tdf::document_free(&document);
    return count;
}

/// The computer's label is the second shuffled roster name. The menu's own stream draws it, so
/// the shared generator and the tick stream stay put.
bool computer_roster_name(Setup& setup, uint32_t& stream, std::span<char> label) {
    if (label.empty())
        return false;
    label[0] = '\0';
    const uint32_t count = reserve_roster_names(setup.artwork);
    if (count < 2)
        return false;

    RosterNames names(setup);
    namespace roster = sim::ai::knowledge;
    roster::AiNameHooks hooks{};
    hooks.context = &names;
    hooks.variant = [](void*) -> const char* { return nullptr; };
    hooks.build_path = write_definition_path;
    bind_archived_read(hooks.file, names.opened);
    names.opened.document = &names.document;
    names.opened.section = &names.section;
    hooks.file.describe = [](void* context,
                             data::tdf::reader::DefinitionDocument&,
                             void* buffer,
                             int32_t size,
                             int32_t,
                             const char*) {
        auto& opened = *static_cast<OpenedDefinition*>(context);
        if (!opened.document || !opened.section)
            return;
        formats::tdf::ParseError error{};
        const bool parsed = formats::tdf::parse_text(
            opened.document,
            static_cast<const char*>(buffer),
            static_cast<uint32_t>(size),
            true,
            &error
        );
        *opened.section =
            parsed ? formats::tdf::find_child(opened.document->root, "AI_NAMES") : nullptr;
    };
    hooks.section =
        [](void* context, data::tdf::reader::DefinitionDocument&, const char* name) -> int32_t {
        const auto& names = *static_cast<RosterNames*>(context);
        return names.section != nullptr && formats::tdf::compare_nocase(name, "AI_NAMES") == 0;
    };
    hooks.read_text = [](void* context,
                         data::tdf::reader::DefinitionDocument&,
                         char* dest,
                         const char* key,
                         uint32_t capacity,
                         const char* fallback) -> int32_t {
        const auto& names = *static_cast<RosterNames*>(context);
        const char* value = formats::tdf::find_value(names.section, key);
        const char* text = value != nullptr ? value : fallback;
        uint32_t used = 0;
        if (capacity > 0) {
            if (text != nullptr) {
                while (text[used] != '\0' && used + 1 < capacity) {
                    dest[used] = text[used];
                    ++used;
                }
            }
            dest[used] = '\0';
        }
        return value != nullptr;
    };
    hooks.lookup = [](void* context, const char* key) -> const char* {
        const auto& names = *static_cast<RosterNames*>(context);
        return data::languages::translate(&names.setup->battle_labels, key);
    };
    hooks.release = [](void* context, data::tdf::reader::DefinitionDocument&) {
        auto& names = *static_cast<RosterNames*>(context);
        formats::tdf::document_free(&names.document);
        names.section = nullptr;
    };

    roster::AiNameList list{};
    const auto slot_bytes = static_cast<uint32_t>(sizeof(KingdomsStringObject));
    list.limit = count * slot_bytes;
    std::vector<KingdomsStringObject> slots(count);
    std::vector<roster::AiNameText> text(count);
    roster::sim_load_ai_names(list, {slots, text, 0}, stream, hooks);
    const uint32_t stored = (list.end - list.begin) / slot_bytes;
    if (stored < 2 || slots[1].characters == 0 || slots[1].length == 0)
        return false;
    const auto* bytes = reinterpret_cast<const char*>(text.data());
    const char* source = bytes + slots[1].characters;
    std::size_t used = 0;
    while (source[used] != '\0' && used + 1 < label.size()) {
        label[used] = source[used];
        ++used;
    }
    label[used] = '\0';
    return used > 0;
}

} // namespace

namespace match_calls {

std::string
read_chapter(Setup& setup, const Campaign& story, std::string_view source, std::ostream& out) {
    namespace tdf = formats::tdf;
    namespace files = scenario::mission_files;
    auto& chapter = setup.chapter.emplace();
    chapter.player = story.journal.player();
    tdf::OwnedDocument document;
    if (!document.parse(source))
        return "Could not read mission data.";
    const auto* header = tdf::find_child(document.root(), "GlobalHeader");
    constexpr auto section = "Map Data";
    const auto* map = tdf::find_child(header, section);
    if (!map)
        return "Mission has no Map Data.";
    auto& selected = setup.selected;
    out << "Campaign file: " << selected.strings[0]
        << "\nMission description: " << oa::data::campaign_file::description(selected) << '\n';
    auto& objectives = setup.objectives;
    const goals::ConditionSource condition_keys{
        &document, [](void* owner, const char* key) {
            auto& data = *static_cast<tdf::OwnedDocument*>(owner);
            return tdf::find_value(tdf::find_child(data.root(), "GlobalHeader"), key);
        }
    };
    if (!goals::sim_bind_mission_conditions(objectives, selected.header, condition_keys))
        return "Could not register mission objectives.";
    auto& lists = setup.end.lists;
    lists.victory_count = objectives.victory_count;
    lists.defeat_count = objectives.defeat_count;
    for (int32_t i = 0; i < lists.victory_count; ++i)
        lists.victory[i] = static_cast<oa_ref32>(1 + i);
    for (int32_t i = 0; i < lists.defeat_count; ++i)
        lists.defeat[i] = static_cast<oa_ref32>(1 + outcome::group_capacity + i);
    out << "Mission objectives: " << lists.victory_count << " victory, " << lists.defeat_count
        << " defeat.\n";
    for (int32_t i = 0; i < lists.victory_count; ++i) {
        const auto& objective = objectives.victory[static_cast<size_t>(i)];
        if (objective.kind == goals::Kind::move_unit_to_radius)
            out << "MoveUnitToRadius " << objective.type_name << " at " << (objective.point.x >> 20)
                << ',' << (objective.point.z >> 20) << " radius " << (objective.radius >> 20)
                << '\n';
        if (objective.kind == goals::Kind::kill_all_of_type)
            out << "KillAllOfType " << objective.type_name << '\n';
    }
    for (int32_t i = 0; i < lists.defeat_count; ++i) {
        const auto& objective = objectives.defeat[static_cast<size_t>(i)];
        if (objective.kind == goals::Kind::all_units_killed_of_type)
            out << "AllUnitsKilledOfType " << objective.type_name << '\n';
    }
    selected.cell_scale = scale;
    auto& rules = setup.rules;
    rules.unit_modulus = tdf::get_int(header, "MaxUnits", favourite_units);
    if (rules.unit_modulus < 1 || rules.unit_modulus > max_seat_units)
        return "Mission unit limit outside the match pool.";
    rules.los_on = tdf::get_int(header, "LineOfSight", 1) != 0;
    rules.mapping_on = tdf::get_int(header, "Mapping", 0) != 0;
    rules.disable_map_script = 0;
    for (size_t i = 0; i < std::size(selected.seats); ++i) {
        auto& seat = selected.seats[i];
        seat.colour = -1;
        const auto key = "Player" + std::to_string(i + 1);
        const char* row = tdf::find_value(header, key.c_str());
        if (!row)
            continue;
        const std::string_view description(row);
        const auto has = [&](std::string_view token) {
            return std::search(
                       description.begin(),
                       description.end(),
                       token.begin(),
                       token.end(),
                       [](char a, char b) { return same_name({&a, 1}, {&b, 1}); }
                   ) != description.end();
        };
        const bool active = has("strategic"), passive = has("passive");
        const bool opponent = has("opponent"), ally = has("ally"), neutral = has("neutral");
        seat.present = i == 0 || active + passive + opponent + ally + neutral == 2;
        seat.units_live = active && !passive;
        seat.alliance = neutral ? 0 : ally ? 1 : opponent ? 2 : 0;
        assign_declared_side(seat.side, description, setup.game.sides, setup.game.side_count);
        constexpr std::string_view logo = "logo ";
        if (const auto where = description.find(logo); where != std::string_view::npos)
            seat.colour = tdf::parse_int(row + where + logo.size());
    }
    const auto count = [map](const char* name) {
        return tdf::child_count(tdf::find_child(map, name));
    };
    chapter.placements.resize(count("units"));
    setup.markers.resize(count("specials"));
    std::vector<files::MissionFeature> features(count("features"));
    // Unit names and orders are substrings of the source. The pool has two spare pages.
    constexpr uint32_t page = 8192;
    chapter.strings.resize(
        mission::unit_block_bytes(static_cast<uint32_t>(source.size()), 0, page, 0)
    );
    files::PlacementStore storage{
        chapter.placements, chapter.strings, setup.markers, features, 1, 1, 1
    };
    files::sim_load_mission_units(selected, section, *document.get(), storage);
    chapter.strings.resize(storage.strings.size());
    chapter.placed.resize(selected.unit_count);
    // The name references count bytes from the beginning of the placement
    // block. Preserve those references for the second pass over the same rows.
    const size_t base = storage.unit_base + storage.units.size_bytes();
    chapter.names.resize(base + chapter.strings.size());
    for (const auto& row : storage.units) {
        for (const auto ref : {row.unit_name, row.identifier, row.initial_mission}) {
            if (!ref)
                continue;
            if (ref < base || ref >= chapter.names.size())
                return "Mission text outside placement storage.";
            chapter.names[ref] = chapter.strings.data() + (ref - base);
        }
    }
    for (const auto& row : storage.features)
        chapter.features.push_back(std::bit_cast<sim::features::MissionFeature>(row));
    auto& schema = setup.schema;
    schema.header = selected.header;
    std::copy_n(selected.seats, std::size(selected.seats), schema.seats);
    base::text::copy_terminated(schema.cob, selected.strings[2]);
    base::text::copy_terminated(schema.crt, selected.strings[3]);
    out << "Campaign mission: " << story.mission_path << ", " << selected.unit_count
        << " unit placements, " << selected.rule_count << " markers, " << selected.feature_count
        << " features\n";
    return {};
}

bool read_features(const AssetStore& store, const formats::tnt::Map& terrain, Setup& setup) {
    features::net_list_feature_files(store, setup.feature_files);
    std::vector<const char*> names;
    for (const auto& feature : terrain.features)
        names.push_back(feature.name.c_str());
    const features::FeatureSources context{
        .sides = setup.game.sides, .side_count = setup.game.side_count
    };
    return features::load_feature_names(setup.feature_files, names, &setup.scenery, &context);
}

std::string take_room(Setup& setup, const ui::screens_skirmish::Battle& room) {
    const auto& roster = room.game;
    if (roster.local_seat != 0 || !roster.players[0].occupied ||
        roster.players[OA_KINGDOMS_PLAYER_COUNT].occupied)
        return "Invalid local roster.";
    setup.rules = room.rules;
    setup.game.player_count = roster.player_count;
    take_vacant_seats(setup.game, roster);
    size_t participants = 0;
    size_t assigned = 0;
    for (size_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& seat = roster.players[i];
        if (!seat.occupied)
            continue;
        if (seat.index != i || seat.player_info != i + 1 ||
            seat.status != (i ? tick::seat_mode_remote : tick::seat_mode_local))
            return "Invalid skirmish seat.";
        ++assigned;
        const auto& data = room.info[i];
        if (data.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) {
            if (!i)
                return "The local player needs a start.";
            continue;
        }
        if (data.side >= setup.game.side_count || data.colour >= OA_KINGDOMS_PLAYER_COUNT ||
            !setup.game.sides[data.side].commander[0])
            return "Invalid skirmish side or colour.";
        setup.game.players[i] = seat;
        setup.info[i] = data;
        setup.info[i].unit_modulus_low = static_cast<uint16_t>(setup.rules.unit_modulus);
        ++participants;
    }
    if (participants < 2 || assigned != roster.player_count)
        return "Invalid skirmish player count.";
    set_solo_balance(setup.info[0], setup.rules);
    setup.markers.resize(participants);
    return {};
}

void seat_builtin_computers(Setup& setup, std::string_view brain_match) {
    if (brain_match.empty())
        return;
    std::string error;
    const auto parsed = oa::app::parse_brain_match(brain_match, {}, error);
    if (!parsed)
        return;
    for (std::size_t index = 0; index < parsed->size(); ++index) {
        if (!oa::app::brain_match_builtin((*parsed)[index].spec))
            continue;
        setup.game.players[index].status = tick::seat_mode_remote;
    }
}

void Setup::size_pool(int32_t seat_units) {
    // A match at one of the original game's limits keeps the storage of its largest, so the
    // references its saved games and traces hold keep their values.
    const int32_t units = std::max(seat_units, OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX);
    const std::size_t count = pool_slots(units);
    const auto make = [](auto& storage, std::size_t entries) {
        std::remove_reference_t<decltype(storage)>(entries).swap(storage);
    };
    const auto seat = static_cast<std::size_t>(units);
    make(slots, count);
    make(hot, pool::hot_unit_bytes * seat / sizeof(uint16_t));
    make(radar, pool::hot_radar_bytes * seat / sizeof(sim::orders::PlotMark));
    make(candidates, count);
    make(bolt_targets, count);
    make(ordinary, count);
    make(gates, count);

    make(script_sounds, count);
    make(hosts, count);
    make(machines, count);
    const std::size_t pictures = count + OA_KINGDOMS_FEATURE_ANIM_COUNT;
    make(models, pictures);
    make(build_slots, pictures);
    make(fires, pictures);
    make(sprays, pictures + static_cast<std::size_t>(sim::script::calls::flying_capacity));

    make(given_names, count);
    commands.state.names = given_names;

    const std::size_t movers = count + 1;
    make(motions, movers);
    make(free_motions, movers);
    make(paths, movers);
    make(remote_paths, movers);
    make(local_flyers, movers);
    make(remote_flyers, movers);
    member_capacity = std::bit_ceil(seat);
    make(member_slots, OA_KINGDOMS_PLAYER_COUNT * sim::orders::seat_squad_slots * member_capacity);

    const std::size_t pieces_kept = count + 3;
    make(nodes, pieces_kept);
    make(used, pieces_kept);
    make(goal_bytes, pieces_kept * sim::orders::goal_slot_bytes);
    make(goal_used, pieces_kept);
    orders = {nodes.data(), used.data(), static_cast<uint32_t>(nodes.size())};
    goal_store = {goal_bytes.data(), goal_used.data(), static_cast<uint32_t>(goal_used.size())};
}

void open_pool(
    Setup& setup,
    units::UnitEnv& env,
    bool fixed_seats,
    bool chapter,
    std::optional<uint32_t> match_seed
) {
    setup.size_pool(setup.rules.unit_modulus);
    setup.picture_seed = match_seed.value_or(setup.runtime_seed);
    shuffle_menu_playlist(setup.artwork, setup.picture_seed);
    if (fixed_seats || chapter) {
        // The roster labels every seat, and gives a vacant seat no network id,
        // before the occupied seats are named. The local label is written over
        // that text, so a vacant seat keeps both. A new match keeps no chat.
        auto hooks = match_roster(setup);
        hooks.clear_chat = [](void*, KingdomsGame& game) { ui::console::clear_message_ring(game); };
        netgame::lobby::net_reset_player_roster(setup.game, 0, hooks);
    }
    if (fixed_seats) {
        setup.game.player_count = occupied_seats;
        std::array<char, 16> computer_label{};
        const char* computer = nullptr;
        if (match_seed && computer_roster_name(setup, setup.picture_seed, computer_label))
            computer = computer_label.data();
        for (uint8_t index = 0; index < occupied_seats; ++index) {
            const auto mode = index == 0 ? tick::seat_mode_local : tick::seat_mode_remote;
            const auto side = index == 0 ? setup.rules.side : setup.rules.enemy_side;
            const char* name = index == 0 ? nullptr : computer;
            name_seat(setup, index, static_cast<int8_t>(mode), static_cast<int8_t>(side), name);
        }
        set_solo_balance(setup.info[0], setup.rules);
    }
    setup.game.unit_def_count = static_cast<int32_t>(setup.definitions.size());
    setup.game.feature_def_count = static_cast<int32_t>(setup.scenery.features.size());
    env.game = &setup.game;
    setup.game.unit_defs = 1;
    env.calls.seat_type_limit = [](void* owner, uint32_t seat, uint32_t type, int32_t count) {
        const auto& state = match(owner);
        return sim::ai::knowledge::sim_seat_allows_type(
            state.game, state.seat_data, seat, type, count
        );
    };
    env.defs = setup.definitions.data();
    env.def_count = setup.game.unit_def_count;
    env.settings = &setup.rules;
    env.mission = &setup.selected.header;
    const auto hot_units = 1 + setup.slots.size() * sizeof(KingdomsUnit);
    setup.load.storage = {
        .units = setup.slots,
        .units_ref = 1,
        .hot_units = std::as_writable_bytes(std::span{setup.hot}),
        .hot_units_ref = static_cast<oa_ref32>(hot_units),
        .hot_radar = std::as_writable_bytes(std::span{setup.radar}),
        .hot_radar_ref = static_cast<oa_ref32>(hot_units + setup.hot.size() * sizeof(uint16_t)),
    };
    setup.load.order = {
        .context = &setup.selected.header,
        .order_mode = [](void* context) {
            return mission::campaign_kind(static_cast<units::MissionHeader*>(context));
        },
    };
    pool::sim_allocate_unit_pool(
        env, setup.rules.unit_modulus, setup.load.storage, setup.load.order
    );
}

bool read_marker(
    Setup& setup, const formats::ota::MapMarker& source, uint8_t seat, sim::map::CellPoint& point
) {
    constexpr int32_t limit = std::numeric_limits<int16_t>::max() / scale;
    if (source.x < 0 || source.x > limit || source.z < 0 || source.z > limit)
        return false;
    setup.markers[seat] = {
        start_marker,
        seat,
        static_cast<int16_t>(source.x * scale),
        static_cast<int16_t>(source.z * scale)
    };
    const map_script::MapScriptHooks& script = setup.load.script_hooks.owner;
    return script.marker_point(script.context, setup.game, point, seat) != 0;
}

uint32_t send_roster(void* context) {
    auto& setup = match(context);
    const records::RosterHooks hooks{
        .context = context,
        .player_info = [](void* owner, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            return *player_info(owner, ref);
        }
    };
    return records::net_send_loaded_and_roster(
        setup.delivery, setup.roster, setup.runtime_seed, hooks
    );
}

void publish_types(Setup& setup) {
    auto& env = setup.env;
    env.def_count = setup.game.unit_def_count;
    env.map.definition_count = env.def_count;
    setup.active_types.bind_spells(setup.types.weapons, setup.weapons);
    size_t pictures = 0;
    size_t capacity = 0;
    for (const auto& spell : setup.types.weapons) {
        if (!wave_impact(spell.assets.kind))
            continue;
        const auto& remote = spell.assets.remote;
        pictures += spell.assets.radius_art.size();
        if (remote.sprite_count > 0 && remote.ring_count > 0)
            capacity = std::max(
                capacity,
                static_cast<size_t>(remote.sprite_count) * static_cast<size_t>(remote.ring_count)
            );
    }
    setup.wave_pictures.reserve(pictures);
    for (auto& wave : setup.waves) {
        if (wave.nodes.size() <= capacity) {
            wave.nodes.resize(capacity + 1);
            wave.store.nodes = wave.nodes;
        }
    }
    auto& shots = setup.shot_env;
    shots.definitions = {env.defs, env.def_count};
    shots.weapons = {setup.weapons.data(), static_cast<int32_t>(setup.weapons.size())};
}

void bind_class_paths(Setup& setup) {
    namespace movement = sim::movement;
    using MoveClass = data::defs_movement::MovementClass;
    auto& paths = setup.path_hooks;
    paths.context = &setup;
    paths.start_position = [](void* owner, uint32_t, movement::PathStartPosition* out, int32_t id) {
        sim::map::CellPoint point{};
        const auto found = scenario::sim_marker_point(match(owner).markers, point, id);
        if (found) {
            *out = {
                static_cast<uint32_t>(point.x),
                static_cast<uint32_t>(point.y),
                static_cast<uint32_t>(point.z)
            };
        }
        return found;
    };
    paths.clear_sample = [](void*, movement::PathShoreSample* sample) {
        movement::sim_clear_sample_24(*sample);
    };
    paths.shore_slot =
        [](void* owner, const movement::PathTile* tile, int32_t slot, movement::PathTile* out) {
            const sim::map::CellIndex origin{
                static_cast<int16_t>(tile->column), static_cast<int16_t>(tile->row)
            };
            sim::map::CellIndex point{};
            const auto found =
                sim::map::map_walk_until_shore_change(origin, slot, point, match(owner).env.map);
            if (found)
                *out = {static_cast<uint16_t>(point.x), static_cast<uint16_t>(point.z)};
            return found;
        };
    paths.allocate_path_grid = [](void* owner, MoveClass* move, int32_t width, int32_t height) {
        auto& active = match(owner);
        const auto index = static_cast<std::size_t>(move - active.movement.classes);
        auto& words = active.class_paths[index].words;
        words.resize(movement::sim_class_grid_words(width, height));
        auto& grid = active.passability.grids[index];
        grid.cells = words;
        movement::sim_alloc_class_grid(*move, width, height, grid);
    };
    paths.fill_path_grid = [](void* owner, MoveClass* move) {
        auto& active = match(owner);
        const auto index = static_cast<std::size_t>(move - active.movement.classes);
        std::vector<uint8_t> line(movement::sim_class_grid_line_size(*move));
        movement::sim_fill_class_grid(
            *move,
            active.passability.grids[index],
            active.game,
            active.plots,
            active.features.definitions,
            line
        );
    };
    paths.refresh_move_class = [](void* owner, MoveClass* move) {
        auto& active = match(owner);
        const auto index = static_cast<std::size_t>(move - active.movement.classes);
        auto& storage = active.class_paths[index];
        const auto sites = active.sites.storage.first(static_cast<std::size_t>(active.sites.count));
        storage.sites.resize(sites.size());
        storage.groups.sites = storage.sites;
        sim::features::sim_cluster_shore_records(
            active.yard(storage),
            active.start_samples,
            sites,
            active.env.map,
            storage.groups,
            active.border
        );
        storage.lists = {
            storage.groups.starts, storage.groups.sites.first(storage.groups.site_count)
        };
    };
}

bool profile_member(const ui::console::UnitMask& mask, uint32_t type) {
    constexpr uint32_t word_bits = 32;
    return type / word_bits < std::size(mask.word) &&
           (mask.word[type / word_bits] & (uint32_t{1} << (type % word_bits))) != 0;
}

void downloadable_profile(Setup& state, std::span<const uint32_t> locks) {
    using Lines = sim::ai::profile::ProfileLines;
    auto& console = state.commands.state;
    const Lines lines{state.definitions, locks};
    bool matches{};
    oa::sim::ai_shared::apply_downloadable<Lines, Lines>(
        lines,
        static_cast<uint32_t>(locks.size()),
        matches,
        [&](const char* text, std::size_t length, bool& active) {
            console.plan_matches = active;
            ui::console::CommandLine caller{};
            ui::console::console_clear_tokens(caller);
            static_cast<void>(
                ui::console::console_exec_script(console, {text, length}, caller, UINT32_MAX)
            );
            active = console.plan_matches != 0;
        }
    );
    console.plan_matches = matches;
}

} // namespace match_calls

} // namespace oa::kingdoms::app
