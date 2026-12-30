// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "gauge_images.hpp"

#include "oa/kingdoms/present/core/image_slots.hpp"
#include "oa/kingdoms/present/core/picture_files.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"

#include <cstdlib>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace oa::kingdoms::app {
namespace {

namespace gui = oa::kingdoms::ui::gui;
using Picture = formats::gui::Frame;

// A battle desktop owns a single cache shared by all four bars.
constexpr oa_ref32 image_table = 1;
constexpr oa_ref32 picture_loader = 2;
constexpr oa_ref32 image_calls = 3;

/// Names a frame in the shared panel cache.
Picture named_picture(const char* file, const char* part, int32_t index) {
    Picture result{};
    result.gaf = {static_cast<int32_t>(std::strlen(file)), file};
    result.sequence = {static_cast<int32_t>(std::strlen(part)), part};
    result.frame = index;
    return result;
}

} // namespace

struct GaugeImages::State {
    GaugeImages& owner;
    AssetStore& files;
    PictureCache& cache;
    std::recursive_mutex access{};
    present::core::ImageBuffers buffers{};
    KingdomsImageHandler record{};
    present::core::ImageHandler handler{record, buffers};

    /// Resolves a toolkit or image table operation.
    static State& from(void* context) { return *static_cast<State*>(context); }

    /// Loads the chosen frame under the file and sequence names the control uses.
    static int32_t
    load(void* context, const char* file, const char* part, int32_t tag, int32_t flags) {
        return from(context).handler.load(file, part, tag, flags);
    }

    /// Resolves the current picture service for hooks that receive the widget host.
    static State& active() {
        const auto* service = oa::ui::toolkit::services().images;
        if (!service || service->load != load)
            throw std::runtime_error("The unit card's image service is not active.");
        return from(service->self);
    }

    /// Resolves a loaded picture while its image slot holds the handle.
    Picture& picture(int32_t handle) {
        return *reinterpret_cast<Picture*>(buffers.bytes(static_cast<oa_ref32>(handle)).data());
    }

    /// Retains a copied string until the control takes ownership.
    oa_ref32 keep(const char* text) {
        const auto length = std::strlen(text) + 1;
        const auto ref = buffers.allocate(length);
        std::memcpy(buffers.bytes(ref).data(), text, length);
        return ref;
    }

    /// Resolves the sequence string or one of the two copied picture names.
    const char* text_at(oa_ref32 ref) const {
        return reinterpret_cast<const char*>(buffers.bytes(ref).data());
    }

    /// Binds the panel cache before the first control loads a picture.
    State(GaugeImages& gauges, AssetStore& store, PictureCache& pictures)
        : owner(gauges), files(store), cache(pictures) {
        owner.ui.image_handler = image_table;
        owner.ui.firesurf = picture_loader;
        handler.construct(image_calls);
        record.tail = static_cast<int32_t>(owner.ui.firesurf);

        auto& loader = handler.loader;
        loader.context = this;
        loader.joined = [](void* p, oa_ref32, const char* path, const char* part, int32_t index) {
            auto& state = from(p);
            return static_cast<uint32_t>(
                picture_count(state.files, state.cache, named_picture(path, part, index))
            );
        };
        loader.frame =
            [](void* p, oa_ref32, const char* path, const char* part, int32_t, int32_t tag) {
                auto& state = from(p);
                return picture_delay(state.files, state.cache, named_picture(path, part, tag));
            };
        loader.open =
            [](void* p, oa_ref32, const char* path, const char* part, int32_t tag) -> int32_t {
            auto& state = from(p);
            auto frame = named_picture(path, part, tag);
            if (tag < 0 || tag >= picture_count(state.files, state.cache, frame))
                return -1;
            const auto ref = state.buffers.allocate(sizeof(Picture));
            std::construct_at(
                reinterpret_cast<Picture*>(state.buffers.bytes(ref).data()), std::move(frame)
            );
            return static_cast<int32_t>(ref);
        };
        loader.release = [](void* p, oa_ref32, int32_t handle) {
            if (handle < 0)
                return;
            auto& state = from(p);
            std::destroy_at(&state.picture(handle));
            state.buffers.release(static_cast<oa_ref32>(handle));
        };
        loader.draw = [](void* p,
                         oa_ref32,
                         int32_t handle,
                         int32_t x,
                         int32_t y,
                         int32_t width,
                         int32_t height,
                         int32_t flags) {
            auto& state = from(p);
            if (handle < 0 || !state.owner.target)
                throw std::runtime_error("The unit card has no picture or drawing surface.");
            auto& frame = state.picture(handle);
            frame.flag = flags;
            const auto problem = draw_picture(
                state.files, state.cache, frame, *state.owner.target, x, y, width, height
            );
            if (!problem.empty())
                throw std::runtime_error(problem);
        };

        auto& service = owner.images;
        service.self = this;
        service.load = load;
        service.add_ref = [](void* p, int32_t index) { from(p).handler.add_ref(index); };
        service.release = [](void* p, int32_t index) { from(p).handler.release(index); };
        service.frame_count = [](void* p, const char* file, const char* part, int32_t index) {
            return static_cast<int32_t>(from(p).handler.load_joined(file, part, index));
        };
        service.frame_delay = [](void* p, int32_t index) {
            return static_cast<int32_t>(
                present::core::render_image_slot_dword(from(p).record, index)
            );
        };
        service.draw = [](
                           void* p, int32_t x, int32_t y, int32_t width, int32_t height, int32_t id
                       ) { from(p).handler.draw_image(x, y, width, height, id); };
    }

    /// Drops every remaining frame and the names of unused slots.
    ~State() { handler.destroy(image_calls, 0); }
};

GaugeImages::GaugeImages(AssetStore& store, PictureCache& cache)
    : state_(std::make_unique<State>(*this, store, cache)) {
}

GaugeImages::~GaugeImages() = default;

void GaugeImages::bind(gui::AnimHooks& hooks) {
    hooks.acquire = [](void*) -> const KingdomsUi& {
        auto& state = State::active();
        state.access.lock();
        return state.owner.ui;
    };
    hooks.unlock = [](void*) { State::active().access.unlock(); };
    hooks.images.context = state_.get();
    hooks.images.copy_indexed_strings = [](void* p,
                                           oa_ref32 table,
                                           int32_t index,
                                           oa_ref32& file,
                                           oa_ref32& part,
                                           uint32_t& tag,
                                           uint32_t& flags) {
        auto& state = State::from(p);
        if (table != state.owner.ui.image_handler)
            throw std::runtime_error("The unit card names an unknown image table.");
        gui::TextHooks text{};
        text.context = p;
        text.image_name = [](void*, const KingdomsImageSlot& slot) {
            return reinterpret_cast<const char*>(&slot);
        };
        text.image_caption = [](void* context, oa_ref32 ref) {
            return State::from(context).text_at(ref);
        };
        char* path{};
        char* sequence{};
        auto frame = static_cast<int32_t>(tag);
        auto options = static_cast<int32_t>(flags);
        gui::gui_copy_indexed_strings(
            state.record, index, &path, &sequence, &frame, &options, text
        );
        const std::unique_ptr<char, decltype(&std::free)> name(path, &std::free);
        const std::unique_ptr<char, decltype(&std::free)> label(sequence, &std::free);
        file = state.keep(name.get());
        part = state.keep(label.get());
        tag = static_cast<uint32_t>(frame);
        flags = static_cast<uint32_t>(options);
    };
    hooks.take_name = [](void*, oa_ref32 ref) {
        auto& state = State::active();
        std::string name(state.text_at(ref));
        state.buffers.release(ref);
        return name;
    };
    hooks.frame_delay = [](void*, oa_ref32 table, int32_t index) {
        auto& state = State::active();
        if (table != state.owner.ui.image_handler)
            throw std::runtime_error("The unit card names an unknown image table.");
        return present::core::render_image_slot_dword(state.record, index);
    };
}

} // namespace oa::kingdoms::app
