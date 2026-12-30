// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle card in a build without the platform layer, which has no
// graphics card to give the battle to: opening it says so, and Software
// draws the battle.

#include "oa/app/battle_card.hpp"

namespace oa::app {

namespace {

constexpr const char* no_card = "This build draws on no graphics card.";

} // namespace

struct BattleCard::Parts {
    CardCounts counts{};
};

BattleCard::BattleCard() : parts_(std::make_unique<Parts>()) {
}

BattleCard::~BattleCard() = default;

CardResult BattleCard::open(SDL_Renderer*, uint32_t, bool, CardMemory) {
    return {CardStop::function_test, no_card};
}

CardResult BattleCard::open_offscreen() {
    return {CardStop::function_test, no_card};
}

bool BattleCard::is_open() const noexcept {
    return false;
}

CardResult BattleCard::draw(const CardView&) {
    return {CardStop::function_test, no_card};
}

SDL_Texture* BattleCard::picture() const noexcept {
    return nullptr;
}

const CardCounts& BattleCard::counts() const noexcept {
    return parts_->counts;
}

std::string BattleCard::read_back(std::span<uint32_t>) {
    return no_card;
}

void BattleCard::drop_model_frames() noexcept {
}

void BattleCard::close() noexcept {
}

CardPort offscreen_port(BattleCard&) noexcept {
    return {};
}

std::vector<uint32_t> through_texture(std::span<const uint32_t> pixels, int32_t, int32_t) {
    return {pixels.begin(), pixels.end()};
}

void report_card(std::ostream&, const CardView&, const CardCounts&) {
}

} // namespace oa::app
