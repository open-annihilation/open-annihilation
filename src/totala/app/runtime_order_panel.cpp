// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order and build pages: the selection summary, the pages and their
// download buttons, button states and clicks, through the order panel.
#include "oa/app/runtime.hpp"
#include "oa/sim/selection/shortcuts.hpp"
#include "oa/data/defs/layout.hpp"

#include "oa/sim/match_runtime/construction_orders.hpp"
#include "oa/core/weapon_def.h"
#include "oa/ui/gui_layout/gui_gadget.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/display_layout.hpp"
#include "oa/core/world.h"
#include "oa/sim/match_runtime.hpp"
#include "oa/data/mission_types.hpp"
#include "oa/ui/hud/order_panel.hpp"

#include "factory_button_art.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>

namespace oa::app {

namespace {

namespace hud = oa::ui::hud;

// guis\<name> with its extension replaced by GUI, as the game builds it.
std::string gui_panel_path(const char* name) {
    std::string stem(name);
    if (const auto dot = stem.rfind('.'); dot != std::string::npos)
        stem.resize(dot);
    return oa::data::defs::gui_path(stem + ".GUI");
}

bool ascii_iequals(std::string_view left, std::string_view right) {
    return left.size() == right.size() &&
           std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
               return std::tolower(static_cast<unsigned char>(a)) ==
                      std::tolower(static_cast<unsigned char>(b));
           });
}

// Mission descriptor bit 0x200, which an order carries as bit 0x02 of its
// command flags: the mission takes a target unit.
constexpr uint32_t kMissionTakesTarget = 0x200;

// FIREORD, MOVEORD, ONOFF, CLOAK, REPEAT and PAUSE draw their status as a frame.
bool shows_status_frame(const oa::ui::gui_layout::Gadget& gadget) {
    return gadget.common.type == oa::ui::gui_layout::GadgetType::button &&
           (static_cast<uint32_t>(gadget.common.attributes) &
            oa::ui::gui_layout::attribute::cycle_frames) != 0;
}

bool name_ends_with(std::string_view name, std::string_view suffix) {
    return name.size() >= suffix.size() &&
           ascii_iequals(name.substr(name.size() - suffix.size()), suffix);
}

/// Tells whether a control is a factory's Repeat or Pause button.
bool factory_control(std::string_view name) {
    return name_ends_with(name, "REPEAT") || name_ends_with(name, "PAUSE");
}

/// Tells whether two controls share a pixel.
bool controls_overlap(
    const oa::ui::gui_layout::Gadget& left, const oa::ui::gui_layout::Gadget& right
) {
    const auto& a = left.common;
    const auto& b = right.common;
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

const oa::UnitDef* selected_type(const oa::World& world, uint16_t id) {
    if (world.units == nullptr || id >= world.unit_slot_count)
        return nullptr;
    const auto type = world.units[id].type_index;
    if (world.unit_defs == nullptr || type == 0 || type >= world.unit_def_count)
        return nullptr;
    return &world.unit_defs[type];
}

bool builds_in_place(const oa::UnitDef& def) {
    return (def.flags & OA_UNIT_DEF_FLAG_BUILDER) != 0 && def.bm_code == 0;
}

} // namespace

oa::ui::hud::UnitTable Runtime::order_panel_table() {
    oa::World& world = match_->state();
    return {
        world.units,
        static_cast<uint16_t>(std::min<uint32_t>(world.unit_slot_count, 0xffffu)),
        world.unit_defs,
        static_cast<int32_t>(world.unit_def_count),
        [](const void* context, uint16_t unit) {
            return static_cast<const oa::sim::match_runtime::Match*>(context)->metal_maker_resting(
                unit
            );
        },
        match_.get()
    };
}

oa::ui::hud::PanelControls Runtime::order_panel_controls() {
    hud::PanelControls controls{};
    controls.user = this;
    // The first gadget after the panel whose name holds `name`.
    controls.find = [](void* user, const char* name) -> int32_t {
        const auto& self = *static_cast<Runtime*>(user);
        if (!self.match_hud_)
            return -1;
        const auto& gadgets = self.match_hud_->layout.gadgets;
        for (std::size_t index = 1; index < gadgets.size(); ++index)
            if (gadgets[index].common.name.find(name) != std::string::npos)
                return static_cast<int32_t>(index);
        return -1;
    };
    const auto set_status = [](void* user, int32_t index, int32_t value) {
        auto& states = static_cast<Runtime*>(user)->match_hud_states_;
        if (index >= 0 && static_cast<std::size_t>(index) < states.size())
            states[static_cast<std::size_t>(index)].status = static_cast<int16_t>(value);
    };
    controls.set_group_value = set_status;
    controls.set_value = set_status;
    // A greyed button stays drawn, in its greyed art, and takes no click.
    controls.disable = [](void* user, int32_t index) {
        auto& self = *static_cast<Runtime*>(user);
        if (index < 0 || !self.match_hud_)
            return;
        const auto at = static_cast<std::size_t>(index);
        auto& gadgets = self.match_hud_->layout.gadgets;
        if (at < gadgets.size())
            if (auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadgets[at].fields))
                button->grayed_out = true;
        if (at < self.match_hud_states_.size())
            self.match_hud_states_[at].grayed = true;
    };
    // A hidden control is neither drawn nor under the pointer.
    controls.set_active = [](void* user, int32_t index, bool shown) {
        auto& self = *static_cast<Runtime*>(user);
        if (index < 0 || !self.match_hud_ ||
            static_cast<std::size_t>(index) >= self.match_hud_->layout.gadgets.size())
            return;
        self.match_hud_->layout.gadgets[static_cast<std::size_t>(index)].common.active =
            shown ? 1 : 0;
    };
    return controls;
}

oa::ui::hud::HudEvents Runtime::order_panel_events() {
    return {
        this,
        [](void* user, const char* name) {
            static_cast<Runtime*>(user)->play_match_interface_sound(name);
        },
        [](void* user, const char* tag, int32_t value) {
            static_cast<Runtime*>(user)->apply_group_order(tag, value);
        },
    };
}

void Runtime::apply_group_order(const char* tag, int32_t value) {
    if (!match_)
        return;
    for_each_selected([&](uint16_t id) { give_state_order(id, tag, value); });
}

bool Runtime::give_state_order(uint16_t unit, const char* tag, int32_t value) {
    const auto kind = oa::data::mission_types::index_for_name(tag);
    if (!match_ || kind == oa::data::mission_types::unknown_mission)
        return false;
    const auto table = order_panel_table();
    if (unit >= table.unit_count)
        return false;
    const auto* def = hud::unit_def(table, table.units[unit]);
    if (def == nullptr || !hud::group_order_reaches(tag, *def))
        return false;
    match_->issue_state_order(unit, kind, value);
    return true;
}

void Runtime::issue_group_mission(uint8_t kind, int32_t parameter_1, int32_t parameter_2) {
    namespace runtime = oa::sim::match_runtime;
    if (!match_ || kind == oa::data::mission_types::unknown_mission ||
        kind >= runtime::mission_descriptor_table.size())
        return;
    const auto& world = match_->state();
    const bool takes_target = (runtime::mission_descriptor_table[kind] & kMissionTakesTarget) != 0;
    const uint16_t target = takes_target ? world.game.cursor_unit_id : 0;
    const char* tag = oa::data::mission_types::registered_names()[kind].data();
    const bool queue = queueing();
    const auto table = order_panel_table();
    for_each_selected([&](uint16_t id) {
        if (id >= table.unit_count || (target != 0 && id == target))
            return;
        const auto* def = hud::unit_def(table, table.units[id]);
        if (def == nullptr || !hud::group_order_reaches(tag, *def))
            return;
        try {
            match_->issue_or_cancel_order(
                id, kind, queue, target, nullptr, parameter_1, parameter_2
            );
        } catch (const std::exception& error) {
            status_ = std::string("assign: ") + error.what();
        }
    });
}

oa::ui::hud::SelectionSummary Runtime::summarize_order_panel(hud::OrderPanelState& state) {
    oa::World& world = match_->state();
    uint32_t count = 0;
    const auto* first =
        oa::world_player_units(&world, &world.game.players[match_local_player_], &count);
    const auto first_index = first != nullptr ? oa::world_unit_slot(&world, first) : 1u;
    const auto last_index = first != nullptr ? first_index + count - 1u : 0u;
    const auto summary = hud::summarize_selection(
        state,
        order_panel_table(),
        static_cast<uint16_t>(first_index),
        static_cast<uint16_t>(last_index)
    );
    state.frame_flags = summary.frame_flags;
    state.order_flags = summary.order_flags;
    state.order_flags2 = summary.order_flags2;
    return summary;
}

bool Runtime::order_command_available(std::string_view name) {
    if (!match_)
        return true;
    // The selection's abilities, as the order panel reads them; the panel's
    // own words are left as they are.
    auto state = hud::order_panel_load(match_->state().game);
    const auto summary = summarize_order_panel(state);
    if (summary.count == 0)
        return true;
    const auto open = [&summary](uint16_t bit) { return (summary.order_flags & bit) != 0; };
    const auto action = match_hud_action(name);
    if (action == "MOVE")
        return open(hud::kOrderCanMove);
    if (action == "STOP")
        return open(hud::kOrderCanStop);
    if (action == "ATTACK")
        return open(hud::kOrderCanAttack);
    if (action == "DEFEND" || action == "GUARD")
        return open(hud::kOrderCanGuard);
    if (action == "PATROL")
        return open(hud::kOrderCanPatrol);
    if (action == "RECLAIM")
        return open(hud::kOrderCanReclaim);
    if (action == "REPAIR")
        return open(hud::kOrderCanRepair);
    if (action == "CAPTURE")
        return open(hud::kOrderCanCapture);
    if (action == "LOAD" || action == "UNLOAD")
        return open(hud::kOrderCanTransport);
    if (action == "BLAST" || action == "DGUN")
        return (summary.order_flags2 & hud::kOrder2CanBlast) != 0 && !open(hud::kOrderCanTransport);
    return true;
}

std::string Runtime::match_side_name_prefix() const {
    const auto side = match_view_side();
    if (side < side_table_.count) {
        const auto& prefix =
            oa::data::defs::side_at(side_table_, static_cast<uint32_t>(side))->name_prefix;
        return std::string(prefix, strnlen(prefix, sizeof prefix));
    }
    auto prefix = match_side_prefix();
    for (auto& c : prefix)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return prefix;
}

void Runtime::bind_gadget_gaf_art() {
    if (!match_hud_)
        return;
    for (const auto& gadget : match_hud_->layout.gadgets)
        if (gadget.common.gaf_file &&
            gaf_sequence(match_hud_->sprites, gadget.common.name) == nullptr)
            append_gaf_file(match_hud_->sprites, "anims/" + gadget.common.name + "_gadget.gaf");
}

int Runtime::side_column_page_rows() {
    if (!match_)
        return kCanvasHeight;
    const oa::World& world = match_->state();
    if (side_column_measured_for_ == &world)
        return side_column_rows_;
    int rows = kCanvasHeight;
    const auto measure = [&](const char* name) {
        const auto bytes = assets_.load_file_contents(gui_panel_path(name));
        if (!bytes)
            return;
        auto parsed = oa::ui::gui_layout::parse(*bytes);
        if (!parsed.ok())
            return;
        auto& gadgets = parsed.layout->gadgets;
        if (gadgets.empty())
            return;
        // The page's panel reaches down to its authored height, and its
        // controls may reach below that.
        const auto& panel = gadgets.front().common;
        rows = std::max(rows, panel.y + panel.height);
        std::ignore = place_in_side_panel(gadgets);
        rows = std::max(rows, page_bottom_row(gadgets, true));
    };
    char name[256];
    for (uint32_t type = 1; type < world.unit_def_count; ++type) {
        const auto& definition = world.unit_defs[type];
        if (definition.unit_name[0] == '\0')
            continue;
        for (uint32_t page = 0; page < definition.gui_page_count; ++page) {
            hud::format_build_page_name(name, sizeof name, definition, page);
            measure(name);
        }
    }
    for (std::size_t side = 0; side < side_table_.count; ++side) {
        const auto& field =
            oa::data::defs::side_at(side_table_, static_cast<uint32_t>(side))->name_prefix;
        const std::string prefix(field, strnlen(field, sizeof field));
        hud::format_general_page_name(name, sizeof name, prefix.c_str());
        measure(name);
        // The page shown when nothing is selected, whose art fills the well.
        hud::format_idle_page_name(name, sizeof name, prefix.c_str());
        measure(name);
        std::snprintf(name, sizeof name, "%sDL", prefix.c_str());
        measure(name);
    }
    side_column_measured_for_ = &world;
    side_column_rows_ = rows;
    return rows;
}

oa::ui::display_layout::MatchLayout Runtime::lay_out_match(int width, int height) {
    return make_room_for_clock_line(
        oa::ui::display_layout::fit_side_column(
            oa::ui::display_layout::make_match_layout(width, height, match_chrome_most_scale()),
            side_column_page_rows()
        )
    );
}

oa::ui::hud::PanelLoader Runtime::order_panel_loader() {
    hud::PanelLoader loader{};
    loader.user = this;
    loader.unfinished_factories = match_ && match_->rules().orders.factory_prequeue.enabled;
    loader.close_to_root = [](void*) { return true; };
    loader.is_loaded = [](void* user, const char* name) {
        return ascii_iequals(static_cast<Runtime*>(user)->match_hud_panel_, gui_panel_path(name));
    };
    // A unit's page, and the general page, which comes without a unit, are
    // drawn in the side column as authored, scaled down when taller than it.
    loader.load = [](void* user, const char* name, const oa::Unit*, int32_t) {
        return static_cast<Runtime*>(user)->load_match_hud_layout(
            gui_panel_path(name), hud::SidePage::unit
        );
    };
    loader.downloads = unit_table_.tables.downloads.groups;
    loader.download_count = unit_table_.tables.downloads.count;
    // The linked gadget becomes a unit button named after the unit, ungreyed,
    // with its art from the unit's _gadget GAF.
    loader.link_button = [](void* user, int32_t index, const char* unit_name) {
        auto& self = *static_cast<Runtime*>(user);
        if (!self.match_hud_ || index < 0 ||
            static_cast<std::size_t>(index) >= self.match_hud_->layout.gadgets.size())
            return;
        auto& gadget = self.match_hud_->layout.gadgets[static_cast<std::size_t>(index)];
        gadget.common.name = unit_name;
        gadget.common.common_attributes = static_cast<int8_t>(hud::kCommonUnitButton);
        gadget.common.gaf_file = true;
        if (auto* button = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields))
            button->grayed_out = false;
        if (static_cast<std::size_t>(index) < self.match_hud_states_.size())
            self.match_hud_states_[static_cast<std::size_t>(index)].grayed = false;
    };
    // Buttons linked into the page's empty slots take their places in it.
    loader.redraw = [](void* user) {
        auto& self = *static_cast<Runtime*>(user);
        self.bind_gadget_gaf_art();
        self.fit_match_build_page();
    };
    loader.exists = [](void* user, const char* name) {
        return static_cast<Runtime*>(user)->assets_.file_size(gui_panel_path(name)) != 0;
    };
    loader.format_counts = [](void* user, const oa::Unit&) {
        static_cast<Runtime*>(user)->refresh_build_page(false);
    };
    loader.check_validity = [](void* user) {
        static_cast<Runtime*>(user)->refresh_build_page(true);
    };
    return loader;
}

oa::ui::hud::BuildPanelHost Runtime::build_panel_host() {
    hud::BuildPanelHost host{};
    host.user = this;
    host.type_for_name = [](void* user, const char* name) {
        return oa::sim::unit_spawn::find_type_index(
            static_cast<Runtime*>(user)->spawn_type_names_, name
        );
    };
    host.order_click = [](void* user, const char* name) {
        auto& self = *static_cast<Runtime*>(user);
        const auto& gadgets = self.match_hud_->layout.gadgets;
        for (std::size_t index = 1; index < gadgets.size(); ++index)
            if (gadgets[index].common.name == name)
                return self.run_match_order_button(index, name);
        return false;
    };
    // x5 is the build buttons' Shift while touch controls are on.
    host.shift_down = [](void* user) {
        const auto& self = *static_cast<Runtime*>(user);
        return self.modifier_role_active("build.queue-modifier") ||
               self.virtual_shift(ModifierUse::build_button);
    };
    // ui.selection-shortcuts: with the hundred modifier held a shift-click steps by 100.
    if (ui_rules().selection_shortcuts.enabled)
        host.shift_step =
            oa::sim::selection::shift_queue_step(modifier_role_active("build.hundred-modifier"));
    host.change_queue = [](void* user, const char* name, oa::Unit& builder, int32_t count) {
        auto& self = *static_cast<Runtime*>(user);
        const auto type_for_name = [](void* context, const char* unit_name) {
            return oa::sim::unit_spawn::find_type_index(
                static_cast<Runtime*>(context)->spawn_type_names_, unit_name
            );
        };
        const auto change = hud::classify_build_queue_change(
            name,
            builder,
            self.match_view_player(),
            count,
            type_for_name,
            user,
            self.order_panel_events()
        );
        if (change.kind == hud::BuildQueueKind::none) {
            self.status_ = std::string(name) + " is not implemented yet.";
            std::cerr << "unsupported operation: " << self.status_ << '\n';
            return;
        }
        try {
            self.match_->change_queued_count(
                builder.id, oa::data::mission_types::index_for_name(change.tag), change.type, count
            );
            self.note_shared_latch_used(2);
            self.consume_sticky_modifiers();
            self.status_ = std::string("Build ") + name + " x" +
                           std::to_string(self.match_->queued_build_count(builder.id, change.type));
        } catch (const std::exception& error) {
            self.status_ = std::string("build queue: ") + error.what();
            std::cerr << "unsupported operation: " << self.status_ << '\n';
        }
    };
    host.stockpiles = [](void* user, const oa::Unit& unit) {
        const auto* weapon = oa::world_weapon_def(
            &static_cast<Runtime*>(user)->match_->state(), unit.weapons[0].def
        );
        return weapon != nullptr && (weapon->flags & OA_WEAPON_FLAG_STOCKPILE) != 0;
    };
    host.format_counts = [](void* user, const oa::Unit&) {
        static_cast<Runtime*>(user)->refresh_build_page(false);
    };
    if (const auto* profile = mod_profile())
        host.placement_by_builder = profile->rules.units.placement_by_builder.enabled;
    return host;
}

bool Runtime::toggle_order_button(std::size_t index) {
    if (!match_ || !match_hud_ || index >= match_hud_->layout.gadgets.size())
        return false;
    if (press_factory_control(match_hud_->layout.gadgets[index].common.name))
        return true;
    oa::World& world = match_->state();
    auto state = hud::order_panel_load(world.game);
    const bool toggled = hud::order_panel_toggle(
        state,
        order_panel_table(),
        order_panel_controls(),
        static_cast<int32_t>(index),
        match_hud_->layout.gadgets[index].common.name.c_str(),
        order_panel_events()
    );
    if (toggled)
        hud::order_panel_store(world.game, state);
    return toggled;
}

const Runtime::MatchGadgetState*
Runtime::match_gadget_state(const oa::ui::gui_layout::Gadget& gadget) const {
    if (!match_hud_ || !shows_status_frame(gadget))
        return nullptr;
    const auto& gadgets = match_hud_->layout.gadgets;
    if (&gadget < gadgets.data() || &gadget >= gadgets.data() + gadgets.size())
        return nullptr;
    const auto index = static_cast<std::size_t>(&gadget - gadgets.data());
    return index < match_hud_states_.size() ? &match_hud_states_[index] : nullptr;
}

std::string Runtime::match_hud_fault_file(const renderer::DrawFault& fault) const {
    if (!match_hud_ || !match_hud_art_)
        return {};
    const auto& art = *match_hud_art_;
    if (fault.archive == renderer::SpriteArchive::shared)
        return art.read_panel;
    if (fault.archive != renderer::SpriteArchive::screen)
        return {};
    // The page's art is its own GAF's sequences, then commongui.gaf's, then
    // the side's interface GAF's, then a download button's own
    // (load_match_hud_layout).
    const std::size_t own = art.page_sequences;
    const std::size_t common = own + art.common_sequences;
    const std::size_t side = common + match_hud_->shared_sprites.sequences.size();
    if (fault.sequence_index < own)
        return "anims/" + oa::data::defs::file_stem(match_hud_panel_) + ".GAF";
    if (fault.sequence_index < common)
        return "anims/commongui.gaf";
    if (fault.sequence_index < side)
        return art.read_panel;
    for (const auto& gadget : match_hud_->layout.gadgets)
        if (gadget.common.gaf_file && gadget.common.name == fault.gadget)
            return "anims/" + gadget.common.name + "_gadget.gaf";
    return {};
}

void Runtime::report_match_hud_faults(std::span<const renderer::DrawFault> faults) {
    if (faults.empty())
        return;
    std::string where = "match HUD " + match_hud_panel_;
    // The unit whose own page this is: its file is named for the unit, and
    // its page number follows the name.
    if (match_ && match_hud_side_page_ == hud::SidePage::unit) {
        const oa::World& world = match_->state();
        const auto state = hud::order_panel_load(world.game);
        if (state.unit_type != 0 && state.unit_type < world.unit_def_count) {
            const auto& definition = world.unit_defs[state.unit_type];
            const std::string unit(
                definition.unit_name, strnlen(definition.unit_name, sizeof definition.unit_name)
            );
            const std::string name(
                definition.name, strnlen(definition.name, sizeof definition.name)
            );
            const std::string stem = oa::data::defs::file_stem(match_hud_panel_);
            const bool own_page =
                !unit.empty() && stem.size() > unit.size() &&
                ascii_iequals(std::string_view(stem).substr(0, unit.size()), unit) &&
                std::all_of(
                    stem.begin() + static_cast<std::ptrdiff_t>(unit.size()),
                    stem.end(),
                    [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
                );
            if (own_page)
                where += " (unit " + unit + (name.empty() ? "" : ", " + name) + ")";
        }
    }
    for (const auto& fault : faults)
        report_data_fault(
            where + ": " + renderer::describe_draw_fault(fault, match_hud_fault_file(fault))
        );
}

std::optional<std::size_t> Runtime::match_status_frame(std::size_t index) const {
    if (!match_hud_ || index >= match_hud_->layout.gadgets.size())
        return std::nullopt;
    const auto& gadget = match_hud_->layout.gadgets[index];
    const auto* state = match_gadget_state(gadget);
    if (state == nullptr)
        return std::nullopt;
    const auto* sequence = gaf_sequence(match_hud_->sprites, gadget.common.name);
    if (sequence == nullptr)
        sequence = gaf_sequence(match_hud_->shared_sprites, gadget.common.name);
    if (sequence == nullptr || sequence->frames.empty())
        return std::nullopt;
    const auto last = sequence->frames.size() - 1U;
    if (state->grayed)
        return last;
    const auto status = static_cast<std::size_t>(std::max<int16_t>(state->status, 0));
    if (match_->rules().orders.factory_repeat.enabled && factory_control(gadget.common.name))
        return factory_button_picture(
            status, match_hud_held_ == index && hovered_ == index, sequence->frames.size()
        );
    return std::min(status, last);
}

Runtime::SelectedFactories Runtime::selected_factories() {
    const oa::World& world = match_->state();
    SelectedFactories counts;
    for_each_selected([&](uint16_t id) {
        const auto* def = selected_type(world, id);
        if (def == nullptr)
            return;
        if ((def->abilities & OA_UNIT_DEF_ABILITY_CAN_CLOAK) != 0)
            ++counts.cloaking;
        if (!builds_in_place(*def))
            return;
        ++counts.factories;
        if (match_->factory_repeating(id))
            ++counts.repeating;
        if (match_->factory_paused(id))
            ++counts.paused;
    });
    return counts;
}

const oa::formats::gaf::Sequence* Runtime::factory_button_sequence(const std::string& name) {
    const auto find = [&](std::string_view wanted) {
        const auto* found = gaf_sequence(match_hud_->sprites, wanted);
        return found != nullptr ? found : gaf_sequence(match_hud_->shared_sprites, wanted);
    };
    if (const auto* found = find(name); found != nullptr && !found->frames.empty())
        return found;
    // A mod keeps the pictures in its Orders page's GAF, whatever page shows them.
    const auto side = match_side_name_prefix();
    if (const auto file = "anims/" + side + "GEN.GAF"; assets_.file_size(file) != 0) {
        oa::formats::gaf::Archive orders;
        append_gaf_file(orders, file);
        if (const auto* found = gaf_sequence(orders, name);
            found != nullptr && !found->frames.empty()) {
            match_hud_->sprites.sequences.push_back(*found);
            return &match_hud_->sprites.sequences.back();
        }
    }
    const auto* cloak = find(side + "CLOAK");
    if (cloak == nullptr)
        return nullptr;
    const bool repeat = name_ends_with(name, "REPEAT");
    auto made = caption_factory_button(
        name,
        *cloak,
        static_cast<uint16_t>(repeat ? hud::factory_repeat_width : hud::factory_pause_width),
        oa::data::languages::interface_text(repeat ? "REPEAT" : "PAUSE")
    );
    if (!made)
        return nullptr;
    match_hud_->sprites.sequences.push_back(std::move(*made));
    return &match_hud_->sprites.sequences.back();
}

void Runtime::present_factory_controls() {
    if (!match_ || !match_hud_ || !match_->rules().orders.factory_repeat.enabled)
        return;
    auto& gadgets = match_hud_->layout.gadgets;
    const auto named = [&](const auto& matches) {
        std::size_t index = 1;
        while (index < gadgets.size() && !matches(gadgets[index].common.name))
            ++index;
        return index < gadgets.size() ? static_cast<int32_t>(index) : -1;
    };
    const auto find_button = [&](std::string_view word) {
        return named([&](std::string_view name) { return name_ends_with(name, word); });
    };
    const auto cloak =
        named([](std::string_view name) { return name.find("CLOAK") != std::string_view::npos; });
    auto repeat = find_button("REPEAT");
    auto pause = find_button("PAUSE");
    const auto counts = selected_factories();
    if (counts.factories > 0 && counts.cloaking == 0 && cloak >= 0 && repeat < 0 && pause < 0) {
        const auto& place = gadgets[static_cast<std::size_t>(cloak)].common;
        hud::FactoryButtonBox repeat_box{};
        hud::FactoryButtonBox pause_box{};
        hud::factory_button_boxes(place.x, place.y, repeat_box, pause_box);
        const auto add = [&](const char* word, const hud::FactoryButtonBox& box) {
            oa::ui::gui_layout::Gadget gadget;
            gadget.common.type = oa::ui::gui_layout::GadgetType::button;
            gadget.common.name = match_side_name_prefix() + word;
            gadget.common.x = box.x;
            gadget.common.y = box.y;
            gadget.common.width = box.width;
            gadget.common.height = box.height;
            gadget.common.active = 1;
            gadget.fields = oa::ui::gui_layout::ButtonFields{};
            if (factory_button_sequence(gadget.common.name) == nullptr)
                return -1;
            gadgets.push_back(std::move(gadget));
            match_hud_states_.resize(gadgets.size());
            return static_cast<int32_t>(gadgets.size() - 1);
        };
        repeat = add("REPEAT", repeat_box);
        pause = add("PAUSE", pause_box);
    }
    if (repeat < 0 || pause < 0)
        return;
    for (const auto index : {repeat, pause}) {
        auto& gadget = gadgets[static_cast<std::size_t>(index)];
        gadget.common.attributes |=
            static_cast<int32_t>(oa::ui::gui_layout::attribute::cycle_frames);
        // The button takes its picture's size, as every order button's art has.
        if (const auto* art = factory_button_sequence(gadget.common.name)) {
            gadget.common.width = static_cast<int16_t>(art->frames.front().width);
            gadget.common.height = static_cast<int16_t>(art->frames.front().height);
        }
    }
    const auto over_cloak = [&](int32_t index) {
        return cloak >= 0 && controls_overlap(
                                 gadgets[static_cast<std::size_t>(index)],
                                 gadgets[static_cast<std::size_t>(cloak)]
                             );
    };
    const bool shares_place = over_cloak(repeat) || over_cloak(pause);
    const bool shown = counts.factories > 0 && !(shares_place && counts.cloaking > 0);
    const auto summary = [&](int32_t on) {
        return shown ? hud::factory_control_summary(on, counts.factories - on) : -1;
    };
    hud::show_factory_buttons(
        order_panel_controls(),
        summary(counts.repeating),
        summary(counts.paused),
        shares_place ? cloak : -1
    );
}

bool Runtime::press_factory_control(std::string_view name) {
    if (!match_ || !match_->rules().orders.factory_repeat.enabled || !factory_control(name))
        return false;
    const auto watching = current_extension_state();
    if ((watching & (extension_state::local_watcher | extension_state::replay)) != 0)
        return true;
    const bool repeat = name_ends_with(name, "REPEAT");
    const auto counts = selected_factories();
    if (counts.factories == 0)
        return true;
    const bool enable = hud::factory_control_click_enables(
        counts.factories - (repeat ? counts.repeating : counts.paused)
    );
    const oa::World& world = match_->state();
    for_each_selected([&](uint16_t id) {
        const auto* def = selected_type(world, id);
        if (def == nullptr || !builds_in_place(*def))
            return;
        if (repeat)
            (void)match_->set_factory_repeating(id, enable);
        else
            (void)match_->set_factory_paused(id, enable);
    });
    hud::play_factory_control_sound(order_panel_events());
    present_factory_controls();
    status_ = repeat ? (enable ? "Repeat on" : "Repeat off") : (enable ? "Paused" : "Building");
    return true;
}

} // namespace oa::app
