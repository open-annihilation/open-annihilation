// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Progress bars, group boxes and the desktop's size, against reference cases.

#include "oa/kingdoms/ui/gui/progress_group.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string_view>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/progress_group_test.txt"
};

enum ProgressConstructBuffer : int8_t { progress_construct_progress };

struct ProgressConstructCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into progress_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into progress_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ProgressConstructCalled : uint8_t {
    progress_construct_calls_gadget_construct,
    progress_construct_calls_set_state_count,
    progress_construct_calls_set_state
};

inline const auto& progress_construct_cases =
    reference_file.cases<ProgressConstructCase, 1>("progress_construct");
inline const auto& progress_construct_changes = reference_file.changes<18>("progress_construct");
inline const auto& progress_construct_calls =
    reference_file.calls<ProgressConstructCalled, 2, 3>("progress_construct");

enum GroupForwardBuffer : int8_t {
    group_forward_box,
    group_forward_parent,
    group_forward_note,
    group_forward_table
};

struct GroupForwardCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref event{};
    oa::test::Ref box_parent{};
    oa::test::Ref parent_calls{};
    /// Index into group_forward_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroupForwardCalled : uint8_t { group_forward_calls_notify };

inline const auto& group_forward_cases = reference_file.cases<GroupForwardCase, 3>("group_forward");
inline const auto& group_forward_calls =
    reference_file.calls<GroupForwardCalled, 2, 1>("group_forward");

constexpr oa_ref32 k_list_base = 0x10000;

enum class Role : uint16_t { notify, tick, gadget_construct, set_state_count, set_state, count };

struct RefArg {
    int8_t buffer{};
    int64_t offset{};
};

struct Step {
    uint16_t called{};
    uint8_t nargs{};
    RefArg args[6]{};
    RefArg result{};
};

struct Actual {
    const void* pointer{};
    int64_t number{};
};

Actual as_number(int64_t number) {
    // Recorded arguments are unsigned words, including negative coordinates.
    return {nullptr, static_cast<uint32_t>(number)};
}

Actual as_pointer(const void* pointer) {
    return {pointer, 0};
}

struct Identity {
    int8_t buffer = -1;
    const uint8_t* pointer = nullptr;
    uint32_t size = 0;
    oa_ref32 token = 0;
    bool has_token = false;
};

struct Replay {
    const char* case_name = "";
    Step steps[48]{};
    uint32_t count = 0;
    uint32_t index = 0;
    Identity ids[16]{};
    int id_count = 0;
    uint16_t role[static_cast<int>(Role::count)]{};

    Replay() {
        for (uint16_t& id : role) {
            id = 0xffff;
        }
    }

    Identity* find(int8_t buffer) {
        for (int i = 0; i < id_count; ++i) {
            if (ids[i].buffer == buffer) {
                return &ids[i];
            }
        }
        return nullptr;
    }

    void add_pointer(int8_t buffer, const void* pointer, uint32_t size) {
        Identity* id = find(buffer);
        if (id == nullptr) {
            id = &ids[id_count++];
            id->buffer = buffer;
        }
        id->pointer = static_cast<const uint8_t*>(pointer);
        id->size = size;
    }

    oa_ref32 token(int8_t buffer) {
        Identity* id = find(buffer);
        if (id == nullptr) {
            id = &ids[id_count++];
            id->buffer = buffer;
        }
        if (!id->has_token) {
            id->has_token = true;
            id->token = 0xA100u + static_cast<oa_ref32>(buffer) * 0x10u;
        }
        return id->token;
    }

    int8_t buffer_holding(const void* pointer) const {
        const auto* bytes = static_cast<const uint8_t*>(pointer);
        for (int i = 0; i < id_count; ++i) {
            const Identity& id = ids[i];
            if (id.pointer != nullptr && bytes >= id.pointer && bytes < id.pointer + id.size) {
                return id.buffer;
            }
        }
        return -1;
    }

    bool matches(RefArg expected, Actual actual) {
        if (expected.buffer == -1) {
            return actual.pointer == nullptr && actual.number == expected.offset;
        }
        if (expected.buffer == -2) {
            return actual.pointer != nullptr && buffer_holding(actual.pointer) < 0;
        }
        Identity* id = find(expected.buffer);
        if (id == nullptr) {
            return false;
        }
        if (actual.pointer != nullptr) {
            return id->pointer != nullptr &&
                   actual.pointer == id->pointer + static_cast<uint32_t>(expected.offset);
        }
        return id->has_token && actual.number == static_cast<int64_t>(id->token) + expected.offset;
    }

    Step& take(Role which, std::initializer_list<Actual> args) {
        if (index >= count) {
            std::fprintf(stderr, "%s: extra call\n", case_name);
            OA_CHECK(index < count);
            static Step dummy{};
            return dummy;
        }
        Step& step = steps[index++];
        if (step.called != role[static_cast<int>(which)]) {
            std::fprintf(stderr, "%s: call %u\n", case_name, index - 1);
        }
        OA_CHECK(step.called == role[static_cast<int>(which)]);
        OA_CHECK(args.size() == step.nargs);
        uint8_t arg = 0;
        for (const Actual& actual : args) {
            if (arg < step.nargs) {
                OA_CHECK(matches(step.args[arg], actual));
            }
            ++arg;
        }
        return step;
    }
};

template <class Call>
void load_calls(Replay& replay, const Call* calls, uint32_t first, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        const Call& call = calls[first + i];
        Step& step = replay.steps[replay.count++];
        step.called = call.called;
        step.nargs = call.argument_count;
        for (uint8_t arg = 0; arg < call.argument_count; ++arg) {
            step.args[arg] = {call.arguments[arg].buffer, call.arguments[arg].offset};
        }
        step.result = {call.result.buffer, call.result.offset};
    }
}

template <class Change>
void expect_memory(
    const void* actual_ptr,
    const void* initial_ptr,
    size_t size,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int8_t buffer,
    bool skip_calls_slot
) {
    const auto* actual = static_cast<const uint8_t*>(actual_ptr);
    const auto* initial = static_cast<const uint8_t*>(initial_ptr);
    OA_CHECK(size <= 256);
    uint8_t expected[256];
    std::memcpy(expected, initial, size);
    bool saw_calls = false;
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < size);
        if (skip_calls_slot && change.offset < 4) {
            saw_calls = true;
            OA_CHECK(actual[change.offset] == initial[change.offset]);
            continue;
        }
        expected[change.offset] = change.value;
    }
    if (skip_calls_slot) {
        OA_CHECK(saw_calls);
    }
    OA_CHECK(std::memcmp(actual, expected, size) == 0);
}

template <class Ref>
oa_ref32 object_token(Replay& replay, Ref ref) {
    if (ref.buffer < 0) {
        return static_cast<oa_ref32>(ref.offset);
    }
    return replay.token(ref.buffer);
}

ProgressGroupServices bind(Replay& replay) {
    ProgressGroupServices services{};
    services.context = &replay;
    services.gadget_construct = [](void* context, KingdomsProgress& self) -> KingdomsProgress& {
        static_cast<Replay*>(context)->take(Role::gadget_construct, {as_pointer(&self)});
        return self;
    };
    return services;
}

void finish(Replay& replay) {
    OA_CHECK(replay.index == replay.count);
}

enum ProgressClassBuffer : int8_t { progress_class_bar, progress_class_label };

struct ProgressClassCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref text{};
    int32_t bar_count{};
    uint8_t label_chars[12]{};
    uint8_t result{};
};

inline const auto& progress_class_cases =
    reference_file.cases<ProgressClassCase, 3>("progress_class");

enum DesktopExtentBuffer : int8_t {
    desktop_extent_desk,
    desktop_extent_slots,
    desktop_extent_window,
    desktop_extent_table
};

struct DesktopExtentCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref desk_begin{};
    oa::test::Ref desk_end{};
    oa::test::Ref slots_slot{};
    oa::test::Ref window_calls{};
    /// Index into desktop_extent_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_extent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DesktopExtentCalled : uint8_t { desktop_extent_calls_tick };

inline const auto& desktop_extent_cases =
    reference_file.cases<DesktopExtentCase, 2>("desktop_extent");
inline const auto& desktop_extent_changes = reference_file.changes<8>("desktop_extent");
inline const auto& desktop_extent_calls =
    reference_file.calls<DesktopExtentCalled, 1, 1>("desktop_extent");

void check_progress_names() {
    for (const auto& item : progress_class_cases) {
        const char* name =
            item.text.buffer < 0 ? nullptr : reinterpret_cast<const char*>(item.label_chars);
        OA_CHECK(progress_class_name_is(name) == (item.result != 0));
    }
}

void check_desktop_extent() {
    for (const auto& item : desktop_extent_cases) {
        KingdomsUiBlock desk{};
        KingdomsWindow window{};
        Replay live;
        live.add_pointer(desktop_extent_desk, &desk, sizeof desk);
        live.add_pointer(desktop_extent_window, &window, sizeof window);
        oa_ref32 slot = object_token(live, item.slots_slot);
        live.add_pointer(desktop_extent_slots, &slot, sizeof slot);
        desk.begin = object_token(live, item.desk_begin);
        desk.end = desk.begin + static_cast<oa_ref32>(item.desk_end.offset);
        desk.cap = desk.end;
        const auto initial = desk;
        ToolkitStore store{};
        store.context = &live;
        store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& replay = *static_cast<Replay*>(context);
            for (int i = 0; i < replay.id_count; ++i) {
                auto& id = replay.ids[i];
                if (id.token == ref) {
                    return const_cast<uint8_t*>(id.pointer);
                }
            }
            OA_CHECK(false);
            return nullptr;
        };
        store.reference_of = [](void* context, const void* ptr) {
            auto& replay = *static_cast<Replay*>(context);
            return replay.token(replay.buffer_holding(ptr));
        };
        ToolkitHooks hooks{};
        hooks.context = &live;
        hooks.tick = [](void* context, oa_ref32 ref) {
            static_cast<Replay*>(context)->take(Role::tick, {as_number(ref)});
        };
        live.role[static_cast<int>(Role::tick)] = desktop_extent_calls_tick;
        load_calls(live, desktop_extent_calls, item.first_call, item.call_count);
        const ToolkitAccess access(store, hooks, live.token(desktop_extent_desk));
        access.gui_set_top_and_width(item.width, item.height);
        expect_memory(
            &desk,
            &initial,
            sizeof desk,
            desktop_extent_changes,
            item.first_change,
            item.change_count,
            desktop_extent_desk,
            false
        );
        finish(live);
    }
}

enum MaskAmountBuffer : int8_t { mask_amount_widget };

struct MaskAmountCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t amount{};
    int32_t widget_prior{};
    int32_t widget_limit{};
    /// Index into mask_amount_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mask_amount_cases = reference_file.cases<MaskAmountCase, 8>("mask_amount");
inline const auto& mask_amount_changes = reference_file.changes<5>("mask_amount");

void check_progress_value() {
    for (const auto& item : mask_amount_cases) {
        KingdomsProgress bar{};
        bar.range = item.widget_limit;
        bar.value = item.widget_prior;
        const auto initial = bar;
        progress_set_value(bar, item.amount);
        expect_memory(
            &bar,
            &initial,
            sizeof bar,
            mask_amount_changes,
            item.first_change,
            item.change_count,
            mask_amount_widget,
            false
        );
    }
}

void check_progress_construct() {
    for (const ProgressConstructCase& item : progress_construct_cases) {
        KingdomsProgress progress{};
        std::memset(&progress, 0xa5, sizeof progress);
        progress.window.frame_begin = 0;
        progress.window.text_begin = 0;
        progress.window.sound_begin = 0;
        progress.window.state_count = 0;
        KingdomsProgress initial = progress;
        Replay replay;
        replay.case_name = item.name;
        replay.add_pointer(progress_construct_progress, &progress, sizeof progress);
        replay.role[static_cast<int>(Role::gadget_construct)] =
            progress_construct_calls_gadget_construct;
        replay.role[static_cast<int>(Role::set_state_count)] =
            progress_construct_calls_set_state_count;
        replay.role[static_cast<int>(Role::set_state)] = progress_construct_calls_set_state;
        load_calls(replay, progress_construct_calls, item.first_call, item.call_count);

        // The recorder stubbed the two state setters. Run both for real
        // and check the stored values against their recorded arguments.
        struct Rows {
            uint8_t bytes[48]{};
            oa_ref32 used{};
        } rows;

        auto services = bind(replay);
        services.store.context = &rows;
        services.store.allocate = [](void* context, uint32_t size) -> oa_ref32 {
            auto& storage = *static_cast<Rows*>(context);
            if (size > sizeof storage.bytes - storage.used) {
                return 0;
            }
            const oa_ref32 block = storage.used + 1;
            storage.used += size;
            return block;
        };
        services.store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& storage = *static_cast<Rows*>(context);
            return ref && ref <= storage.used ? &storage.bytes[ref - 1] : nullptr;
        };
        OA_CHECK(&progress_construct(progress, services, {}) == &progress);
        replay.take(
            Role::set_state_count, {as_pointer(&progress), as_number(progress.window.state_count)}
        );
        replay.take(
            Role::set_state, {as_pointer(&progress), as_number(progress.window.state_index)}
        );
        // The test store allocates three contiguous rows starting at 1.
        initial.window.frame_begin = 1;
        initial.window.frame_end = 17;
        initial.window.frame_cap = 17;
        initial.window.text_begin = 17;
        initial.window.text_end = 33;
        initial.window.text_cap = 33;
        initial.window.sound_begin = 33;
        initial.window.sound_end = 49;
        initial.window.sound_cap = 49;
        initial.window.state_count = static_cast<int32_t>(replay.steps[1].args[1].offset);
        initial.window.state_index = static_cast<int32_t>(replay.steps[2].args[1].offset);
        expect_memory(
            &progress,
            &initial,
            sizeof progress,
            progress_construct_changes,
            item.first_change,
            item.change_count,
            progress_construct_progress,
            true
        );
        finish(replay);
    }
}

struct GroupWindows {
    KingdomsWindow records[6]{};
    oa_ref32 slots[4]{};
    Replay replay;

    ToolkitStore store() {
        ToolkitStore result{};
        result.context = this;
        result.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& self = *static_cast<GroupWindows*>(context);
            if (ref >= k_list_base && ref < k_list_base + sizeof self.slots) {
                return reinterpret_cast<uint8_t*>(self.slots) + (ref - k_list_base);
            }
            for (int8_t i = 0; i < 6; ++i) {
                if (self.replay.token(i) == ref) {
                    return reinterpret_cast<uint8_t*>(&self.records[i]);
                }
            }
            OA_CHECK(false);
            return nullptr;
        };
        result.reference_of = [](void* context, const void* pointer) -> oa_ref32 {
            auto& self = *static_cast<GroupWindows*>(context);
            for (int8_t i = 0; i < 6; ++i) {
                if (&self.records[i] == pointer) {
                    return self.replay.token(i);
                }
            }
            OA_CHECK(false);
            return 0;
        };
        return result;
    }
};

void check_group_routing() {
    for (const auto& item : group_forward_cases) {
        GroupWindows owner;
        auto& replay = owner.replay;
        replay.case_name = item.name;
        WindowNotify note{};
        replay.add_pointer(group_forward_note, &note, sizeof note);
        auto& box = owner.records[group_forward_box];
        box.parent = object_token(replay, item.box_parent);
        replay.role[static_cast<int>(Role::notify)] = group_forward_calls_notify;
        load_calls(replay, group_forward_calls, item.first_call, item.call_count);
        ToolkitHooks hooks{};
        hooks.context = &replay;
        hooks.notify = [](void* context, oa_ref32 window, const WindowNotify* event) {
            static_cast<Replay*>(context)->take(
                Role::notify, {as_number(window), as_pointer(event)}
            );
        };
        const auto store = owner.store();
        const ToolkitAccess access(store, hooks);
        group_box_forward_message(box, item.event.buffer < 0 ? nullptr : &note, access);
        finish(replay);
    }
}

} // namespace

void check_progress_group() {
    check_progress_names();
    check_desktop_extent();
    check_progress_value();
    check_progress_construct();
    check_group_routing();
}
