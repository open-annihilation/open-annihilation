// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The screen that owns the gathering lists.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/ui.hpp"

#include <cstdint>

namespace oa::kingdoms::ui::frontend::objects {

/// Screen that owns the gathering lists.
///
/// The screen is a window, closed through `window.close`. The four
/// list-widget words at bytes 0xd6, 0xda, 0xde and 0xe2 hold the widgets'
/// references. `ready` is set once a join's keys are applied. The house id is
/// at byte 0x1af and the house byte at 0x1b3. `join_mark` is cleared when a
/// join's keys are read. The three row words at bytes 0x1f4, 0x1f8 and 0x1fc
/// hold the kept rows' references, 0 when none is kept.
#pragma pack(push, 1)

struct GatheringScreen {
    oa::kingdoms::KingdomsWindow window{};
    uint8_t carried_to_widgets[0xd6 - 0x79]{};
    oa_ref32 chat_widget{};
    oa_ref32 people_widget{};
    oa_ref32 battle_widget{};
    oa_ref32 typed_widget{};
    uint8_t carried_to_ready[0x1a5 - 0xe6]{};
    uint8_t ready{};
    uint8_t carried_to_house[0x1af - 0x1a6]{};
    uint32_t house_id{};
    uint8_t house_flag{};
    uint8_t carried_to_mark[0x1d5 - 0x1b4]{};
    uint8_t join_mark{};
    uint8_t carried_to_rows[0x1f4 - 0x1d6]{};
    oa_ref32 chat_row{};
    oa_ref32 people_row{};
    oa_ref32 battle_row{};
};

#pragma pack(pop)

OA_ASSERT_OFFSET(GatheringScreen, window.close, 0x17);
OA_ASSERT_OFFSET(GatheringScreen, chat_widget, 0xd6);
OA_ASSERT_OFFSET(GatheringScreen, people_widget, 0xda);
OA_ASSERT_OFFSET(GatheringScreen, battle_widget, 0xde);
OA_ASSERT_OFFSET(GatheringScreen, typed_widget, 0xe2);
OA_ASSERT_OFFSET(GatheringScreen, ready, 0x1a5);
OA_ASSERT_OFFSET(GatheringScreen, house_id, 0x1af);
OA_ASSERT_OFFSET(GatheringScreen, house_flag, 0x1b3);
OA_ASSERT_OFFSET(GatheringScreen, join_mark, 0x1d5);
OA_ASSERT_OFFSET(GatheringScreen, chat_row, 0x1f4);
OA_ASSERT_OFFSET(GatheringScreen, people_row, 0x1f8);
OA_ASSERT_OFFSET(GatheringScreen, battle_row, 0x1fc);

} // namespace oa::kingdoms::ui::frontend::objects
