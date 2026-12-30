// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "loading.hpp"

#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace oa::kingdoms::app {
namespace front = ui::frontend;

LoadDialog& LoadDialog::dialog(void* context) {
    return *static_cast<LoadDialog*>(static_cast<LoadMovie*>(context));
}

void LoadDialog::open(const char* name) {
    const auto file = store_.read(std::string("guis/") + name);
    auto gui =
        formats::gui::parse({reinterpret_cast<const char*>(file.bytes.data()), file.bytes.size()});
    if (!gui.ok() || gui.value->roots.empty())
        throw std::runtime_error("Could not read the loading screen.");
    panel_ = std::move(gui.value->roots.front());
    // The animation is a child of the background panel. Child positions
    // are already in screen coordinates, including those inside a panel.
    ui::gui::panel::flatten(panel_);
    controls_.resize(panel_.children.size());
    brushes_.assign(controls_.size(), {});
    for (size_t i = 0; i < controls_.size(); ++i) {
        const auto& child = panel_.children[i];
        auto& bar = controls_[i];
        bar.window.left = child.x;
        bar.window.top = child.y;
        bar.window.width = child.width;
        bar.window.height = child.height;
        bar.window.enabled = child.enabled != 0;
        bar.reverse = child.reverse != 0;
    }
}

void InterfaceLabels::load(AssetStore& store, const char* language_name) {
    if (!data::languages::load_translation_table(this, store, language_name))
        throw std::runtime_error("Could not read the interface language.");
}

LoadDialog::LoadDialog(
    AssetStore& store,
    const InterfaceLabels& labels,
    present::surface::Frame& target,
    std::string map_name,
    int32_t kind,
    std::span<const KingdomsPlayerInfo> players
)
    : LoadMovie{store, target}, store_(store), map_(std::move(map_name)), kind_(kind),
      players_(players), labels_(labels) {
    auto& h = hooks_;
    h = services();
    h.open_screen = [](void* p, void*, const char* name, int32_t) { dialog(p).open(name); };
    h.find_widget = [](void* p, void*, const char* name, const char* kind_name) -> KingdomsWindow* {
        auto& self = dialog(p);
        for (size_t i = 0; i < self.controls_.size(); ++i) {
            const auto& child = self.panel_.children[i];
            if (same_name(child.name.text, name) &&
                (!kind_name || !same_name(kind_name, "Progress") ||
                 child.kind == formats::gui::Kind::progress))
                return &self.controls_[i].window;
        }
        return nullptr;
    };
    h.map_key = [](void* p) { return dialog(p).map_.c_str(); };
    h.lookup = [](void* p, const char* key) {
        return data::languages::translate(&dialog(p).labels_, key);
    };
    h.set_caption = [](void* p, KingdomsWindow* window, const char* text, int32_t) {
        auto& self = dialog(p);
        for (size_t i = 0; i < self.controls_.size(); ++i) {
            if (window != &self.controls_[i].window)
                continue;
            auto& child = self.panel_.children[i];
            for (auto& caption : child.texts) {
                caption.text.text = text;
                caption.text.length = static_cast<int32_t>(caption.text.text.size());
            }
            break;
        }
    };
    h.set_progress = [](void*, KingdomsWindow* window, int32_t value) {
        reinterpret_cast<KingdomsProgress*>(window)->value = value;
    };
    h.place_bar =
        [](
            void* p, KingdomsWindow* window, int32_t red, int32_t green, int32_t blue, int32_t alpha
        ) {
            // A bar's brush has the bar's own number.
            auto& self = dialog(p);
            const auto bar = reinterpret_cast<KingdomsProgress*>(window) - self.controls_.data();
            window->brush_id = static_cast<int32_t>(bar);
            self.brushes_.at(static_cast<size_t>(bar)) = {red, green, blue, alpha};
        };
    h.mission_kind = [](void* p, uint32_t) { return dialog(p).kind_; };
    h.load_mark = [](void* p, oa_ref32 ref) {
        const auto seats = dialog(p).players_;
        if (!ref || ref > seats.size())
            throw std::runtime_error("Missing player settings for the loading screen.");
        return seats[ref - 1].lobby_role;
    };
    h.waiting_name = [](void* p) -> const char* {
        const auto& waiting = dialog(p).waiting_name;
        return waiting ? waiting() : nullptr;
    };
    h.load_percent = [](void* p) { return dialog(p).percent; };
    h.step_screen = [](void* p, front::LoadScreen*) { dialog(p).draw(); };
    // Map setup owns the text and has no window cursor or button handlers.
    h.text_object = [](void* p) { return &dialog(p).text_; };
    h.bind_text = [](void*, front::TextLock* lock) { return lock; };
    h.seal_text = [](void*, front::TextLock*) {};
    h.pop_text = [](void*, front::TextLock*) {};
    h.hide_cursor = [](void*) {};
    h.show_cursor = [](void*) {};
    h.finish_load_setup = [](void*, int32_t) {};
    h.release_buttons = [](void* p, front::LoadScreen*) { dialog(p).controls_.clear(); };
    (void)front::ui_build_load_screen(screen, h);
}

LoadDialog::~LoadDialog() {
    front::ui_close_load_screen(screen, hooks_);
}

void fill_progress(
    present::surface::Frame& target, int32_t x, int32_t y, int32_t w, int32_t h, int32_t brush
) {
    const auto first = std::max<int64_t>(0, x);
    const auto end = std::min<int64_t>(target.width(), int64_t(x) + w);
    const auto bottom = std::min<int64_t>(target.height(), int64_t(y) + h);
    if (first >= end)
        return;
    for (auto row = std::max<int64_t>(0, y); row < bottom; ++row)
        std::fill_n(
            target.pixels() + row * target.stride() + first,
            end - first,
            static_cast<uint16_t>(brush)
        );
}

void LoadDialog::draw() {
    if (const auto problem = draw_panel(store_, panel_, canvas, pictures_); !problem.empty())
        throw std::runtime_error(problem);
    // The panel holds its controls directly. No parent slots need resolving.
    const ui::gui::ToolkitStore records{};
    ui::gui::ToolkitHooks paint{};
    paint.context = this;
    // The wall shows through the bar.
    paint.fill_color = [](void* p, int32_t x, int32_t y, int32_t w, int32_t h, int32_t brush) {
        const auto& self = *static_cast<LoadDialog*>(p);
        fill_brush(self.canvas, x, y, w, h, self.brushes_.at(static_cast<size_t>(brush)));
    };
    const ui::gui::ToolkitAccess access(records, paint);
    formats::gui::Widget visible;
    for (size_t i = 0; i < controls_.size(); ++i) {
        auto& bar = controls_[i];
        auto& child = panel_.children[i];
        child.enabled = bar.window.enabled;
        if (child.kind == formats::gui::Kind::progress) {
            child.range = bar.range;
            child.value = bar.value;
        }
        if (!child.enabled)
            continue;
        if (child.kind == formats::gui::Kind::panel) {
            if (const auto problem = draw_panel(store_, child, canvas, pictures_); !problem.empty())
                throw std::runtime_error(problem);
            continue;
        }
        if (child.kind != formats::gui::Kind::progress) {
            visible.children.push_back(child);
            continue;
        }
        (void)ui::gui::toolkit_ops::progress_draw(&bar, access);
    }
    auto drawn = draw_controls(store_, visible, canvas, pictures_);
    if (!drawn.problem.empty())
        throw std::runtime_error(drawn.problem);
}

void LoadDialog::update(KingdomsGame& game, const front::LoadStageMarks& stages) {
    percent = ui::hud::hud_load_progress(
        game,
        stages.textures,
        {stages.map,
         stages.terrain,
         stages.map_data,
         stages.units,
         stages.features,
         stages.move_info}
    );
    front::ui_set_load_status(screen, game, stages, hooks_);
    (void)front::ui_present_load_movie_frame(screen, hooks_);
}

} // namespace oa::kingdoms::app
