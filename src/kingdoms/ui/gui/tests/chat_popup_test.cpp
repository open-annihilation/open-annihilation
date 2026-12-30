// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Pane state, against reference cases.
#include "oa/kingdoms/ui/gui/chat_popup.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/gui/tests/cases/chat_popup_test.txt"};

enum PaneStateBuffer : int8_t { pane_state_pane, pane_state_control };

struct PaneStateCase {
    oa::test::Ref self{};
    oa::test::Ref pane_control{};
    int32_t control_state{};
    int32_t control_states{};
    /// Index into pane_state_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& pane_state_cases = reference_file.cases<PaneStateCase, 2>("pane_state");
inline const auto& pane_state_changes = reference_file.changes<1>("pane_state");

// clang-format on

struct Event {
    std::string_view name;
    int32_t object{};
    int32_t x{};
    int32_t y{};
    bool operator==(const Event&) const = default;
};

struct Screen {
    std::vector<Event> events;
    std::array<KingdomsWindow, 3> windows{};

    int32_t id(const KingdomsWindow& w) const {
        for (int32_t i = 0; i < 3; ++i) {
            if (&w == &windows[i])
                return i + 1;
        }
        OA_CHECK(false);
        return -1;
    }
};

Screen& screen(void* context) {
    return *static_cast<Screen*>(context);
}

PopupHooks services(Screen& s) {
    PopupHooks h{};
    h.context = &s;
    h.window = [](void* c, oa_ref32 id) -> KingdomsWindow& { return screen(c).windows.at(id - 1); };
    h.set_value = [](void* c, KingdomsWindow& w, int32_t value) {
        screen(c).events.push_back({"state", screen(c).id(w), value});
        if (value >= 0 && value < w.state_count)
            w.state_index = value;
    };
    return h;
}

void test_pane() {
    Screen s{};
    PaneControls pane{};
    pane.control = 3;
    auto& w = s.windows[2];
    w.state_index = 1;
    w.state_count = 2;
    gui_disable_pane_whisper_icon(pane, services(s));
    OA_CHECK(w.state_index == 1);
    w.state_count = 3;
    gui_disable_pane_whisper_icon(pane, services(s));
    OA_CHECK(w.state_index == 2);
    OA_CHECK((s.events == std::vector<Event>{{"state", 3, 2}, {"state", 3, 2}}));
}

struct PaneRig {
    KingdomsWindow control{};
    uint32_t requests{};
};

void test_recorded_pane_state() {
    for (const PaneStateCase& row : pane_state_cases) {
        PaneRig rig{};
        rig.control.state_index = row.control_state;
        rig.control.state_count = row.control_states;
        PaneControls pane{};
        pane.control = 1;
        PopupHooks hooks{};
        hooks.context = &rig;
        hooks.window = [](void* c, oa_ref32 slot) -> KingdomsWindow& {
            OA_CHECK(slot == 1);
            return static_cast<PaneRig*>(c)->control;
        };
        hooks.set_value = [](void* c, KingdomsWindow& window, int32_t value) {
            auto& rig = *static_cast<PaneRig*>(c);
            OA_CHECK(&window == &rig.control && value == 2);
            rig.requests += 1u;
            if (value >= 0 && value < window.state_count) {
                window.state_index = value;
            }
        };
        gui_disable_pane_whisper_icon(pane, hooks);
        OA_CHECK(rig.requests == 1u);
        std::array<uint8_t, 4> state{};
        std::memcpy(state.data(), &row.control_state, state.size());
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const oa::test::Change& change = pane_state_changes[row.first_change + i];
            OA_CHECK(change.buffer == pane_state_control && change.offset >= 60);
            OA_CHECK(change.offset < 64);
            state[change.offset - 60] = change.value;
        }
        int32_t expected{};
        std::memcpy(&expected, state.data(), state.size());
        OA_CHECK(rig.control.state_index == expected);
    }
}

} // namespace

int main() {
    test_pane();
    test_recorded_pane_state();
    return oa::test::check_exit_status();
}
