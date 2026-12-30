// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Features account of a saved battle.
#include "oa/kingdoms/sim/features/archive.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/sim/features.hpp"

#include <cstring>
#include <type_traits>

namespace oa::kingdoms::sim::features {
namespace {
using oa::data::save_bank::Bank;
constexpr char account[] = "Features";
constexpr char types[] = "Feature Type Names";

struct Section {
    const char* name{};
    const char* count{};
};

constexpr Section normal{"Normal Features", "Number of Normal Features"};
constexpr Section models{"3D Features", "Number of 3D Features"};
constexpr Section pictures{"Animating Features", "Number of Animating Features"};
constexpr uint16_t marked = 0x800;
constexpr uint8_t timer_mask = 0xf0;
constexpr uint8_t reclaimed = 2;
constexpr uint8_t initial_metal = 10;

/// The continuation bytes hold damage on static pictures and a slot on animations.
uint16_t counter(const map::MapPlot& plot) {
    return static_cast<uint16_t>(plot.back_z | (plot.back_x << 8));
}

/// Resolves the slot after placement has changed the plot.
FeatureAnimation& animation(const FeatureObjects& objects, const map::MapPlot& plot) {
    const auto index = counter(plot);
    if (index >= objects.animations.size())
        not_implemented("saved feature animation");
    return objects.animations[index];
}

/// Adds one entry at the end of its list.
template <class T>
void append(Bank& bank, Section section, const T& record) {
    bank_open_blob_name(&bank, section.name);
    bank_blob_seek(&bank, bank_blob_size(&bank));
    bank_blob_write(&bank, &record, sizeof record);
}

/// Rebuilds the saved index table. Older battles lack the name list.
std::span<const uint16_t> resolve(Bank& bank, FeatureRestore& restore) {
    auto& table = restore.table;
    const bool named = bank_open_blob_name(&bank, types);
    const auto count = named ? static_cast<size_t>(bank_blob_size(&bank)) / sizeof(SavedFeatureName)
                             : static_cast<size_t>(table.game.feature_def_count);
    if (count > restore.indices.size() || count > OA_KINGDOMS_NO_FEATURE)
        not_implemented("saved feature index list full");
    if (named) {
        if (count > restore.names.size())
            not_implemented("saved feature name list full");
        bank_blob_read(
            &bank, restore.names.data(), static_cast<uint32_t>(count * sizeof(SavedFeatureName))
        );
    }
    for (size_t i = 0; i < count; ++i) {
        restore.indices[i] = static_cast<uint16_t>(i);
        if (!named)
            continue;
        char name[sizeof(SavedFeatureName) + 1]{};
        std::memcpy(name, restore.names[i].text, sizeof(SavedFeatureName));
        if (i < static_cast<size_t>(table.game.feature_def_count)) {
            char current[sizeof(SavedFeatureName) + 1]{};
            std::memcpy(current, table.definitions[i].name, sizeof(SavedFeatureName));
            if (oa::formats::tdf::compare_nocase(name, current) == 0)
                continue;
        }
        restore.indices[i] = sim_ensure_feature_def(table, name);
    }
    return restore.indices.first(count);
}

/// Reads complete entries only. A picture's low nibble selects the action
/// and its high nibble restores the remaining burn time.
template <class Record>
void restore_list(
    Bank& bank, Section section, FeatureEvents& events, std::span<const uint16_t> indices
) {
    auto& objects = events.objects;
    const int32_t count = bank_get_int(&bank, section.count, 0);
    bank_open_blob_name(&bank, section.name);
    for (int32_t i = 0; i < count; ++i) {
        Record row{};
        bank_blob_seek(&bank, static_cast<int32_t>(static_cast<uint32_t>(i) * sizeof(Record)));
        if (bank_blob_read(&bank, &row, sizeof row) < sizeof row)
            continue;
        SavedFeature header{};
        if constexpr (std::is_same_v<Record, SavedFeature>)
            header = row;
        else
            header = row.feature;
        const auto* cell = map::map_plot_cell(objects.game, objects.plots, header.x, header.z);
        if (!cell || header.definition >= indices.size())
            not_implemented("saved feature cell or definition");
        auto* plot = &objects.plots[static_cast<size_t>(cell - objects.plots.data())];
        const auto definition = indices[header.definition];
        if constexpr (std::is_same_v<Record, SavedModel>) {
            const auto position = row.position;
            const auto angles = row.angles;
            net_place_map_object(objects, plot, definition, &position, &angles, initial_metal);
        } else {
            net_place_map_object(objects, plot, definition, nullptr, nullptr, initial_metal);
        }
        if constexpr (std::is_same_v<Record, SavedFeature>) {
            plot->back_z = static_cast<uint8_t>(header.damage);
            plot->back_x = static_cast<uint8_t>(header.damage >> 8);
        } else {
            if constexpr (std::is_same_v<Record, SavedPicture>) {
                switch (row.action & 0xf) {
                case 0:
                    net_send_map_tile_action(events, header.x, header.z, 0);
                    break;
                case 1:
                    net_apply_map_tile_action(events, header.x, header.z, 0);
                    break;
                case 2:
                    net_apply_map_tile_action(events, header.x, header.z, 1);
                    break;
                }
            }
            auto& slot = animation(objects, *plot);
            slot.damage = header.damage;
            if constexpr (std::is_same_v<Record, SavedPicture>) {
                auto cursor = picture_cursor(slot, offsetof(FeatureAnimation, model));
                cursor.frame = row.frame;
                set_picture_cursor(slot, offsetof(FeatureAnimation, model), cursor);
                slot.burn_timer = row.action & timer_mask;
            }
        }
    }
}

/// Counts the complete entries of one list.
/// @return the entries, or -1 when one names a definition past `limit` or a
///     cell outside the map
template <class Record>
int64_t
fitting_rows(Bank& bank, Section section, size_t limit, uint32_t columns, uint32_t rows_down) {
    const int32_t count = bank_get_int(&bank, section.count, 0);
    bank_open_blob_name(&bank, section.name);
    bank_blob_seek(&bank, 0);
    int64_t rows = 0;
    Record row{};
    for (; rows < count && bank_blob_read(&bank, &row, sizeof row) == sizeof row; ++rows) {
        const SavedFeature* header{};
        if constexpr (std::is_same_v<Record, SavedFeature>)
            header = &row;
        else
            header = &row.feature;
        if (header->definition >= limit || header->x >= columns || header->z >= rows_down)
            return -1;
    }
    return rows;
}
} // namespace

bool saved_features_fit(Bank& bank, uint32_t columns, uint32_t rows) {
    if (!bank_open_account(&bank, account))
        return true;
    size_t names = OA_KINGDOMS_NO_FEATURE;
    if (bank_open_blob_name(&bank, types))
        names = static_cast<size_t>(bank_blob_size(&bank)) / sizeof(SavedFeatureName);
    if (names > OA_KINGDOMS_NO_FEATURE)
        return false;
    const auto still = fitting_rows<SavedFeature>(bank, normal, names, columns, rows);
    const auto moving = fitting_rows<SavedPicture>(bank, pictures, names, columns, rows);
    const auto solid = fitting_rows<SavedModel>(bank, models, names, columns, rows);
    return still >= 0 && moving >= 0 && solid >= 0 &&
           moving + solid <= OA_KINGDOMS_FEATURE_ANIM_COUNT;
}

void net_list_feature_types(
    Bank& bank, const FeatureObjects& objects, std::span<SavedFeatureName> names
) {
    bank_open_account(&bank, account);
    const auto count = static_cast<size_t>(objects.game.feature_def_count);
    if (count > names.size() || count > objects.definitions.size())
        not_implemented("saved feature name list full");
    for (size_t i = 0; i < count; ++i) {
        const auto& src = objects.definitions[i].name;
        auto& dst = names[i];
        dst = {};
        for (size_t j = 0; j < sizeof dst.text && src[j]; ++j)
            dst.text[j] = src[j];
    }
    bank_open_blob_name(&bank, types);
    bank_blob_write(&bank, names.data(), static_cast<uint32_t>(count * sizeof(SavedFeatureName)));
    int32_t still{}, moving{}, solid{};
    const auto width = static_cast<size_t>(objects.game.map_tiles_x);
    const auto cells = width * static_cast<size_t>(objects.game.map_tiles_y);
    if (cells > objects.plots.size())
        not_implemented("saved feature terrain");
    for (size_t i = 0; i < cells; ++i) {
        const auto& plot = objects.plots[i];
        if (plot.feature >= map::feature_index_limit)
            continue;
        const auto& def = objects.definitions[plot.feature];
        SavedFeature header{
            static_cast<uint16_t>(i % width),
            static_cast<uint16_t>(i / width),
            plot.feature,
            counter(plot)
        };
        if (!(def.flags & OA_KINGDOMS_FEATURE_PICTURE)) {
            const auto& slot = animation(objects, plot);
            header.damage = slot.damage;
            append(
                bank,
                models,
                SavedModel{
                    header,
                    {slot.pos_x, slot.pos_y, slot.pos_z},
                    {slot.angle_xy, slot.angle_xz, slot.angle_yz}
                }
            );
            ++solid;
        } else if (!(plot.marks & marked)) {
            append(bank, normal, header);
            ++still;
        } else {
            const auto& slot = animation(objects, plot);
            const auto cursor = picture_cursor(slot, offsetof(FeatureAnimation, model));
            uint8_t action = slot.burn_timer & timer_mask;
            if (cursor.sequence != def.seq_name_burn) {
                if (cursor.sequence == def.seq_name_die)
                    action |= 1;
                else if (slot.allow & reclaimed)
                    action |= 2;
                else
                    continue;
            }
            header.damage = slot.damage;
            append(
                bank, pictures, SavedPicture{header, static_cast<uint8_t>(cursor.frame), action}
            );
            ++moving;
        }
    }
    bank_set_int(&bank, normal.count, still);
    bank_set_int(&bank, models.count, solid);
    bank_set_int(&bank, pictures.count, moving);
}

void net_describe_feature_counts(Bank& bank, FeatureEvents& events, FeatureRestore& restore) {
    bank_open_account(&bank, account);
    if (!restore.open)
        not_implemented("open feature files");
    restore.open(restore.table.context);
    const auto indices = resolve(bank, restore);
    sim_link_feature_wrecks(restore.table, restore.progress, restore.pending, restore.wreck);
    events.objects.definitions = restore.table.definitions;
    if (!restore.close)
        not_implemented("close feature files");
    restore.close(restore.table.context);
    restore_list<SavedFeature>(bank, normal, events, indices);
    restore_list<SavedPicture>(bank, pictures, events, indices);
    restore_list<SavedModel>(bank, models, events, indices);
}
} // namespace oa::kingdoms::sim::features
