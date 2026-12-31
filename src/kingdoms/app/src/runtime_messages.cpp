// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's message lines: their fonts, words and drawing.

#include "match_setup.hpp"

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/ui/hud/messages.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/present/scene/picture_use.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::app {

namespace match_calls {

void bind_messages(Setup& setup) {
    auto& messages = setup.battle.messages;
    messages.context = &*setup.software;
    messages.text_lock = setup.battle.hooks.text_lock;
    messages.release = setup.battle.hooks.leave;
    messages.acquire = [](void* context, oa_ref32 lock) -> ui::hud::MessageDisplay {
        auto& state = display_match(context);
        auto& battle = state.battle;
        return {
            battle.hooks.enter(context, lock),
            state.battle_fonts.font_handler(),
            state.battle_fonts.font_store(),
            battle.text,
            state.message_text
        };
    };
    messages.font_slot = [](void* context) {
        auto& state = display_match(context);
        const auto slot = state.battle_fonts.load_face(
            state.artwork, state.software->frame, ui::text::fonts::default_font_file.data()
        );
        if (slot < 0)
            records::not_implemented("message font");
        return slot;
    };
    messages.logo = [](void* context, const KingdomsPlayer& player, int32_t x, int32_t y) {
        auto& state = display_match(context);
        const auto& info = *player_info(&state, player.player_info);
        if (sim::core::phases::unowned_seat(state.game.sides[info.side], info))
            return;
        ui::hud::LogoHooks logo{};
        logo.context = context;
        logo.info = [](void* source, oa_ref32 link) -> const KingdomsPlayerInfo& {
            return *player_info(&display_match(source), link);
        };
        logo.frame =
            [](void* source, oa_ref32 link, int32_t colour) -> const present::core::Picture* {
            auto& active = display_match(source);
            const auto* sequence = active.animations.sequence(link);
            if (!sequence || static_cast<size_t>(colour) >= sequence->frames.size())
                return nullptr;
            return &active.software->bind_indexed(
                sequence->frames[colour], oa::present::PictureUse::logo
            );
        };
        logo.texture = [](void* source, oa_ref32 link) {
            const auto& pixels = display_match(source).software->backend.hooks.pixels;
            const auto* binding = reinterpret_cast<const present::core::PictureTexture*>(
                pixels.resolve(pixels.context, link)
            );
            return binding->handle;
        };
        logo.mode = state.battle.hooks.pass;
        state.software->draw_message_logo(state.game, player, x, y, logo);
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app
