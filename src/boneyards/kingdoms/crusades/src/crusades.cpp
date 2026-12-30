// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Darien territory map and its data: reading the territory definition
// and the pictures, painting the map and the crests, and applying the answers
// and events the Crusades service sends.

#include "oa/boneyards/kingdoms_crusades.hpp"

#include "oa/base/rand15.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/png.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/platform/files.hpp"
#include "oa/ui/label_table/table.hpp"

#include "bags.h"
#include "platform_select.h"
#include "records.h"
#include "slots.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string_view>
#include <utility>

namespace oa::boneyards::kingdoms_crusades {

namespace {

/// The definition being read by the shared record reader, whose callback
/// takes no context pointer.
DarienParse* g_darien_reading = nullptr;
bool g_darien_saw_world = false;

/// Reads one text field of a record bag, or empty when it holds none.
std::string bag_text(RoverPropertyBag* bag, const char* key) {
    std::string value;
    for (RoverBagLink* link = bag->head.next; link != nullptr && link != &bag->head;
         link = link->next) {
        const auto* node = reinterpret_cast<const RoverBagNode*>(link);
        if (node->entry.type == OA_ROVER_ENTRY_STRING &&
            std::string{rover_string_text(&node->key)} == key)
            value = rover_string_text(&node->entry.string_value);
    }
    return value;
}

/// Reads one numbered field of a record bag; 0 when absent.
int32_t bag_number(RoverPropertyBag* bag, const char* key) {
    for (RoverBagLink* link = bag->head.next; link != nullptr && link != &bag->head;
         link = link->next) {
        const auto* node = reinterpret_cast<const RoverBagNode*>(link);
        if (std::string{rover_string_text(&node->key)} != key)
            continue;
        if (node->entry.type == OA_ROVER_ENTRY_INT)
            return node->entry.int_value;
        if (node->entry.type == OA_ROVER_ENTRY_UINT)
            return static_cast<int32_t>(node->entry.uint_value);
    }
    return 0;
}

/// Takes one record of the definition file into the map being read.
void ROVER_CALL on_darien_record(RoverPropertyBag* bag, bool) {
    DarienMap& map = g_darien_reading->map;
    const std::string command = bag_text(bag, "command");
    if (command == "world_attribs") {
        map.name = bag_text(bag, "name");
        map.width = bag_number(bag, "width");
        map.height = bag_number(bag, "height");
        map.parcel_count = bag_number(bag, "parcels");
        map.border_count = bag_number(bag, "borders");
        g_darien_saw_world = true;
    } else if (command == "parcel") {
        Territory territory{};
        territory.name = bag_text(bag, "name");
        territory.description = bag_text(bag, "description");
        territory.terrain = bag_text(bag, "terrain");
        territory.native_race = bag_text(bag, "nativerace");
        territory.native_icon = bag_number(bag, "nativeicon");
        territory.terr_id = bag_number(bag, "chatareaid");
        territory.fire_x = bag_number(bag, "xfireanchor");
        territory.fire_y = bag_number(bag, "yfireanchor");
        constexpr int32_t shortest_step = 5, spread = 10;
        territory.fire_step =
            shortest_step + spread * oa::base::rand15::rand15() / oa::base::rand15::kRand15Max;
        territory.text_x = bag_number(bag, "xtextanchor");
        territory.text_y = bag_number(bag, "ytextanchor");
        if (territory.text_x == 0)
            territory.text_x = territory.fire_x;
        if (territory.text_y == 0)
            territory.text_y = territory.fire_y;
        map.territories.push_back(std::move(territory));
    }
}

/// Reads a whole file as Rover opens it, or returns false with what went wrong.
/// A relative path is the session's: the player's copy, then the game's files.
bool read_file(const std::string& path, std::vector<uint8_t>* bytes, std::string* error) {
    const RoverPlatform* const platform = rover_platform();
    RoverFile* const file = platform->file_open(path.c_str());
    if (file == nullptr) {
        *error = "cannot open " + path;
        return false;
    }
    bytes->clear();
    uint8_t part[16384];
    int32_t got = 0;
    while ((got = platform->file_read(file, part, sizeof part)) > 0)
        bytes->insert(bytes->end(), part, part + got);
    platform->file_close(file);
    if (got < 0) {
        *error = "cannot read " + path;
        return false;
    }
    return true;
}

/// Most pixels one picture of the map may have. The installed map has under
/// two million; a picture's header alone says how much memory its rows take.
constexpr uint64_t most_picture_pixels = uint64_t{64} << 20U;

/// Reads one indexed picture from a file's bytes; `path` names it in an error.
bool read_picture(
    std::span<const uint8_t> file,
    const std::string& path,
    IndexedPicture* picture,
    std::string* error
) {
    oa::formats::png::Info info{};
    if (!oa::formats::png::read_info(file, {}, &info)) {
        *error = "cannot read the picture header of " + path;
        return false;
    }
    const auto header = oa::formats::png::header_of(info, {});
    if (header.color_type != oa::formats::png::ColorType::palette || header.bit_depth != 8 ||
        !header.width || !header.height) {
        *error = "picture is not an indexed picture: " + path;
        return false;
    }
    if (header.width > most_picture_pixels / header.height) {
        *error = "picture is too large: " + path;
        return false;
    }
    IndexedPicture loaded{};
    loaded.width = static_cast<int32_t>(header.width);
    loaded.height = static_cast<int32_t>(header.height);
    loaded.palette_entries = info.palette_entries;
    std::memcpy(loaded.palette, info.palette, sizeof loaded.palette);
    loaded.pixels.resize(
        static_cast<std::size_t>(loaded.width) * static_cast<std::size_t>(loaded.height)
    );
    const auto progress =
        oa::formats::png::read_image(file, info, {}, {}, std::span<uint8_t>{loaded.pixels});
    if (progress != oa::formats::png::Progress::rows &&
        progress != oa::formats::png::Progress::end) {
        *error = "cannot read the picture rows of " + path;
        return false;
    }
    *picture = std::move(loaded);
    return true;
}

/// Loads one indexed picture from an installation-relative path.
bool load_picture(const std::string& path, IndexedPicture* picture, std::string* error) {
    std::vector<uint8_t> bytes;
    return read_file(path, &bytes, error) && read_picture(bytes, path, picture, error);
}

/// Names a file of the map. With no installation folder the path is relative
/// and the session finds it; in a folder the first spelling that is there wins.
std::string metagame_path(const std::string& install_dir, std::string_view file) {
    if (install_dir.empty())
        return "Boneyards/Metagame/" + std::string{file};
    const std::string upper = install_dir + "/Boneyards/Metagame/" + std::string{file};
    std::ifstream probe(upper, std::ios::binary);
    if (probe)
        return upper;
    return install_dir + "/boneyards/metagame/" + std::string{file};
}

/// Compares names without regard to letter case.
bool same_text(std::string_view first, std::string_view second);

/// Loads one sheet of pictures and its colours: the sequence named, or the
/// file's first. Left empty when the installation does not hold it.
CrestSheet load_crest_sheet(
    const oa::AssetStore& store, const std::string& resource, std::string_view sequence = {}
) {
    CrestSheet sheet{};
    const auto file = store.read_if_present(resource);
    if (!file)
        return sheet;
    const auto palette = oa::formats::fnt::picture_palette(store, resource);
    if (!palette)
        return sheet;
    const auto parsed = oa::formats::gaf::parse(
        file->bytes,
        oa::formats::gaf::PixelData::decoded,
        UINT16_MAX,
        oa::formats::gaf::Game::kingdoms
    );
    if (!parsed.ok())
        return sheet;
    const auto& sequences = parsed.archive->sequences;
    const auto wanted = std::ranges::find_if(sequences, [&](const auto& held) {
        return sequence.empty() || same_text(held.name, sequence);
    });
    if (wanted == sequences.end())
        return sheet;
    for (const auto& source : wanted->frames) {
        auto rendered = oa::formats::gaf::render_normal(source);
        if (!rendered.ok())
            return CrestSheet{};
        CrestSheet::Frame frame{};
        frame.width = rendered.frame->width;
        frame.height = rendered.frame->height;
        frame.origin_x = rendered.frame->origin_x;
        frame.origin_y = rendered.frame->origin_y;
        frame.pixels = std::move(rendered.frame->pixels);
        std::size_t at = 0;
        for (const uint8_t covered : rendered.frame->coverage) {
            if (covered == 0)
                frame.pixels[at] = rendered.frame->transparency_index;
            ++at;
        }
        sheet.frames.push_back(std::move(frame));
    }
    std::size_t at = 0;
    for (uint8_t (&colour)[3] : sheet.palette) {
        colour[0] = (*palette)[at];
        colour[1] = (*palette)[at + 1];
        colour[2] = (*palette)[at + 2];
        at += 4;
    }
    return sheet;
}

/// Loads the crest pictures, map frame, capture scale mask, markers and lettering.
/// Missing pictures stay empty.
CrestPictures load_crest_pictures(
    const std::string& install_dir,
    const oa::AssetStore* files,
    CrestSheet* map_frame,
    IndexedPicture* scale_mask,
    MarkerPictures& markers
) {
    CrestPictures pictures{};
    try {
        std::optional<oa::AssetStore> installed;
        if (files == nullptr) {
            installed.emplace(std::filesystem::path{oa::platform::path_from_utf8(install_dir)});
            installed->discover(oa::kingdoms_discovery_plan());
        }
        const oa::AssetStore& store = files != nullptr ? *files : *installed;
        pictures.shadows = load_crest_sheet(store, "Anims/BYC_Shadows.gaf");
        pictures.primary = load_crest_sheet(store, "Anims/BYC_Primary.gaf");
        pictures.secondary = load_crest_sheet(store, "Anims/BYC_Secondary.gaf");
        pictures.icons = load_crest_sheet(store, "Anims/BYC_Icons.gaf");
        pictures.standards = load_crest_sheet(store, "Anims/KnightErrant.gaf");
        *map_frame = load_crest_sheet(store, "Anims/BYMetaConsole.gaf", "MapBorder");
        const std::string mask = "Anims/spectralHL.png";
        std::string unread;
        if (const auto file = store.read_if_present(mask))
            read_picture(file->bytes, mask, scale_mask, &unread);

        constexpr const char* suffix[] = {"", "_h", "_t"};
        for (std::size_t i = 0; i < std::size(MarkerPictures::levels); ++i)
            markers.activity[i] =
                load_crest_sheet(store, "Anims/activity_fires.GAF", MarkerPictures::levels[i]);
        const std::string points = "Anims/StrategicPoint.gaf";
        for (std::size_t i = 0; i < std::size(suffix); ++i) {
            markers.strategic[i] =
                load_crest_sheet(store, points, std::string{"StrategicPoint"} + suffix[i]);
            markers.strategic_jr[i] =
                load_crest_sheet(store, points, std::string{"StrategicPointJr"} + suffix[i]);
        }
        markers.mini_fire = load_crest_sheet(store, "Anims/MiniFire.GAF", "MiniFire");
        markers.attack = load_crest_sheet(store, "Anims/cursors.gaf", "CursorAttack");
        auto font = oa::formats::fnt::load_text_font(store, "Fonts/metamap font.gaf");
        if (font.ok())
            markers.font = std::make_shared<oa::formats::fnt::Font>(std::move(*font.value));
        auto help = oa::formats::fnt::load_text_font(store, "Fonts/B_Times New Roman (100).gaf");
        if (help.ok())
            markers.help_font = std::make_shared<oa::formats::fnt::Font>(std::move(*help.value));
    } catch (const std::exception&) {
        // Crests without pictures are painted clear.
    }
    std::vector<uint8_t> bytes;
    std::string unread;
    if (read_file(metagame_path(install_dir, "wdhit.jje"), &bytes, &unread)) {
        std::istringstream lifts(std::string(bytes.begin(), bytes.end()));
        for (int32_t rows{}; lifts >> rows;)
            pictures.lift.push_back(rows);
    }
    return pictures;
}

/// Reads a numbered field; leaves the target alone when there is none.
bool set_number(int32_t* target, const ServiceAnswer& answer, std::string_view key) {
    const std::string* text = answer.text(key);
    if (text == nullptr)
        return false;
    *target = rover_parse_decimal(text->c_str());
    return true;
}

/// Reads a text field; leaves the target alone when there is none.
void set_text(std::string* target, const ServiceAnswer& answer, std::string_view key) {
    if (const std::string* text = answer.text(key))
        *target = *text;
}

/// Reads a numbered field as off (0) or on.
void set_switch(std::optional<bool>* target, const ServiceAnswer& answer, std::string_view key) {
    int32_t value{};
    if (set_number(&value, answer, key))
        *target = value != 0;
}

/// The territory an answer names, or null when the map holds none.
Territory* answer_territory(DarienMap* map, const ServiceAnswer& answer) {
    int32_t terr_id{};
    if (!set_number(&terr_id, answer, "terr_id") || terr_id == 0)
        return nullptr;
    const int index = find_territory(*map, terr_id);
    return index < 0 ? nullptr : &map->territories[static_cast<std::size_t>(index)];
}

/// How long a territory has been contested, in the words given.
std::string contested_text(std::string_view words, int32_t minutes) {
    const uint32_t total = static_cast<uint32_t>(minutes);
    return worded(
        words,
        {{"{days}", std::to_string(total / 1440)},
         {"{hours}", std::to_string(total % 1440 / 60)},
         {"{minutes}", std::to_string(total % 60)}}
    );
}

/// The sentence that names the side with more momentum; empty when tied.
std::string momentum_text(int32_t honor, int32_t terror) {
    if (honor == terror)
        return {};
    return worded(
        "{side} has momentum ( {lead} / {all} )",
        {{"{side}", worded(honor > terror ? "Honor" : "Terror")},
         {"{lead}", std::to_string(std::max(honor, terror))},
         {"{all}", std::to_string(honor + terror)}}
    );
}

/// Takes a crest number into a house and paints the crest.
void set_crest(HouseStanding* house, const CrestPictures& pictures, int32_t number) {
    house->crest = crest_from_number(static_cast<uint32_t>(number));
    house->picture = paint_crest(pictures, house->crest);
}

/// Status: battles, players, how long contested, and the map.
bool apply_status(CrusadesData* data, const ServiceAnswer& answer) {
    Territory* territory = answer_territory(&data->map, answer);
    if (territory == nullptr)
        return false;
    set_number(&territory->games_forming, answer, "games_form");
    set_number(&territory->battles_in_progress, answer, "in_progress");
    set_number(&territory->players_chatting, answer, "players_chat");
    const bool timed = set_number(&territory->contested_minutes, answer, "time_cont");
    set_text(&territory->map_name, answer, "map_name");
    set_text(&territory->map_type, answer, "map_type");
    territory->contest_line =
        contested_text("{days}d {hours}h {minutes}m Contested", territory->contested_minutes);
    if (timed)
        territory->contest_duration = contested_text(
            "{days} days {hours} hours and {minutes} minutes", territory->contested_minutes
        );
    return true;
}

/// Recon: the leading houses of both sides, the numbers and the momentum.
bool apply_recon(CrusadesData* data, const ServiceAnswer& answer) {
    Territory* territory = answer_territory(&data->map, answer);
    if (territory == nullptr)
        return false;

    struct Side {
        HouseStanding* house;
        const char* key;
    };

    for (int place = 0; place < 3; ++place) {
        const Side sides[] = {
            {&territory->honor_houses[place], "hhouse"},
            {&territory->terror_houses[place], "thouse"}
        };
        for (const Side& side : sides) {
            const std::string key = side.key + std::to_string(place + 1);
            set_text(&side.house->name, answer, key + "_name");
            int32_t number{};
            if (set_number(&number, answer, key + "_crest"))
                set_crest(side.house, data->crests, number);
        }
    }
    set_number(&territory->traffic, answer, "traffic");
    set_number(&territory->influence, answer, "influence");
    set_number(&territory->victory_points, answer, "victory_pnts");
    if (const std::string* momentum = answer.text("momentum")) {
        territory->honor_momentum =
            static_cast<int32_t>(std::count(momentum->begin(), momentum->end(), 'H'));
        territory->terror_momentum =
            static_cast<int32_t>(std::count(momentum->begin(), momentum->end(), 'T'));
        territory->momentum_line =
            momentum_text(territory->honor_momentum, territory->terror_momentum);
    }
    return true;
}

/// Adds the race a letter stands for to a list; other letters add none.
void add_race(std::string* races, char letter) {
    const char* race = nullptr;
    if (letter == 'A')
        race = "Aramon";
    else if (letter == 'T')
        race = "Taros";
    else if (letter == 'V')
        race = "Veruna";
    else if (letter == 'Z')
        race = "Zhon";
    if (race == nullptr)
        return;
    if (!races->empty())
        *races += ", ";
    *races += worded(race);
}

/// Reads the races a map allows: pairs of a side (H or T) and a race letter.
/// A T that follows an H is both: the race Taros for Honor, and the start of
/// a Terror pair.
void read_races(std::string_view text, std::string* honor, std::string* terror) {
    honor->clear();
    terror->clear();
    for (std::size_t at = 0; at < text.size(); ++at) {
        if (text[at] == 'H') {
            if (++at == text.size())
                return;
            add_race(honor, text[at]);
        }
        if (text[at] == 'T') {
            if (++at == text.size())
                return;
            add_race(terror, text[at]);
        }
    }
}

/// Map information: the map, who may play on it and its rules.
bool apply_mapinfo(CrusadesData* data, const ServiceAnswer& answer) {
    Territory* territory = answer_territory(&data->map, answer);
    if (territory == nullptr)
        return false;
    set_text(&territory->map_script, answer, "map_script");
    set_text(&territory->map_name, answer, "map_name");
    if (const std::string* races = answer.text("map_races_allowed"))
        read_races(*races, &territory->honor_races, &territory->terror_races);
    set_switch(&territory->on_death, answer, "on_death");
    set_switch(&territory->map_revealed, answer, "map_revealed");
    set_switch(&territory->line_of_sight, answer, "los");
    return true;
}

/// History: the last three owners and how often the territory was taken.
bool apply_history(CrusadesData* data, const ServiceAnswer& answer) {
    Territory* territory = answer_territory(&data->map, answer);
    if (territory == nullptr)
        return false;
    for (int place = 0; place < 3; ++place) {
        const std::string key = "house" + std::to_string(place + 1);
        int32_t side{};
        set_number(&side, answer, key + "_alleg");
        if (side == 1)
            territory->past_owner[place] = Owner::honor;
        else if (side == 2)
            territory->past_owner[place] = Owner::terror;
        HouseStanding& house = territory->past_house[place];
        // The game names all three after the first house.
        set_text(&house.name, answer, "house1_name");
        int32_t number{};
        set_number(&number, answer, key + "_crest");
        set_crest(&house, data->crests, number);
    }
    set_number(&territory->conquest_count, answer, "conq_cnt");
    return true;
}

/// Overview: the territories each side still needs.
bool apply_overview(CrusadesData* data, const ServiceAnswer& answer) {
    DarienMap& map = data->map;
    map.needed.clear();
    int32_t terr_id{};
    if (const std::string* honor = answer.text("req_honor"))
        for (const char* list = honor->c_str(); next_listed_id(&list, &terr_id);)
            if (const int index = find_territory(map, terr_id); index >= 0)
                map.needed.push_back({index, Owner::honor});
    if (const std::string* terror = answer.text("req_terror"))
        for (const char* list = terror->c_str(); next_listed_id(&list, &terr_id);) {
            const int index = find_territory(map, terr_id);
            if (index < 0)
                continue;
            bool both = false;
            for (NeededTerritory& needed : map.needed)
                if (needed.index == index) {
                    needed.side = Owner::contested;
                    both = true;
                }
            if (!both)
                map.needed.push_back({index, Owner::terror});
        }
    return true;
}

/// Activity: two bytes for each contested territory, in map order. The first
/// holds the strength and the side ahead, the second the size.
bool apply_activity(CrusadesData* data, const ServiceAnswer& answer) {
    const std::string* info = answer.text("info");
    if (info == nullptr)
        return true;
    std::size_t at = 0;
    for (Territory& territory : data->map.territories) {
        if (territory.owner != Owner::contested)
            continue;
        // A text that ends early leaves the remaining territories as they were.
        if (info->size() - at < 2)
            break;
        const uint8_t first = static_cast<uint8_t>((*info)[at]);
        const uint8_t second = static_cast<uint8_t>((*info)[at + 1]);
        territory.activity_count = first >> 4;
        territory.activity_side = (first & 0x0f) - 1;
        territory.activity_scale = static_cast<float>(second) * (1.0f / 255.0f);
        at += 2;
    }

    auto& fires = data->map.mini_fires;
    const auto& territories = data->map.territories;
    fires.clear();
    for (std::size_t i = 0; i < territories.size(); ++i)
        if (territories[i].owner == Owner::contested && territories[i].activity_count > 0)
            fires.push_back(static_cast<int32_t>(i));

    // Equal counts have no tie-breaker. In a long list the partition can move
    // equal counts across the last place shown on the small map.
    if (fires.size() > 1)
        oa::ui::label_table::labels_sort(
            fires.data(), fires.data() + fires.size(), [&](int32_t a, int32_t b) noexcept {
                return territories[static_cast<std::size_t>(a)].activity_count >
                       territories[static_cast<std::size_t>(b)].activity_count;
            }
        );
    constexpr std::size_t small_map_limit = 5;
    if (fires.size() > small_map_limit)
        fires.resize(small_map_limit);
    return true;
}

/// Crests: eight characters a territory, read at eight times the first
/// territory they are for.
bool apply_crests(CrusadesData* data, const ServiceAnswer& answer) {
    const std::string* text = answer.text("crests");
    int32_t start{};
    set_number(&start, answer, "start_id");
    if (text == nullptr)
        return true;
    std::size_t index = 0;
    for (Territory& territory : data->map.territories) {
        const std::size_t at = index * 8;
        ++index;
        if (index <= static_cast<std::size_t>(start))
            continue;
        // A text that ends early leaves the remaining territories as they were.
        if (at + 8 > text->size())
            break;
        int32_t digit[8]{};
        std::size_t from = at;
        for (int32_t& value : digit)
            value = static_cast<signed char>((*text)[from++]) - '0';
        territory.crest = Crest{
            digit[7],
            digit[0] * 16 + digit[1],
            digit[2],
            digit[3] * 16 + digit[4],
            digit[5],
            digit[6]
        };
    }
    return true;
}

/// Whether two texts are the same, small letters being capitals.
bool same_text(std::string_view first, std::string_view second) {
    const auto capital = [](char letter) {
        return letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - 'a' + 'A') : letter;
    };
    return std::equal(
        first.begin(), first.end(), second.begin(), second.end(), [&](char left, char right) {
            return capital(left) == capital(right);
        }
    );
}

/// An event: the war ends or begins, or a territory's top honors change hands.
bool apply_event(CrusadesData* data, const ServiceAnswer& answer) {
    DarienMap& map = data->map;
    const std::string* type = answer.text("type");
    if (type == nullptr)
        return true;
    if (same_text(*type, "EOW_TERROR")) {
        map.war_over = true;
        map.honor_won = false;
        map.event_line = "The War is Over - Terror is Victorious.";
    } else if (same_text(*type, "EOW_HONOR")) {
        map.war_over = true;
        map.honor_won = true;
        map.event_line = "The War is Over - Honor is Victorious.";
    } else if (same_text(*type, "BOW")) {
        map.war_begun = true;
    } else if (same_text(*type, "TC")) {
        const Territory* territory = answer_territory(&map, answer);
        if (territory == nullptr)
            return false;
        int32_t side{};
        set_number(&side, answer, "top_alleg");
        std::string holder;
        set_text(&holder, answer, "top_name");
        map.event_line = worded(
            "{territory} is now controlled by {side}. {holder} owns top honors in this land.",
            {{"{territory}", worded(territory->name)},
             {"{side}",
              worded(
                  side == 1   ? "Honor"
                  : side == 2 ? "Terror"
                              : "Unknown"
              )},
             {"{holder}", holder}}
        );
    }
    return true;
}

/// The entry confirmation: whether the player is in, and which war it is.
bool apply_entry(CrusadesData* data, const ServiceAnswer& answer) {
    int32_t result{};
    set_number(&result, answer, "result");
    if (result == 0 || result == 2)
        data->map.entered = true;
    if (result == 1)
        data->map.owners_known = false; // no old map for a player who is not let in
    else
        set_text(&data->map.darien_id, answer, "darien_id");
    return true;
}

/// The leave confirmation: the player is out when its result is 0.
bool apply_leave(CrusadesData* data, const ServiceAnswer& answer) {
    int32_t result{};
    set_number(&result, answer, "result");
    if (result == 0)
        data->map.entered = false;
    return true;
}

/// Gives each territory the owner its letter names: H for Honor, T for
/// Terror, C for contested. Any other letter leaves the owner alone.
///
/// @return true when an owner changed
bool apply_owner_letters(DarienMap* map, std::string_view letters) {
    bool changed = false;
    std::size_t index = 0;
    for (Territory& territory : map->territories) {
        if (index >= letters.size())
            break;
        Owner owner = territory.owner;
        if (letters[index] == 'H')
            owner = Owner::honor;
        else if (letters[index] == 'T')
            owner = Owner::terror;
        else if (letters[index] == 'C')
            owner = Owner::contested;
        changed = changed || territory.owner != owner;
        territory.owner = owner;
        ++index;
    }
    return changed;
}

/// The owner letters: new owners repaint the map.
bool apply_allegiance(CrusadesData* data, const ServiceAnswer& answer) {
    const std::string* letters = answer.text("allegiances");
    if (letters == nullptr)
        return true;
    data->map.owners_known = true;
    if (apply_owner_letters(&data->map, *letters))
        data->painted = paint_territory_map(data->map, data->pictures);
    return true;
}

} // namespace

int32_t crusades_rect_x_or_width(const FrameRect& rect, int32_t mode) noexcept {
    switch (mode) {
    case 0:
    case 2:
        return rect.left;
    case 1:
    case 3:
        return rect.right - rect.left;
    default:
        return 0;
    }
}

int32_t crusades_rect_y_or_height(const FrameRect& rect, int32_t mode) noexcept {
    switch (mode) {
    case 0:
    case 1:
        return rect.top;
    case 2:
    case 3:
        return rect.bottom - rect.top;
    default:
        return 0;
    }
}

DarienParse load_darien_definition(const std::string& path) {
    DarienParse result{};
    g_darien_reading = &result;
    g_darien_saw_world = false;
    const bool read = rover_enumerate_record_file(path.c_str(), on_darien_record);
    if (!read) {
        result.error = "cannot read the definition";
        result.map = DarienMap{};
        return result;
    }
    if (!g_darien_saw_world) {
        result.error = "definition has no world record";
        result.map = DarienMap{};
        return result;
    }
    std::sort(result.map.territories.begin(), result.map.territories.end(), territory_id_less);
    result.ok = true;
    return result;
}

bool next_listed_id(const char** list, int32_t* terr_id) {
    constexpr int hexadecimal = 16;
    char* end = nullptr;
    const unsigned long value = std::strtoul(*list, &end, hexadecimal);
    if (end == *list)
        return false;
    *terr_id = static_cast<int32_t>(static_cast<uint32_t>(value));
    while (**list != '\0' && **list != ' ')
        ++*list;
    if (**list == ' ')
        ++*list;
    return true;
}

int find_territory(const DarienMap& map, int32_t terr_id) noexcept {
    int index = 0;
    for (const Territory& territory : map.territories) {
        if (territory.terr_id == terr_id)
            return index;
        ++index;
    }
    return -1;
}

bool territory_id_less(const Territory& first, const Territory& second) noexcept {
    return static_cast<uint32_t>(first.terr_id) < static_cast<uint32_t>(second.terr_id);
}

int contested_territory(const DarienMap& map, int from) noexcept {
    const int count = static_cast<int>(map.territories.size());
    for (const int32_t above : {2, 1, -1})
        for (int step = 0; step < count; ++step) {
            const int index = (from + step) % count;
            const Territory& territory = map.territories[static_cast<std::size_t>(index)];
            if (territory.owner == Owner::contested && territory.activity_count > above)
                return index;
        }
    return -1;
}

int opening_territory(const DarienMap& map, int32_t last_terr_id) noexcept {
    if (const int last = find_territory(map, last_terr_id); last >= 0)
        return last;
    return std::max(contested_territory(map, 0), 0);
}

uint16_t picture_colour16(uint8_t red, uint8_t green, uint8_t blue) noexcept {
    // The high bit is always set; each channel keeps its top five bits.
    const uint32_t colour = 0x8000u | ((red & 0xf8u) << 7) | ((green & 0xf8u) << 2) | (blue >> 3);
    return static_cast<uint16_t>(colour);
}

std::vector<MapRun> joined_runs(
    const RunWalk& walk, int32_t x, int32_t y, const std::function<bool(std::size_t)>& inside
) {
    if (walk.width <= 0 || walk.height <= 0)
        return {};
    const std::size_t width = static_cast<std::size_t>(walk.width);
    std::vector<bool> taken(width * static_cast<std::size_t>(walk.height));
    std::vector<MapRun> runs;
    const auto take_run = [&](int32_t column, int32_t row) {
        if (column < 0 || row < 0 || column >= walk.width || row >= walk.height)
            return;
        const std::size_t first = static_cast<std::size_t>(row) * width;
        const auto belongs = [&](int32_t at) {
            const std::size_t place = first + static_cast<std::size_t>(at);
            return !taken[place] && inside(place);
        };
        if (!belongs(column))
            return;
        MapRun run{row, column, column};
        while (run.left > 0 && belongs(run.left - 1))
            --run.left;
        while (run.right < walk.width && belongs(run.right))
            ++run.right;
        for (int32_t at = run.left; at < run.right; ++at)
            taken[first + static_cast<std::size_t>(at)] = true;
        runs.push_back(run);
    };
    take_run(x, y);
    for (std::size_t next = 0; next < runs.size(); ++next) {
        const MapRun run = runs[next];
        for (int32_t at = run.right - 1; at >= run.left - (walk.slants ? 1 : 0); --at) {
            if (run.y + 1 < walk.down_to)
                take_run(at, run.y + 1);
            take_run(at, run.y - 1);
        }
    }
    return runs;
}

bool fill_territory(
    PaintedMap* painted, const IndexedPicture& side, int32_t x, int32_t y, uint16_t territory
) {
    const uint16_t interior = picture_colour16(255, 0, 255);
    const std::size_t width = static_cast<std::size_t>(painted->width);
    const std::vector<MapRun> runs = joined_runs(
        {painted->width, painted->height, painted->height, true}, x, y, [&](std::size_t place) {
            return painted->pixels[place] == interior;
        }
    );
    for (const MapRun& run : runs)
        for (int32_t at = run.left; at < run.right; ++at) {
            const uint8_t index =
                side.pixels[static_cast<std::size_t>(run.y) * width + static_cast<std::size_t>(at)];
            painted
                ->pixels[static_cast<std::size_t>(run.y) * width + static_cast<std::size_t>(at)] =
                picture_colour16(
                    side.palette[index][0], side.palette[index][1], side.palette[index][2]
                );
            const std::size_t half =
                static_cast<std::size_t>(run.y / 2) * width / 2 + static_cast<std::size_t>(at / 2);
            if (half < painted->territories.size())
                painted->territories[half] = territory;
        }
    return !runs.empty();
}

PaintedMap paint_territory_map(const DarienMap& map, const AllegiancePictures& pictures) {
    struct SidePicture {
        Owner owner;
        const IndexedPicture* picture;
    };

    const SidePicture sides[] = {
        {Owner::contested, &pictures.contested},
        {Owner::honor, &pictures.honor},
        {Owner::terror, &pictures.terror},
    };
    PaintedMap painted{};
    const IndexedPicture& borders = pictures.borders;
    if (borders.width <= 0 || borders.height <= 0)
        return painted;
    for (const SidePicture& side : sides)
        if (side.picture->width != borders.width || side.picture->height != borders.height)
            return painted;
    FrameRect frame{};
    frame.right = borders.width;
    frame.bottom = borders.height;
    painted.width = crusades_rect_x_or_width(frame, 1);
    painted.height = crusades_rect_y_or_height(frame, 2);
    const std::size_t width = static_cast<std::size_t>(painted.width);
    const std::size_t height = static_cast<std::size_t>(painted.height);
    painted.territories.assign((width + 1) * (height + 1) / 4, kNoTerritory);
    painted.pixels.reserve(width * height);
    for (const uint8_t index : borders.pixels)
        painted.pixels.push_back(picture_colour16(
            borders.palette[index][0], borders.palette[index][1], borders.palette[index][2]
        ));
    for (const SidePicture& side : sides) {
        uint16_t index = 0;
        for (const Territory& territory : map.territories) {
            const uint16_t place = index++;
            if (territory.owner != side.owner)
                continue;
            fill_territory(&painted, *side.picture, territory.fire_x, territory.fire_y, place);
            // The territory anchored at (364, 757) has four more interior
            // regions the game fills from their own starting points.
            if (territory.fire_x == 364 && territory.fire_y == 757) {
                constexpr int32_t more[4][2] = {{367, 869}, {369, 866}, {369, 864}, {371, 864}};
                for (const int32_t (&point)[2] : more)
                    fill_territory(&painted, *side.picture, point[0], point[1], place);
            }
        }
    }
    // Six single pixels the game sets after the fills.
    constexpr int32_t sparkles[6][2] = {
        {994, 139}, {1175, 284}, {680, 827}, {995, 449}, {1185, 428}, {206, 974}
    };
    for (const int32_t (&point)[2] : sparkles)
        if (point[0] < painted.width && point[1] < painted.height)
            painted.pixels
                [static_cast<std::size_t>(point[1]) * width + static_cast<std::size_t>(point[0])] =
                0xff20;
    return painted;
}

Crest crest_from_number(uint32_t number) noexcept {
    return Crest{
        static_cast<int32_t>(number >> 28),
        static_cast<int32_t>(number & 0xff),
        static_cast<int32_t>(number >> 8 & 0x0f),
        static_cast<int32_t>(number >> 12 & 0xff),
        static_cast<int32_t>(number >> 20 & 0x0f),
        static_cast<int32_t>(number >> 24 & 0x0f)
    };
}

void draw_crest_layer(
    ColourPicture* picture,
    const CrestSheet::Frame& frame,
    const uint8_t (&palette)[256][3],
    int32_t colour,
    int32_t lift
) {
    const int32_t left = kCrestWidth / 2 - 1 - frame.origin_x;
    const int32_t top = kCrestHeight / 2 - 1 - frame.origin_y - lift;
    std::size_t at = 0;
    for (int32_t y = top; y < top + frame.height; ++y)
        for (int32_t x = left; x < left + frame.width; ++x) {
            const int32_t index = frame.pixels[at++];
            if (x < 0 || y < 0 || x >= picture->width || y >= picture->height)
                continue;
            const int32_t entry = oa::kingdoms::present::palette::team_colour_index(
                static_cast<uint32_t>(index), static_cast<uint32_t>(colour), true
            );
            if (entry < 0)
                continue;
            const uint8_t (&rgb)[3] = palette[entry];
            picture->pixels
                [static_cast<std::size_t>(y) * static_cast<std::size_t>(picture->width) +
                 static_cast<std::size_t>(x)] = picture_colour16(rgb[0], rgb[1], rgb[2]);
        }
}

void gui_compose_temp_surface(
    ColourPicture* picture,
    const CrestSheet::Frame& frame,
    const uint8_t (&palette)[256][3],
    int32_t x,
    int32_t y,
    int32_t row,
    const MarkerClip& clip
) {
    constexpr int32_t origin_column = 15;
    constexpr uint8_t clear = 9;
    const int32_t left = origin_column - frame.origin_x;
    const int32_t top = row - frame.origin_y;
    std::size_t at = 0;
    for (int32_t v = top; v < top + frame.height; ++v)
        for (int32_t u = left; u < left + frame.width; ++u) {
            const uint8_t index = frame.pixels[at++];
            if (index == clear || u < clip.left || v < clip.top || u > clip.right ||
                v > clip.bottom)
                continue;
            const int64_t column = static_cast<int64_t>(x) + u;
            const int64_t line = static_cast<int64_t>(y) + v;
            if (column < 0 || line < 0 || column >= picture->width || line >= picture->height)
                continue;
            const uint8_t (&entry)[3] = palette[index];
            picture->pixels
                [static_cast<std::size_t>(line) * static_cast<std::size_t>(picture->width) +
                 static_cast<std::size_t>(column)] = picture_colour16(entry[0], entry[1], entry[2]);
        }
}

ColourPicture paint_crest(const CrestPictures& pictures, const Crest& crest) {
    constexpr uint16_t clear = 0x7c1f;
    ColourPicture painted{kCrestWidth, kCrestHeight, {}};
    painted.pixels.assign(static_cast<std::size_t>(kCrestWidth * kCrestHeight), clear);
    const auto frame_of = [](const CrestSheet& sheet, int32_t place) -> const CrestSheet::Frame* {
        if (place < 0 || static_cast<std::size_t>(place) >= sheet.frames.size())
            return nullptr;
        return &sheet.frames[static_cast<std::size_t>(place)];
    };
    if (crest.kind != 0) {
        // A standard's own colours are all drawn, two rows higher than a crest.
        const CrestSheet::Frame* standard = frame_of(pictures.standards, crest.kind - 1);
        if (standard == nullptr || crest.kind > 2)
            return painted;
        constexpr int32_t standard_row = 14;
        gui_compose_temp_surface(
            &painted,
            *standard,
            pictures.standards.palette,
            0,
            0,
            standard_row,
            {0, 0, kCrestWidth - 1, kCrestHeight - 1}
        );
        return painted;
    }

    struct Layer {
        const CrestSheet* sheet;
        int32_t place;
        int32_t colour;
    };

    const Layer layers[] = {
        {&pictures.shadows, crest.shape, 0},
        {&pictures.primary, crest.shape, crest.primary},
        {&pictures.secondary, crest.shape, crest.secondary},
        {&pictures.icons, crest.icon, crest.icon_colour},
    };
    for (const Layer& layer : layers)
        if (frame_of(*layer.sheet, layer.place) == nullptr)
            return painted;
    if (static_cast<std::size_t>(crest.shape) >= pictures.lift.size())
        return painted;
    const int32_t lift = pictures.lift[static_cast<std::size_t>(crest.shape)];
    for (const Layer& layer : layers)
        draw_crest_layer(
            &painted, *frame_of(*layer.sheet, layer.place), layer.sheet->palette, layer.colour, lift
        );
    return painted;
}

namespace {

/// Loads the map from an installation folder, or from the session's files when `files` is given.
bool load_data(
    const std::string& install_dir,
    const oa::AssetStore* files,
    CrusadesData* data,
    std::string* error
) {
    std::string local_error;
    const DarienParse parsed = load_darien_definition(metagame_path(install_dir, "Darien.def"));
    if (!parsed.ok) {
        if (error != nullptr)
            *error = "Darien definition: " + parsed.error;
        return false;
    }
    CrusadesData loaded{};
    loaded.map = parsed.map;

    struct PictureFile {
        std::string_view file;
        IndexedPicture AllegiancePictures::* slot;
    };

    const PictureFile painted_parts[4] = {
        {"Borders.png", &AllegiancePictures::borders},
        {"ContestedMap.png", &AllegiancePictures::contested},
        {"HonorMap.png", &AllegiancePictures::honor},
        {"TerrorMap.png", &AllegiancePictures::terror},
    };
    for (const PictureFile& picture : painted_parts) {
        if (!load_picture(
                metagame_path(install_dir, picture.file),
                &(loaded.pictures.*picture.slot),
                &local_error
            )) {
            if (error != nullptr)
                *error = local_error;
            return false;
        }
    }
    loaded.painted = paint_territory_map(loaded.map, loaded.pictures);
    if (loaded.painted.pixels.empty()) {
        if (error != nullptr)
            *error = "the allegiance pictures disagree in size";
        return false;
    }
    load_picture(
        metagame_path(install_dir, "aramonShield.png"), &loaded.honor_shield, &local_error
    );
    load_picture(
        metagame_path(install_dir, "tarosShield.png"), &loaded.terror_shield, &local_error
    );
    std::vector<uint8_t> owners;
    if (read_file(metagame_path(install_dir, "PreInit.jje"), &owners, &local_error))
        loaded.opening_owners.assign(owners.begin(), owners.end());
    loaded.crests = load_crest_pictures(
        install_dir, files, &loaded.map_frame, &loaded.scale_mask, loaded.markers
    );
    *data = std::move(loaded);
    return true;
}

} // namespace

bool load_crusades_data(const std::string& install_dir, CrusadesData* data, std::string* error) {
    return load_data(install_dir, nullptr, data, error);
}

bool load_crusades_data(const oa::AssetStore& files, CrusadesData* data, std::string* error) {
    return load_data({}, &files, data, error);
}

bool apply_answer(CrusadesData* data, const ServiceAnswer& answer) {
    struct Command {
        std::string_view name;
        bool (*apply)(CrusadesData* data, const ServiceAnswer& answer);
    };

    static constexpr Command commands[] = {
        {"metagame_enter_conf", apply_entry},
        {"metagame_leave_conf", apply_leave},
        {"metagame_overview", apply_overview},
        {"terr_allegiance", apply_allegiance},
        {"terr_activity", apply_activity},
        {"terr_crests", apply_crests},
        {"meta_event", apply_event},
        {"terr_status", apply_status},
        {"terr_recon", apply_recon},
        {"metagame_mapinfo", apply_mapinfo},
        {"terr_hist", apply_history},
    };
    for (const Command& command : commands)
        if (command.name == answer.command)
            return command.apply(data, answer);
    return false;
}

} // namespace oa::boneyards::kingdoms_crusades
