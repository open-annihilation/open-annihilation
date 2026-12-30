// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The font handler: twelve slots, glyph pictures and wrapping.
// Each check compares the handler with every byte of its reference cases.

#include "oa/kingdoms/ui/text.hpp"

#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

std::size_t g_last_array_bytes = 0;

void* operator new[](std::size_t bytes) {
    g_last_array_bytes = bytes;
    if (void* memory = std::malloc(bytes == 0 ? 1 : bytes))
        return memory;
    throw std::bad_alloc();
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    std::free(memory);
}

namespace {

namespace fonts = oa::kingdoms::ui::text::fonts;

// The checks name fields of the core font handler. The name text, the kerning
// table and the picture calls live in the host store, behind the handler's
// references, so a slot view reads them back on each use.
struct TextRef {
    fonts::FontHostStore* store = nullptr;
    oa::kingdoms::oa_ref32* ref = nullptr;

    TextRef& operator=(const std::string& value) {
        store->set_text(*ref, value);
        return *this;
    }

    TextRef& operator=(const char* value) {
        store->set_text(*ref, value == nullptr ? std::string() : std::string(value));
        return *this;
    }

    [[nodiscard]] bool empty() const { return store->text(*ref).empty(); }

    [[nodiscard]] std::size_t size() const { return store->text(*ref).size(); }

    void push_back(char byte) {
        std::string value = store->text(*ref);
        value.push_back(byte);
        store->set_text(*ref, std::move(value));
    }

    [[nodiscard]] bool operator==(const std::string& other) const {
        return store->text(*ref) == other;
    }

    [[nodiscard]] bool operator==(const char* other) const {
        if (other == nullptr)
            return store->text(*ref).empty();
        return store->text(*ref) == other;
    }
};

struct OpenFlag {
    fonts::FontHostStore* store = nullptr;
    fonts::FontSlot* slot = nullptr;

    [[nodiscard]] explicit operator bool() const {
        if (slot->kerning == 0 || slot->kerning >= store->kerning.size())
            return false;
        return store->kerning[slot->kerning].open;
    }

    [[nodiscard]] bool operator==(bool other) const { return static_cast<bool>(*this) == other; }

    OpenFlag& operator=(bool open) {
        if (!open) {
            store->forget_kerning(*slot);
            return *this;
        }
        store->hold_for(*slot).open = true;
        return *this;
    }
};

struct PictureRef {
    fonts::FontHostStore* store = nullptr;
    oa::kingdoms::oa_ref32* word = nullptr;

    PictureRef& operator=(fonts::FontPictureHooks* hooks) {
        store->pictures = hooks;
        *word = hooks == nullptr ? 0 : 1;
        return *this;
    }

    [[nodiscard]] bool operator==(std::nullptr_t) const { return store->pictures == nullptr; }
};

struct SlotView {
    fonts::FontHostStore* store = nullptr;
    fonts::FontSlot* slot = nullptr;
    int32_t& line_height;
    int32_t& extra_spacing;
    int32_t& first_code;
    int32_t& frame_count;
    int32_t& references;
    int32_t& red;
    int32_t& green;
    int32_t& blue;
    std::array<fonts::FontGlyph, fonts::glyphs_per_font>& glyphs;
    TextRef name;
    OpenFlag table_open;

    SlotView(fonts::FontHostStore& host, fonts::FontSlot& held)
        : store(&host), slot(&held), line_height(held.line_height),
          extra_spacing(held.extra_spacing), first_code(held.first_code),
          frame_count(held.frame_count), references(held.references), red(held.red),
          green(held.green), blue(held.blue), glyphs(held.glyphs), name{&host, &held.name},
          table_open{&host, &held} {}
};

struct FontRig;

struct SlotList {
    FontRig* rig = nullptr;

    [[nodiscard]] SlotView operator[](std::size_t index) const;
};

/// Test stand-in: the core handler plus the host store its references name.
struct FontRig {
    alignas(8) oa::kingdoms::KingdomsFontHandler raw{};
    fonts::FontHostStore store{};
    TextRef directory;
    PictureRef pictures;
    fonts::FontTableHooks*& tables;
    int32_t& current;
    SlotList slots;

    FontRig();
    ~FontRig();
    FontRig(const FontRig&) = delete;
    FontRig& operator=(const FontRig&) = delete;

    void destroy();
    [[nodiscard]] int32_t height(int32_t index) const;
    void release(int32_t index);
    void draw_text(int32_t x, int32_t y, int32_t index, const char* text, int32_t count);
    [[nodiscard]] int32_t find_font(const char* name, uint32_t colour);
    [[nodiscard]] int32_t load(const char* name);
    void set_directory(const char* path);
    [[nodiscard]] int32_t wrap_line(int32_t width, char* text, int32_t index);
    void set_active(int32_t index);
    void load_glyphs(const char* name, int32_t index);
};

FontRig::FontRig()
    : directory{&store, &fonts::font_words(raw).directory},
      pictures{&store, &fonts::font_words(raw).pictures}, tables(store.tables),
      current(fonts::font_words(raw).current), slots{this} {
    fonts::construct_font(raw, store);
}

FontRig::~FontRig() {
    fonts::destroy_font(raw, store);
}

void FontRig::destroy() {
    fonts::destroy_font(raw, store);
}

int32_t FontRig::height(int32_t index) const {
    return fonts::font_height(raw, index);
}

void FontRig::release(int32_t index) {
    fonts::release_font(raw, store, index);
}

void FontRig::draw_text(int32_t x, int32_t y, int32_t index, const char* text, int32_t count) {
    fonts::draw_text(raw, store, x, y, index, text, count);
}

int32_t FontRig::find_font(const char* name, uint32_t colour) {
    return fonts::find_font(raw, store, name, colour);
}

int32_t FontRig::load(const char* name) {
    return fonts::load_font(raw, store, name);
}

void FontRig::set_directory(const char* path) {
    fonts::text_set_font_directory(raw, store, path);
}

int32_t FontRig::wrap_line(int32_t width, char* text, int32_t index) {
    return fonts::text_wrap_font_line(raw, store, width, text, index);
}

void FontRig::set_active(int32_t index) {
    fonts::text_set_active_font(raw, index);
}

void FontRig::load_glyphs(const char* name, int32_t index) {
    fonts::text_load_font_glyphs(raw, store, name, index);
}

SlotView SlotList::operator[](std::size_t index) const {
    return SlotView{rig->store, fonts::font_words(rig->raw).slots.at(index)};
}

const char* g_case = "";

#define EXPECT(condition)                                                                          \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "font case %s\n", g_case);                                        \
            ::oa::test::report_failed_check(__FILE__, __LINE__, #condition);                       \
        }                                                                                          \
    } while (false)

constexpr uint32_t kObjectBytes = 61936;
constexpr uint32_t kSlotStride = 5160;
constexpr int kSlotCount = 12;
constexpr int kGlyphCount = 256;

// Sizes and origins the picture calls write into the glyph. The reference
// bytes are what the handler stored after those writes.
constexpr int32_t kFrameWidth = 3;
constexpr int32_t kFrameHeight = 8;
constexpr int32_t kFrameOriginX = -2;
constexpr int32_t kFrameOriginY = -4;

enum class Place : uint8_t {
    none,
    allow,
    line_height,
    extra_spacing,
    first_code,
    frame_count,
    references,
    glyph_width,
    glyph_height,
    glyph_extra,
    glyph_y,
    glyph_surface,
    red,
    green,
    blue,
    current,
};

struct Located {
    Place place = Place::none;
    int slot = -1;
    int glyph = -1;
    uint32_t word = 0;
};

Located locate(uint32_t offset) {
    Located found;
    if (offset < 4) {
        found.place = Place::allow;
        return found;
    }
    if (offset < 8) {
        found.place = Place::allow;
        found.word = 4;
        return found;
    }
    if (offset >= 61928 && offset < 61932) {
        found.place = Place::allow;
        found.word = 61928;
        return found;
    }
    if (offset >= 61932 && offset < kObjectBytes) {
        found.place = Place::current;
        found.word = 61932;
        return found;
    }
    if (offset >= kObjectBytes)
        return found;
    for (int slot = 0; slot < kSlotCount; ++slot) {
        const auto base = static_cast<uint32_t>(slot) * kSlotStride;
        if (offset < base + 5156u || offset >= base + 5168u)
            continue;
        const auto which = (offset - (base + 5156u)) / 4u;
        found.place = which == 0 ? Place::red : which == 1 ? Place::green : Place::blue;
        found.slot = slot;
        found.word = base + 5156u + which * 4u;
        return found;
    }
    for (int slot = 0; slot < kSlotCount; ++slot) {
        const auto base = static_cast<uint32_t>(slot) * kSlotStride;
        if (offset < base + 8u || offset >= base + 5156u)
            continue;
        const auto rel = offset - base;
        found.slot = slot;
        if (rel < 24u) {
            const auto which = (rel - 8u) / 4u;
            found.place = static_cast<Place>(static_cast<uint8_t>(Place::line_height) + which);
            found.word = base + 8u + which * 4u;
            return found;
        }
        if (rel < 28u) {
            found.place = Place::allow;
            found.word = base + 24u;
            return found;
        }
        if (rel < 32u) {
            found.place = Place::references;
            found.word = base + 28u;
            return found;
        }
        if (rel < 36u) {
            found.place = Place::allow;
            found.word = base + 32u;
            return found;
        }
        const auto grel = rel - 36u;
        const auto glyph = grel / 20u;
        const auto within = grel % 20u;
        if (glyph >= 256u)
            return Located{};
        const auto field = within / 4u;
        found.place = static_cast<Place>(static_cast<uint8_t>(Place::glyph_width) + field);
        found.glyph = static_cast<int>(glyph);
        found.word = base + 36u + glyph * 20u + field * 4u;
        return found;
    }
    return found;
}

bool is_value(Place place) {
    return place != Place::none && place != Place::allow;
}

int32_t& word_of(FontRig& handler, const Located& found) {
    auto& words = fonts::font_words(handler.raw);
    if (found.place == Place::current)
        return words.current;
    auto& slot = words.slots[static_cast<std::size_t>(found.slot)];
    switch (found.place) {
    case Place::line_height:
        return slot.line_height;
    case Place::extra_spacing:
        return slot.extra_spacing;
    case Place::first_code:
        return slot.first_code;
    case Place::frame_count:
        return slot.frame_count;
    case Place::references:
        return slot.references;
    case Place::glyph_width:
        return slot.glyphs[static_cast<std::size_t>(found.glyph)].width;
    case Place::glyph_height:
        return slot.glyphs[static_cast<std::size_t>(found.glyph)].height;
    case Place::glyph_extra:
        return slot.glyphs[static_cast<std::size_t>(found.glyph)].extra;
    case Place::glyph_y:
        return slot.glyphs[static_cast<std::size_t>(found.glyph)].y_origin;
    case Place::glyph_surface:
        return slot.glyphs[static_cast<std::size_t>(found.glyph)].surface;
    case Place::red:
        return slot.red;
    case Place::green:
        return slot.green;
    case Place::blue:
        return slot.blue;
    default:
        return words.current;
    }
}

int32_t word_at(const FontRig& handler, uint32_t offset) {
    return word_of(const_cast<FontRig&>(handler), locate(offset));
}

uint8_t byte_at(const FontRig& handler, uint32_t offset) {
    const auto found = locate(offset);
    const auto bits = static_cast<uint32_t>(word_at(handler, found.word));
    return static_cast<uint8_t>(bits >> ((offset - found.word) * 8u));
}

void set_byte(FontRig& handler, uint32_t offset, uint8_t value) {
    const auto found = locate(offset);
    const auto shift = (offset - found.word) * 8u;
    auto bits = static_cast<uint32_t>(word_of(handler, found));
    bits = (bits & ~(0xffu << shift)) | (static_cast<uint32_t>(value) << shift);
    word_of(handler, found) = static_cast<int32_t>(bits);
}

template <typename Fn>
void each_value_word(Fn&& visit) {
    visit(61932u);
    for (uint32_t slot = 0; slot < 12u; ++slot) {
        const auto base = slot * kSlotStride;
        visit(base + 8u);
        visit(base + 12u);
        visit(base + 16u);
        visit(base + 20u);
        visit(base + 28u);
        for (uint32_t glyph = 0; glyph < 256u; ++glyph) {
            const auto at = base + 36u + glyph * 20u;
            visit(at);
            visit(at + 4u);
            visit(at + 8u);
            visit(at + 12u);
            visit(at + 16u);
        }
        visit(base + 5156u);
        visit(base + 5160u);
        visit(base + 5164u);
    }
}

void put_i32(uint8_t* image, uint32_t offset, int32_t value) {
    const auto bits = static_cast<uint32_t>(value);
    image[offset] = static_cast<uint8_t>(bits);
    image[offset + 1] = static_cast<uint8_t>(bits >> 8);
    image[offset + 2] = static_cast<uint8_t>(bits >> 16);
    image[offset + 3] = static_cast<uint8_t>(bits >> 24);
}

void capture(const FontRig& handler, uint8_t* image) {
    std::memset(image, 0, kObjectBytes);
    each_value_word([&](uint32_t offset) { put_i32(image, offset, word_at(handler, offset)); });
}

void zero_glyphs(FontRig& handler) {
    for (auto& slot : fonts::font_words(handler.raw).slots) {
        for (auto& glyph : slot.glyphs) {
            glyph.width = 0;
            glyph.height = 0;
            glyph.extra = 0;
            glyph.y_origin = 0;
            glyph.surface = 0;
        }
    }
}

std::string bytes_of(const uint8_t* data, int count) {
    std::string text;
    for (int index = 0; index < count; ++index) {
        if (data[index] == 0)
            break;
        text.push_back(static_cast<char>(data[index]));
    }
    return text;
}

template <typename Change>
std::string
text_from_changes(const Change* changes, uint32_t first, uint32_t count, int8_t buffer) {
    std::string text;
    for (uint32_t index = 0; index < count; ++index) {
        const Change& change = changes[first + index];
        if (change.buffer != buffer)
            continue;
        if (change.offset >= text.size())
            text.resize(static_cast<std::size_t>(change.offset) + 1, '\0');
        text[static_cast<std::size_t>(change.offset)] = static_cast<char>(change.value);
    }
    const auto end = text.find('\0');
    if (end != std::string::npos)
        text.resize(end);
    return text;
}

template <typename Change>
void arm_changes(
    FontRig& handler, const Change* changes, uint32_t first, uint32_t count, int8_t buffer
) {
    for (uint32_t index = 0; index < count; ++index) {
        const Change& change = changes[first + index];
        if (change.buffer != buffer)
            continue;
        const auto found = locate(change.offset);
        if (!is_value(found.place))
            continue;
        if (byte_at(handler, change.offset) == change.value)
            set_byte(handler, change.offset, static_cast<uint8_t>(change.value ^ 0xffu));
    }
}

template <typename Change>
void expect_image(
    const FontRig& handler,
    const uint8_t* before,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int8_t buffer,
    bool check_unchanged
) {
    uint8_t after[kObjectBytes];
    capture(handler, after);
    std::vector<uint8_t> touched(kObjectBytes, 0);
    int mismatches = 0;
    for (uint32_t index = 0; index < count; ++index) {
        const Change& change = changes[first + index];
        if (change.buffer != buffer)
            continue;
        const auto found = locate(change.offset);
        if (found.place == Place::allow)
            continue;
        if (found.place == Place::none) {
            if (mismatches < 4) {
                std::fprintf(
                    stderr, "font case %s: offset %u is not a font field\n", g_case, change.offset
                );
            }
            ++mismatches;
            continue;
        }
        touched[change.offset] = 1;
        if (after[change.offset] != change.value) {
            if (mismatches < 4) {
                std::fprintf(
                    stderr,
                    "font case %s: offset %u got %u expected %u\n",
                    g_case,
                    change.offset,
                    after[change.offset],
                    change.value
                );
            }
            ++mismatches;
        }
    }
    if (check_unchanged) {
        each_value_word([&](uint32_t offset) {
            for (uint32_t byte = 0; byte < 4u; ++byte) {
                const auto at = offset + byte;
                if (touched[at] != 0)
                    continue;
                if (after[at] == before[at])
                    continue;
                if (mismatches < 4) {
                    std::fprintf(
                        stderr, "font case %s: offset %u changed to %u\n", g_case, at, after[at]
                    );
                }
                ++mismatches;
            }
        });
    }
    EXPECT(mismatches == 0);
}

enum StepKind {
    step_count,
    step_load,
    step_size,
    step_origin,
    step_blit,
    step_release,
    step_set_colour,
    step_clear_colour,
};

struct Step {
    int kind = 0;
    int32_t plain[6]{};
    int plain_count = 0;
    int32_t result = 0;
    bool check_path = false;
    bool check_sequence = false;
};

struct Stage {
    std::vector<Step> steps;
    std::size_t at = 0;
    bool live = true;
    std::string path;
    std::string directory;
    std::string file_name;
    const char* kern_text = nullptr;
    int kern_calls = 0;
    int expected_kern = 0;
    fonts::FontPictureHooks pictures{};
    fonts::FontTableHooks tables{};
};

Stage* g_stage = nullptr;
std::vector<char*> g_sequences;

struct ReleaseGuard {
    FontRig& handler;
    Stage& stage;

    ~ReleaseGuard() {
        stage.live = false;
        handler.pictures = nullptr;
        handler.tables = nullptr;
        if (g_stage == &stage)
            g_stage = nullptr;
    }
};

void note_sequence(char* sequence) {
    EXPECT(sequence != nullptr && sequence[0] == '\0');
    if (sequence == nullptr)
        return;
    for (char* seen : g_sequences) {
        if (seen == sequence)
            return;
    }
    g_sequences.push_back(sequence);
}

const Step* take_step(int kind) {
    if (g_stage == nullptr || !g_stage->live)
        return nullptr;
    if (g_stage->at >= g_stage->steps.size() || g_stage->steps[g_stage->at].kind != kind) {
        std::fprintf(stderr, "font case %s: unexpected call %d\n", g_case, kind);
        EXPECT(g_stage->at < g_stage->steps.size() && g_stage->steps[g_stage->at].kind == kind);
        return nullptr;
    }
    return &g_stage->steps[g_stage->at++];
}

int32_t on_count_frames(void*, const char* path, char* sequence, int32_t index) {
    const Step* step = take_step(step_count);
    if (step == nullptr)
        return 0;
    if (step->check_path)
        EXPECT(path != nullptr && g_stage->path == path);
    if (step->check_sequence)
        note_sequence(sequence);
    EXPECT(step->plain_count == 1 && index == step->plain[0]);
    return step->result;
}

int32_t on_load_frame(void*, const char* path, char* sequence, int32_t index) {
    const Step* step = take_step(step_load);
    if (step == nullptr)
        return 0;
    if (step->check_path)
        EXPECT(path != nullptr && g_stage->path == path);
    if (step->check_sequence)
        note_sequence(sequence);
    EXPECT(step->plain_count == 1 && index == step->plain[0]);
    return step->result;
}

void on_frame_size(void*, int32_t surface, int32_t* width, int32_t* height) {
    const Step* step = take_step(step_size);
    if (step == nullptr)
        return;
    EXPECT(step->plain_count == 1 && surface == step->plain[0]);
    *width = kFrameWidth;
    *height = kFrameHeight;
}

void on_frame_origin(void*, int32_t surface, int32_t* x, int32_t* y) {
    const Step* step = take_step(step_origin);
    if (step == nullptr)
        return;
    EXPECT(step->plain_count == 1 && surface == step->plain[0]);
    *x = kFrameOriginX;
    *y = kFrameOriginY;
}

void on_blit(
    void*, int32_t surface, int32_t x, int32_t y, int32_t width, int32_t height, int32_t mode
) {
    const Step* step = take_step(step_blit);
    if (step == nullptr)
        return;
    EXPECT(step->plain_count == 6);
    EXPECT(surface == step->plain[0]);
    EXPECT(x == step->plain[1]);
    EXPECT(y == step->plain[2]);
    EXPECT(width == step->plain[3]);
    EXPECT(height == step->plain[4]);
    EXPECT(mode == step->plain[5]);
}

void on_release_frame(void*, int32_t surface) {
    if (g_stage == nullptr || !g_stage->live)
        return;
    const Step* step = take_step(step_release);
    if (step == nullptr)
        return;
    EXPECT(step->plain_count == 1 && surface == step->plain[0]);
}

void on_set_colour(void*, int32_t channel, int32_t red, int32_t green, int32_t blue) {
    const Step* step = take_step(step_set_colour);
    if (step == nullptr)
        return;
    EXPECT(step->plain_count == 4);
    EXPECT(channel == step->plain[0]);
    EXPECT(red == step->plain[1]);
    EXPECT(green == step->plain[2]);
    EXPECT(blue == step->plain[3]);
}

void on_clear_colour(void*, int32_t channel) {
    const Step* step = take_step(step_clear_colour);
    if (step == nullptr)
        return;
    EXPECT(step->plain_count == 1 && channel == step->plain[0]);
}

const char* on_kerning(void*, const char* directory, const char* file_name) {
    EXPECT(directory != nullptr && g_stage->directory == directory);
    EXPECT(file_name != nullptr && g_stage->file_name == file_name);
    ++g_stage->kern_calls;
    return g_stage->kern_text;
}

void prepare(Stage& stage) {
    stage.pictures.context = &stage;
    stage.pictures.count_frames = on_count_frames;
    stage.pictures.load_frame = on_load_frame;
    stage.pictures.frame_size = on_frame_size;
    stage.pictures.frame_origin = on_frame_origin;
    stage.pictures.blit = on_blit;
    stage.pictures.release_frame = on_release_frame;
    stage.pictures.set_colour = on_set_colour;
    stage.pictures.clear_colour = on_clear_colour;
    stage.tables.context = &stage;
    stage.tables.read_kerning_text = on_kerning;
}

void finish_stage(const Stage& stage) {
    EXPECT(stage.at == stage.steps.size());
    EXPECT(stage.kern_calls == stage.expected_kern);
}

template <typename Call>
void add_plain(Stage& stage, const Call& call, int kind, bool want_path) {
    Step step;
    step.kind = kind;
    step.result = static_cast<int32_t>(static_cast<uint32_t>(call.result.offset));
    for (uint8_t index = 1; index < call.argument_count; ++index) {
        const int8_t buffer = call.arguments[index].buffer;
        if (buffer == -1) {
            if (step.plain_count < 6)
                step.plain[step.plain_count++] =
                    static_cast<int32_t>(static_cast<uint32_t>(call.arguments[index].offset));
        } else if (buffer == -3) {
            step.check_sequence = true;
        } else if (buffer >= 0 && want_path) {
            step.check_path = true;
        }
    }
    stage.steps.push_back(step);
}

template <typename Call>
void install_pair(SlotView slot, const Call& call) {
    const auto first = static_cast<unsigned>(call.arguments[1].offset) & 0xffu;
    const auto second = static_cast<unsigned>(call.arguments[2].offset) & 0xffu;
    const auto key = static_cast<uint16_t>((first << 8u) | second);
    auto& table = slot.store->hold_for(*slot.slot).table;
    table.pairs[key] = static_cast<int32_t>(static_cast<uint32_t>(call.result.offset));
    table.present = true;
    slot.table_open = true;
}

std::string kerning_text(int32_t tracking, int32_t numeral) {
    return "[Kerning Table]\n{\n\tTracking = " + std::to_string(tracking) +
           ";\n\tNumeralTracking = " + std::to_string(numeral) + ";\n}\n";
}

void check_layout() {
    EXPECT(kGlyphCount == fonts::glyphs_per_font);
    const auto surface = locate(61912);
    EXPECT(surface.place == Place::glyph_surface && surface.slot == 11 && surface.glyph == 255);
    const auto green = locate(5160);
    EXPECT(green.place == Place::green && green.slot == 0);
    const auto line = locate(5168);
    EXPECT(line.place == Place::line_height && line.slot == 1);
    const auto red = locate(5156);
    EXPECT(red.place == Place::red && red.slot == 0);
    const auto refs = locate(56788);
    EXPECT(refs.place == Place::references && refs.slot == 11);
}

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/text/tests/cases/fonts_test.txt"};

enum ConstructFontBuffer : int8_t { construct_font_handler, construct_font_out };

struct ConstructFontCase {
    const char* name{};
    oa::test::Ref object{};
    /// Index into construct_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into construct_font_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ConstructFontCalled : uint8_t { construct_font_calls_allocate };

inline const auto& construct_font_cases = reference_file.cases<ConstructFontCase, 1>("construct_font");
inline const auto& construct_font_changes = reference_file.changes<12443>("construct_font");
inline const auto& construct_font_calls = reference_file.calls<ConstructFontCalled, 1, 1>("construct_font");


enum DestroyFontBuffer : int8_t { destroy_font_handler, destroy_font_old, destroy_font_label, destroy_font_table };

struct DestroyFontCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t handler_references{};
    int32_t handler_first_code{};
    int32_t handler_line_height{};
    int32_t handler_extra_spacing{};
    int32_t handler_frame_count{};
    oa::test::Ref handler_name{};
    oa::test::Ref handler_kerning{};
    oa::test::Ref handler_directory{};
    oa::test::Ref handler_pictures{};
    int32_t handler_current{};
    int32_t handler_red{};
    int32_t handler_green{};
    int32_t handler_blue{};
    int32_t handler_slot11_references{};
    oa::test::Ref handler_slot11_name{};
    int32_t handler_surface0{};
    uint8_t old_c0{};
    uint8_t old_c1{};
    uint8_t old_c2{};
    uint8_t old_c3{};
    uint8_t label_c0{};
    uint8_t label_c1{};
    uint8_t label_c2{};
    uint8_t label_c3{};
    /// Index into destroy_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_font_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DestroyFontCalled : uint8_t { destroy_font_calls_release, destroy_font_calls_drop_table };

inline const auto& destroy_font_cases = reference_file.cases<DestroyFontCase, 2>("destroy_font");
inline const auto& destroy_font_changes = reference_file.changes<28>("destroy_font");
inline const auto& destroy_font_calls = reference_file.calls<DestroyFontCalled, 1, 5>("destroy_font");


enum SetFontDirectoryBuffer : int8_t { set_font_directory_handler, set_font_directory_path, set_font_directory_out, set_font_directory_old };

struct SetFontDirectoryCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref given{};
    oa::test::Ref handler_directory{};
    uint8_t path_c0{};
    uint8_t path_c1{};
    uint8_t path_c2{};
    uint8_t path_c3{};
    uint8_t path_c4{};
    uint8_t path_c5{};
    uint8_t old_c0{};
    /// Index into set_font_directory_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_font_directory_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SetFontDirectoryCalled : uint8_t { set_font_directory_calls_allocate, set_font_directory_calls_release };

inline const auto& set_font_directory_cases = reference_file.cases<SetFontDirectoryCase, 2>("set_font_directory");
inline const auto& set_font_directory_changes = reference_file.changes<7>("set_font_directory");
inline const auto& set_font_directory_calls = reference_file.calls<SetFontDirectoryCalled, 1, 2>("set_font_directory");


enum DrawFontTextBuffer : int8_t { draw_font_text_handler, draw_font_text_chars, draw_font_text_image, draw_font_text_methods, draw_font_text_table };

struct DrawFontTextCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t pen_x{};
    int32_t pen_y{};
    int32_t index{};
    oa::test::Ref line{};
    int32_t count{};
    int32_t handler_references{};
    int32_t handler_first_code{};
    int32_t handler_line_height{};
    int32_t handler_extra_spacing{};
    int32_t handler_frame_count{};
    oa::test::Ref handler_name{};
    oa::test::Ref handler_kerning{};
    oa::test::Ref handler_directory{};
    oa::test::Ref handler_pictures{};
    int32_t handler_current{};
    int32_t handler_red{};
    int32_t handler_green{};
    int32_t handler_blue{};
    int32_t handler_slot11_references{};
    oa::test::Ref handler_slot11_name{};
    int32_t handler_width_a{};
    int32_t handler_height_a{};
    int32_t handler_extra_a{};
    int32_t handler_surface_a{};
    int32_t handler_width_sp{};
    int32_t handler_height_sp{};
    int32_t handler_extra_sp{};
    int32_t handler_surface_sp{};
    int32_t handler_width_b{};
    int32_t handler_height_b{};
    int32_t handler_extra_b{};
    int32_t handler_surface_b{};
    int32_t handler_width_z{};
    int32_t handler_height_z{};
    int32_t handler_extra_z{};
    int32_t handler_surface_z{};
    uint8_t chars_b0{};
    uint8_t chars_b1{};
    uint8_t chars_b2{};
    uint8_t chars_b3{};
    oa::test::Ref image_vt{};
    uint32_t methods_load_frame{};
    uint32_t methods_release_frame{};
    uint32_t methods_frame_size{};
    uint32_t methods_frame_origin{};
    uint32_t methods_blit{};
    uint32_t methods_count_frames{};
    uint32_t methods_set_colour{};
    uint32_t methods_clear_colour{};
    /// Index into draw_font_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawFontTextCalled : uint8_t { draw_font_text_calls_blit, draw_font_text_calls_pair };

inline const auto& draw_font_text_cases = reference_file.cases<DrawFontTextCase, 9>("draw_font_text");
inline const auto& draw_font_text_calls = reference_file.calls<DrawFontTextCalled, 7, 9>("draw_font_text");


enum FindFontBuffer : int8_t { find_font_handler, find_font_query, find_font_label, find_font_other, find_font_dir, find_font_pathbuf, find_font_namebuf, find_font_kern, find_font_image, find_font_methods };

struct FindFontCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref file_name{};
    uint32_t colour{};
    int32_t handler_s0_references{};
    oa::test::Ref handler_s0_name{};
    int32_t handler_s0_red{};
    int32_t handler_s0_green{};
    int32_t handler_s0_blue{};
    int32_t handler_s1_references{};
    oa::test::Ref handler_s1_name{};
    int32_t handler_s1_red{};
    int32_t handler_s1_green{};
    int32_t handler_s1_blue{};
    int32_t handler_s2_references{};
    oa::test::Ref handler_s2_name{};
    int32_t handler_s2_red{};
    int32_t handler_s2_green{};
    int32_t handler_s2_blue{};
    int32_t handler_s3_references{};
    oa::test::Ref handler_s3_name{};
    int32_t handler_s3_red{};
    int32_t handler_s3_green{};
    int32_t handler_s3_blue{};
    int32_t handler_s4_references{};
    oa::test::Ref handler_s4_name{};
    int32_t handler_s4_red{};
    int32_t handler_s4_green{};
    int32_t handler_s4_blue{};
    int32_t handler_s5_references{};
    oa::test::Ref handler_s5_name{};
    int32_t handler_s5_red{};
    int32_t handler_s5_green{};
    int32_t handler_s5_blue{};
    int32_t handler_s6_references{};
    oa::test::Ref handler_s6_name{};
    int32_t handler_s6_red{};
    int32_t handler_s6_green{};
    int32_t handler_s6_blue{};
    int32_t handler_s7_references{};
    oa::test::Ref handler_s7_name{};
    int32_t handler_s7_red{};
    int32_t handler_s7_green{};
    int32_t handler_s7_blue{};
    int32_t handler_s8_references{};
    oa::test::Ref handler_s8_name{};
    int32_t handler_s8_red{};
    int32_t handler_s8_green{};
    int32_t handler_s8_blue{};
    int32_t handler_s9_references{};
    oa::test::Ref handler_s9_name{};
    int32_t handler_s9_red{};
    int32_t handler_s9_green{};
    int32_t handler_s9_blue{};
    int32_t handler_s10_references{};
    oa::test::Ref handler_s10_name{};
    int32_t handler_s10_red{};
    int32_t handler_s10_green{};
    int32_t handler_s10_blue{};
    int32_t handler_s11_references{};
    oa::test::Ref handler_s11_name{};
    int32_t handler_s11_red{};
    int32_t handler_s11_green{};
    int32_t handler_s11_blue{};
    oa::test::Ref handler_directory{};
    oa::test::Ref handler_pictures{};
    int32_t handler_first_code{};
    uint8_t query_c0{};
    uint8_t query_c1{};
    uint8_t query_c2{};
    uint8_t query_c3{};
    uint8_t query_c4{};
    uint8_t query_c5{};
    uint8_t query_c6{};
    uint8_t query_c7{};
    uint8_t label_c0{};
    uint8_t label_c1{};
    uint8_t label_c2{};
    uint8_t label_c3{};
    uint8_t label_c4{};
    uint8_t label_c5{};
    uint8_t label_c6{};
    uint8_t label_c7{};
    uint8_t other_c0{};
    uint8_t other_c1{};
    uint8_t other_c2{};
    uint8_t other_c3{};
    uint8_t other_c4{};
    uint8_t other_c5{};
    uint8_t other_c6{};
    uint8_t other_c7{};
    uint8_t dir_c0{};
    uint8_t dir_c1{};
    uint8_t dir_c2{};
    uint8_t dir_c3{};
    uint8_t dir_c4{};
    uint8_t dir_c5{};
    uint8_t dir_c6{};
    uint8_t dir_c7{};
    uint8_t kern_flag{};
    oa::test::Ref image_vt{};
    uint32_t methods_load_frame{};
    uint32_t methods_release_frame{};
    uint32_t methods_frame_size{};
    uint32_t methods_frame_origin{};
    uint32_t methods_blit{};
    uint32_t methods_count_frames{};
    uint32_t methods_set_colour{};
    uint32_t methods_clear_colour{};
    int32_t result{};
    /// Index into find_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into find_font_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FindFontCalled : uint8_t { find_font_calls_allocate, find_font_calls_release, find_font_calls_open_kerning, find_font_calls_drop_table, find_font_calls_count_frames, find_font_calls_load_frame, find_font_calls_frame_size, find_font_calls_frame_origin, find_font_calls_set_colour, find_font_calls_clear_colour };

inline const auto& find_font_cases = reference_file.cases<FindFontCase, 8>("find_font");
inline const auto& find_font_changes = reference_file.changes<42>("find_font");
inline const auto& find_font_calls = reference_file.calls<FindFontCalled, 5, 13>("find_font");


enum LoadFontGlyphsBuffer : int8_t { load_font_glyphs_handler, load_font_glyphs_label, load_font_glyphs_dir, load_font_glyphs_pathbuf, load_font_glyphs_namebuf, load_font_glyphs_kern, load_font_glyphs_image, load_font_glyphs_methods };

struct LoadFontGlyphsCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref file_name{};
    int32_t index{};
    int32_t handler_references{};
    int32_t handler_first_code{};
    int32_t handler_line_height{};
    int32_t handler_extra_spacing{};
    int32_t handler_frame_count{};
    oa::test::Ref handler_name{};
    oa::test::Ref handler_kerning{};
    oa::test::Ref handler_directory{};
    oa::test::Ref handler_pictures{};
    int32_t handler_current{};
    int32_t handler_red{};
    int32_t handler_green{};
    int32_t handler_blue{};
    int32_t handler_slot11_references{};
    oa::test::Ref handler_slot11_name{};
    uint8_t label_c0{};
    uint8_t label_c1{};
    uint8_t label_c2{};
    uint8_t label_c3{};
    uint8_t label_c4{};
    uint8_t label_c5{};
    uint8_t label_c6{};
    uint8_t label_c7{};
    uint8_t dir_c0{};
    uint8_t dir_c1{};
    uint8_t dir_c2{};
    uint8_t dir_c3{};
    uint8_t dir_c4{};
    uint8_t dir_c5{};
    uint8_t dir_c6{};
    uint8_t dir_c7{};
    uint8_t kern_flag{};
    int32_t kern_tracking{};
    int32_t kern_numeral{};
    oa::test::Ref image_vt{};
    uint32_t methods_load_frame{};
    uint32_t methods_release_frame{};
    uint32_t methods_frame_size{};
    uint32_t methods_frame_origin{};
    uint32_t methods_blit{};
    uint32_t methods_count_frames{};
    uint32_t methods_set_colour{};
    uint32_t methods_clear_colour{};
    /// Index into load_font_glyphs_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_font_glyphs_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadFontGlyphsCalled : uint8_t { load_font_glyphs_calls_allocate, load_font_glyphs_calls_release, load_font_glyphs_calls_open_kerning, load_font_glyphs_calls_drop_table, load_font_glyphs_calls_count_frames, load_font_glyphs_calls_load_frame, load_font_glyphs_calls_frame_size, load_font_glyphs_calls_frame_origin };

inline const auto& load_font_glyphs_cases = reference_file.cases<LoadFontGlyphsCase, 7>("load_font_glyphs");
inline const auto& load_font_glyphs_changes = reference_file.changes<1770>("load_font_glyphs");
inline const auto& load_font_glyphs_calls = reference_file.calls<LoadFontGlyphsCalled, 4, 1035>("load_font_glyphs");


enum FontHeightBuffer : int8_t { font_height_handler };

struct FontHeightCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t index{};
    int32_t handler_current{};
    int32_t handler_slot0_line{};
    int32_t handler_slot0_references{};
    int32_t handler_slot11_line{};
    int32_t handler_slot11_references{};
    int32_t result{};
};

inline const auto& font_height_cases = reference_file.cases<FontHeightCase, 8>("font_height");


enum LoadFontBuffer : int8_t { load_font_handler, load_font_label, load_font_dir, load_font_pathbuf, load_font_namebuf, load_font_kern };

struct LoadFontCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref file_name{};
    int32_t handler_references{};
    int32_t handler_first_code{};
    int32_t handler_line_height{};
    int32_t handler_extra_spacing{};
    int32_t handler_frame_count{};
    oa::test::Ref handler_name{};
    oa::test::Ref handler_kerning{};
    oa::test::Ref handler_directory{};
    oa::test::Ref handler_pictures{};
    int32_t handler_current{};
    int32_t handler_red{};
    int32_t handler_green{};
    int32_t handler_blue{};
    int32_t handler_slot11_references{};
    oa::test::Ref handler_slot11_name{};
    uint32_t handler_methods{};
    uint8_t label_c0{};
    uint8_t label_c1{};
    uint8_t label_c2{};
    uint8_t label_c3{};
    uint8_t label_c4{};
    uint8_t label_c5{};
    uint8_t label_c6{};
    uint8_t label_c7{};
    uint8_t dir_c0{};
    uint8_t dir_c1{};
    uint8_t dir_c2{};
    uint8_t dir_c3{};
    uint8_t dir_c4{};
    uint8_t dir_c5{};
    uint8_t dir_c6{};
    uint8_t dir_c7{};
    uint8_t kern_flag{};
    int32_t result{};
    /// Index into load_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_font_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadFontCalled : uint8_t { load_font_calls_allocate, load_font_calls_release, load_font_calls_open_kerning, load_font_calls_drop_table };

inline const auto& load_font_cases = reference_file.cases<LoadFontCase, 2>("load_font");
inline const auto& load_font_changes = reference_file.changes<21>("load_font");
inline const auto& load_font_calls = reference_file.calls<LoadFontCalled, 3, 5>("load_font");


enum ReleaseFontBuffer : int8_t { release_font_handler };

struct ReleaseFontCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t index{};
    int32_t handler_line_height{};
    int32_t handler_extra_spacing{};
    int32_t handler_first_code{};
    int32_t handler_frame_count{};
    int32_t handler_references{};
    int32_t handler_current{};
    int32_t handler_width_a{};
    /// Index into release_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& release_font_cases = reference_file.cases<ReleaseFontCase, 4>("release_font");
inline const auto& release_font_changes = reference_file.changes<27>("release_font");


enum SelectFontBeforeBuffer : int8_t { select_font_before_storage };

struct SelectFontBeforeCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t index{};
    int32_t storage_current{};
    int32_t storage_slot0_references{};
};

inline const auto& select_font_before_cases = reference_file.cases<SelectFontBeforeCase, 1>("select_font_before");


enum SelectFontBuffer : int8_t { select_font_handler };

struct SelectFontCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t index{};
    int32_t handler_current{};
    int32_t handler_slot0_references{};
    int32_t handler_slot11_references{};
    /// Index into select_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& select_font_cases = reference_file.cases<SelectFontCase, 6>("select_font");
inline const auto& select_font_changes = reference_file.changes<9>("select_font");


enum WrapFontPairBuffer : int8_t { wrap_font_pair_handler, wrap_font_pair_text, wrap_font_pair_table };

struct WrapFontPairCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t width{};
    oa::test::Ref line{};
    int32_t index{};
    int32_t handler_references{};
    int32_t handler_first_code{};
    int32_t handler_current{};
    int32_t handler_width_a{};
    int32_t handler_extra_a{};
    int32_t handler_width_sp{};
    int32_t handler_extra_sp{};
    int32_t handler_width_b{};
    int32_t handler_extra_b{};
    int32_t handler_width_nl{};
    int32_t handler_extra_nl{};
    oa::test::Ref handler_kerning{};
    uint8_t text_b0{};
    uint8_t text_b1{};
    uint8_t text_b2{};
    uint8_t text_b3{};
    uint8_t text_b4{};
    int32_t result{};
    /// Index into wrap_font_pair_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WrapFontPairCalled : uint8_t { wrap_font_pair_calls_pair };

inline const auto& wrap_font_pair_cases = reference_file.cases<WrapFontPairCase, 1>("wrap_font_pair");
inline const auto& wrap_font_pair_calls = reference_file.calls<WrapFontPairCalled, 3, 1>("wrap_font_pair");


enum WrapFontLineBuffer : int8_t { wrap_font_line_handler, wrap_font_line_text };

struct WrapFontLineCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t width{};
    oa::test::Ref line{};
    int32_t index{};
    int32_t handler_references{};
    int32_t handler_first_code{};
    int32_t handler_current{};
    int32_t handler_width_a{};
    int32_t handler_extra_a{};
    int32_t handler_width_sp{};
    int32_t handler_extra_sp{};
    int32_t handler_width_b{};
    int32_t handler_extra_b{};
    int32_t handler_width_nl{};
    int32_t handler_extra_nl{};
    uint8_t text_b0{};
    uint8_t text_b1{};
    uint8_t text_b2{};
    uint8_t text_b3{};
    uint8_t text_b4{};
    int32_t result{};
    /// Index into wrap_font_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& wrap_font_line_cases = reference_file.cases<WrapFontLineCase, 12>("wrap_font_line");
inline const auto& wrap_font_line_changes = reference_file.changes<1>("wrap_font_line");


// clang-format on

void check_construct() {
    for (const auto& item : construct_font_cases) {
        g_case = item.name;
        FontRig handler;
        int mismatches = 0;
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const auto& change = construct_font_changes[item.first_change + index];
            if (change.buffer != construct_font_handler)
                continue;
            const auto found = locate(change.offset);
            if (found.place == Place::allow)
                continue;
            if (!is_value(found.place) || byte_at(handler, change.offset) != change.value) {
                if (mismatches < 4) {
                    std::fprintf(
                        stderr,
                        "font case %s: offset %u got %u expected %u\n",
                        g_case,
                        change.offset,
                        is_value(found.place) ? byte_at(handler, change.offset) : 0u,
                        change.value
                    );
                }
                ++mismatches;
            }
        }
        EXPECT(mismatches == 0);
        EXPECT(handler.directory.empty());
        const auto& call = construct_font_calls[item.first_call];
        EXPECT(call.argument_count == 1);
        EXPECT(
            static_cast<int32_t>(handler.directory.size() + 1) ==
            static_cast<int32_t>(call.arguments[0].offset)
        );
        const auto written = text_from_changes(
            construct_font_changes, item.first_change, item.change_count, construct_font_out
        );
        EXPECT(written.empty());
    }
}

void check_destroy() {
    for (const auto& item : destroy_font_cases) {
        g_case = item.name;
        FontRig handler;
        Stage stage;
        prepare(stage);
        ReleaseGuard guard{handler, stage};
        g_stage = &stage;
        const uint8_t old_bytes[] = {item.old_c0, item.old_c1, item.old_c2, item.old_c3};
        const uint8_t label_bytes[] = {item.label_c0, item.label_c1, item.label_c2, item.label_c3};
        handler.directory = bytes_of(old_bytes, 4);
        handler.slots[0].references = item.handler_references;
        handler.slots[0].first_code = item.handler_first_code;
        handler.slots[0].line_height = item.handler_line_height;
        handler.slots[0].extra_spacing = item.handler_extra_spacing;
        handler.slots[0].frame_count = item.handler_frame_count;
        handler.current = item.handler_current;
        handler.slots[0].red = item.handler_red;
        handler.slots[0].green = item.handler_green;
        handler.slots[0].blue = item.handler_blue;
        handler.slots[11].references = item.handler_slot11_references;
        if (item.handler_name.buffer >= 0)
            handler.slots[0].name = bytes_of(label_bytes, 4);
        if (item.handler_kerning.buffer >= 0)
            handler.slots[0].table_open = true;
        arm_changes(
            handler,
            destroy_font_changes,
            item.first_change,
            item.change_count,
            destroy_font_handler
        );
        uint8_t before[kObjectBytes];
        capture(handler, before);
        handler.destroy();
        expect_image(
            handler,
            before,
            destroy_font_changes,
            item.first_change,
            item.change_count,
            destroy_font_handler,
            true
        );
        EXPECT(handler.directory.empty());
        EXPECT(handler.slots[0].name.empty());
        EXPECT(!handler.slots[0].table_open);
        EXPECT(handler.pictures == nullptr);
        EXPECT(item.call_count == 0 || destroy_font_calls[item.first_call].argument_count >= 1);
    }
}

void check_directory() {
    for (const auto& item : set_font_directory_cases) {
        g_case = item.name;
        FontRig handler;
        handler.directory =
            item.old_c0 == 0 ? std::string() : std::string(1, static_cast<char>(item.old_c0));
        const char* given = nullptr;
        std::string path;
        if (item.given.buffer >= 0) {
            const uint8_t bytes[] = {
                item.path_c0, item.path_c1, item.path_c2, item.path_c3, item.path_c4, item.path_c5
            };
            path = bytes_of(bytes, 6);
            given = path.c_str();
        }
        uint8_t before[kObjectBytes];
        capture(handler, before);
        handler.set_directory(given);
        expect_image(
            handler,
            before,
            set_font_directory_changes,
            item.first_change,
            item.change_count,
            set_font_directory_handler,
            true
        );
        if (item.given.buffer < 0) {
            const auto kept =
                item.old_c0 == 0 ? std::string() : std::string(1, static_cast<char>(item.old_c0));
            EXPECT(handler.directory == kept);
            EXPECT(item.call_count == 0);
        } else {
            const auto written = text_from_changes(
                set_font_directory_changes,
                item.first_change,
                item.change_count,
                set_font_directory_out
            );
            EXPECT(handler.directory == written);
            EXPECT(item.call_count >= 1u);
            const auto& allocated = set_font_directory_calls[item.first_call + item.call_count - 1];
            EXPECT(
                static_cast<int32_t>(handler.directory.size() + 1) ==
                static_cast<int32_t>(allocated.arguments[0].offset)
            );
        }
    }
}

void check_height() {
    for (const auto& item : font_height_cases) {
        g_case = item.name;
        FontRig handler;
        handler.current = item.handler_current;
        handler.slots[0].line_height = item.handler_slot0_line;
        handler.slots[0].references = item.handler_slot0_references;
        handler.slots[11].line_height = item.handler_slot11_line;
        handler.slots[11].references = item.handler_slot11_references;
        EXPECT(handler.height(item.index) == item.result);
        EXPECT(handler.current == item.handler_current);
        EXPECT(handler.slots[0].references == item.handler_slot0_references);
        EXPECT(handler.slots[11].references == item.handler_slot11_references);
    }
}

void check_select() {
    for (const auto& item : select_font_cases) {
        g_case = item.name;
        FontRig handler;
        handler.current = item.handler_current;
        handler.slots[0].references = item.handler_slot0_references;
        handler.slots[11].references = item.handler_slot11_references;
        uint8_t before[kObjectBytes];
        capture(handler, before);
        handler.set_active(item.index);
        expect_image(
            handler,
            before,
            select_font_changes,
            item.first_change,
            item.change_count,
            select_font_handler,
            true
        );
    }
    for (const auto& item : select_font_before_cases) {
        g_case = item.name;
        FontRig handler;
        handler.current = item.storage_current;
        handler.slots[0].references = item.storage_slot0_references;
        handler.set_active(item.index);
        EXPECT(handler.current == item.storage_current);
    }
}

void check_release() {
    for (const auto& item : release_font_cases) {
        g_case = item.name;
        FontRig handler;
        handler.slots[0].line_height = item.handler_line_height;
        handler.slots[0].extra_spacing = item.handler_extra_spacing;
        handler.slots[0].first_code = item.handler_first_code;
        handler.slots[0].frame_count = item.handler_frame_count;
        handler.slots[0].references = item.handler_references;
        handler.current = item.handler_current;
        handler.slots[0].glyphs[0x41].width = item.handler_width_a;
        arm_changes(
            handler,
            release_font_changes,
            item.first_change,
            item.change_count,
            release_font_handler
        );
        uint8_t before[kObjectBytes];
        capture(handler, before);
        handler.release(item.index);
        expect_image(
            handler,
            before,
            release_font_changes,
            item.first_change,
            item.change_count,
            release_font_handler,
            true
        );
    }
}

void set_wrap_glyphs(
    SlotView slot,
    int32_t width_a,
    int32_t extra_a,
    int32_t width_sp,
    int32_t extra_sp,
    int32_t width_b,
    int32_t extra_b,
    int32_t width_nl,
    int32_t extra_nl
) {
    slot.glyphs[0x41].width = width_a;
    slot.glyphs[0x41].extra = extra_a;
    slot.glyphs[0x20].width = width_sp;
    slot.glyphs[0x20].extra = extra_sp;
    slot.glyphs[0x42].width = width_b;
    slot.glyphs[0x42].extra = extra_b;
    slot.glyphs[0x0a].width = width_nl;
    slot.glyphs[0x0a].extra = extra_nl;
}

template <typename Change>
void expect_text(char* text, const Change* changes, uint32_t first, uint32_t count, int8_t buffer) {
    for (uint32_t index = 0; index < count; ++index) {
        const Change& change = changes[first + index];
        if (change.buffer != buffer)
            continue;
        EXPECT(static_cast<uint8_t>(text[change.offset]) == change.value);
    }
}

void check_wrap() {
    for (const auto& item : wrap_font_line_cases) {
        g_case = item.name;
        FontRig handler;
        handler.slots[0].references = item.handler_references;
        handler.slots[0].first_code = item.handler_first_code;
        handler.current = item.handler_current;
        set_wrap_glyphs(
            handler.slots[0],
            item.handler_width_a,
            item.handler_extra_a,
            item.handler_width_sp,
            item.handler_extra_sp,
            item.handler_width_b,
            item.handler_extra_b,
            item.handler_width_nl,
            item.handler_extra_nl
        );
        char text[8] = {};
        text[0] = static_cast<char>(item.text_b0);
        text[1] = static_cast<char>(item.text_b1);
        text[2] = static_cast<char>(item.text_b2);
        text[3] = static_cast<char>(item.text_b3);
        text[4] = static_cast<char>(item.text_b4);
        char* line = item.line.buffer < 0 ? nullptr : text;
        const auto lines = handler.wrap_line(item.width, line, item.index);
        EXPECT(lines == item.result);
        if (line != nullptr) {
            expect_text(
                text,
                wrap_font_line_changes,
                item.first_change,
                item.change_count,
                wrap_font_line_text
            );
        }
    }
    for (const auto& item : wrap_font_pair_cases) {
        g_case = item.name;
        FontRig handler;
        handler.slots[0].references = item.handler_references;
        handler.slots[0].first_code = item.handler_first_code;
        handler.current = item.handler_current;
        set_wrap_glyphs(
            handler.slots[0],
            item.handler_width_a,
            item.handler_extra_a,
            item.handler_width_sp,
            item.handler_extra_sp,
            item.handler_width_b,
            item.handler_extra_b,
            item.handler_width_nl,
            item.handler_extra_nl
        );
        for (uint32_t index = 0; index < item.call_count; ++index)
            install_pair(handler.slots[0], wrap_font_pair_calls[item.first_call + index]);
        char text[8] = {};
        text[0] = static_cast<char>(item.text_b0);
        text[1] = static_cast<char>(item.text_b1);
        text[2] = static_cast<char>(item.text_b2);
        text[3] = static_cast<char>(item.text_b3);
        text[4] = static_cast<char>(item.text_b4);
        const auto lines = handler.wrap_line(item.width, text, item.index);
        EXPECT(lines == item.result);
    }
}

void check_draw() {
    for (const auto& item : draw_font_text_cases) {
        g_case = item.name;
        FontRig handler;
        Stage stage;
        prepare(stage);
        ReleaseGuard guard{handler, stage};
        g_stage = &stage;
        handler.slots[0].references = item.handler_references;
        handler.slots[0].first_code = item.handler_first_code;
        handler.slots[0].line_height = item.handler_line_height;
        handler.slots[0].extra_spacing = item.handler_extra_spacing;
        handler.slots[0].frame_count = item.handler_frame_count;
        handler.current = item.handler_current;
        handler.slots[0].red = item.handler_red;
        handler.slots[0].green = item.handler_green;
        handler.slots[0].blue = item.handler_blue;
        handler.slots[11].references = item.handler_slot11_references;
        auto slot = handler.slots[0];
        slot.glyphs[0x41].width = item.handler_width_a;
        slot.glyphs[0x41].height = item.handler_height_a;
        slot.glyphs[0x41].extra = item.handler_extra_a;
        slot.glyphs[0x41].surface = item.handler_surface_a;
        slot.glyphs[0x20].width = item.handler_width_sp;
        slot.glyphs[0x20].height = item.handler_height_sp;
        slot.glyphs[0x20].extra = item.handler_extra_sp;
        slot.glyphs[0x20].surface = item.handler_surface_sp;
        slot.glyphs[0x42].width = item.handler_width_b;
        slot.glyphs[0x42].height = item.handler_height_b;
        slot.glyphs[0x42].extra = item.handler_extra_b;
        slot.glyphs[0x42].surface = item.handler_surface_b;
        slot.glyphs[0].width = item.handler_width_z;
        slot.glyphs[0].height = item.handler_height_z;
        slot.glyphs[0].extra = item.handler_extra_z;
        slot.glyphs[0].surface = item.handler_surface_z;
        if (item.handler_pictures.buffer >= 0)
            handler.pictures = &stage.pictures;
        for (uint32_t index = 0; index < item.call_count; ++index) {
            const auto& call = draw_font_text_calls[item.first_call + index];
            if (call.called == draw_font_text_calls_pair)
                install_pair(slot, call);
            else if (call.called == draw_font_text_calls_blit)
                add_plain(stage, call, step_blit, false);
        }
        char text[8] = {};
        text[0] = static_cast<char>(item.chars_b0);
        text[1] = static_cast<char>(item.chars_b1);
        text[2] = static_cast<char>(item.chars_b2);
        text[3] = static_cast<char>(item.chars_b3);
        handler.draw_text(item.pen_x, item.pen_y, item.index, text, item.count);
        finish_stage(stage);
    }
}

void take_glyph_calls(Stage& stage, const LoadFontGlyphsCase& item) {
    for (uint32_t index = 0; index < item.call_count; ++index) {
        const auto& call = load_font_glyphs_calls[item.first_call + index];
        switch (call.called) {
        case load_font_glyphs_calls_open_kerning:
            ++stage.expected_kern;
            break;
        case load_font_glyphs_calls_count_frames:
            add_plain(stage, call, step_count, true);
            break;
        case load_font_glyphs_calls_load_frame:
            add_plain(stage, call, step_load, true);
            break;
        case load_font_glyphs_calls_frame_size:
            add_plain(stage, call, step_size, false);
            break;
        case load_font_glyphs_calls_frame_origin:
            add_plain(stage, call, step_origin, false);
            break;
        default:
            break;
        }
    }
}

void check_glyphs() {
    for (const auto& item : load_font_glyphs_cases) {
        g_case = item.name;
        FontRig handler;
        Stage stage;
        prepare(stage);
        ReleaseGuard guard{handler, stage};
        g_stage = &stage;
        zero_glyphs(handler);
        const uint8_t label_bytes[] = {
            item.label_c0,
            item.label_c1,
            item.label_c2,
            item.label_c3,
            item.label_c4,
            item.label_c5,
            item.label_c6,
            item.label_c7
        };
        const uint8_t dir_bytes[] = {
            item.dir_c0,
            item.dir_c1,
            item.dir_c2,
            item.dir_c3,
            item.dir_c4,
            item.dir_c5,
            item.dir_c6,
            item.dir_c7
        };
        stage.file_name = bytes_of(label_bytes, 8);
        stage.directory = bytes_of(dir_bytes, 8);
        handler.directory = stage.directory;
        auto slot = handler.slots[static_cast<std::size_t>(item.index)];
        slot.references = item.handler_references;
        slot.first_code = item.handler_first_code;
        slot.line_height = item.handler_line_height;
        slot.extra_spacing = item.handler_extra_spacing;
        slot.frame_count = item.handler_frame_count;
        handler.current = item.handler_current;
        slot.red = item.handler_red;
        slot.green = item.handler_green;
        slot.blue = item.handler_blue;
        handler.slots[11].references = item.handler_slot11_references;
        handler.tables = &stage.tables;
        if (item.handler_pictures.buffer >= 0)
            handler.pictures = &stage.pictures;
        const auto kern = item.kern_flag == 0 ? std::string()
                                              : kerning_text(item.kern_tracking, item.kern_numeral);
        stage.kern_text = item.kern_flag == 0 ? nullptr : kern.c_str();
        take_glyph_calls(stage, item);
        stage.path = text_from_changes(
            load_font_glyphs_changes, item.first_change, item.change_count, load_font_glyphs_pathbuf
        );
        if (stage.path.empty())
            stage.path = stage.directory + stage.file_name;
        arm_changes(
            handler,
            load_font_glyphs_changes,
            item.first_change,
            item.change_count,
            load_font_glyphs_handler
        );
        uint8_t before[kObjectBytes];
        capture(handler, before);
        handler.load_glyphs(stage.file_name.c_str(), item.index);
        expect_image(
            handler,
            before,
            load_font_glyphs_changes,
            item.first_change,
            item.change_count,
            load_font_glyphs_handler,
            true
        );
        finish_stage(stage);
        EXPECT(slot.name == stage.file_name);
        EXPECT(slot.table_open == (item.kern_flag != 0));
        EXPECT(handler.directory == stage.directory);
    }
}

void take_find_calls(Stage& stage, const FindFontCase& item) {
    for (uint32_t index = 0; index < item.call_count; ++index) {
        const auto& call = find_font_calls[item.first_call + index];
        switch (call.called) {
        case find_font_calls_open_kerning:
            ++stage.expected_kern;
            break;
        case find_font_calls_count_frames:
            add_plain(stage, call, step_count, true);
            break;
        case find_font_calls_load_frame:
            add_plain(stage, call, step_load, true);
            break;
        case find_font_calls_frame_size:
            add_plain(stage, call, step_size, false);
            break;
        case find_font_calls_frame_origin:
            add_plain(stage, call, step_origin, false);
            break;
        case find_font_calls_set_colour:
            add_plain(stage, call, step_set_colour, false);
            break;
        case find_font_calls_clear_colour:
            add_plain(stage, call, step_clear_colour, false);
            break;
        default:
            break;
        }
    }
}

void check_find() {
    for (const auto& item : find_font_cases) {
        g_case = item.name;
        FontRig handler;
        Stage stage;
        prepare(stage);
        ReleaseGuard guard{handler, stage};
        g_stage = &stage;
        zero_glyphs(handler);
        const uint8_t query_bytes[] = {
            item.query_c0,
            item.query_c1,
            item.query_c2,
            item.query_c3,
            item.query_c4,
            item.query_c5,
            item.query_c6,
            item.query_c7
        };
        const uint8_t label_bytes[] = {
            item.label_c0,
            item.label_c1,
            item.label_c2,
            item.label_c3,
            item.label_c4,
            item.label_c5,
            item.label_c6,
            item.label_c7
        };
        const uint8_t other_bytes[] = {
            item.other_c0,
            item.other_c1,
            item.other_c2,
            item.other_c3,
            item.other_c4,
            item.other_c5,
            item.other_c6,
            item.other_c7
        };
        const uint8_t dir_bytes[] = {
            item.dir_c0,
            item.dir_c1,
            item.dir_c2,
            item.dir_c3,
            item.dir_c4,
            item.dir_c5,
            item.dir_c6,
            item.dir_c7
        };
        const auto label = bytes_of(label_bytes, 8);
        const auto other = bytes_of(other_bytes, 8);
        stage.directory = bytes_of(dir_bytes, 8);
        stage.file_name = item.file_name.buffer >= 0 ? bytes_of(query_bytes, 8) : label;
        handler.directory = stage.directory;
        handler.slots[0].first_code = item.handler_first_code;
        const int32_t refs[12] = {
            item.handler_s0_references,
            item.handler_s1_references,
            item.handler_s2_references,
            item.handler_s3_references,
            item.handler_s4_references,
            item.handler_s5_references,
            item.handler_s6_references,
            item.handler_s7_references,
            item.handler_s8_references,
            item.handler_s9_references,
            item.handler_s10_references,
            item.handler_s11_references
        };
        const int8_t names[12] = {
            item.handler_s0_name.buffer,
            item.handler_s1_name.buffer,
            item.handler_s2_name.buffer,
            item.handler_s3_name.buffer,
            item.handler_s4_name.buffer,
            item.handler_s5_name.buffer,
            item.handler_s6_name.buffer,
            item.handler_s7_name.buffer,
            item.handler_s8_name.buffer,
            item.handler_s9_name.buffer,
            item.handler_s10_name.buffer,
            item.handler_s11_name.buffer
        };
        const int32_t reds[12] = {
            item.handler_s0_red,
            item.handler_s1_red,
            item.handler_s2_red,
            item.handler_s3_red,
            item.handler_s4_red,
            item.handler_s5_red,
            item.handler_s6_red,
            item.handler_s7_red,
            item.handler_s8_red,
            item.handler_s9_red,
            item.handler_s10_red,
            item.handler_s11_red
        };
        const int32_t greens[12] = {
            item.handler_s0_green,
            item.handler_s1_green,
            item.handler_s2_green,
            item.handler_s3_green,
            item.handler_s4_green,
            item.handler_s5_green,
            item.handler_s6_green,
            item.handler_s7_green,
            item.handler_s8_green,
            item.handler_s9_green,
            item.handler_s10_green,
            item.handler_s11_green
        };
        const int32_t blues[12] = {
            item.handler_s0_blue,
            item.handler_s1_blue,
            item.handler_s2_blue,
            item.handler_s3_blue,
            item.handler_s4_blue,
            item.handler_s5_blue,
            item.handler_s6_blue,
            item.handler_s7_blue,
            item.handler_s8_blue,
            item.handler_s9_blue,
            item.handler_s10_blue,
            item.handler_s11_blue
        };
        for (int slot = 0; slot < 12; ++slot) {
            handler.slots[static_cast<std::size_t>(slot)].references = refs[slot];
            handler.slots[static_cast<std::size_t>(slot)].red = reds[slot];
            handler.slots[static_cast<std::size_t>(slot)].green = greens[slot];
            handler.slots[static_cast<std::size_t>(slot)].blue = blues[slot];
            if (names[slot] == find_font_label)
                handler.slots[static_cast<std::size_t>(slot)].name = label;
            else if (names[slot] == find_font_other)
                handler.slots[static_cast<std::size_t>(slot)].name = other;
        }
        handler.tables = &stage.tables;
        if (item.handler_pictures.buffer >= 0)
            handler.pictures = &stage.pictures;
        const auto kern = item.kern_flag == 0 ? std::string() : kerning_text(0, 0);
        stage.kern_text = item.kern_flag == 0 ? nullptr : kern.c_str();
        take_find_calls(stage, item);
        stage.path = text_from_changes(
            find_font_changes, item.first_change, item.change_count, find_font_pathbuf
        );
        if (stage.path.empty())
            stage.path = stage.directory + stage.file_name;
        arm_changes(
            handler, find_font_changes, item.first_change, item.change_count, find_font_handler
        );
        uint8_t before[kObjectBytes];
        capture(handler, before);
        const char* query = item.file_name.buffer < 0 ? nullptr : stage.file_name.c_str();
        const auto found = handler.find_font(query, item.colour);
        expect_image(
            handler,
            before,
            find_font_changes,
            item.first_change,
            item.change_count,
            find_font_handler,
            true
        );
        finish_stage(stage);
        EXPECT(found == item.result);
        if (found >= 0) {
            const auto copied = text_from_changes(
                find_font_changes, item.first_change, item.change_count, find_font_namebuf
            );
            if (!copied.empty())
                EXPECT(handler.slots[static_cast<std::size_t>(found)].name == copied);
            else if (names[found] == find_font_label)
                EXPECT(handler.slots[static_cast<std::size_t>(found)].name == label);
        }
    }
}

void check_load() {
    for (const auto& item : load_font_cases) {
        g_case = item.name;
        FontRig handler;
        Stage stage;
        prepare(stage);
        ReleaseGuard guard{handler, stage};
        g_stage = &stage;
        zero_glyphs(handler);
        const uint8_t label_bytes[] = {
            item.label_c0,
            item.label_c1,
            item.label_c2,
            item.label_c3,
            item.label_c4,
            item.label_c5,
            item.label_c6,
            item.label_c7
        };
        const uint8_t dir_bytes[] = {
            item.dir_c0,
            item.dir_c1,
            item.dir_c2,
            item.dir_c3,
            item.dir_c4,
            item.dir_c5,
            item.dir_c6,
            item.dir_c7
        };
        stage.file_name = bytes_of(label_bytes, 8);
        stage.directory = bytes_of(dir_bytes, 8);
        handler.directory = stage.directory;
        handler.slots[0].references = item.handler_references;
        handler.slots[0].first_code = item.handler_first_code;
        handler.slots[0].line_height = item.handler_line_height;
        handler.slots[0].extra_spacing = item.handler_extra_spacing;
        handler.slots[0].frame_count = item.handler_frame_count;
        handler.current = item.handler_current;
        handler.slots[0].red = item.handler_red;
        handler.slots[0].green = item.handler_green;
        handler.slots[0].blue = item.handler_blue;
        handler.slots[11].references = item.handler_slot11_references;
        if (item.file_name.buffer >= 0)
            handler.tables = &stage.tables;
        const auto kern = item.kern_flag == 0 ? std::string() : kerning_text(0, 0);
        stage.kern_text = item.kern_flag == 0 ? nullptr : kern.c_str();
        for (uint32_t index = 0; index < item.call_count; ++index) {
            const auto& call = load_font_calls[item.first_call + index];
            if (call.called == load_font_calls_open_kerning)
                ++stage.expected_kern;
        }
        arm_changes(
            handler, load_font_changes, item.first_change, item.change_count, load_font_handler
        );
        uint8_t before[kObjectBytes];
        capture(handler, before);
        const auto found =
            handler.load(item.file_name.buffer < 0 ? nullptr : stage.file_name.c_str());
        expect_image(
            handler,
            before,
            load_font_changes,
            item.first_change,
            item.change_count,
            load_font_handler,
            true
        );
        finish_stage(stage);
        EXPECT(found == item.result);
        if (item.kern_flag != 0)
            EXPECT(handler.slots[0].table_open);
        if (found >= 0)
            EXPECT(handler.slots[static_cast<std::size_t>(found)].name == stage.file_name);
    }
}

// Picture calls for the edge checks. The recorded cases keep their own hooks.
struct PictureProbe {
    int32_t frames = 1;
    int32_t origin_x = 0;
    int32_t origin_y = 0;
    int32_t width = 3;
    int32_t height = 8;
    int releases = 0;
    int loads = 0;
    int blits = 0;
    int max_frame = -1;
    bool saw_surface_7 = false;
};

int32_t probe_count(void* context, const char*, char*, int32_t) {
    return static_cast<PictureProbe*>(context)->frames;
}

int32_t probe_load(void* context, const char*, char*, int32_t index) {
    auto* probe = static_cast<PictureProbe*>(context);
    ++probe->loads;
    if (index > probe->max_frame)
        probe->max_frame = index;
    return 100 + index;
}

void probe_size(void* context, int32_t, int32_t* width, int32_t* height) {
    auto* probe = static_cast<PictureProbe*>(context);
    *width = probe->width;
    *height = probe->height;
}

void probe_origin(void* context, int32_t, int32_t* x, int32_t* y) {
    auto* probe = static_cast<PictureProbe*>(context);
    *x = probe->origin_x;
    *y = probe->origin_y;
}

void probe_blit(void* context, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t) {
    ++static_cast<PictureProbe*>(context)->blits;
}

void probe_release(void* context, int32_t surface) {
    auto* probe = static_cast<PictureProbe*>(context);
    ++probe->releases;
    if (surface == 7)
        probe->saw_surface_7 = true;
}

void bind_probe(fonts::FontPictureHooks& hooks, PictureProbe& probe) {
    hooks.context = &probe;
    hooks.count_frames = probe_count;
    hooks.load_frame = probe_load;
    hooks.frame_size = probe_size;
    hooks.frame_origin = probe_origin;
    hooks.blit = probe_blit;
    hooks.release_frame = probe_release;
}

const char* probe_kern(void* context, const char*, const char*) {
    return static_cast<const char*>(context);
}

void bind_kern(fonts::FontTableHooks& tables, const char* text) {
    tables.context = const_cast<char*>(text);
    tables.read_kerning_text = probe_kern;
}

constexpr char kNoSection[] = "[Other]\n{\nX = 1;\n}\n";

constexpr char kPairSection[] = "[Kerning Table]\n"
                                "{\n"
                                "\tTracking = 0;\n"
                                "\tNumeralTracking = 0;\n"
                                "\t[Lowercase Lowercase Pairs]\n"
                                "\t{\n"
                                "\t\tab = -4;\n"
                                "\t}\n"
                                "}\n";

constexpr char kDigitSection[] = "[Kerning Table]\n"
                                 "{\n"
                                 "\tTracking = 4;\n"
                                 "\tNumeralTracking = 9;\n"
                                 "}\n";

void check_edges() {
    g_case = "fresh records";
    {
        FontRig handler;
        const auto& glyph = handler.slots[0].glyphs[0];
        const auto& slot = handler.slots[0];
        EXPECT(handler.current == -1);
        EXPECT(glyph.width == 0);
        EXPECT(glyph.height == 0);
        EXPECT(glyph.extra == 0);
        EXPECT(glyph.y_origin == 0);
        EXPECT(glyph.surface == -1);
        EXPECT(slot.line_height == 0);
        EXPECT(slot.extra_spacing == 0);
        EXPECT(slot.first_code == 0);
        EXPECT(slot.frame_count == 0);
        EXPECT(slot.references == 0);
        EXPECT(slot.red == -1);
        EXPECT(slot.green == -1);
        EXPECT(slot.blue == -1);
        EXPECT(handler.slots[0].glyphs[255].surface == -1);
    }

    g_case = "directory";
    {
        FontRig handler;
        handler.set_directory("Fonts\\");
        EXPECT(handler.directory == "Fonts\\");
    }

    g_case = "same letters";
    {
        FontRig handler;
        fonts::FontTableHooks tables;
        bind_kern(tables, kNoSection);
        handler.tables = &tables;
        handler.slots[0].name = "a";
        handler.slots[0].references = 1;
        handler.slots[0].red = 0xffff;
        handler.slots[0].green = 0xffff;
        handler.slots[0].blue = 0xffff;
        EXPECT(handler.find_font("A", 0xff000000u) == 0);
        EXPECT(handler.slots[0].references == 2);
    }

    g_case = "folded z";
    {
        FontRig handler;
        fonts::FontTableHooks tables;
        bind_kern(tables, kNoSection);
        handler.tables = &tables;
        handler.slots[0].name = "Z";
        handler.slots[0].references = 1;
        handler.slots[0].red = 0xffff;
        handler.slots[0].green = 0xffff;
        handler.slots[0].blue = 0xffff;
        EXPECT(handler.find_font("z", 0xff000000u) == 0);
        EXPECT(handler.slots[0].references == 2);
    }

    g_case = "different letters";
    {
        FontRig handler;
        fonts::FontTableHooks tables;
        bind_kern(tables, kNoSection);
        handler.tables = &tables;
        handler.slots[0].name = "ab";
        handler.slots[0].references = 1;
        handler.slots[0].red = 0xffff;
        handler.slots[0].green = 0xffff;
        handler.slots[0].blue = 0xffff;
        EXPECT(handler.find_font("ac", 0xff000000u) == 1);
        EXPECT(handler.slots[0].references == 1);
        EXPECT(handler.slots[1].name == "ac");
    }

    g_case = "coloured font without pictures";
    {
        FontRig handler;
        fonts::FontTableHooks tables;
        bind_kern(tables, kNoSection);
        handler.tables = &tables;
        const auto found = handler.find_font("plain.gaf", 0x00010203u);
        EXPECT(found == 0);
        EXPECT(handler.slots[0].red == 0x01);
        EXPECT(handler.slots[0].green == 0x02);
        EXPECT(handler.slots[0].blue == 0x03);
        const auto again = handler.find_font("plain.gaf", 0x00010204u);
        EXPECT(again == 1);
        EXPECT(handler.slots[0].references == 1);
        EXPECT(handler.slots[1].blue == 0x04);
    }

    g_case = "origin size";
    {
        PictureProbe probe;
        fonts::FontPictureHooks pictures;
        FontRig handler;
        probe.frames = 0x31;
        probe.origin_x = 1073741825;
        probe.origin_y = -3;
        fonts::FontTableHooks tables;
        bind_probe(pictures, probe);
        bind_kern(tables, kNoSection);
        handler.pictures = &pictures;
        handler.tables = &tables;
        handler.load_glyphs("origin.gaf", 0);
        EXPECT(handler.slots[0].glyphs[0].extra == 1073741825);
        EXPECT(handler.slots[0].glyphs[0].y_origin == 3);
        EXPECT(handler.slots[0].glyphs[0x30].extra == 1073741825);
        EXPECT(probe.max_frame == 0x30);
    }

    g_case = "one frame";
    {
        PictureProbe probe;
        fonts::FontPictureHooks pictures;
        FontRig handler;
        probe.frames = 1;
        fonts::FontTableHooks tables;
        bind_probe(pictures, probe);
        bind_kern(tables, kNoSection);
        handler.pictures = &pictures;
        handler.tables = &tables;
        handler.load_glyphs("one.gaf", 0);
        EXPECT(handler.slots[0].glyphs[0].surface == 100);
        EXPECT(handler.slots[0].glyphs[1].surface == -1);
        EXPECT(handler.slots[0].frame_count == 1);
        EXPECT(probe.max_frame == 0);
    }

    g_case = "digit tracking";
    {
        PictureProbe probe;
        fonts::FontPictureHooks pictures;
        FontRig handler;
        probe.frames = 0x31;
        fonts::FontTableHooks tables;
        bind_probe(pictures, probe);
        bind_kern(tables, kDigitSection);
        handler.pictures = &pictures;
        handler.tables = &tables;
        handler.load_glyphs("digits.gaf", 0);
        EXPECT(handler.slots[0].glyphs[0].extra == 4);
        EXPECT(handler.slots[0].glyphs[0x30].extra == 9);
    }

    g_case = "pair advance";
    {
        PictureProbe probe;
        fonts::FontPictureHooks pictures;
        FontRig handler;
        probe.frames = 99;
        probe.width = 6;
        fonts::FontTableHooks tables;
        bind_probe(pictures, probe);
        bind_kern(tables, kPairSection);
        handler.pictures = &pictures;
        handler.tables = &tables;
        handler.load_glyphs("pair.gaf", 0);
        EXPECT(handler.slots[0].table_open);
        char text[] = "ab";
        EXPECT(handler.wrap_line(10, text, 0) == 1);
    }

    g_case = "wide glyph";
    {
        FontRig handler;
        handler.slots[0].references = 1;
        handler.slots[0].glyphs['A'].width = 10;
        char text[] = "A";
        EXPECT(handler.wrap_line(10, text, 0) == 0);
        handler.slots[0].glyphs['a'].width = 5;
        handler.slots[0].glyphs['b'].width = 5;
        handler.slots[0].glyphs['c'].width = 5;
        char word[] = "abc";
        EXPECT(handler.wrap_line(12, word, 0) == 0);
    }

    g_case = "glyph past the font";
    {
        FontRig handler;
        handler.slots[0].references = 1;
        handler.slots[0].first_code = -1;
        handler.slots[0].red = 1000;
        handler.slots[0].blue = 1000;
        char text[] = "\xff";
        EXPECT(handler.wrap_line(50, text, 0) == 1);
    }

    g_case = "no text";
    {
        FontRig handler;
        EXPECT(handler.wrap_line(10, nullptr, 0) == 0);
    }

    g_case = "draw";
    {
        PictureProbe probe;
        fonts::FontPictureHooks pictures;
        FontRig handler;
        bind_probe(pictures, probe);
        handler.pictures = &pictures;
        handler.slots[0].references = 1;
        handler.slots[0].glyphs['A'].width = 3;
        handler.slots[0].glyphs['A'].height = 8;
        handler.slots[0].glyphs['A'].surface = 5;
        char letter[] = "A";
        handler.draw_text(0, 0, 0, letter, 1);
        EXPECT(probe.blits == 1);
        char space[] = " ";
        handler.draw_text(0, 0, 0, space, 1);
        EXPECT(probe.blits == 1);
    }

    g_case = "users";
    {
        FontRig handler;
        handler.slots[0].references = 2;
        handler.slots[0].line_height = 21;
        handler.slots[0].name = "face";
        EXPECT(handler.height(0) == 21);
        handler.current = 3;
        handler.set_active(0);
        EXPECT(handler.current == 0);
        handler.current = 0;
        handler.release(0);
        EXPECT(handler.slots[0].references == 1);
        EXPECT(handler.current == 0);
        handler.release(0);
        EXPECT(handler.slots[0].references == 0);
        EXPECT(handler.current == -1);
    }

    g_case = "drop the handler";
    {
        PictureProbe probe;
        fonts::FontPictureHooks pictures;
        bind_probe(pictures, probe);
        {
            FontRig handler;
            handler.pictures = &pictures;
            handler.slots[0].references = 1;
            handler.slots[0].glyphs[0].surface = 7;
        }
        EXPECT(probe.saw_surface_7);
        EXPECT(probe.releases == 256 * fonts::font_slot_count);
    }

    g_case = "clear the handler";
    {
        PictureProbe probe;
        fonts::FontPictureHooks pictures;
        FontRig handler;
        bind_probe(pictures, probe);
        handler.pictures = &pictures;
        handler.directory = "Fonts\\";
        handler.slots[0].name = "face";
        handler.slots[0].references = 1;
        handler.slots[0].glyphs[0].surface = 7;
        handler.slots[0].glyphs[255].surface = 9;
        handler.destroy();
        EXPECT(handler.pictures == nullptr);
        EXPECT(handler.directory.empty());
        EXPECT(handler.slots[0].name.empty());
        EXPECT(handler.slots[0].glyphs[0].surface == -1);
        EXPECT(handler.slots[0].glyphs[255].surface == -1);
        EXPECT(probe.saw_surface_7);
    }

    g_case = "index past the slots";
    {
        FontRig handler;
        EXPECT(handler.height(12) == 0);
        EXPECT(handler.height(-1) == 0);
        EXPECT(handler.height(-2) == 0);
        char empty[] = "";
        EXPECT(handler.wrap_line(10, empty, 12) == 0);
        EXPECT(handler.wrap_line(10, empty, -2) == 0);
        handler.current = 3;
        handler.set_active(12);
        EXPECT(handler.current == 3);
        handler.set_active(-2);
        EXPECT(handler.current == 3);
        handler.release(12);
        handler.release(-2);
        EXPECT(handler.slots[0].references == 0);

        for (int index = 0; index < fonts::font_slot_count; ++index) {
            handler.slots[static_cast<std::size_t>(index)].references = 1;
            handler.slots[static_cast<std::size_t>(index)].name = "used";
            handler.slots[static_cast<std::size_t>(index)].name.push_back(
                static_cast<char>('a' + index)
            );
        }
        EXPECT(handler.find_font("missing.gaf", 0xff000000u) == -1);
    }

    g_case = "empty slot record";
    {
        const fonts::FontSlot born{};
        EXPECT(born.frame_count == 0);
        EXPECT(born.green == -1);
        EXPECT(born.blue == -1);
    }

    g_case = "construct clears the first code";
    {
        FontRig handler;
        handler.slots[0].first_code = 5;
        fonts::construct_font(handler.raw, handler.store);
        EXPECT(handler.slots[0].first_code == 0);
    }

    g_case = "destroy clears the picture word";
    {
        FontRig handler;
        fonts::font_words(handler.raw).pictures = 7;
        handler.destroy();
        EXPECT(fonts::font_words(handler.raw).pictures == 0);
    }

    g_case = "empty kerning reference";
    {
        FontRig handler;
        set_wrap_glyphs(handler.slots[0], 3, 0, 0, 0, 3, 0, 0, 0);
        handler.slots[0].references = 1;
        handler.store.kerning[0].open = true;
        handler.store.kerning[0].table.pairs[static_cast<uint16_t>((0x41u << 8u) | 0x42u)] = 100;
        char text[] = "AB";
        EXPECT(handler.wrap_line(10, text, 0) == 1);
    }

    g_case = "kerning reference past the store";
    {
        FontRig handler;
        set_wrap_glyphs(handler.slots[0], 3, 0, 0, 0, 3, 0, 0, 0);
        handler.slots[0].references = 1;
        fonts::font_words(handler.raw).slots[0].kerning =
            static_cast<oa::kingdoms::oa_ref32>(handler.store.kerning.size());
        char text[] = "AB";
        EXPECT(handler.wrap_line(10, text, 0) == 1);
        EXPECT(fonts::font_words(handler.raw).slots[0].kerning == handler.store.kerning.size());
    }

    g_case = "name replaces the same reference";
    {
        FontRig handler;
        handler.slots[0].name = "one";
        const auto ref = fonts::font_words(handler.raw).slots[0].name;
        handler.slots[0].name = "two";
        EXPECT(fonts::font_words(handler.raw).slots[0].name == ref);
        EXPECT(handler.slots[0].name == "two");
    }

    g_case = "name reference past the store";
    {
        FontRig handler;
        auto& name = fonts::font_words(handler.raw).slots[0].name;
        name = static_cast<oa::kingdoms::oa_ref32>(handler.store.texts.size());
        handler.slots[0].name = "edge";
        EXPECT(handler.slots[0].name == "edge");
        EXPECT(name > 0u);
        EXPECT(name < handler.store.texts.size());
    }

    g_case = "forgetting an empty name";
    {
        FontRig handler;
        handler.store.texts[0] = "sentinel";
        handler.slots[0].references = 1;
        handler.release(0);
        EXPECT(handler.store.texts[0] == "sentinel");
    }

    g_case = "forgetting a name clears it";
    {
        FontRig handler;
        handler.slots[0].name = "face";
        handler.slots[0].references = 1;
        const auto ref = fonts::font_words(handler.raw).slots[0].name;
        handler.release(0);
        EXPECT(handler.store.texts[ref].empty());
    }

    g_case = "forgetting a name past the store";
    {
        FontRig handler;
        auto& name = fonts::font_words(handler.raw).slots[0].name;
        name = static_cast<oa::kingdoms::oa_ref32>(handler.store.texts.size());
        handler.slots[0].references = 1;
        handler.release(0);
        EXPECT(name == 0u);
    }

    g_case = "kerning reference past the store opens";
    {
        FontRig handler;
        fonts::FontTableHooks tables;
        bind_kern(tables, kNoSection);
        handler.tables = &tables;
        fonts::font_words(handler.raw).slots[0].kerning =
            static_cast<oa::kingdoms::oa_ref32>(handler.store.kerning.size());
        handler.load_glyphs("a.gaf", 0);
        const auto ref = fonts::font_words(handler.raw).slots[0].kerning;
        EXPECT(ref > 0u);
        EXPECT(ref < handler.store.kerning.size());
        EXPECT(handler.slots[0].table_open == true);
    }

    g_case = "forgetting an empty kerning table";
    {
        FontRig handler;
        handler.store.kerning[0].open = true;
        handler.store.kerning[0].table.tracking = 3;
        handler.slots[0].references = 1;
        handler.release(0);
        EXPECT(handler.store.kerning[0].open);
        EXPECT(handler.store.kerning[0].table.tracking == 3);
    }

    g_case = "forgetting a kerning table clears it";
    {
        FontRig handler;
        handler.slots[0].references = 1;
        handler.slots[0].table_open = true;
        const auto ref = fonts::font_words(handler.raw).slots[0].kerning;
        handler.store.kerning[ref].table.tracking = 4;
        handler.release(0);
        EXPECT(handler.store.kerning[ref].open == false);
        EXPECT(handler.store.kerning[ref].table.tracking == 0);
    }

    g_case = "forgetting a kerning table past the store";
    {
        FontRig handler;
        auto& kerning = fonts::font_words(handler.raw).slots[0].kerning;
        kerning = static_cast<oa::kingdoms::oa_ref32>(handler.store.kerning.size());
        handler.slots[0].references = 1;
        handler.release(0);
        EXPECT(kerning == 0u);
    }
}

} // namespace

void check_fonts() {
    namespace fonts = oa::kingdoms::ui::text::fonts;
    OA_CHECK(fonts::default_font_file == "Times New Roman (100B).gaf");
    OA_CHECK(fonts::font_slot_count == 12);
    OA_CHECK(fonts::glyphs_per_font == 256);
    g_case = "layout";
    check_layout();
    check_construct();
    check_destroy();
    check_directory();
    check_height();
    check_select();
    check_release();
    check_wrap();
    check_draw();
    check_glyphs();
    check_find();
    check_load();
    check_edges();
    g_case = "sequences";
    EXPECT(g_sequences.size() == 2u);
}
