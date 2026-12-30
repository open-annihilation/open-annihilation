// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Animated buttons, the group box, the message box, the progress child, and the help clock.

#include "oa/kingdoms/ui/gui/anim_buttons.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/anim_buttons_test.txt"
};

enum ProgressClassNameBuffer : int8_t { progress_class_name_button, progress_class_name_label };

struct ProgressClassNameCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref sought{};
    uint8_t label_text[24]{};
    uint8_t result{};
};

inline const auto& progress_class_name_cases =
    reference_file.cases<ProgressClassNameCase, 5>("progress_class_name");

enum MessageBoxBuffer : int8_t {
    message_box_box,
    message_box_note,
    message_box_control,
    message_box_label
};

struct MessageBoxCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref notice{};
    uint8_t box_close{};
    int32_t box_result_call{};
    oa::test::Ref note_source{};
    oa::test::Ref control_title{};
    uint8_t label_text[12]{};
    /// Index into message_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into message_box_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MessageBoxCalled : uint8_t { message_box_calls_result };

using MessageBoxCall = oa::test::Call<MessageBoxCalled, 1>;

inline const auto& message_box_cases = reference_file.cases<MessageBoxCase, 7>("message_box");
inline const auto& message_box_changes = reference_file.changes<5>("message_box");
inline const auto& message_box_calls = reference_file.calls<MessageBoxCalled, 1, 4>("message_box");

enum ProgressConstructBuffer : int8_t { progress_construct_button, progress_construct_child };

struct ProgressConstructCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t source{};
    int32_t button_left{};
    int32_t button_top{};
    int32_t button_width{};
    int32_t button_height{};
    uint8_t child_enabled{};
    uint8_t child_reverse{};
    oa::test::Ref result{};
    /// Index into progress_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into progress_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ProgressConstructCalled : uint8_t {
    progress_construct_calls_load,
    progress_construct_calls_allocate,
    progress_construct_calls_create,
    progress_construct_calls_place,
    progress_construct_calls_colour
};

using ProgressConstructCall = oa::test::Call<ProgressConstructCalled, 8>;

inline const auto& progress_construct_cases =
    reference_file.cases<ProgressConstructCase, 3>("progress_construct");
inline const auto& progress_construct_changes = reference_file.changes<15>("progress_construct");
inline const auto& progress_construct_calls =
    reference_file.calls<ProgressConstructCalled, 8, 15>("progress_construct");

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

template <class Call>
struct Cursor {
    const Call* base{};
    uint32_t at{};
    uint32_t end{};
    const char* label{};

    const Call* take(int kind) {
        if (at >= end) {
            std::fprintf(stderr, "missing call in %s\n", label);
            OA_CHECK(at < end);
            return nullptr;
        }
        const Call* call = &base[at];
        at += 1;
        if (int(call->called) != kind) {
            std::fprintf(stderr, "call %u in %s\n", at - 1, label);
        }
        OA_CHECK(int(call->called) == kind);
        return call;
    }

    void done() const {
        if (at != end) {
            std::fprintf(stderr, "calls left in %s\n", label);
        }
        OA_CHECK(at == end);
    }
};

template <class Call>
int32_t plain_at(const Call& call, int index) {
    int seen = 0;
    for (uint8_t i = 0; i < call.argument_count; ++i) {
        if (call.arguments[i].buffer == -1) {
            if (seen == index) {
                return int32_t(call.arguments[i].offset);
            }
            seen += 1;
        }
    }
    OA_CHECK(seen > index);
    return 0;
}

template <class Call>
int32_t plain(const Call& call) {
    return plain_at(call, 0);
}

template <class T, class Change>
T edited(T before, const Change* changes, uint32_t first, uint32_t count, int buffer) {
    auto* raw = reinterpret_cast<uint8_t*>(&before);
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        if (change.buffer != buffer) {
            continue;
        }
        OA_CHECK(change.offset < sizeof(T));
        if (change.offset < sizeof(T)) {
            raw[change.offset] = change.value;
        }
    }
    return before;
}

template <class T>
void same(const T& left, const T& right) {
    OA_CHECK(std::memcmp(&left, &right, sizeof(T)) == 0);
}

template <class Change>
oa_ref32 method_id(const Change* changes, uint32_t first, uint32_t count, int buffer) {
    uint32_t value = 0;
    bool any = false;
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        if (change.buffer == buffer && change.offset < 4) {
            value |= uint32_t(change.value) << (8u * change.offset);
            any = true;
        }
    }
    OA_CHECK(any);
    return oa_ref32(value);
}

template <class Case>
const char* sought_name(const Case& c) {
    return c.sought.buffer < 0 ? nullptr : reinterpret_cast<const char*>(c.label_text);
}

void check_class_names() {
    for (const auto& c : progress_class_name_cases)
        OA_CHECK(static_cast<uint8_t>(anim_progress_bar_class_name_is(sought_name(c))) == c.result);
}

void check_message() {
    for (const auto& c : message_box_cases) {
        KingdomsWindow box{};
        box.close = c.box_close;
        const auto before = box;

        struct BoxCase {
            KingdomsWindow source{};
            char name[12]{};
            Cursor<MessageBoxCall> calls{};
            oa_ref32 answer{};
        } ctx{};

        ctx.calls = {message_box_calls + c.first_call, 0, c.call_count, c.name};
        ctx.source.name = 1;
        ctx.answer = oa_ref32(c.box_result_call);
        std::memcpy(ctx.name, c.label_text, sizeof(ctx.name));
        WindowNotify note{0, 2, 0};
        WidgetHooks hooks{};
        hooks.context = &ctx;
        hooks.window_at = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 2);
            return &static_cast<BoxCase*>(p)->source;
        };
        hooks.store.context = &ctx;
        hooks.store.name_text = [](void* p, oa_ref32 ref) -> char* {
            OA_CHECK(ref == 1);
            return static_cast<BoxCase*>(p)->name;
        };
        hooks.message_result = [](void* p, oa_ref32 ref, int32_t code) {
            auto& ctx = *static_cast<BoxCase*>(p);
            auto* call = ctx.calls.take(message_box_calls_result);
            OA_CHECK(ref == ctx.answer && call && plain(*call) == code);
        };
        message_box_on_notify(box, ctx.answer, &note, hooks);
        ctx.calls.done();
        same(
            box,
            edited(before, message_box_changes, c.first_change, c.change_count, message_box_box)
        );
    }
}

struct ProgCtx {
    Cursor<ProgressConstructCall> cursor{};
    KingdomsProgress* child{};
    KingdomsWindow* button{};
    KingdomsWindow* source{};
    oa_ref32 source_ref{};
    KingdomsUi owner{};
};

AnimHooks progress_animation(ProgCtx& ctx) {
    AnimHooks animation{};
    animation.context = &ctx;
    animation.static_init = [](void* p, KingdomsWindow& window) {
        auto& state = *static_cast<ProgCtx*>(p);
        const auto* call = state.cursor.take(progress_construct_calls_load);
        OA_CHECK(&window == state.button);
        if (call) {
            OA_CHECK(call->arguments[0].buffer == progress_construct_button);
            OA_CHECK(uint32_t(plain(*call)) == state.source_ref);
        }
    };
    animation.resize_states = [](void*, KingdomsWindow& window, int32_t count) {
        window.state_count = count;
    };
    animation.set_state = [](void*, KingdomsWindow& window, int32_t index) {
        window.state_index = index;
    };
    animation.set_width = [](void*, KingdomsWindow& window, int32_t width) {
        window.width = width;
    };
    animation.set_height = [](void*, KingdomsWindow& window, int32_t height) {
        window.height = height;
    };
    animation.shown = [](void* p, const KingdomsWindow& source) {
        OA_CHECK(&source == static_cast<ProgCtx*>(p)->source);
        return source.enabled != 0;
    };
    animation.set_name = [](void*, KingdomsWindow& window, oa_ref32 name) { window.name = name; };
    animation.set_parent = [](void*, KingdomsWindow& window, oa_ref32 parent) {
        window.parent = parent;
    };
    animation.acquire = [](void* p) -> const KingdomsUi& {
        return static_cast<ProgCtx*>(p)->owner;
    };
    animation.handles = [](void*, oa_ref32) -> std::span<const int32_t> {
        static constexpr int32_t empty[] = {-1, -1};
        return empty;
    };
    animation.images.copy_indexed_strings =
        [](void*, oa_ref32, int32_t, oa_ref32& file, oa_ref32& sequence, uint32_t&, uint32_t&) {
            file = sequence = 0;
        };
    animation.take_name = [](void*, oa_ref32) { return std::string{}; };
    animation.label = [](void*, const KingdomsUi&, int32_t) { return std::string{}; };
    animation.state_text = [](void*, KingdomsWindow&, int32_t, const char*, int32_t) {};
    animation.unlock = [](void*) {};
    return animation;
}

void check_progress() {
    for (const auto& c : progress_construct_cases) {
        AnimStatic label{};
        KingdomsWindow source{};
        source.left = c.button_left;
        source.top = c.button_top;
        source.width = c.button_width;
        source.height = c.button_height;
        source.state_count = 2;
        AnimRange rows[2]{};
        uint32_t flags[2]{};
        int32_t frames[2]{};
        AnimBuffer<int32_t> pictures[] = {{512, {frames, 1}}, {516, {frames + 1, 1}}};
        AnimStore store{{256, rows}, {384, flags}, pictures};
        KingdomsProgress child{};
        child.window.enabled = c.child_enabled;
        child.reverse = c.child_reverse;
        const auto before = child;
        ProgCtx ctx{
            {progress_construct_calls + c.first_call, 0, c.call_count, c.name},
            &child,
            &label.animation.window,
            &source,
            c.source,
            {}
        };
        WidgetHooks hooks{};
        hooks.context = &ctx;
        hooks.progress_method = method_id(
            progress_construct_changes, c.first_change, c.change_count, progress_construct_button
        );
        hooks.make_progress = [](void* p, uint32_t bytes) {
            auto* ctx = static_cast<ProgCtx*>(p);
            const auto* call = ctx->cursor.take(progress_construct_calls_allocate);
            if (call != nullptr) {
                OA_CHECK(bytes == uint32_t(plain(*call)));
            }
            return ctx->child;
        };
        hooks.create_progress = [](void* p, KingdomsProgress& storage) {
            auto* ctx = static_cast<ProgCtx*>(p);
            ctx->cursor.take(progress_construct_calls_create);
            OA_CHECK(&storage == ctx->child);
            return &storage;
        };
        hooks.place_child = [](void* p,
                               KingdomsProgress* child,
                               const char* name,
                               int32_t left,
                               int32_t top,
                               int32_t width,
                               int32_t height,
                               KingdomsWindow* parent,
                               int32_t zero) {
            auto* ctx = static_cast<ProgCtx*>(p);
            const auto* call = ctx->cursor.take(progress_construct_calls_place);
            OA_CHECK(child == ctx->child);
            OA_CHECK(std::strcmp(name, "ProgressBar") == 0);
            OA_CHECK(parent == ctx->button);
            if (call) {
                OA_CHECK(left == plain_at(*call, 0));
                OA_CHECK(top == plain_at(*call, 1));
                OA_CHECK(width == plain_at(*call, 2));
                OA_CHECK(height == plain_at(*call, 3));
                OA_CHECK(zero == plain_at(*call, 4));
            }
        };
        hooks.set_colour = [](void* p,
                              KingdomsProgress* child,
                              int32_t red,
                              int32_t green,
                              int32_t blue,
                              int32_t alpha) {
            auto* ctx = static_cast<ProgCtx*>(p);
            const auto* call = ctx->cursor.take(progress_construct_calls_colour);
            OA_CHECK(child == ctx->child);
            if (call != nullptr) {
                OA_CHECK(red == plain_at(*call, 0));
                OA_CHECK(green == plain_at(*call, 1));
                OA_CHECK(blue == plain_at(*call, 2));
                OA_CHECK(alpha == plain_at(*call, 3));
            }
        };
        auto* got =
            anim_progress_bar_construct(label, source, store, progress_animation(ctx), hooks);
        OA_CHECK(got == &label);
        OA_CHECK(c.result.buffer == progress_construct_button);
        ctx.cursor.done();
        OA_CHECK(label.animation.window.calls == hooks.progress_method);
        OA_CHECK(source.close == 1);
        same(
            child,
            edited(
                before,
                progress_construct_changes,
                c.first_change,
                c.change_count,
                progress_construct_child
            )
        );
    }
}

// Panel and button lifetime cases.

} // namespace

int main() {
    check_class_names();
    check_message();
    check_progress();
    return oa::test::check_exit_status();
}
