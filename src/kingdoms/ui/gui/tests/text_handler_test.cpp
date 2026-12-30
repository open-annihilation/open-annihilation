// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text table, font glyph widths, image names, and the button that never takes focus.

#include "oa/kingdoms/ui/gui/text_handler.hpp"

#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/ui/toolkit/services.hpp"

#include <algorithm>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/text_handler_test.txt"
};
} // namespace

enum BuildTableBuffer : int8_t { build_table_table, build_table_heap };

struct BuildTableCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into build_table_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_table_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BuildTableCalled : uint8_t { build_table_calls_allocate };

inline const auto& build_table_cases = reference_file.cases<BuildTableCase, 1>("build_table");
inline const auto& build_table_changes = reference_file.changes<3003>("build_table");
inline const auto& build_table_calls =
    reference_file.calls<BuildTableCalled, 1, 1500>("build_table");

enum ReleaseTableBuffer : int8_t {
    release_table_table,
    release_table_stored,
    release_table_stored_b,
    release_table_shown,
    release_table_heap
};

struct ReleaseTableCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t table_methods{};
    oa::test::Ref table_fonts{};
    int32_t table_count0{};
    oa::test::Ref table_text0{};
    uint32_t table_style0{};
    int32_t table_count1{};
    oa::test::Ref table_text1{};
    uint32_t table_style1{};
    int32_t table_count_last{};
    oa::test::Ref table_text_last{};
    uint32_t table_style_last{};
    /// Index into release_table_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_table_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseTableCalled : uint8_t { release_table_calls_find, release_table_calls_release };

inline const auto& release_table_cases = reference_file.cases<ReleaseTableCase, 1>("release_table");
inline const auto& release_table_changes = reference_file.changes<6>("release_table");
inline const auto& release_table_calls =
    reference_file.calls<ReleaseTableCalled, 1, 1502>("release_table");

enum MeasurePlainBuffer : int8_t {
    measure_plain_table,
    measure_plain_fonts,
    measure_plain_text,
    measure_plain_wide,
    measure_plain_high
};

struct MeasurePlainCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t font{};
    oa::test::Ref width_at{};
    oa::test::Ref height_at{};
    oa::test::Ref words{};
    oa::test::Ref table_fonts{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    /// Index into measure_plain_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into measure_plain_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MeasurePlainCalled : uint8_t { measure_plain_calls_measure };

inline const auto& measure_plain_cases = reference_file.cases<MeasurePlainCase, 2>("measure_plain");
inline const auto& measure_plain_changes = reference_file.changes<8>("measure_plain");
inline const auto& measure_plain_calls =
    reference_file.calls<MeasurePlainCalled, 5, 1>("measure_plain");

enum CopyImageBuffer : int8_t {
    copy_image_images,
    copy_image_caption,
    copy_image_heap,
    copy_image_name_out,
    copy_image_caption_out,
    copy_image_primary,
    copy_image_secondary
};

struct CopyImageCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t index{};
    oa::test::Ref name_at{};
    oa::test::Ref caption_at{};
    oa::test::Ref primary_at{};
    oa::test::Ref secondary_at{};
    int32_t images_live{};
    int32_t images_primary{};
    int32_t images_secondary{};
    oa::test::Ref images_caption{};
    int32_t images_live_last{};
    int32_t images_primary_last{};
    int32_t images_secondary_last{};
    oa::test::Ref images_caption_last{};
    /// Index into copy_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CopyImageCalled : uint8_t { copy_image_calls_allocate };

using CopyImageCall = oa::test::Call<CopyImageCalled, 1>;

inline const auto& copy_image_cases = reference_file.cases<CopyImageCase, 6>("copy_image");
inline const auto& copy_image_changes = reference_file.changes<79>("copy_image");
inline const auto& copy_image_calls = reference_file.calls<CopyImageCalled, 1, 12>("copy_image");

enum ClearStatusByteBuffer : int8_t { clear_status_byte_draw };

struct ClearStatusByteCase {
    const char* name{};
    oa::test::Ref self{};
    /// Index into clear_status_byte_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_status_byte_cases =
    reference_file.cases<ClearStatusByteCase, 1>("clear_status_byte");
inline const auto& clear_status_byte_changes = reference_file.changes<1>("clear_status_byte");

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;
using oa::kingdoms::oa_ref32;

struct TextOwner;

/// Owner stand-in. The engine stores references; this map holds the blocks.
TextOwner* g_owner = nullptr;

struct TextOwner {
    KingdomsTextHandler handler{};
    oa_ref32 font_reference{};
    std::vector<int32_t> counts;
    std::vector<oa_ref32> texts;
    std::vector<uint32_t> styles;
    std::vector<char*> held;
    const KingdomsFontHandler* fonts = nullptr;
    uint32_t last_bytes = 0;

    TextOwner() {
        g_owner = this;
        // A live guard after the last slot exposes a walk past the table.
        counts.assign(1501, 0);
        texts.assign(1501, 0);
        styles.assign(1501, 0);
        counts.back() = 11;
    }

    TextOwner(const TextOwner&) = delete;
    TextOwner& operator=(const TextOwner&) = delete;

    ~TextOwner() {
        OA_CHECK(counts.back() == 11);
        for (char* text : held) {
            std::free(text);
        }
        if (g_owner == this) {
            g_owner = nullptr;
        }
    }

    TextSpans spans() { return TextSpans{font_reference, counts, texts, styles}; }

    char* chars_of(oa_ref32 ref) const {
        if (ref == 0 || ref > held.size()) {
            return nullptr;
        }
        return held[ref - 1];
    }

    char* text_at(int32_t index) const { return chars_of(texts[static_cast<std::size_t>(index)]); }

    oa_ref32 adopt(std::span<char> text) {
        OA_CHECK(!text.empty() && text.back() == 0);
        held.push_back(text.data());
        last_bytes = static_cast<uint32_t>(text.size());
        return static_cast<oa_ref32>(held.size());
    }

    void forget(oa_ref32 ref) {
        if (ref == 0 || ref > held.size()) {
            return;
        }
        held[ref - 1] = nullptr;
    }

    void set_slot(int32_t index, int32_t count, const char* text, uint32_t style) {
        const auto at = static_cast<std::size_t>(index);
        if (texts[at] != 0) {
            std::free(chars_of(texts[at]));
            forget(texts[at]);
            texts[at] = 0;
        }
        counts[at] = count;
        styles[at] = style;
        if (text == nullptr) {
            return;
        }
        const std::size_t bytes = std::strlen(text) + 1;
        char* copy = static_cast<char*>(std::malloc(bytes));
        std::memcpy(copy, text, bytes);
        texts[at] = adopt({copy, bytes});
    }
};

void paint(void* dest, uint8_t value, std::size_t size) {
    auto* bytes = static_cast<uint8_t*>(dest);
    for (std::size_t index = 0; index < size; ++index) {
        bytes[index] = value;
    }
}

template <typename Change>
uint32_t word_after(
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int buffer,
    uint32_t offset,
    uint32_t before
) {
    uint8_t bytes[4];
    std::memcpy(bytes, &before, 4);
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        if (change.buffer == buffer && change.offset >= offset && change.offset < offset + 4) {
            bytes[change.offset - offset] = change.value;
        }
    }
    uint32_t after = 0;
    std::memcpy(&after, bytes, 4);
    return after;
}

template <typename Change>
void expect_region(
    const void* actual,
    uint32_t size,
    uint8_t fill,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int buffer
) {
    std::vector<uint8_t> expected(size, fill);
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        if (change.buffer == buffer && change.offset < size) {
            expected[change.offset] = change.value;
        }
    }
    OA_CHECK(std::memcmp(actual, expected.data(), size) == 0);
}

template <typename Change>
std::string
recorded_text(const Change* changes, uint32_t first, uint32_t count, int buffer, uint32_t origin) {
    char raw[64]{};
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        if (change.buffer == buffer && change.offset >= origin &&
            change.offset < origin + sizeof raw) {
            raw[change.offset - origin] = static_cast<char>(change.value);
        }
    }
    return std::string(raw);
}

template <typename Call>
uint32_t count_kind(const Call* calls, uint32_t first, uint32_t count, int kind) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (calls[first + i].called == kind) {
            found += 1;
        }
    }
    return found;
}

void arm(TextHooks& hooks) {
    hooks.text_of = [](void*, oa_ref32 ref) -> char* {
        return g_owner == nullptr ? nullptr : g_owner->chars_of(ref);
    };
    hooks.adopt_text = [](void*, std::span<char> text) -> oa_ref32 { return g_owner->adopt(text); };
    hooks.forget_text = [](void*, oa_ref32 ref) {
        if (g_owner != nullptr) {
            g_owner->forget(ref);
        }
    };
    hooks.font_handler = [](void*, const KingdomsTextHandler&) -> const KingdomsFontHandler* {
        return g_owner == nullptr ? nullptr : g_owner->fonts;
    };
}

void check_shared_services() {
    for (const auto& item : clear_status_byte_cases) {
        oa::ui::toolkit::DrawService draw{};
        draw.box_close_flag = 0xa5;
        draw.self = &draw;
        oa::ui::toolkit::draw_service_clear_flag(&draw);
        OA_CHECK(draw.box_close_flag == clear_status_byte_changes[item.first_change].value);
        OA_CHECK(draw.self == &draw);
    }
}

void check_build_and_release() {
    const BuildTableCase& built = build_table_cases[0];
    TextOwner owned;
    TextHooks hooks{};
    arm(hooks);
    // The method table that the finished handler holds.
    const auto methods = word_after(
        build_table_changes, built.first_change, built.change_count, build_table_table, 0, 0
    );
    OA_CHECK(methods != 0);
    hooks.text_calls = methods;
    owned.font_reference = 17;
    std::fill_n(owned.counts.begin(), 1500, 1);
    std::fill_n(owned.styles.begin(), 1500, 2u);
    auto storage = owned.spans();
    storage.counts = storage.counts.first(1500);
    storage.texts = storage.texts.first(1500);
    storage.styles = storage.styles.first(1500);
    OA_CHECK(construct(owned.handler, storage, hooks) == &owned.handler);
    OA_CHECK(owned.font_reference == 0);
    OA_CHECK(owned.held.size() == built.call_count);
    OA_CHECK(owned.last_bytes == 1u);
    OA_CHECK(owned.handler.calls == methods);
    OA_CHECK(built.call_count == 1500u);
    for (uint32_t i = 0; i < built.call_count; ++i) {
        OA_CHECK(build_table_calls[built.first_call + i].arguments[0].offset == 1);
    }
    for (int32_t index = 0; index < 1500; ++index) {
        OA_CHECK(owned.counts[static_cast<std::size_t>(index)] == 0);
        OA_CHECK(owned.styles[static_cast<std::size_t>(index)] == 0u);
        OA_CHECK(owned.text_at(index) != nullptr && owned.text_at(index)[0] == '\0');
    }
    hooks.find_text = [](void*, const char*) {
        OA_CHECK(false);
        return "";
    };
    destroy(owned.handler, owned.spans(), hooks);
    for (int32_t index = 0; index < 1500; ++index) {
        OA_CHECK(owned.text_at(index) == nullptr);
    }

    const ReleaseTableCase& item = release_table_cases[0];
    TextOwner mixed;
    mixed.set_slot(0, item.table_count0, "Hi", item.table_style0);
    mixed.set_slot(1, item.table_count1, "Z", item.table_style1);
    mixed.set_slot(1499, item.table_count_last, "Hi", item.table_style_last);

    struct Finds {
        int count = 0;
        int wrong = 0;
    } finds;

    TextHooks lookup{};
    arm(lookup);
    lookup.context = &finds;
    lookup.find_text = [](void* context, const char* text) {
        auto* finds = static_cast<Finds*>(context);
        finds->count += 1;
        if (std::strcmp(text, "Hi") != 0) {
            finds->wrong += 1;
        }
        return "Shown";
    };
    lookup.text_calls = methods;
    lookup.base_calls = word_after(
        release_table_changes, item.first_change, item.change_count, release_table_table, 0, 0
    );
    mixed.font_reference = 23;
    destroy(mixed.handler, mixed.spans(), lookup);
    OA_CHECK(mixed.font_reference == 0);
    OA_CHECK(
        finds.count ==
        static_cast<int>(count_kind(
            release_table_calls, item.first_call, item.call_count, release_table_calls_find
        ))
    );
    OA_CHECK(finds.wrong == 0);
    OA_CHECK(
        mixed.handler.calls ==
        word_after(
            release_table_changes, item.first_change, item.change_count, release_table_table, 0, 0
        )
    );
    OA_CHECK(mixed.counts[0] == 0);
    OA_CHECK(mixed.counts[1] == 0);
    OA_CHECK(mixed.counts[1499] == 0);
    for (int32_t index = 0; index < 1500; ++index) {
        OA_CHECK(mixed.text_at(index) == nullptr);
    }
}

struct MeasureProbe {
    int32_t font = 0;
    std::string text;
    int calls = 0;
    int32_t width = 21;
    int32_t height = 9;
};

void bind_measure(TextHooks& hooks, MeasureProbe& probe) {
    hooks.context = &probe;
    hooks.measure_text = [](void* context,
                            const KingdomsFontHandler*,
                            int32_t* width,
                            int32_t* height,
                            int32_t font,
                            const char* text) {
        auto* probe = static_cast<MeasureProbe*>(context);
        probe->font = font;
        probe->text = text == nullptr ? "" : text;
        probe->calls += 1;
        if (width != nullptr) {
            *width = probe->width;
        }
        if (height != nullptr) {
            *height = probe->height;
        }
    };
}

void check_measure_draw() {
    auto fonts = std::make_unique<KingdomsFontHandler>();
    for (const MeasurePlainCase& item : measure_plain_cases) {
        TextOwner owner;
        owner.fonts = fonts.get();
        int32_t width = static_cast<int32_t>(0xa5a5a5a5u);
        int32_t height = static_cast<int32_t>(0xa5a5a5a5u);
        MeasureProbe probe;
        TextHooks hooks{};
        arm(hooks);
        bind_measure(hooks, probe);
        const char* text = item.words.buffer < 0 ? nullptr : "Hi";
        measure_text(owner.handler, item.font, &width, &height, text, hooks);
        expect_region(
            &width,
            4,
            0xa5,
            measure_plain_changes,
            item.first_change,
            item.change_count,
            measure_plain_wide
        );
        expect_region(
            &height,
            4,
            0xa5,
            measure_plain_changes,
            item.first_change,
            item.change_count,
            measure_plain_high
        );
        OA_CHECK(probe.calls == static_cast<int>(item.call_count));
        if (item.call_count != 0u) {
            OA_CHECK(
                probe.font ==
                static_cast<int32_t>(measure_plain_calls[item.first_call].arguments[3].offset)
            );
            OA_CHECK(probe.text == "Hi");
        }
    }
}

struct ImageBag {
    const KingdomsImageHandler* images = nullptr;
    const char* names[1024]{};
    const char* captions[1024]{};
};

const char* image_name_of(void* context, const KingdomsImageSlot& slot) {
    auto* bag = static_cast<ImageBag*>(context);
    const auto index = static_cast<std::size_t>(&slot - bag->images->slots);
    if (index >= static_cast<std::size_t>(1024)) {
        return nullptr;
    }
    return bag->names[index];
}

const char* image_caption_of(void* context, oa_ref32 name) {
    auto* bag = static_cast<ImageBag*>(context);
    if (name == 0 || name > static_cast<oa_ref32>(1024)) {
        return nullptr;
    }
    return bag->captions[name - 1];
}

void plant_image(
    KingdomsImageHandler& images,
    ImageBag& bag,
    int32_t index,
    const char* name,
    const char* caption,
    int32_t live,
    int32_t primary,
    int32_t secondary
) {
    KingdomsImageSlot& slot = images.slots[index];
    slot.cleared_after_name = live;
    slot.name_tag = primary;
    slot.kind_code = secondary;
    slot.name = static_cast<oa_ref32>(index + 1);
    bag.names[index] = name;
    bag.captions[index] = caption;
}

void bind_images(TextHooks& hooks, ImageBag& bag) {
    hooks.context = &bag;
    hooks.image_name = image_name_of;
    hooks.image_caption = image_caption_of;
}

void check_images() {
    OA_CHECK(image_slot_count == 1024);
    if (image_slot_count != 1024) {
        return;
    }
    // An out-of-range index must miss even when the next catalog is full.
    auto catalogs = std::make_unique<KingdomsImageHandler[]>(2);
    paint(&catalogs[1], 0xa5, sizeof catalogs[1]);
    auto* images = &catalogs[0];
    ImageBag bag;
    bag.images = images;
    for (const CopyImageCase& item : copy_image_cases) {
        paint(images, 0, sizeof *images);
        bag = {};
        bag.images = images;
        if (std::strcmp(item.name, "live") == 0) {
            plant_image(
                *images,
                bag,
                0,
                "arch",
                "keep",
                item.images_live,
                item.images_primary,
                item.images_secondary
            );
        } else if (std::strcmp(item.name, "last") == 0) {
            plant_image(
                *images,
                bag,
                1023,
                "last",
                "end",
                item.images_live_last,
                item.images_primary_last,
                item.images_secondary_last
            );
        } else if (std::strcmp(item.name, "dead") == 0) {
            plant_image(
                *images,
                bag,
                0,
                "",
                nullptr,
                item.images_live,
                item.images_primary,
                item.images_secondary
            );
        }
        char* name = nullptr;
        char* caption = nullptr;
        int32_t primary = static_cast<int32_t>(0xa5a5a5a5u);
        int32_t secondary = static_cast<int32_t>(0xa5a5a5a5u);
        TextHooks hooks{};
        bind_images(hooks, bag);
        gui_copy_indexed_strings(*images, item.index, &name, &caption, &primary, &secondary, hooks);
        const std::string copied_name = recorded_text(
            copy_image_changes, item.first_change, item.change_count, copy_image_heap, 0
        );
        const std::string copied_caption = recorded_text(
            copy_image_changes, item.first_change, item.change_count, copy_image_heap, 32
        );
        OA_CHECK(name != nullptr && std::strcmp(name, copied_name.c_str()) == 0);
        OA_CHECK(caption != nullptr && std::strcmp(caption, copied_caption.c_str()) == 0);
        expect_region(
            &primary,
            4,
            0xa5,
            copy_image_changes,
            item.first_change,
            item.change_count,
            copy_image_primary
        );
        expect_region(
            &secondary,
            4,
            0xa5,
            copy_image_changes,
            item.first_change,
            item.change_count,
            copy_image_secondary
        );
        uint32_t allocs = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const CopyImageCall& call = copy_image_calls[item.first_call + i];
            if (call.called == copy_image_calls_allocate) {
                const std::size_t length = allocs == 0 ? copied_name.size() : copied_caption.size();
                OA_CHECK(length + 1 == static_cast<std::size_t>(call.arguments[0].offset));
                allocs += 1;
            }
        }
        OA_CHECK(allocs == 2u);
        std::free(name);
        std::free(caption);
    }

    char* extra_name = nullptr;
    char* extra_caption = nullptr;
    int32_t primary = 0;
    int32_t secondary = 0;
    TextHooks hooks{};
    bind_images(hooks, bag);
    gui_copy_indexed_strings(
        *images, 1024, &extra_name, &extra_caption, &primary, &secondary, hooks
    );
    OA_CHECK(extra_name != nullptr && extra_name[0] == '\0');
    OA_CHECK(extra_caption != nullptr && extra_caption[0] == '\0');
    std::free(extra_name);
    std::free(extra_caption);
}

void die_image_name() {
    auto images = std::make_unique<KingdomsImageHandler>();
    char* caption = nullptr;
    int32_t primary = 0;
    int32_t secondary = 0;
    TextHooks hooks{};
    gui_copy_indexed_strings(*images, 0, nullptr, &caption, &primary, &secondary, hooks);
}

void die_image_primary() {
    auto images = std::make_unique<KingdomsImageHandler>();
    ImageBag bag;
    bag.images = images.get();
    images->slots[0].cleared_after_name = 1;
    images->slots[0].name = 1;
    bag.names[0] = "H";
    bag.captions[0] = "Cap";
    char* name = nullptr;
    char* caption = nullptr;
    int32_t secondary = 0;
    TextHooks hooks{};
    bind_images(hooks, bag);
    gui_copy_indexed_strings(*images, 0, &name, &caption, nullptr, &secondary, hooks);
}

void die_measure_plain() {
    TextOwner owner;
    int32_t width = 0;
    int32_t height = 0;
    TextHooks hooks{};
    measure_text(owner.handler, 0, &width, &height, "Hi", hooks);
}

void check_missing_calls() {
    oa::test::expect_not_implemented("image copy", die_image_name);
    oa::test::expect_not_implemented("image copy", die_image_primary);
    oa::test::expect_not_implemented("measure text", die_measure_plain);
}

} // namespace

void check_text_handler() {
    const auto capacity = static_cast<int32_t>(build_table_cases[0].call_count);
    OA_CHECK(oa::kingdoms::ui::gui::text_slot_count == capacity);
    if (oa::kingdoms::ui::gui::text_slot_count != capacity) {
        return;
    }
    check_shared_services();
    check_build_and_release();
    check_measure_draw();
    check_images();
    check_missing_calls();
}
