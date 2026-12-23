// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which installed unit shader draws a unit, and what the unit hands it.

#include "oa/present/shader_packs/unit_shading.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <utility>

namespace oa::present::shader_packs {
namespace {

/// The set Full 3D draws with.
std::atomic<UnitShading*>& bound() noexcept {
    static std::atomic<UnitShading*> shading{nullptr};
    return shading;
}

/// The largest byte of a colour channel.
constexpr float channel_most = 255.0F;

} // namespace

UnitBlock unit_block(const UnitInputs& inputs) noexcept {
    UnitBlock block{};
    block[0] = std::bit_cast<uint32_t>(inputs.team_colour[0]);
    block[1] = std::bit_cast<uint32_t>(inputs.team_colour[1]);
    block[2] = std::bit_cast<uint32_t>(inputs.team_colour[2]);
    block[3] = std::bit_cast<uint32_t>(1.0F);
    block[4] = std::bit_cast<uint32_t>(inputs.health);
    block[5] = std::bit_cast<uint32_t>(inputs.build);
    block[6] = std::bit_cast<uint32_t>(inputs.damage);
    block[7] = std::bit_cast<uint32_t>(inputs.time);
    block[8] = inputs.cloaked ? 1U : 0U;
    block[9] = inputs.veterancy;
    block[10] = inputs.side;
    block[11] = inputs.unit_name;
    block[12] = inputs.tags;
    return block;
}

bool draws_unit(Draws draws, const UnitInputs& inputs) noexcept {
    switch (draws) {
    case Draws::all:
        return true;
    case Draws::cloaked:
        return inputs.cloaked;
    case Draws::damaged:
        return inputs.damage > 0.0F;
    case Draws::unfinished:
        return inputs.build < 1.0F;
    }
    return false;
}

void UnitShading::set_shaders(std::vector<InstalledShader> shaders) {
    std::stable_sort(
        shaders.begin(),
        shaders.end(),
        [](const InstalledShader& left, const InstalledShader& right) {
            if (left.priority != right.priority)
                return left.priority > right.priority;
            return left.order > right.order;
        }
    );
    shaders_ = std::move(shaders);
    states_ = std::make_unique<std::atomic<uint8_t>[]>(shaders_.size());
    for (std::size_t index = 0; index < shaders_.size(); ++index)
        states_[index].store(static_cast<uint8_t>(ShaderState::untried));
    tag_words_.clear();
}

std::span<const InstalledShader> UnitShading::shaders() const noexcept {
    return shaders_;
}

ShaderState UnitShading::state(std::size_t shader) const noexcept {
    if (shader >= shaders_.size())
        return ShaderState::failed;
    return static_cast<ShaderState>(states_[shader].load(std::memory_order_acquire));
}

void UnitShading::set_state(std::size_t shader, ShaderState state) noexcept {
    if (shader < shaders_.size())
        states_[shader].store(static_cast<uint8_t>(state), std::memory_order_release);
}

void UnitShading::set_types(
    std::vector<TypeFacts> facts,
    std::vector<uint32_t> tag_words,
    VeterancyLevel veterancy,
    const void* veterancy_context
) {
    facts_ = std::move(facts);
    tag_words_ = std::move(tag_words);
    veterancy_ = veterancy;
    veterancy_context_ = veterancy_context;
}

void UnitShading::read_types(
    const TypeSource& source, VeterancyLevel veterancy, const void* veterancy_context
) {
    std::vector<TypeFacts> facts(source.count);
    std::vector<uint32_t> tag_words(std::size_t{source.count} * shaders_.size(), 0);
    for (uint32_t type = 0; type < source.count; ++type) {
        facts[type] = source.facts(source.context, type);
        for (std::size_t shader = 0; shader < shaders_.size(); ++shader) {
            const auto& tags = shaders_[shader].shader.tags;
            uint32_t word = 0;
            for (std::size_t tag = 0; tag < tags.size(); ++tag)
                if (source.tagged(source.context, type, tags[tag].c_str()))
                    word |= uint32_t{1} << tag;
            tag_words[std::size_t{type} * shaders_.size() + shader] = word;
        }
    }
    set_types(std::move(facts), std::move(tag_words), veterancy, veterancy_context);
}

UnitInputs UnitShading::inputs(
    const UnitState& unit, std::size_t shader, std::array<uint8_t, 3> team_colour, uint32_t tick
) const noexcept {
    UnitInputs inputs;
    const uint16_t type = unit.type_index;
    const TypeFacts facts = type < facts_.size() ? facts_[type] : TypeFacts{};
    const int32_t health = unit.health;
    inputs.health =
        facts.max_health == 0
            ? 1.0F
            : std::clamp(
                  static_cast<float>(health) / static_cast<float>(facts.max_health), 0.0F, 1.0F
              );
    inputs.build = 1.0F - std::clamp(unit.build_remaining, 0.0F, 1.0F);
    inputs.damage =
        std::min(1.0F, static_cast<float>(unit.damage_countdown) / damage_countdown_ticks);
    inputs.time = static_cast<float>(tick) / ticks_per_second;
    inputs.cloaked = unit.cloaked;
    inputs.veterancy = unit.veterancy.value_or(
        veterancy_ != nullptr ? veterancy_(veterancy_context_, type, unit.kills) : 0
    );
    for (std::size_t channel = 0; channel < team_colour.size(); ++channel)
        inputs.team_colour[channel] = static_cast<float>(team_colour[channel]) / channel_most;
    inputs.side = facts.side;
    inputs.unit_name = facts.unit_name;
    const std::size_t word = static_cast<std::size_t>(type) * shaders_.size() + shader;
    inputs.tags = word < tag_words_.size() ? tag_words_[word] : 0;
    return inputs;
}

std::optional<Choice> UnitShading::choose(
    const UnitState& unit, std::array<uint8_t, 3> team_colour, uint32_t tick
) const noexcept {
    for (std::size_t shader = 0; shader < shaders_.size(); ++shader) {
        if (state(shader) != ShaderState::ready)
            continue;
        const UnitInputs inputs = this->inputs(unit, shader, team_colour, tick);
        if (draws_unit(shaders_[shader].shader.manifest.draws, inputs))
            return Choice{static_cast<uint32_t>(shader), unit_block(inputs)};
    }
    return std::nullopt;
}

bool UnitShading::draws(const UnitState& unit) const noexcept {
    return choose(unit, {}, 0).has_value();
}

void bind_unit_shading(UnitShading* shading) noexcept {
    bound().store(shading, std::memory_order_release);
}

UnitShading* bound_unit_shading() noexcept {
    return bound().load(std::memory_order_acquire);
}

bool drawn_by_pack_shader(const UnitState& unit) noexcept {
    const UnitShading* shading = bound_unit_shading();
    return shading != nullptr && shading->draws(unit);
}

} // namespace oa::present::shader_packs
