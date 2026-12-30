// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A card for a test that draws a frame's battle stage: SDL's software
// renderer over a surface of the test's own, whose pixels it reads back.
#pragma once

#include "oa/present/card.hpp"
#include "oa/present/card/executor.hpp"
#include "oa/present/card_scene/battle_stage.hpp"
#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>

namespace oa::test {

/// Red, green and blue.
using CardColour = std::array<uint8_t, 3>;

/// The surface, its renderer, and the stage on it.
struct SceneCard {
    int32_t width;
    int32_t height;
    SDL_Surface* surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
    oa::present::card::Executor executor;
    oa::app::card_scene::BattleStage stage{executor};

    /// @param across the surface's width
    /// @param down the surface's height
    SceneCard(int32_t across, int32_t down) : width(across), height(down) {
        OA_CHECK(surface != nullptr && renderer != nullptr);
        OA_CHECK(executor.open(renderer, 0));
    }

    /// Gives the pages back before the renderer goes.
    ~SceneCard() {
        stage.destroy_pages();
        executor.close();
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(surface);
    }

    SceneCard(const SceneCard&) = delete;
    SceneCard& operator=(const SceneCard&) = delete;

    /// Makes a frame's view the whole surface, on a map of the same size.
    ///
    /// @param[in,out] frame the frame
    void fit(oa::present::scene::Frame& frame) const {
        frame.view.width = width;
        frame.view.height = height;
        frame.view.clip = {0, 0, width, height};
        frame.shown_map_width = width;
        frame.shown_map_height = height;
    }

    /// Returns what the stage reads to draw a frame over the whole surface,
    /// one pixel for each of the map.
    ///
    /// @param frame the frame
    /// @param rules its game's rules
    [[nodiscard]] oa::app::card_scene::StageInputs inputs(
        const oa::present::scene::Frame& frame, const oa::present::GameRenderProfile& rules
    ) const {
        oa::app::card_scene::StageInputs inputs;
        inputs.sprites.list = &frame;
        inputs.sprites.profile = &rules;
        inputs.sprites.view.width = width;
        inputs.sprites.view.height = height;
        inputs.sprites.view.zoom = 1.0F;
        inputs.models.draws = &frame;
        inputs.models.policy = rules.model;
        return inputs;
    }

    /// Draws a frame over a ground of one colour.
    ///
    /// @param inputs what the stage reads
    /// @param ground the ground
    void draw(oa::app::card_scene::StageInputs inputs, const CardColour& ground) {
        OA_CHECK(SDL_SetRenderDrawColor(renderer, ground[0], ground[1], ground[2], 255));
        OA_CHECK(SDL_RenderClear(renderer));
        stage.begin_frame({}, false);
        oa::present::card::CardFrame built;
        stage.emit(inputs, built);
        OA_CHECK(oa::present::card::check_frame(built).empty());
        OA_CHECK(executor.execute(built, nullptr));
        OA_CHECK(SDL_FlushRenderer(renderer));
    }

    /// Returns a pixel of the surface.
    ///
    /// @param x its column
    /// @param y its row
    [[nodiscard]] CardColour at(int32_t x, int32_t y) const {
        const auto* row = static_cast<const uint8_t*>(surface->pixels) + y * surface->pitch;
        return {row[x * 4], row[x * 4 + 1], row[x * 4 + 2]};
    }
};

} // namespace oa::test
