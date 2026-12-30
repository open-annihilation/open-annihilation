// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/scene/render_profile.hpp"

#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/model_binding/replacements.hpp"
#include "oa/present/model_pipeline.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::present::scene {
namespace {

namespace sets = formats::palette_sets;
using oa::present::PictureUse;

/// The index that stands for each player's colour in the palette of the units'
/// textures, which every side shares: the middle shade, by lightness, of all
/// that the installed game's team textures show in that colour. White takes the
/// next darker one, for much of it is at the light end already.
constexpr std::array<int, team_colour_count> team_dots{41, 189, 7, 117, 45, 92, 181, 15, 228, 235};

/// Tells this game's team pictures from the others: ten frames in a sequence
/// whose name holds logo, in any archive.
bool team_sequence(void*, std::string_view, std::string_view sequence, std::size_t frames) {
    return frames == 10 && oa::present::model_pipeline::fold_texture_name(sequence).find("logo") !=
                               std::string::npos;
}

/// Names a use as the palettes of the game's own drawing do.
palette::Asset asset_of(PictureUse use) noexcept {
    switch (use) {
    case PictureUse::terrain:
        return palette::Asset::map;
    case PictureUse::unit:
        return palette::Asset::unit;
    case PictureUse::feature:
        return palette::Asset::feature;
    case PictureUse::effect:
        return palette::Asset::effect;
    case PictureUse::logo:
        return palette::Asset::logo;
    case PictureUse::cursor:
        return palette::Asset::cursor;
    case PictureUse::panel:
        return palette::Asset::gui;
    case PictureUse::font:
        return palette::Asset::font;
    case PictureUse::display:
        break;
    }
    return palette::Asset::display;
}

/// Gives a table the game has as a span, and an empty one for the others.
std::span<const uint8_t> table(const uint8_t* bytes, std::size_t size) noexcept {
    return bytes ? std::span(bytes, size) : std::span<const uint8_t>{};
}

} // namespace

oa::present::ModelPolicy model_policy(const ModelLight& light) noexcept {
    oa::present::ModelPolicy policy{};
    policy.light = {light.direction.x, light.direction.y, light.direction.z};
    policy.light_scale = static_cast<float>(light.diffuse);
    policy.shading = oa::present::ModelShading::face_ambient;
    policy.ambient = light.ambient;
    constexpr uint8_t hole = 9;
    policy.image_key = hole;
    policy.texture_inset = 0;
    policy.sampled_at_corner = true;
    policy.textured_triangles = true;
    policy.faced_by_first_corners = true;
    policy.unlit_texture_tie = oa::present::TextureTie::first;
    return policy;
}

namespace {

/// Reads team textures. `drop_mixed` leaves out a texture an index besides the
/// two keys shows in three or more frames of.
std::vector<oa::present::colour_vision::RawSequence> read_team_sequences(
    const oa::present::model_pipeline::TextureIndex& textures,
    const oa::present::ModelPolicy& policy,
    bool drop_mixed
) {
    namespace vision = oa::present::colour_vision;
    static_assert(vision::kPlayerCount == team_colour_count);
    constexpr std::size_t indices = 256;
    // An index in this many frames of a texture is not a team's colour.
    constexpr uint8_t shared_frames = 3;
    std::vector<vision::RawSequence> taken;
    for (const auto& texture : textures.sequences) {
        if (!texture.team || texture.sequence == nullptr ||
            texture.sequence->frames.size() != team_colour_count)
            continue;
        const auto& frames = texture.sequence->frames;
        std::array<uint8_t, indices> shown_in{};
        bool readable = true;
        for (const auto& frame : frames) {
            if (!frame.layers.empty() ||
                frame.pixels.size() != std::size_t{frame.width} * frame.height) {
                readable = false;
                break;
            }
            std::bitset<indices> shows;
            for (const uint8_t index : frame.pixels)
                shows.set(index);
            for (std::size_t index = 0; index < indices; ++index)
                shown_in[index] += shows[index];
        }
        if (!readable)
            continue;
        bool mixed = false;
        for (std::size_t index = 0; index < indices && !mixed; ++index)
            mixed = index != static_cast<std::size_t>(policy.texture_key) &&
                    index != static_cast<std::size_t>(policy.image_key) &&
                    shown_in[index] >= shared_frames;
        if (drop_mixed && mixed)
            continue;
        vision::RawSequence& raw = taken.emplace_back();
        for (std::size_t team = 0; team < team_colour_count; ++team)
            raw.frames[team] = {
                frames[team].pixels.data(), frames[team].pixels.size(), policy.texture_key
            };
    }
    return taken;
}

} // namespace

std::vector<oa::present::colour_vision::RawSequence> team_colour_sequences(
    const oa::present::model_pipeline::TextureIndex& textures,
    const oa::present::ModelPolicy& policy
) {
    return read_team_sequences(textures, policy, true);
}

std::array<std::vector<uint8_t>, team_colour_count> team_ramps(
    const oa::present::model_pipeline::TextureIndex& textures,
    std::span<const uint8_t> palette,
    const oa::present::ModelPolicy& policy
) {
    namespace vision = oa::present::colour_vision;
    // The indices a pack's model wears are the mode's maps of the file shades,
    // ordered by the file palette. Off leaves the file shades.
    const auto sequences = team_colour_sequences(textures, policy);
    const auto shades = vision::team_shades(sequences);
    const auto maps = vision::team_maps(vision::active_mode(), palette, sequences, team_dots);
    std::array<std::vector<uint8_t>, team_colour_count> ramps;
    for (std::size_t team = 0; team < team_colour_count; ++team) {
        std::vector<uint8_t> shown;
        shown.reserve(shades[team].size());
        for (const uint8_t shade : shades[team])
            shown.push_back(maps[team][shade]);
        ramps[team] = oa::present::model_binding::ordered_team_ramp(shown, palette, policy);
    }
    return ramps;
}

KingdomsRenderProfile::KingdomsRenderProfile() noexcept {
    rules.context = this;
    rules.colours = [](void* context, PictureUse use, uint8_t colour_set) {
        return static_cast<KingdomsRenderProfile*>(context)->colours(use, colour_set);
    };
    rules.team_sequence = team_sequence;
    rules.team_ramp = [](void* context, uint8_t colour_set, uint8_t team) {
        return static_cast<KingdomsRenderProfile*>(context)->team_ramp(colour_set, team);
    };
    rules.model = model_policy({});
    rules.fog.explored = oa::present::ExploredLook::darkened;
    // Ground out of sight all round is mixed half and half with black. Beside
    // other ground its corners' own weight counts, a little less.
    constexpr uint8_t half = 0x80;
    constexpr uint8_t explored_corner = 0x78;
    rules.fog.darkness = half;
    rules.fog.corner_darkness = explored_corner;
    constexpr uint8_t channel_steps = 32;
    rules.blend_steps = channel_steps;
    rules.turned_blends_half = true;
    rules.models_open_behind = true;
    rules.widen_sample = widen_sample;
}

oa::present::ColourTables KingdomsRenderProfile::colours(PictureUse use, uint8_t colour_set) {
    auto chosen = sources;
    chosen.side = colour_set < units.size() ? units[colour_set] : nullptr;
    const auto set = palette::tables_for(asset_of(use), chosen);
    oa::present::ColourTables tables{};
    if (!set.colours)
        return tables;
    const auto [entry, fresh] = shown_.try_emplace(set.colours);
    auto& held = entry->second;
    if (fresh) {
        palette::Ramp ramp;
        palette::pack_ramp({set.colours, palette_bytes}, ramp);
        for (std::size_t i = 0; i < ramp.samples.size(); ++i) {
            const auto colour = output::display_rgb565(ramp.samples[i]);
            held.file[i * 4] = static_cast<uint8_t>(colour >> 16);
            held.file[i * 4 + 1] = static_cast<uint8_t>(colour >> 8);
            held.file[i * 4 + 2] = static_cast<uint8_t>(colour);
        }
    }
    tables.palette = held.file;
    tables.shade = table(set.shade, sets::shade_bytes);
    tables.light = table(set.light, sets::light_bytes);
    tables.gray = table(set.gray, sets::gray_bytes);
    tables.blue = table(set.blue, sets::blue_bytes);
    return tables;
}

std::span<const uint8_t> KingdomsRenderProfile::team_ramp(uint8_t colour_set, uint8_t team) {
    if (textures == nullptr || team >= team_colour_count)
        return {};
    const uint64_t stamp = oa::present::colour_vision::mode_stamp();
    if (stamp != ramp_stamp_) {
        ramps_.clear();
        ramp_stamp_ = stamp;
    }
    auto found = ramps_.find(colour_set);
    if (found == ramps_.end()) {
        // Order the indices the mode shows by the file palette's brightness.
        (void)colours(PictureUse::unit, colour_set);
        std::span<const uint8_t> file;
        const palette::Set* const loaded = colour_set < units.size() ? units[colour_set] : nullptr;
        if (loaded != nullptr && loaded->colours != nullptr) {
            const auto held = shown_.find(loaded->colours);
            if (held != shown_.end())
                file = held->second.file;
        }
        found = ramps_.emplace(colour_set, team_ramps(*textures, file, rules.model)).first;
    }
    return found->second[team];
}

void paint_team_frames(
    std::span<oa::formats::gaf::Archive> archives,
    std::span<const uint8_t> palette,
    const oa::present::ModelPolicy& policy,
    bool paint
) {
    namespace vision = oa::present::colour_vision;
    constexpr std::string_view role = "unit-textures";

    struct HeldFrame {
        std::span<uint8_t> indices{};
        uint8_t key{};
        bool ready{false};
    };

    std::vector<std::array<HeldFrame, team_colour_count>> held;
    for (std::size_t archive_index = 0; archive_index < archives.size(); ++archive_index) {
        auto& archive = archives[archive_index];
        for (std::size_t sequence_index = 0; sequence_index < archive.sequences.size();
             ++sequence_index) {
            auto& sequence = archive.sequences[sequence_index];
            if (!team_sequence(nullptr, {}, sequence.name, sequence.frames.size()))
                continue;
            const auto& first = sequence.frames.front();
            const std::size_t count = std::size_t{first.width} * first.height;
            bool readable = count > 0;
            for (const auto& frame : sequence.frames) {
                if (!frame.layers.empty() || frame.width != first.width ||
                    frame.height != first.height || frame.pixels.size() != count)
                    readable = false;
            }
            if (!readable)
                continue;
            const std::string key = std::to_string(archive_index) + "/" +
                                    std::to_string(sequence_index) + "/" + sequence.name;
            std::array<HeldFrame, team_colour_count> frames{};
            bool every = true;
            for (std::size_t player = 0; player < team_colour_count; ++player) {
                auto& frame = sequence.frames[player];
                const auto prepared = vision::prepare_original(
                    role,
                    key,
                    static_cast<int>(player),
                    std::span<uint8_t>(frame.pixels.data(), count),
                    paint
                );
                if (prepared != vision::FramePaint::ready) {
                    every = false;
                    continue;
                }
                frames[player] = {
                    std::span<uint8_t>(frame.pixels.data(), count), frame.transparency_index, true
                };
            }
            if (paint && every)
                held.push_back(frames);
        }
    }
    if (!paint)
        return;

    std::vector<vision::RawSequence> reading;
    reading.reserve(held.size());
    for (const auto& frames : held) {
        vision::RawSequence raw;
        for (std::size_t player = 0; player < team_colour_count; ++player)
            raw.frames[player] = {
                frames[player].indices.data(), frames[player].indices.size(), policy.texture_key
            };
        reading.push_back(raw);
    }
    const vision::TeamMaps maps =
        vision::team_maps(vision::active_mode(), palette, reading, team_dots);
    const auto stays = [&](const HeldFrame& frame, uint8_t index) {
        return index == frame.key || index == policy.texture_key || index == policy.image_key;
    };
    for (const auto& frames : held) {
        const std::size_t count = frames[0].indices.size();
        for (std::size_t pixel = 0; pixel < count; ++pixel) {
            const uint8_t sample = frames[0].indices[pixel];
            bool agree = true;
            for (std::size_t player = 1; player < team_colour_count; ++player)
                agree = agree && frames[player].indices[pixel] == sample;
            if (agree)
                continue;
            for (std::size_t player = 0; player < team_colour_count; ++player) {
                uint8_t& index = frames[player].indices[pixel];
                if (!stays(frames[player], index))
                    index = maps[player][index];
            }
        }
    }
}

} // namespace oa::kingdoms::present::scene
