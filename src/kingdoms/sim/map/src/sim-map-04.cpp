// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sight disks, free cells, typed field text, and the lists a map load builds.

#include "oa/kingdoms/sim/map/areas.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::map {
namespace {

constexpr int32_t cell_divisor_shift = 5;
constexpr int32_t cell_divisor_bias = 31;
constexpr float extent_scale = 32.0f;
constexpr int32_t near_dist2 = 2;
constexpr int32_t height_slack = 5;
constexpr int32_t sea_level_bias = 1;
constexpr int32_t sea_level_shift = 16;
constexpr int32_t half_cell = 0x80000;
constexpr int32_t all_players_length = 11;
constexpr int32_t all_players_short = 12;
constexpr int32_t area_margin = 10000;
constexpr int32_t area_origin = static_cast<int32_t>(0xffffd8f0u);
constexpr int32_t skipped_name_table = 0x110;
constexpr int32_t skipped_wide_table = 0x238;
constexpr uint8_t seat_note_code = 0x73;
constexpr int32_t name_scan_limit = 4096;
constexpr int32_t blob_part_count = 5;
constexpr int32_t blob_part_bytes = 0x40;
constexpr int32_t blob_head_bytes = 4;
constexpr int32_t tag_shift = 24;
constexpr int32_t effect_mark_at = 0x48;
constexpr int32_t render_byte_offset = 4;
constexpr char all_players[] = "All Players";
constexpr char anywhere_name[] = "Anywhere";
constexpr char field_join[] = " %d ";

[[noreturn]] void stop(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[nodiscard]] int32_t div32_toward_zero(int32_t value) noexcept {
    return (value + ((value >> 31) & cell_divisor_bias)) >> cell_divisor_shift;
}

[[nodiscard]] int32_t text_length(const char* text, const char* what) noexcept {
    int32_t length = 0;
    while (text[length] != '\0') {
        ++length;
        if (length > name_scan_limit) {
            stop(what);
        }
    }
    return length;
}

/// Folds A–Z and compares at most `count` bytes. Zero means equal.
[[nodiscard]] int32_t compare_folded(const char* left, const char* right, int32_t count) noexcept {
    if (count == 0) {
        return 0;
    }
    auto left_byte = static_cast<unsigned char>(*left);
    auto right_byte = static_cast<unsigned char>(*right);
    while (count != 0) {
        left_byte = static_cast<unsigned char>(*left);
        right_byte = static_cast<unsigned char>(*right);
        if (left_byte == 0 || right_byte == 0) {
            break;
        }
        ++left;
        ++right;
        if (left_byte > 0x40 && left_byte < 0x5b) {
            left_byte = static_cast<unsigned char>(left_byte + 0x20);
        }
        if (right_byte > 0x40 && right_byte < 0x5b) {
            right_byte = static_cast<unsigned char>(right_byte + 0x20);
        }
        if (left_byte != right_byte) {
            break;
        }
        --count;
    }
    if (left_byte < right_byte) {
        return -1;
    }
    if (left_byte > right_byte) {
        return 1;
    }
    return 0;
}

[[nodiscard]] bool is_ascii_space(unsigned char byte) noexcept {
    return byte == ' ' || (byte >= 0x09 && byte <= 0x0d);
}

[[nodiscard]] int32_t parse_decimal(const char* text) noexcept {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text);
    while (is_ascii_space(*bytes)) {
        ++bytes;
    }
    const unsigned char sign = *bytes;
    if (sign == '-' || sign == '+') {
        ++bytes;
    }
    int32_t value = 0;
    while (*bytes >= '0' && *bytes <= '9') {
        value = static_cast<int32_t>(
            static_cast<uint32_t>(value) * 10u + static_cast<uint32_t>(*bytes - '0')
        );
        ++bytes;
    }
    if (sign == '-') {
        value = static_cast<int32_t>(0u - static_cast<uint32_t>(value));
    }
    return value;
}

void clear_triple(BufferTriple& triple) noexcept {
    triple.begin = 0;
    triple.end = 0;
    triple.cap = 0;
}

const char* input_at(const TypedInput& in, int32_t offset) noexcept {
    return reinterpret_cast<const char*>(reinterpret_cast<const uint8_t*>(&in) + offset);
}

void write_text_at(TypedField& out, int32_t offset, const char* text) noexcept {
    auto* bytes = reinterpret_cast<char*>(&out);
    while (*text != '\0') {
        if (offset >= static_cast<int32_t>(typed_field_bytes)) {
            stop("typed field text");
        }
        bytes[offset] = *text;
        ++offset;
        ++text;
    }
    if (offset >= static_cast<int32_t>(typed_field_bytes)) {
        stop("typed field text");
    }
    bytes[offset] = '\0';
}

void append_text_at(TypedField& out, const char* text) noexcept {
    auto* bytes = reinterpret_cast<char*>(&out);
    int32_t offset = static_cast<int32_t>(offsetof(TypedField, text));
    while (offset < static_cast<int32_t>(typed_field_bytes) && bytes[offset] != '\0') {
        ++offset;
    }
    write_text_at(out, offset, text);
}

void store_player_number(TypedField& out, const TypedInput& in) noexcept {
    const char* name = input_at(in, 4);
    const int32_t length = text_length(name, "player name");
    const int32_t compared = length < all_players_short ? all_players_length : length;
    if (compare_folded(name, all_players, compared) == 0) {
        out.first = -1;
    } else {
        out.first = parse_decimal(input_at(in, 0xb)) - 1;
    }
}

uint16_t unit_type_word(const AreaHooks& hooks, const char* name) noexcept {
    if (hooks.find_unit_type == nullptr) {
        stop("unit type");
    }
    return static_cast<uint16_t>(hooks.find_unit_type(hooks.context, name));
}

void read_exact(const AreaHooks& hooks, void* file, void* dest, int32_t size) noexcept {
    if (hooks.read_file == nullptr) {
        stop("read file");
    }
    hooks.read_file(hooks.context, file, dest, size);
}

[[nodiscard]] int32_t read_count(const AreaHooks& hooks, void* file) noexcept {
    int32_t count = 0;
    read_exact(hooks, file, &count, 4);
    return count;
}

void skip_table(const AreaHooks& hooks, void* file, int32_t count, uint32_t stride) noexcept {
    if (hooks.tell_file == nullptr || hooks.seek_file == nullptr) {
        stop("file position");
    }
    const auto tell = hooks.tell_file(hooks.context, file);
    const auto next =
        static_cast<int32_t>(static_cast<uint32_t>(tell) + static_cast<uint32_t>(count) * stride);
    hooks.seek_file(hooks.context, file, next);
}

void read_blob_run(const AreaHooks& hooks, void* file, uint8_t* triple) noexcept {
    const int32_t count = read_count(hooks, file);
    uint8_t blob[area_blob_bytes];
    for (int32_t index = 0; index < count; ++index) {
        read_exact(hooks, file, blob, blob_head_bytes);
        for (int32_t part = 0; part < blob_part_count; ++part) {
            read_exact(
                hooks, file, blob + blob_head_bytes + part * blob_part_bytes, blob_part_bytes
            );
        }
    }
    // The list pointer is kept only until this item is released. A positive
    // count leaves a nonzero token so the kept copy still shows the run.
    triple[0] = count > 0 ? 1 : 0;
    triple[4] = static_cast<uint8_t>(count);
}

void init_member_buffers(MemberBuffers& buffers) noexcept {
    const auto tag = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(&buffers) >> tag_shift);
    buffers.tag_areas = tag;
    buffers.tag_records = tag;
    buffers.tag_mid = tag;
    buffers.tag_high = tag;
    clear_triple(buffers.areas);
    clear_triple(buffers.mid);
    clear_triple(buffers.high);
    buffers.records = nullptr;
    buffers.record_count = 0;
    buffers.area_count = 0;
    for (MemberSlot& slot : buffers.slots) {
        slot.tag = tag;
        slot.tag_b = tag;
        clear_triple(slot.first);
        clear_triple(slot.second);
    }
}

void release_picture_slots(const LoadedMapHooks& hooks, PictureBody& body) noexcept {
    if (body.slot_count > 0) {
        if (body.slots == nullptr || hooks.release_def == nullptr) {
            stop("picture def");
        }
        for (int16_t index = 0; index < body.slot_count; ++index) {
            hooks.release_def(hooks.context, body.slots[index]);
        }
    }
    if (body.extra != nullptr) {
        if (hooks.release_render == nullptr) {
            stop("picture render");
        }
        auto* extra = static_cast<uint8_t*>(body.extra);
        hooks.release_render(hooks.context, extra + render_byte_offset);
        body.extra = nullptr;
    }
}

void release_picture_rows(
    const LoadedMapHooks& hooks, PictureRow* rows, int32_t count, bool drop_body
) noexcept {
    if (rows == nullptr) {
        if (count > 0) {
            stop("picture body");
        }
        return;
    }
    for (int32_t index = 0; index < count; ++index) {
        PictureBody* body = rows[index].body;
        if (body == nullptr) {
            stop("picture body");
        }
        release_picture_slots(hooks, *body);
        if (drop_body) {
            if (body->slots == nullptr) {
                stop("picture slot");
            }
            body->slots[0] = nullptr;
            rows[index].body = nullptr;
        }
    }
}

void place_cell(
    int32_t& pos_x,
    int32_t& pos_y,
    int32_t& pos_z,
    const KingdomsUnitDef& def,
    int32_t cell_x,
    int32_t cell_z,
    const CellHeightHooks& hooks
) noexcept {
    const auto footprint_x = static_cast<int16_t>(def.footprint_x);
    const auto footprint_z = static_cast<int16_t>(def.footprint_z);
    const auto x_cells =
        static_cast<int32_t>(footprint_x) + static_cast<int32_t>(static_cast<int16_t>(cell_x)) * 2;
    const auto z_cells =
        static_cast<int32_t>(footprint_z) + static_cast<int32_t>(static_cast<int16_t>(cell_z)) * 2;
    pos_x = static_cast<int32_t>(static_cast<uint32_t>(x_cells) * static_cast<uint32_t>(half_cell));
    pos_y = 0;
    pos_z = static_cast<int32_t>(static_cast<uint32_t>(z_cells) * static_cast<uint32_t>(half_cell));
    map_snap_immobile_to_cell(def, pos_x, pos_y, pos_z, hooks);
}

} // namespace

std::span<const std::string_view> area_not_implemented() noexcept {
    return {};
}

int32_t is_space(const char* text) noexcept {
    return *text == ' ' ? 1 : 0;
}

int32_t find_record_by_name(const NameRecord* records, int32_t count, const char* name) noexcept {
    if (records == nullptr || count <= 0) {
        return -1;
    }
    for (int32_t index = 0; index < count; ++index) {
        const char* record_name = records[index].name;
        const int32_t record_length = text_length(record_name, "record name");
        const int32_t name_length = text_length(name, "record name");
        const int32_t compared = name_length < record_length ? record_length : name_length;
        if (compare_folded(record_name, name, compared) == 0) {
            return index;
        }
    }
    return -1;
}

void stamp_sight_disk(
    LosDisk& disk,
    const KingdomsPlayer& player,
    uint8_t* los_bytes,
    const KingdomsGame& game,
    uint16_t* sight_words,
    const HeightGrid& heights,
    uint8_t apply,
    uint8_t mark,
    const SightHooks& hooks
) noexcept {
    if ((disk.live == 0) == (apply == 0)) {
        return;
    }
    const int8_t delta = apply != 0 ? static_cast<int8_t>(1) : static_cast<int8_t>(-1);
    if (player.index == game.periodic_seat) {
        if (hooks.effect_object == nullptr) {
            stop("effect object");
        }
        uint8_t* effect = hooks.effect_object(hooks.context);
        effect[effect_mark_at] = 1;
    }
    const auto seat_bit = static_cast<uint16_t>(1u << (player.index & 31));
    const int32_t half_x = game.map_tiles_x / 2;
    const int32_t half_z = game.map_tiles_y / 2;
    const int32_t cell_x = disk.cell_x;
    const int32_t cell_z = disk.cell_z;
    const int32_t radius = div32_toward_zero(static_cast<int32_t>(disk.sight_distance) * 2);
    const int32_t radius2 = radius * radius;
    const float quotient = static_cast<float>(
        static_cast<double>(disk.sight_distance) /
        (static_cast<double>(disk.extent) * static_cast<double>(extent_scale))
    );
    int32_t x1 = cell_x + radius;
    int32_t x0 = cell_x - radius;
    int32_t z0 = cell_z - radius;
    int32_t z1 = cell_z + radius;
    if (x1 >= 0 && z1 >= 0 && x0 < half_x && z0 < half_z) {
        if (x0 < 0) {
            x0 = 0;
        }
        if (z0 < 0) {
            z0 = 0;
        }
        if (x1 >= half_x) {
            x1 = half_x - 1;
        }
        if (z1 >= half_z) {
            z1 = half_z - 1;
        }
        for (int32_t z = z0; z <= z1; ++z) {
            for (int32_t x = x0; x <= x1; ++x) {
                const int32_t dx = x - cell_x;
                const int32_t dz = z - cell_z;
                const int32_t dist2 = dx * dx + dz * dz;
                bool cover = false;
                if (dist2 <= near_dist2) {
                    cover = true;
                } else if (dist2 <= radius2) {
                    const uint8_t* pair =
                        heights.bytes + (static_cast<int64_t>(heights.columns) * z + x) * 2;
                    const int32_t drop_high = disk.height - static_cast<int32_t>(pair[1]);
                    const int32_t drop_low = disk.height - static_cast<int32_t>(pair[0]);
                    const int32_t drop = drop_high > drop_low ? drop_high : drop_low;
                    if (drop >= 0) {
                        const double scaled =
                            static_cast<double>(drop) * static_cast<double>(quotient);
                        const double square = scaled * scaled;
                        if (!(square < static_cast<double>(dist2))) {
                            cover = true;
                        }
                    }
                }
                if (cover) {
                    const auto cell = static_cast<int64_t>(player.los_pitch) * z + x;
                    los_bytes[cell] = static_cast<uint8_t>(los_bytes[cell] + delta);
                    if (mark != 0) {
                        sight_words[static_cast<int64_t>(half_x) * z + x] = static_cast<uint16_t>(
                            sight_words[static_cast<int64_t>(half_x) * z + x] | seat_bit
                        );
                    }
                }
            }
        }
    }
    disk.live = apply;
}

void refresh_sight_disk(
    LosDisk& disk,
    const KingdomsPlayer& player,
    uint8_t* los_bytes,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    uint16_t* sight_words,
    const HeightGrid& heights,
    const SightHooks& hooks
) noexcept {
    const auto ix = static_cast<int16_t>(static_cast<uint32_t>(disk.pos_x) >> 16);
    const auto iy = static_cast<int16_t>(static_cast<uint32_t>(disk.pos_y) >> 16);
    const auto iz = static_cast<int16_t>(static_cast<uint32_t>(disk.pos_z) >> 16);
    const int32_t cell_x = div32_toward_zero(ix);
    const int32_t cell_z = div32_toward_zero(iz);
    const int32_t height = static_cast<int32_t>(disk.extent) + static_cast<int32_t>(iy);
    int32_t difference = disk.height - height;
    if (difference < 0) {
        difference = -difference;
    }
    if (disk.cell_x != cell_x || disk.cell_z != cell_z || difference > height_slack) {
        if (disk.live != 0 || settings.los_on != 0) {
            stamp_sight_disk(disk, player, los_bytes, game, sight_words, heights, 0, 0, hooks);
        }
        disk.cell_x = static_cast<int16_t>(cell_x);
        disk.cell_z = static_cast<int16_t>(cell_z);
        disk.height = height;
        if (static_cast<uint32_t>(cell_x) < static_cast<uint32_t>(heights.columns) &&
            static_cast<uint32_t>(cell_z) < static_cast<uint32_t>(heights.rows)) {
            stamp_sight_disk(
                disk, player, los_bytes, game, sight_words, heights, 1, settings.mapping_on, hooks
            );
        }
    }
}

void clamp_height_above_sea(
    KingdomsUnit& unit,
    LosDisk& disk,
    const KingdomsPlayer& player,
    uint8_t* los_bytes,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    uint16_t* sight_words,
    const HeightGrid& heights,
    const SightHooks& hooks
) noexcept {
    disk.pos_x = unit.pos_x;
    disk.pos_y = unit.pos_y;
    disk.pos_z = unit.pos_z;
    unit.sight.pos_copy[0] = unit.pos_x;
    unit.sight.pos_copy[1] = unit.pos_y;
    unit.sight.pos_copy[2] = unit.pos_z;
    const int32_t floor_y = (static_cast<int32_t>(game.sea_level) + sea_level_bias)
                            << sea_level_shift;
    if (disk.pos_y < floor_y) {
        disk.pos_y = floor_y;
        unit.sight.pos_copy[1] = floor_y;
    }
    refresh_sight_disk(disk, player, los_bytes, game, settings, sight_words, heights, hooks);
}

void open_first_listed_map(const MapListHooks& hooks) noexcept {
    const char* first[map_name_limit]{};
    const char* second[map_name_limit]{};
    int32_t first_count = 0;
    int32_t second_count = 0;
    if (hooks.list_map_files == nullptr) {
        stop("list map files");
    }
    hooks.list_map_files(hooks.context, first, &first_count, second, &second_count);
    if (first_count > map_name_limit || second_count > map_name_limit) {
        stop("map names");
    }
    if (second_count <= 0) {
        stop("listed map");
    }
    if (hooks.open_listed_map == nullptr || hooks.release_shared_text == nullptr) {
        stop("open listed map");
    }
    hooks.open_listed_map(hooks.context, second[0]);
    for (int32_t index = 0; index < second_count; ++index) {
        hooks.release_shared_text(hooks.context, &second[index]);
    }
    for (int32_t index = 0; index < first_count; ++index) {
        hooks.release_shared_text(hooks.context, &first[index]);
    }
}

void release_member_buffers(MemberBuffers& buffers) noexcept {
    for (int32_t index = member_slot_count - 1; index >= 0; --index) {
        clear_triple(buffers.slots[index].second);
        clear_triple(buffers.slots[index].first);
    }
    clear_triple(buffers.high);
    clear_triple(buffers.mid);
    if (buffers.record_count > 0 && buffers.records == nullptr) {
        stop("member records");
    }
    for (int32_t index = 0; index < buffers.record_count; ++index) {
        buffers.records[index].high = {};
        buffers.records[index].low = {};
    }
    buffers.records = nullptr;
    buffers.record_count = 0;
    clear_triple(buffers.areas);
    buffers.area_count = 0;
}

void decode_typed_fields(
    const NameRecord* records,
    int32_t count,
    TypedField& out,
    const TypedInput& in,
    const AreaHooks& hooks
) noexcept {
    out = {};
    out.type = in.type;
    switch (in.type) {
    case 0:
    case 1:
        out.first = parse_decimal(input_at(in, 4));
        out.second = parse_decimal(input_at(in, 0x44));
        break;
    case 2:
        out.mark = static_cast<uint8_t>(*input_at(in, 4));
        out.first = parse_decimal(input_at(in, 0x44));
        break;
    case 3:
    case 4:
        out.first = parse_decimal(input_at(in, 4));
        out.mark = static_cast<uint8_t>(*input_at(in, 0x44));
        break;
    case 7:
    case 8:
    case 9:
        out.type_word = unit_type_word(hooks, input_at(in, 4));
        out.name_index = find_record_by_name(records, count, input_at(in, 0x44));
        break;
    case 10:
    case 11:
        out.type_word = unit_type_word(hooks, input_at(in, 4));
        out.first = parse_decimal(input_at(in, 0x44));
        out.name_index = find_record_by_name(records, count, input_at(in, 0x84));
        break;
    case 0xd:
        store_player_number(out, in);
        write_text_at(out, static_cast<int32_t>(offsetof(TypedField, text)), input_at(in, 0x44));
        break;
    case 0xf:
        out.type_word = unit_type_word(hooks, input_at(in, 4));
        out.name_index = find_record_by_name(records, count, input_at(in, 0x44));
        out.name_index_b = find_record_by_name(records, count, input_at(in, 0x84));
        break;
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
        out.first = parse_decimal(input_at(in, 4));
        break;
    case 0x19:
        store_player_number(out, in);
        out.mark = static_cast<uint8_t>(*input_at(in, 0x84));
        write_text_at(out, static_cast<int32_t>(offsetof(TypedField, text)), input_at(in, 0x44));
        append_text_at(out, field_join);
        append_text_at(out, input_at(in, 0xc4));
        break;
    default:
        break;
    }
}

void find_free_cell(
    int32_t& pos_x,
    int32_t& pos_y,
    int32_t& pos_z,
    const AreaRecord* window,
    const KingdomsUnitDef* def,
    const KingdomsGame& game,
    const MapPlot* plots,
    const KingdomsUnit* units,
    int32_t unit_count,
    const CellHeightHooks& hooks
) noexcept {
    if (window == nullptr || def == nullptr) {
        pos_x = 0;
        pos_y = 0;
        pos_z = 0;
        return;
    }
    int32_t x0 = window->x0;
    int32_t z0 = window->z0;
    int32_t x1 = window->x1;
    int32_t z1 = window->z1;
    if (z0 < 0) {
        z0 = 0;
    }
    if (x0 < 0) {
        x0 = 0;
    }
    if (game.map_tiles_y <= z1) {
        z1 = game.map_tiles_y - 1;
    }
    if (game.map_tiles_x <= x1) {
        x1 = game.map_tiles_x - 1;
    }
    for (int32_t z = z0;; ++z) {
        if (z > z1) {
            const auto x_mid = static_cast<int16_t>(
                static_cast<int16_t>((x1 - x0) / 2) + static_cast<int16_t>(x0)
            );
            const auto z_mid = static_cast<int16_t>(
                static_cast<int16_t>((z1 - z0) / 2) + static_cast<int16_t>(z0)
            );
            place_cell(pos_x, pos_y, pos_z, *def, x_mid, z_mid, hooks);
            return;
        }
        for (int32_t x = x0; x <= x1; ++x) {
            const auto cell_x = static_cast<int16_t>(x);
            const auto cell_z = static_cast<int16_t>(z);
            const bool outside = cell_x < 0 || game.map_tiles_x <= cell_x || cell_z < 0 ||
                                 game.map_tiles_y <= cell_z;
            bool free = outside;
            if (!free) {
                const auto id =
                    plots[static_cast<int64_t>(cell_z) * game.map_tiles_x + cell_x].ground_unit;
                if (id == 0 || units == nullptr || id >= unit_count ||
                    (units[id].flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
                    free = true;
                }
            }
            if (free) {
                place_cell(pos_x, pos_y, pos_z, *def, cell_x, cell_z, hooks);
                return;
            }
        }
    }
}

void load_areas(
    const char* path,
    int32_t group_seat,
    int32_t seat_index,
    uint8_t player_mark,
    const KingdomsGame& game,
    MemberBuffers& scratch,
    SeatRecord* seats,
    int32_t& seat_count,
    const AreaHooks& hooks
) noexcept {
    if (hooks.open_file == nullptr) {
        stop("open file");
    }
    void* file = hooks.open_file(hooks.context, path);
    if (file == nullptr) {
        return;
    }
    float version = 0.f;
    read_exact(hooks, file, &version, 4);
    if (static_cast<double>(version) != 1.0) {
        if (hooks.close_file == nullptr) {
            stop("close file");
        }
        hooks.close_file(hooks.context, file);
        return;
    }
    skip_table(hooks, file, read_count(hooks, file), skipped_name_table);
    skip_table(hooks, file, read_count(hooks, file), skipped_wide_table);
    init_member_buffers(scratch);
    const int32_t groups = read_count(hooks, file);
    const auto pair_tag = static_cast<uint8_t>(static_cast<uint32_t>(group_seat + 1) >> tag_shift);
    uint8_t kept[area_pair_limit][area_pair_bytes]{};
    int32_t kept_count = 0;
    for (int32_t group = 0; group < groups; ++group) {
        const int32_t items = read_count(hooks, file);
        for (int32_t item = 0; item < items; ++item) {
            uint8_t pair[area_pair_bytes]{};
            pair[0] = pair_tag;
            pair[0x10] = pair_tag;
            read_blob_run(hooks, file, pair + 4);
            read_blob_run(hooks, file, pair + 0x14);
            if (group == 0 || group == group_seat + 1) {
                if (kept_count >= area_pair_limit) {
                    stop("area pairs");
                }
                std::memcpy(kept[kept_count], pair, area_pair_bytes);
                ++kept_count;
            }
        }
    }
    if (scratch.area_count >= area_record_limit) {
        stop("area records");
    }
    AreaRecord& anywhere = scratch.area_items[scratch.area_count];
    anywhere = {};
    std::memcpy(anywhere.name, anywhere_name, sizeof(anywhere_name));
    anywhere.x0 = area_origin;
    anywhere.z0 = area_origin;
    anywhere.x1 = game.map_tiles_x + area_margin;
    anywhere.z1 = game.map_tiles_y + area_margin;
    ++scratch.area_count;
    const int32_t area_count = read_count(hooks, file);
    for (int32_t index = 0; index < area_count; ++index) {
        if (scratch.area_count >= area_record_limit) {
            stop("area records");
        }
        read_exact(
            hooks,
            file,
            &scratch.area_items[scratch.area_count],
            static_cast<int32_t>(area_record_bytes)
        );
        ++scratch.area_count;
    }
    if (hooks.close_file == nullptr) {
        stop("close file");
    }
    hooks.close_file(hooks.context, file);
    if (seat_count >= seat_record_limit) {
        stop("seat records");
    }
    SeatRecord& seat = seats[seat_count];
    seat = {};
    seat.seat = seat_index;
    ++seat_count;
    for (int32_t index = 0; index < kept_count; ++index) {
        if (hooks.pack_rule == nullptr) {
            stop("pack rule");
        }
        uint8_t packed[area_pair_bytes]{};
        hooks.pack_rule(hooks.context, packed, kept[index]);
        if (seat.nested_count >= area_pair_limit) {
            stop("seat rules");
        }
        std::memcpy(seat.nested[seat.nested_count], packed, area_pair_bytes);
        ++seat.nested_count;
    }
    if (seat.note_count >= seat_note_limit) {
        stop("seat notes");
    }
    seat.notes[seat.note_count].code = seat_note_code;
    seat.notes[seat.note_count].value = player_mark;
    ++seat.note_count;
    release_member_buffers(scratch);
}

void release_loaded_maps(
    KingdomsGame& game, LoadedPictures& pictures, const LoadedMapHooks& hooks
) noexcept {
    if (hooks.lock_surfaces == nullptr || hooks.open_surface == nullptr) {
        stop("surface lock");
    }
    void* lock = hooks.lock_surfaces(hooks.context);
    void* surface = hooks.open_surface(hooks.context, lock);
    if (pictures.effect_count > 0) {
        if (pictures.effects == nullptr) {
            stop("destroy effect");
        }
        for (int32_t index = 0; index < pictures.effect_count; ++index) {
            if (pictures.effects[index] != nullptr) {
                if (hooks.destroy_effect == nullptr) {
                    stop("destroy effect");
                }
                hooks.destroy_effect(hooks.context, pictures.effects[index]);
                pictures.effects[index] = nullptr;
            }
        }
    }
    pictures.effects = nullptr;
    pictures.effect_count = 0;
    pictures.colorlogos_tail = nullptr;
    if (hooks.release_slot == nullptr) {
        stop("release slot");
    }
    void* early_fields[] = {
        &pictures.surface_slot[0],
        &pictures.surface_slot[1],
        &pictures.surface_slot[2],
        &pictures.surface_slot[3],
        &game.weapon_up,
        &game.weapon_down,
        &game.weapon_selected,
        &game.weapon_disabled,
    };
    for (void* field : early_fields) {
        hooks.release_slot(hooks.context, surface, field, 0);
    }
    release_picture_rows(hooks, pictures.rows_full, pictures.rows_full_count, true);
    release_picture_rows(hooks, pictures.rows_partial, pictures.rows_partial_count, false);
    void* pictures_fields[] = {
        &game.gameart_pcx,
        &game.fx_pcx,
        &game.cursors_pcx,
        &game.colorlogos_pcx,
    };
    for (void* field : pictures_fields) {
        hooks.release_slot(hooks.context, surface, field, 1);
    }
    if (pictures.rows_partial != nullptr) {
        for (int32_t index = 0; index < pictures.rows_partial_count; ++index) {
            pictures.rows_partial[index].body = nullptr;
        }
    }
    if (pictures.rows_free != nullptr) {
        for (int32_t index = 0; index < pictures.rows_free_count; ++index) {
            pictures.rows_free[index].body = nullptr;
        }
    }
    pictures.rows_full = nullptr;
    pictures.rows_full_count = 0;
    pictures.rows_partial = nullptr;
    pictures.rows_partial_count = 0;
    pictures.rows_free = nullptr;
    pictures.rows_free_count = 0;
    if (hooks.unlock_surfaces == nullptr) {
        stop("surface unlock");
    }
    void* lock_again = hooks.lock_surfaces(hooks.context);
    hooks.unlock_surfaces(hooks.context, lock_again);
}

} // namespace oa::kingdoms::sim::map
