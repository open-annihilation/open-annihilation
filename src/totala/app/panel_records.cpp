// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/panel_records.hpp"

#include "oa/base/text.hpp"
#include "oa/ui/gui_input/gadget_panel.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"

#include <algorithm>
#include <cstdint>
#include <variant>
#include <vector>

namespace oa::app {

namespace {

using oa::ui::gui_layout::ButtonFields;
using oa::ui::gui_layout::Gadget;

/// The records of the panel loaded now.
std::vector<Gadget>& gadgets_of(void* user) {
    return (*static_cast<PanelRecords*>(user)->screen)->layout.gadgets;
}

/// One record of the panel loaded now.
Gadget& gadget_of(void* user, int32_t index) {
    return gadgets_of(user)[static_cast<std::size_t>(index)];
}

/// Shows a stage of a control's caption and the same frame of its art.
void show_stage(void* user, int32_t index, int32_t value) {
    const auto& records = *static_cast<PanelRecords*>(user);
    const auto& name = gadget_of(user, index).common.name;
    const auto stage = static_cast<std::size_t>(std::max(value, 0));
    (*records.stages)[name] = stage;
    (*records.frames)[name] = stage;
}

/// Greys a control out or makes it live again.
void show_grayed(void* user, int32_t index, bool grayed) {
    const auto& records = *static_cast<PanelRecords*>(user);
    if (auto* button = std::get_if<ButtonFields>(&gadget_of(user, index).fields))
        button->grayed_out = grayed;
    if (records.grayed != nullptr)
        records.grayed(records.context, static_cast<std::size_t>(index), grayed);
}

} // namespace

oa::ui::hud::PanelControls panel_record_controls(PanelRecords& records) {
    oa::ui::hud::PanelControls controls{};
    controls.user = &records;
    controls.find = [](void* user, const char* name) -> int32_t {
        if (!static_cast<PanelRecords*>(user)->screen->has_value() || name == nullptr)
            return -1;
        const auto& gadgets = gadgets_of(user);
        for (std::size_t index = 1; index < gadgets.size(); ++index)
            if (oa::base::text::iequals(gadgets[index].common.name, name))
                return static_cast<int32_t>(index);
        return -1;
    };
    controls.set_group_value = show_stage;
    controls.set_value = show_stage;
    controls.set_state = show_stage;
    controls.value = [](void* user, int32_t index) -> int32_t {
        const auto& stages = *static_cast<PanelRecords*>(user)->stages;
        const auto found = stages.find(gadget_of(user, index).common.name);
        return found != stages.end() ? static_cast<int32_t>(found->second) : 0;
    };
    controls.text = [](void* user, int32_t) -> const char* {
        const auto* typed = static_cast<PanelRecords*>(user)->typed;
        return typed != nullptr ? typed->c_str() : nullptr;
    };
    // A button takes the quick key its new caption gives it, as the gadget
    // engine gives one when a caption is set.
    controls.set_text = [](void* user, int32_t index, const char* text) {
        auto& gadget = gadget_of(user, index);
        if (auto* button = std::get_if<ButtonFields>(&gadget.fields)) {
            button->text = text;
            oa::ui::gui_input::assign_quick_key(gadgets_of(user), static_cast<std::size_t>(index));
        } else if (auto* label = std::get_if<oa::ui::gui_layout::LabelFields>(&gadget.fields))
            label->text = text;
    };
    controls.set_active = [](void* user, int32_t index, bool shown) {
        gadget_of(user, index).common.active = shown ? 1 : 0;
    };
    controls.set_grayed = show_grayed;
    controls.disable = [](void* user, int32_t index) { show_grayed(user, index, true); };
    // A renamed control keeps its stage and frame under its new name.
    controls.set_name = [](void* user, int32_t index, const char* name) {
        const auto& records = *static_cast<PanelRecords*>(user);
        auto& gadget = gadget_of(user, index);
        const std::string old = gadget.common.name;
        for (auto* map : {records.stages, records.frames}) {
            map->erase(name);
            if (const auto found = map->find(old); found != map->end()) {
                const auto kept = found->second;
                map->erase(found);
                (*map)[name] = kept;
            }
        }
        gadget.common.name = name;
    };
    return controls;
}

} // namespace oa::app
