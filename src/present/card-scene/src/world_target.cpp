// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The world target a card draws its battlefield through for anti-aliasing,
// made on the executor of whichever game draws (full_supersampling.hpp).
#include "oa/present/card/executor.hpp"
#include "oa/present/card_scene/full_supersampling.hpp"

#include <cstdint>
#include <string>

namespace oa::app::full_supersampling {

namespace {

constexpr uint64_t bytes_per_mebibyte = 1024 * 1024;

/// Returns the samples a pixel a factor draws, as the log names them.
std::string samples(uint32_t factor) {
    return std::to_string(factor) + "x" + std::to_string(factor);
}

/// Returns a size as the log names it.
std::string sized(uint32_t width, uint32_t height) {
    return std::to_string(width) + "x" + std::to_string(height);
}

} // namespace

void destroy_world_target(card::Executor& executor, WorldTarget& world) noexcept {
    executor.destroy_target(world.world_target);
    world.world_target = {};
    world.world_target_width = 0;
    world.world_target_height = 0;
    world.world_target_factor = 0;
    world.world_target_bytes = 0;
}

void ensure_world_target(
    card::Executor& executor,
    WorldTarget& world,
    uint32_t asked,
    uint32_t fitted,
    uint32_t size_width,
    uint32_t size_height,
    const WorldTargetGuard& guard
) {
    const auto say = [&](const std::string& line) {
        if (guard.say != nullptr)
            guard.say(guard.context, line);
    };
    const auto kept_at = [&](uint32_t factor) {
        return world.world_target != card::TargetHandle{} &&
               world.world_target_width == size_width && world.world_target_height == size_height &&
               world.world_target_factor == factor;
    };
    // A factor the renderer or the memory guard refused at this size, and
    // every factor above it, is not asked for again.
    const auto refused_at = [&](uint32_t factor) {
        return world.refused_world_factor != 0 && world.refused_world_width == size_width &&
               world.refused_world_height == size_height && factor >= world.refused_world_factor;
    };
    const auto refuse = [&](uint32_t factor) {
        world.refused_world_width = size_width;
        world.refused_world_height = size_height;
        world.refused_world_factor = factor;
    };
    const std::string size = sized(size_width, size_height);
    // The anti-aliasing asked for, or the largest halving of it the
    // renderer and the memory guard allow: a refusal costs a halving, never
    // the tier.
    while (fitted > 1 && !kept_at(fitted)) {
        if (refused_at(fitted)) {
            fitted /= 2;
            continue;
        }
        const std::string made =
            "full tier: the world target of " + size + " at factor " + std::to_string(fitted);
        if (guard.fits != nullptr && !guard.fits(guard.context, size_width, size_height, fitted)) {
            say(made + " would leave too little memory");
            refuse(fitted);
            fitted /= 2;
            continue;
        }
        destroy_world_target(executor, world);
        const uint64_t bytes_before = executor.counts().texture_bytes;
        world.world_target = executor.create_target(size_width, size_height, fitted, true);
        if (world.world_target == card::TargetHandle{}) {
            say(made + " could not be made (" + executor.error() + ")");
            refuse(fitted);
            fitted /= 2;
            continue;
        }
        world.world_target_width = size_width;
        world.world_target_height = size_height;
        world.world_target_factor = fitted;
        world.world_target_bytes = executor.counts().texture_bytes - bytes_before;
        say("full tier: anti-aliasing " + samples(fitted) + " (" + std::to_string(fitted * fitted) +
            " samples a pixel): the world target of " + size + " at factor " +
            std::to_string(fitted) + " and its half hold " +
            std::to_string(world.world_target_bytes / bytes_per_mebibyte) + " MiB");
    }
    if (fitted == 1 && world.world_target != card::TargetHandle{})
        destroy_world_target(executor, world);
    if (fitted < asked && (fitted != world.supersample || asked != world.supersample_asked))
        say("full tier: anti-aliasing " + (fitted > 1 ? samples(fitted) : std::string("off")) +
            ": the Enhanced anti-aliasing row asks for " + samples(asked) +
            ", but the renderer's texture limit and the memory allow no larger world target at " +
            size);
    world.supersample = fitted;
    world.supersample_asked = asked;
}

} // namespace oa::app::full_supersampling
