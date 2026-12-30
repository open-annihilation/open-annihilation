// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// EditBox: one-line text entry limited to the box width, with an optional
// password mask. A mask is drawn in place of every character; the text kept
// is what was typed. Text is kept as typed, one character at a time.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>

#include "draw_access.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/boneyards/utf8.hpp"
#include "oa/ui/toolkit/edits.hpp"
#include "oa/ui/toolkit/operations.hpp"
#include "oa/ui/toolkit/routing.hpp"
#include "ops_defaults.hpp"

namespace oa::boneyards {
namespace {

constexpr int32_t k_edit_box_capacity = 0x80; // characters, excluding the terminator
constexpr int32_t k_edit_box_bytes = k_edit_box_capacity * 4 + 1;
const char* const k_edit_state_names[] = {"Disabled", "Enabled"};

EditBox* as_edit(Window* w) {
    return reinterpret_cast<EditBox*>(w);
}

int32_t text_width(Handle font, const char* text) {
    int32_t width = 0;
    int32_t height = 0;
    text_measure_string(font, text, &width, &height);
    return width;
}

int32_t usable_width(const EditBox* box) {
    return box->base.width + box->padding * -2;
}

/// Measures one mask byte per character, leaving space for the terminator.
int32_t masked_width(const EditBox* box, int32_t characters) {
    char shown[k_edit_box_capacity + 1];
    constexpr int32_t limit = static_cast<int32_t>(sizeof shown) - 1;
    const auto count = std::clamp<int32_t>(characters, 0, limit);
    std::memset(shown, static_cast<unsigned char>(box->mask), static_cast<size_t>(count));
    shown[count] = '\0';
    return text_width(box->base.font, shown);
}

int32_t composition_count(const EditBox* box) {
    return utf8::characters(box->composition);
}

// Width of the characters the box shows. A mask measures that many mask
// characters; otherwise the stored text. Characters being composed are not
// part of the stored text.
int32_t shown_width(const EditBox* box) {
    if (box->mask == '\0') {
        return text_width(box->base.font, box->text);
    }
    return masked_width(box, box->length);
}

// A navigation or modifier key shares its numeric range with characters, so
// those keys are never inserted. Other codes are characters the player can type.
bool is_typed_character(int32_t key) {
    if (key_in_nav_span(key, toolkit_keys())) {
        return false;
    }
    return key >= 0 && utf8::taken(static_cast<char32_t>(key));
}

bool composing(const EditBox* box) {
    return box->composition != nullptr && box->composition[0] != '\0';
}

/// A toolkit box stores whole UTF-8 characters and measures its mask when set.
struct BoxAccess {
    static constexpr auto measure_order = ops::MeasureOrder::after_limit;
    static constexpr auto character_limit = k_edit_box_capacity;
    static constexpr auto storage_bytes = k_edit_box_bytes;

    int32_t text_length(EditBox* box) const { return box->length; }

    int32_t caret(EditBox* box) const { return box->caret; }

    void set_text_length(EditBox* box, int32_t length) const { box->length = length; }

    void set_caret(EditBox* box, int32_t at) const { box->caret = at; }

    void set_caret_height(EditBox* box, int32_t height) const { box->caret_height = height; }

    void beep() const { sound_beep(); }

    int32_t usable_width(EditBox* box) const { return boneyards::usable_width(box); }

    int32_t byte_length(EditBox* box) const { return static_cast<int32_t>(std::strlen(box->text)); }

    int32_t byte_offset(EditBox* box, int32_t index) const {
        return utf8::offset(box->text, index);
    }

    int32_t character_bytes(EditBox* box, int32_t byte) const {
        return utf8::read(box->text + byte).bytes;
    }

    char* writable_text(EditBox* box, int32_t) const { return box->text; }

    int32_t encode(int32_t ch, char* bytes) const {
        return utf8::encode(static_cast<char32_t>(ch), bytes);
    }

    int32_t text_height(EditBox* box, const char* text) const {
        int32_t width = 0;
        int32_t height = 0;
        text_measure_string(box->base.font, text, &width, &height);
        return height;
    }

    int32_t insert_width(EditBox* box, int32_t ch, const char* bytes, int32_t count) const {
        if (box->mask != '\0') {
            return masked_width(box, box->length + 1);
        }
        const int32_t added =
            count == 1 ? text_char_width(box->base.font, ch) : text_width(box->base.font, bytes);
        return static_cast<int32_t>(
            static_cast<uint32_t>(text_width(box->base.font, box->text)) +
            static_cast<uint32_t>(added)
        );
    }
};

/// Sets the caret height to the height of "I" in the box's font plus 2
/// pixels (the on_bounds slot).
///
/// @param[in,out] self edit box (an EditBox record) that was placed
void edit_box_on_bounds(Window* self) {
    ops::edit_box_on_bounds(as_edit(self), BoxAccess{});
}

// The access methods share these names with the helpers above. A pointer keeps
// the call on the helper rather than the method.
const auto call_usable_width = &usable_width;
const auto call_shown_width = &shown_width;
const auto call_composing = &composing;

/// Field and service calls for the edit box caption and key handlers.
struct EditAccess {
    void set_composition(Window* self, const char* text) const {
        edit_box_set_composition(as_edit(self), text);
    }

    ops::TextMeasure measure_text(const char* text, int32_t capacity, int32_t byte_limit) const {
        const utf8::Slice slice = utf8::measure_limited(text, capacity, byte_limit);
        return {slice.bytes, slice.chars};
    }

    void copy_text(Window* self, const char* text, int32_t bytes) const {
        std::memcpy(as_edit(self)->text, text, static_cast<std::size_t>(bytes));
    }

    void terminate_text(Window* self, int32_t bytes) const { as_edit(self)->text[bytes] = '\0'; }

    void set_text_length(Window* self, int32_t chars) const { as_edit(self)->length = chars; }

    void set_caret(Window* self, int32_t caret) const { as_edit(self)->caret = caret; }

    int32_t caret(Window* self) const { return as_edit(self)->caret; }

    int32_t text_length(Window* self) const { return as_edit(self)->length; }

    int32_t usable_width(Window* self) const { return call_usable_width(as_edit(self)); }

    int32_t shown_width(Window* self) const { return call_shown_width(as_edit(self)); }

    void delete_char(Window* self, bool forward) const { edit_box_delete(as_edit(self), forward); }

    int32_t message_key(const Message* msg) const { return msg->key; }

    bool is_composing(Window* self) const { return call_composing(as_edit(self)); }

    bool character_taken(int32_t key) const { return utf8::taken(static_cast<char32_t>(key)); }

    void insert_key(Window* self, int32_t key) const {
        ops::edit_box_insert(as_edit(self), key, BoxAccess{});
    }

    void beep() const { sound_beep(); }

    Window* parent(const Window* self) const { return self->parent; }

    bool key_is_down(int32_t key) const { return input_key_down(key); }

    Window* focus_target(Window* self, Window* from, bool backwards) const {
        return self->ops->focus_target(self, from, backwards);
    }

    void desktop_focus(Window* self) const { services_desktop_focus(self); }

    bool key_down(Window* self, const Message* msg) const { return self->ops->key_down(self, msg); }
};

/// Replaces the text and puts the caret at its end, then deletes characters
/// from the end until the text fits the box less its padding.
///
/// At most 128 characters are kept, and the cut is never in the middle of a
/// character. The length and the caret are that stored text. Characters the
/// player was composing are cleared. A mask is measured as mask characters,
/// so the box fits what it shows.
///
/// @param[in,out] self edit box (an EditBox record) to fill
/// @param text new text; null changes nothing
/// @param style text_style bits (unused)
void edit_box_set_caption(Window* self, const char* text, int32_t /*style*/) {
    ops::edit_box_set_caption(
        self, text, k_edit_box_capacity, k_edit_box_bytes - 1, ops::TrimStop::at_empty, EditAccess{}
    );
}

int32_t edit_state_index(Window* self, const char* name) {
    if (name == nullptr) {
        return -1;
    }
    for (int32_t i = 0; i < self->states.count && i < 2; ++i) {
        if (std::strcmp(k_edit_state_names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

const char* edit_state_name(Window* self, int32_t state) {
    if (state < 0 || state >= self->states.count || state >= 2) {
        return nullptr;
    }
    return k_edit_state_names[state];
}

bool edit_box_is_class(const char* name) {
    return ops::is_class_named(name, class_name::edit_box);
}

int32_t edit_box_type_code() {
    return 0;
}

/// Masks the typed and composing characters alike.
std::string masked_text(const EditBox* box) {
    const auto count = box->length + composition_count(box);
    return std::string(static_cast<size_t>(count), box->mask);
}

/// Measures the visual prefix including the input method's composition.
int32_t displayed_prefix(const EditBox* box, int32_t last) {
    const int32_t through = last + composition_count(box);
    if (box->mask != '\0') {
        const auto shown = masked_text(box);
        return text_prefix_width(box->base.font, shown.c_str(), through);
    }
    if (box->text == nullptr || (box->caret <= 0 && !composing(box))) {
        return 0;
    }
    std::string shown(box->text);
    shown.insert(
        static_cast<size_t>(utf8::offset(box->text, box->caret)), edit_box_composition(box)
    );
    shown.resize(static_cast<size_t>(utf8::offset(shown.c_str(), through + 1)));
    return text_width(box->base.font, shown.c_str());
}

struct BoxDrawAccess : detail::DrawAccess {
    mutable std::string masked;

    /// Keeps the mask alive until the draw returns.
    const char* box_display(EditBox* box) const {
        if (box->mask == '\0') {
            return edit_box_shown(box);
        }
        masked = masked_text(box);
        return masked.c_str();
    }

    int32_t caret(EditBox* box) const { return box->caret; }

    int32_t caret_height(EditBox* box) const { return box->caret_height; }

    int32_t inset(EditBox* box) const { return box->padding; }

    int32_t prefix_width(EditBox* box, int32_t last) const { return displayed_prefix(box, last); }

    void draw_string(Handle font, ops::FrameRect r, const char* text, int32_t style) const {
        text_draw_string(font, r.x, r.y, r.width, r.height, text, style);
    }

    void draw_caret(int32_t left, int32_t top, int32_t visible, int32_t height) const {
        boneyards::draw_caret(left, top, visible, height);
    }
};

/// Draws an edit box: its face, the text left-aligned inside the padding and,
/// while focused, the focus frame and a 1-pixel caret.
///
/// The face is the current state's image, or else the background colour. The
/// caret sits one pixel after the text before it, including characters being
/// composed, and is centred vertically. A masked box draws its mask character
/// for each stored character and for each character being composed, and places
/// the caret by that character's width. The stored text is not changed. A
/// hidden box draws nothing; children are not drawn.
///
/// @param self edit box (an EditBox record) to draw
/// @return true (handled)
bool edit_box_draw(Window* self) {
    return ops::edit_box_draw(as_edit(self), BoxDrawAccess{});
}

/// Handles typing and caret keys in an edit box.
///
/// A character the player can type is inserted. Delete and Backspace delete
/// one character, and Left and Right move the caret by one character (beeping
/// at either end). Home and End move the caret and then also take the default
/// key handling; at the start or end they beep instead. While characters are
/// being composed, every key but Escape is kept for that composition. Other
/// keys take the default key handling.
///
/// @param[in,out] self edit box (an EditBox record) receiving the key
/// @param msg key_down message; null is not handled
/// @return true for inserting, deleting, Left/Right and a composition;
///     otherwise the default key_down result
bool edit_box_key_down(Window* self, const Message* msg) {
    return ops::edit_box_key_down(self, msg, toolkit_keys(), EditAccess{});
}

void edit_box_destroy(Window* self) {
    EditBox* box = as_edit(self);
    std::free(box->text);
    std::free(box->composition);
    std::free(box->shown);
    window_release(self);
    std::free(self);
}

constexpr WindowOps make_edit_box_ops() {
    WindowOps ops = detail::plain_window_ops();
    ops.class_name = class_name::edit_box;
    ops.destroy = edit_box_destroy;
    ops.set_caption = edit_box_set_caption;
    ops.state_index = edit_state_index;
    ops.state_name = edit_state_name;
    ops.is_class = edit_box_is_class;
    ops.type_code = edit_box_type_code;
    ops.on_bounds = edit_box_on_bounds;
    ops.draw = edit_box_draw;
    ops.key_down = edit_box_key_down;
    return ops;
}

} // namespace

constinit const WindowOps k_edit_box_ops = make_edit_box_ops();

EditBox* edit_box_create() {
    auto* box = static_cast<EditBox*>(std::calloc(1, sizeof(EditBox)));
    auto* text = static_cast<char*>(std::calloc(static_cast<std::size_t>(k_edit_box_bytes), 1));
    if (box == nullptr || text == nullptr) {
        std::abort();
    }
    window_init(&box->base, &k_edit_box_ops);
    box->text = text;
    return box;
}

void edit_box_insert(EditBox* box, int32_t ch) {
    if (!is_typed_character(ch)) {
        sound_beep();
        return;
    }
    ops::edit_box_insert(box, ch, BoxAccess{});
}

void edit_box_delete(EditBox* box, bool forward) {
    ops::edit_box_delete(box, forward, BoxAccess{});
}

void edit_box_set_composition(EditBox* box, const char* text) {
    std::free(box->composition);
    box->composition = nullptr;
    if (text == nullptr || text[0] == '\0') {
        return;
    }
    const std::size_t count = std::strlen(text);
    box->composition = static_cast<char*>(std::malloc(count + 1));
    if (box->composition == nullptr) {
        std::abort();
    }
    std::memcpy(box->composition, text, count + 1);
}

const char* edit_box_composition(const EditBox* box) {
    return box->composition != nullptr ? box->composition : "";
}

const char* edit_box_shown(EditBox* box) {
    const int32_t bytes = static_cast<int32_t>(std::strlen(box->text != nullptr ? box->text : "")) +
                          static_cast<int32_t>(std::strlen(edit_box_composition(box))) + 1;
    auto* shown = static_cast<char*>(std::realloc(box->shown, static_cast<std::size_t>(bytes)));
    if (shown == nullptr) {
        std::abort();
    }
    box->shown = shown;
    utf8::splice_into(box->shown, box->text, box->caret, box->composition);
    return box->shown;
}

int32_t edit_box_caret_distance(const EditBox* box) {
    return displayed_prefix(box, box->caret - 1) + box->padding + 1;
}

void edit_box_insert_text(EditBox* box, const char* text) {
    edit_box_set_composition(box, nullptr);
    if (text == nullptr || text[0] == '\0') {
        return;
    }
    bool inserted = false;
    bool kept = false;
    for (int32_t byte = 0; text[byte] != '\0';) {
        const utf8::Unit unit = utf8::read(text + byte);
        if (unit.bytes <= 0) {
            break;
        }
        byte += unit.bytes;
        if (!unit.well_formed || !utf8::taken(unit.code)) {
            continue;
        }
        kept = true;
        if (!ops::edit_box_insert(box, static_cast<int32_t>(unit.code), BoxAccess{})) {
            break;
        }
        inserted = true;
    }
    if (!inserted && !kept) {
        sound_beep();
    }
}

} // namespace oa::boneyards
