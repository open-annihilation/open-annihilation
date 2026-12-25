// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Animated buttons, the group box, the message box, the progress child, and the help clock.

#include "oa/kingdoms/ui/gui/anim_buttons.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"
#include <array>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

// Reference cases, generated: set hspryjwknv, 4 cases. Do not edit by hand.
enum BinkActivateBuffer : int8_t { bink_activate_button, bink_activate_sounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BinkActivateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BinkActivateCase {
    const char* name{};
    BinkActivateRef self{};
    int32_t ignored{};
    int32_t button_state_index{};
    int32_t button_state_count{};
    BinkActivateRef button_sound_begin{};
    uint8_t result{};
    /// Index into bink_activate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bink_activate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BinkActivateCase bink_activate_cases[] = {
    {"disabled", {bink_activate_button, 0}, 0, 0, 8, {bink_activate_sounds, 0}, 1u, 0, 0, 0, 0},
    {"selected", {bink_activate_button, 0}, 0, 1, 8, {bink_activate_sounds, 0}, 1u, 0, 0, 0, 0},
    {"negative", {bink_activate_button, 0}, 0, -1, 8, {bink_activate_sounds, 0}, 1u, 0, 0, 0, 0},
    {"idle", {bink_activate_button, 0}, 0, 2, 8, {bink_activate_sounds, 0}, 1u, 0, 1, 0, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BinkActivateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BinkActivateChange bink_activate_changes[] = {
    {bink_activate_button, 60, 0x04},
};

enum BinkActivateCalled : uint8_t {
    bink_activate_calls_capture,
    bink_activate_calls_play,
    bink_activate_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BinkActivateCall {
    BinkActivateCalled called{};
    uint8_t argument_count{};
    BinkActivateRef arguments[2]{};
    BinkActivateRef result{};
};

inline constexpr BinkActivateCall bink_activate_calls[] = {
    {bink_activate_calls_capture,
     2,
     {{bink_activate_button, 0}, {bink_activate_button, 0}},
     {-1, 0}},
    {bink_activate_calls_play, 1, {{-1, 161}}, {-1, 0}},
    {bink_activate_calls_release, 0, {}, {-1, 0}},
    {bink_activate_calls_play, 1, {{-1, 162}}, {-1, 0}},
};
// End of reference cases hspryjwknv.

// Reference cases, generated: set shtgjgxtmv, 1 case. Do not edit by hand.
enum BuildMovieBuffer : int8_t {
    build_movie_button,
    build_movie_source,
    build_movie_parent,
    build_movie_handles
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildMovieRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildMovieCase {
    const char* name{};
    BuildMovieRef self{};
    BuildMovieRef original{};
    uint8_t button_hot{};
    int32_t button_shown{};
    int32_t button_x{};
    int32_t button_y{};
    int32_t button_width{};
    int32_t button_height{};
    BuildMovieRef source_parent{};
    BuildMovieRef source_sounds{};
    int32_t handles_value[3]{};
    BuildMovieRef result{};
    /// Index into build_movie_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_movie_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildMovieCase build_movie_cases[] = {
    {"copy sounds",
     {build_movie_button, 0},
     {build_movie_source, 0},
     1u,
     2,
     3,
     4,
     5,
     6,
     {build_movie_parent, 0},
     {build_movie_handles, 0},
     {31, 32, 33},
     {build_movie_button, 0},
     0,
     14,
     0,
     24},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildMovieChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildMovieChange build_movie_changes[] = {
    {build_movie_button, 0, 0x10},
    {build_movie_button, 1, 0x22},
    {build_movie_button, 2, 0x88},
    {build_movie_button, 41, 0x13},
    {build_movie_button, 43, 0x38},
    {build_movie_button, 60, 0x02},
    {build_movie_button, 64, 0x08},
    {build_movie_button, 313, 0x00},
    {build_movie_button, 314, 0x00},
    {build_movie_button, 318, 0x00},
    {build_movie_button, 322, 0x00},
    {build_movie_button, 326, 0x00},
    {build_movie_button, 330, 0x00},
    {build_movie_source, 23, 0x01},
};

enum BuildMovieCalled : uint8_t {
    build_movie_calls_base,
    build_movie_calls_open,
    build_movie_calls_stream,
    build_movie_calls_write,
    build_movie_calls_read,
    build_movie_calls_load,
    build_movie_calls_resize,
    build_movie_calls_state,
    build_movie_calls_attach,
    build_movie_calls_sound,
    build_movie_calls_retain,
    build_movie_calls_close,
    build_movie_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildMovieCall {
    BuildMovieCalled called{};
    uint8_t argument_count{};
    BuildMovieRef arguments[3]{};
    BuildMovieRef result{};
};

inline constexpr BuildMovieCall build_movie_calls[] = {
    {build_movie_calls_base, 1, {{build_movie_button, 0}}, {build_movie_button, 0}},
    {build_movie_calls_open, 1, {{build_movie_button, 121}}, {-1, 0}},
    {build_movie_calls_open, 1, {{build_movie_button, 145}}, {-1, 0}},
    {build_movie_calls_open, 1, {{build_movie_button, 169}}, {-1, 0}},
    {build_movie_calls_open, 1, {{build_movie_button, 193}}, {-1, 0}},
    {build_movie_calls_open, 1, {{build_movie_button, 217}}, {-1, 0}},
    {build_movie_calls_open, 1, {{build_movie_button, 241}}, {-1, 0}},
    {build_movie_calls_open, 1, {{build_movie_button, 265}}, {-1, 0}},
    {build_movie_calls_open, 1, {{build_movie_button, 289}}, {-1, 0}},
    {build_movie_calls_stream, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {build_movie_calls_write, 2, {{-2, 0}, {build_movie_source, 0}}, {-1, 0}},
    {build_movie_calls_read, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {build_movie_calls_load, 2, {{build_movie_button, 0}, {-2, 0}}, {-1, 0}},
    {build_movie_calls_resize, 2, {{build_movie_button, 0}, {-1, 8}}, {-1, 0}},
    {build_movie_calls_state, 2, {{build_movie_button, 0}, {-1, 2}}, {-1, 0}},
    {build_movie_calls_attach, 2, {{build_movie_button, 0}, {build_movie_parent, 0}}, {-1, 0}},
    {build_movie_calls_sound, 3, {{build_movie_button, 0}, {-1, 0}, {-1, 31}}, {-1, 0}},
    {build_movie_calls_retain, 1, {{-1, 31}}, {-1, 0}},
    {build_movie_calls_sound, 3, {{build_movie_button, 0}, {-1, 1}, {-1, 32}}, {-1, 0}},
    {build_movie_calls_retain, 1, {{-1, 32}}, {-1, 0}},
    {build_movie_calls_sound, 3, {{build_movie_button, 0}, {-1, 2}, {-1, 33}}, {-1, 0}},
    {build_movie_calls_retain, 1, {{-1, 33}}, {-1, 0}},
    {build_movie_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {build_movie_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases shtgjgxtmv.

// Reference cases, generated: set tnyvgmnyxk, 1 case. Do not edit by hand.
enum BuildRadioBuffer : int8_t {
    build_radio_button,
    build_radio_source,
    build_radio_parent,
    build_radio_handles,
    build_radio_lock,
    build_radio_resources,
    build_radio_file,
    build_radio_sequence,
    build_radio_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildRadioRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildRadioCase {
    const char* name{};
    BuildRadioRef self{};
    BuildRadioRef original{};
    BuildRadioRef source_parent{};
    BuildRadioRef source_frames{};
    BuildRadioRef source_table{};
    int32_t handles_value{};
    BuildRadioRef result{};
    /// Index into build_radio_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_radio_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildRadioCase build_radio_cases[] = {
    {"copy frames",
     {build_radio_button, 0},
     {build_radio_source, 0},
     {build_radio_parent, 0},
     {build_radio_handles, 0},
     {build_radio_methods, 0},
     73,
     {build_radio_button, 0},
     0,
     7,
     0,
     20},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildRadioChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildRadioChange build_radio_changes[] = {
    {build_radio_button, 0, 0x10},
    {build_radio_button, 1, 0x1e},
    {build_radio_button, 2, 0x8d},
    {build_radio_button, 41, 0x12},
    {build_radio_button, 43, 0x38},
    {build_radio_button, 60, 0x02},
    {build_radio_button, 64, 0x04},
};

enum BuildRadioCalled : uint8_t {
    build_radio_calls_base,
    build_radio_calls_stream,
    build_radio_calls_write,
    build_radio_calls_read,
    build_radio_calls_load,
    build_radio_calls_resize,
    build_radio_calls_state,
    build_radio_calls_attach,
    build_radio_calls_open,
    build_radio_calls_acquire,
    build_radio_calls_info,
    build_radio_calls_images,
    build_radio_calls_free,
    build_radio_calls_detach,
    build_radio_calls_dispose,
    build_radio_calls_unlock,
    build_radio_calls_close,
    build_radio_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildRadioCall {
    BuildRadioCalled called{};
    uint8_t argument_count{};
    BuildRadioRef arguments[6]{};
    BuildRadioRef result{};
};

inline constexpr BuildRadioCall build_radio_calls[] = {
    {build_radio_calls_base, 1, {{build_radio_button, 0}}, {build_radio_button, 0}},
    {build_radio_calls_stream, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {build_radio_calls_write, 2, {{-2, 0}, {build_radio_source, 0}}, {-1, 0}},
    {build_radio_calls_read, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {build_radio_calls_load, 2, {{build_radio_button, 0}, {-2, 0}}, {-1, 0}},
    {build_radio_calls_resize, 2, {{build_radio_button, 0}, {-1, 4}}, {-1, 0}},
    {build_radio_calls_state, 2, {{build_radio_button, 0}, {-1, 2}}, {-1, 0}},
    {build_radio_calls_attach, 2, {{build_radio_button, 0}, {build_radio_parent, 0}}, {-1, 0}},
    {build_radio_calls_open, 0, {}, {build_radio_lock, 0}},
    {build_radio_calls_acquire, 1, {{build_radio_lock, 0}}, {build_radio_resources, 0}},
    {build_radio_calls_info,
     6,
     {{build_radio_resources, 0}, {-1, 73}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}},
     {-1, 0}},
    {build_radio_calls_images,
     5,
     {{build_radio_button, 0},
      {build_radio_file, 0},
      {build_radio_sequence, 0},
      {-1, 12},
      {-1, 18}},
     {-1, 0}},
    {build_radio_calls_free, 1, {{build_radio_file, 0}}, {-1, 0}},
    {build_radio_calls_free, 1, {{build_radio_sequence, 0}}, {-1, 0}},
    {build_radio_calls_detach, 1, {{build_radio_source, 0}}, {-1, 0}},
    {build_radio_calls_dispose, 2, {{build_radio_source, 0}, {-1, 1}}, {-1, 0}},
    {build_radio_calls_open, 0, {}, {build_radio_lock, 0}},
    {build_radio_calls_unlock, 1, {{build_radio_lock, 0}}, {-1, 0}},
    {build_radio_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {build_radio_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases tnyvgmnyxk.

// Reference cases, generated: set znsxrzykzj, 1 case. Do not edit by hand.
enum ButtonBaseBuffer : int8_t { button_base_button };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonBaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonBaseCase {
    const char* name{};
    ButtonBaseRef self{};
    ButtonBaseRef result{};
    /// Index into button_base_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_base_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonBaseCase button_base_cases[] = {
    {"base", {button_base_button, 0}, {button_base_button, 0}, 0, 3, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonBaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ButtonBaseChange button_base_changes[] = {
    {button_base_button, 0, 0x10},
    {button_base_button, 1, 0x0a},
    {button_base_button, 2, 0x8f},
};

enum ButtonBaseCalled : uint8_t {
    button_base_calls_window,
    button_base_calls_resize,
    button_base_calls_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonBaseCall {
    ButtonBaseCalled called{};
    uint8_t argument_count{};
    ButtonBaseRef arguments[2]{};
    ButtonBaseRef result{};
};

inline constexpr ButtonBaseCall button_base_calls[] = {
    {button_base_calls_window, 1, {{button_base_button, 0}}, {button_base_button, 0}},
    {button_base_calls_resize, 2, {{button_base_button, 0}, {-1, 3}}, {-1, 0}},
    {button_base_calls_state, 2, {{button_base_button, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases znsxrzykzj.

// Reference cases, generated: set sgqhkvhskv, 5 cases. Do not edit by hand.
enum AnimClassNameBuffer : int8_t { anim_class_name_button, anim_class_name_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnimClassNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AnimClassNameCase {
    const char* name{};
    AnimClassNameRef self{};
    AnimClassNameRef sought{};
    uint8_t label_text[24]{};
    uint8_t result{};
};

inline constexpr AnimClassNameCase anim_class_name_cases[] = {
    {"AnimButton",
     {anim_class_name_button, 0},
     {anim_class_name_label, 0},
     {65u, 110u, 105u, 109u, 66u, 117u, 116u, 116u, 111u, 110u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u},
     1u},
    {"AnimButton extra",
     {anim_class_name_button, 0},
     {anim_class_name_label, 0},
     {65u, 110u, 105u, 109u, 66u, 117u, 116u, 116u, 111u, 110u, 88u, 0u,
      0u,  0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u,   0u,   0u,  0u},
     0u},
    {"empty",
     {anim_class_name_button, 0},
     {anim_class_name_label, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"progress name",
     {anim_class_name_button, 0},
     {anim_class_name_label, 0},
     {65u, 110u, 105u, 109u, 80u, 114u, 111u, 103u, 114u, 101u, 115u, 115u,
      66u, 97u,  114u, 0u,   0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u},
     0u},
    {"lower",
     {anim_class_name_button, 0},
     {anim_class_name_label, 0},
     {97u, 110u, 105u, 109u, 98u, 117u, 116u, 116u, 111u, 110u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u},
     0u},
};
// End of reference cases sgqhkvhskv.

// Reference cases, generated: set htgtjhrgwp, 5 cases. Do not edit by hand.
enum ProgressClassNameBuffer : int8_t { progress_class_name_button, progress_class_name_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressClassNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressClassNameCase {
    const char* name{};
    ProgressClassNameRef self{};
    ProgressClassNameRef sought{};
    uint8_t label_text[24]{};
    uint8_t result{};
};

inline constexpr ProgressClassNameCase progress_class_name_cases[] = {
    {"AnimProgressBar",
     {progress_class_name_button, 0},
     {progress_class_name_label, 0},
     {65u, 110u, 105u, 109u, 80u, 114u, 111u, 103u, 114u, 101u, 115u, 115u,
      66u, 97u,  114u, 0u,   0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u},
     1u},
    {"AnimButton",
     {progress_class_name_button, 0},
     {progress_class_name_label, 0},
     {65u, 110u, 105u, 109u, 66u, 117u, 116u, 116u, 111u, 110u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u},
     0u},
    {"prefix",
     {progress_class_name_button, 0},
     {progress_class_name_label, 0},
     {65u, 110u, 105u, 109u, 80u, 114u, 111u, 103u, 114u, 101u, 115u, 115u,
      0u,  0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u},
     0u},
    {"empty",
     {progress_class_name_button, 0},
     {progress_class_name_label, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"longer",
     {progress_class_name_button, 0},
     {progress_class_name_label, 0},
     {65u, 110u, 105u, 109u, 80u, 114u, 111u, 103u, 114u, 101u, 115u, 115u,
      66u, 97u,  114u, 88u,  0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u},
     0u},
};
// End of reference cases htgtjhrgwp.

// Reference cases, generated: set xjwmmrrwyw, 4 cases. Do not edit by hand.
enum ClearHittableBuffer : int8_t {
    clear_hittable_phantom,
    clear_hittable_node,
    clear_hittable_child,
    clear_hittable_kids
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearHittableRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearHittableCase {
    const char* name{};
    ClearHittableRef owner{};
    ClearHittableRef window{};
    uint8_t node_hittable{};
    ClearHittableRef node_children_begin{};
    ClearHittableRef node_children_end{};
    uint8_t child_hittable{};
    ClearHittableRef child_children_begin{};
    ClearHittableRef child_children_end{};
    ClearHittableRef kids_first{};
    /// Index into clear_hittable_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearHittableCase clear_hittable_cases[] = {
    {"null",
     {clear_hittable_phantom, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0},
    {"no children",
     {clear_hittable_phantom, 0},
     {clear_hittable_node, 0},
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     1},
    {"one child",
     {clear_hittable_phantom, 0},
     {clear_hittable_node, 0},
     1u,
     {clear_hittable_kids, 0},
     {clear_hittable_kids, 4},
     1u,
     {-1, 0},
     {-1, 0},
     {clear_hittable_child, 0},
     1,
     2},
    {"short span",
     {clear_hittable_phantom, 0},
     {clear_hittable_node, 0},
     1u,
     {clear_hittable_kids, 0},
     {clear_hittable_kids, 1},
     1u,
     {-1, 0},
     {-1, 0},
     {clear_hittable_child, 0},
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearHittableChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearHittableChange clear_hittable_changes[] = {
    {clear_hittable_node, 21, 0x00},
    {clear_hittable_node, 21, 0x00},
    {clear_hittable_child, 21, 0x00},
    {clear_hittable_node, 21, 0x00},
};
// End of reference cases xjwmmrrwyw.

// Reference cases, generated: set ggvrrpmhqw, 1 case. Do not edit by hand.
enum CloseMoviesBuffer : int8_t { close_movies_button };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseMoviesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseMoviesCase {
    const char* name{};
    CloseMoviesRef self{};
    /// Index into close_movies_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_movies_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CloseMoviesCase close_movies_cases[] = {
    {"reverse order", {close_movies_button, 0}, 0, 3, 0, 9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseMoviesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CloseMoviesChange close_movies_changes[] = {
    {close_movies_button, 0, 0x10},
    {close_movies_button, 1, 0x22},
    {close_movies_button, 2, 0x88},
};

enum CloseMoviesCalled : uint8_t { close_movies_calls_close, close_movies_calls_finish };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseMoviesCall {
    CloseMoviesCalled called{};
    uint8_t argument_count{};
    CloseMoviesRef arguments[1]{};
    CloseMoviesRef result{};
};

inline constexpr CloseMoviesCall close_movies_calls[] = {
    {close_movies_calls_close, 1, {{close_movies_button, 289}}, {-1, 0}},
    {close_movies_calls_close, 1, {{close_movies_button, 265}}, {-1, 0}},
    {close_movies_calls_close, 1, {{close_movies_button, 241}}, {-1, 0}},
    {close_movies_calls_close, 1, {{close_movies_button, 217}}, {-1, 0}},
    {close_movies_calls_close, 1, {{close_movies_button, 193}}, {-1, 0}},
    {close_movies_calls_close, 1, {{close_movies_button, 169}}, {-1, 0}},
    {close_movies_calls_close, 1, {{close_movies_button, 145}}, {-1, 0}},
    {close_movies_calls_close, 1, {{close_movies_button, 121}}, {-1, 0}},
    {close_movies_calls_finish, 1, {{close_movies_button, 0}}, {-1, 0}},
};
// End of reference cases ggvrrpmhqw.

// Reference cases, generated: set mgsgpnxkjz, 11 cases. Do not edit by hand.
enum ContainsPointBuffer : int8_t { contains_point_button };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ContainsPointRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ContainsPointCase {
    const char* name{};
    ContainsPointRef self{};
    int32_t x{};
    int32_t y{};
    int32_t button_left{};
    int32_t button_top{};
    int32_t button_width{};
    int32_t button_height{};
    int32_t button_hit_left{};
    int32_t button_hit_top{};
    int32_t button_hit_width{};
    int32_t button_hit_height{};
    int32_t result{};
};

inline constexpr ContainsPointCase contains_point_cases[] = {
    {"widget corner", {contains_point_button, 0}, 10, 20, 10, 20, 30, 40, 0, 0, 0, 0, 1},
    {"widget far corner", {contains_point_button, 0}, 40, 60, 10, 20, 30, 40, 0, 0, 0, 0, 1},
    {"past widget x", {contains_point_button, 0}, 41, 20, 10, 20, 30, 40, 0, 0, 0, 0, 0},
    {"past widget y", {contains_point_button, 0}, 10, 61, 10, 20, 30, 40, 0, 0, 0, 0, 0},
    {"before widget", {contains_point_button, 0}, 9, 20, 10, 20, 30, 40, 0, 0, 0, 0, 0},
    {"zero width uses widget",
     {contains_point_button, 0},
     10,
     20,
     10,
     20,
     30,
     40,
     100,
     200,
     0,
     10,
     1},
    {"zero height ignores hit",
     {contains_point_button, 0},
     100,
     200,
     10,
     20,
     30,
     40,
     100,
     200,
     5,
     0,
     0},
    {"hit corner", {contains_point_button, 0}, 100, 200, 10, 20, 30, 40, 100, 200, 5, 6, 1},
    {"hit far corner", {contains_point_button, 0}, 105, 206, 0, 0, 0, 0, 100, 200, 5, 6, 1},
    {"past hit", {contains_point_button, 0}, 106, 200, 0, 0, 0, 0, 100, 200, 5, 6, 0},
    {"wrapped box", {contains_point_button, 0}, 2147483640, 0, 2147483640, 0, 20, 1, 0, 0, 0, 0, 0},
};
// End of reference cases mgsgpnxkjz.

// Reference cases, generated: set ygyxpzzphv, 2 cases. Do not edit by hand.
enum DestroyRowsBuffer : int8_t {
    destroy_rows_button,
    destroy_rows_rows,
    destroy_rows_flags,
    destroy_rows_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyRowsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyRowsCase {
    const char* name{};
    DestroyRowsRef self{};
    DestroyRowsRef button_rows{};
    DestroyRowsRef button_end{};
    DestroyRowsRef button_capacity{};
    DestroyRowsRef button_flags{};
    DestroyRowsRef button_flags_end{};
    DestroyRowsRef button_flags_cap{};
    DestroyRowsRef rows_first[3]{};
    DestroyRowsRef rows_second[3]{};
    uint32_t flags_value[3]{};
    int32_t frames_value[6]{};
    /// Index into destroy_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_rows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyRowsCase destroy_rows_cases[] = {
    {"two rows",
     {destroy_rows_button, 0},
     {destroy_rows_rows, 0},
     {destroy_rows_rows, 32},
     {destroy_rows_rows, 48},
     {destroy_rows_flags, 0},
     {destroy_rows_flags, 8},
     {destroy_rows_flags, 12},
     {{destroy_rows_frames, 0}, {destroy_rows_frames, 4}, {destroy_rows_frames, 4}},
     {{destroy_rows_frames, 4}, {destroy_rows_frames, 12}, {destroy_rows_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     0,
     36,
     0,
     8},
    {"empty",
     {destroy_rows_button, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {0u, 0u, 0u},
     {0, 0, 0, 0, 0, 0},
     36,
     3,
     8,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DestroyRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DestroyRowsChange destroy_rows_changes[] = {
    {destroy_rows_button, 0, 0x10},   {destroy_rows_button, 1, 0xdc},
    {destroy_rows_button, 2, 0xc9},   {destroy_rows_button, 142, 0x00},
    {destroy_rows_button, 144, 0x00}, {destroy_rows_button, 145, 0x00},
    {destroy_rows_button, 146, 0x00}, {destroy_rows_button, 148, 0x00},
    {destroy_rows_button, 149, 0x00}, {destroy_rows_button, 150, 0x00},
    {destroy_rows_button, 152, 0x00}, {destroy_rows_button, 158, 0x00},
    {destroy_rows_button, 160, 0x00}, {destroy_rows_button, 161, 0x00},
    {destroy_rows_button, 162, 0x00}, {destroy_rows_button, 164, 0x00},
    {destroy_rows_button, 165, 0x00}, {destroy_rows_button, 166, 0x00},
    {destroy_rows_button, 168, 0x00}, {destroy_rows_rows, 5, 0x00},
    {destroy_rows_rows, 7, 0x00},     {destroy_rows_rows, 8, 0x00},
    {destroy_rows_rows, 9, 0x00},     {destroy_rows_rows, 11, 0x00},
    {destroy_rows_rows, 12, 0x00},    {destroy_rows_rows, 13, 0x00},
    {destroy_rows_rows, 15, 0x00},    {destroy_rows_rows, 20, 0x00},
    {destroy_rows_rows, 21, 0x00},    {destroy_rows_rows, 23, 0x00},
    {destroy_rows_rows, 24, 0x00},    {destroy_rows_rows, 25, 0x00},
    {destroy_rows_rows, 27, 0x00},    {destroy_rows_rows, 28, 0x00},
    {destroy_rows_rows, 29, 0x00},    {destroy_rows_rows, 31, 0x00},
    {destroy_rows_button, 0, 0x10},   {destroy_rows_button, 1, 0xdc},
    {destroy_rows_button, 2, 0xc9},
};

enum DestroyRowsCalled : uint8_t {
    destroy_rows_calls_drop,
    destroy_rows_calls_free,
    destroy_rows_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyRowsCall {
    DestroyRowsCalled called{};
    uint8_t argument_count{};
    DestroyRowsRef arguments[1]{};
    DestroyRowsRef result{};
};

inline constexpr DestroyRowsCall destroy_rows_calls[] = {
    {destroy_rows_calls_drop, 1, {{-1, 11}}, {-1, 0}},
    {destroy_rows_calls_drop, 1, {{-1, 22}}, {-1, 0}},
    {destroy_rows_calls_drop, 1, {{-1, 4294967295}}, {-1, 0}},
    {destroy_rows_calls_free, 1, {{destroy_rows_flags, 0}}, {-1, 0}},
    {destroy_rows_calls_free, 1, {{destroy_rows_frames, 0}}, {-1, 0}},
    {destroy_rows_calls_free, 1, {{destroy_rows_frames, 4}}, {-1, 0}},
    {destroy_rows_calls_free, 1, {{destroy_rows_rows, 0}}, {-1, 0}},
    {destroy_rows_calls_finish, 1, {{destroy_rows_button, 0}}, {-1, 0}},
    {destroy_rows_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {destroy_rows_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {destroy_rows_calls_finish, 1, {{destroy_rows_button, 0}}, {-1, 0}},
};
// End of reference cases ygyxpzzphv.

// Reference cases, generated: set jywgpmsmnr, 6 cases. Do not edit by hand.
enum EnterHoverBuffer : int8_t { enter_hover_button, enter_hover_sounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnterHoverRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EnterHoverCase {
    const char* name{};
    EnterHoverRef self{};
    int32_t button_state_index{};
    int32_t button_state_count{};
    EnterHoverRef button_sound_begin{};
    uint8_t button_hovering{};
    /// Index into enter_hover_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enter_hover_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EnterHoverCase enter_hover_cases[] = {
    {"disabled", {enter_hover_button, 0}, 0, 8, {enter_hover_sounds, 0}, 0u, 0, 1, 0, 0},
    {"selected", {enter_hover_button, 0}, 1, 8, {enter_hover_sounds, 0}, 0u, 1, 1, 0, 0},
    {"idle", {enter_hover_button, 0}, 2, 8, {enter_hover_sounds, 0}, 0u, 2, 2, 0, 1},
    {"release", {enter_hover_button, 0}, 4, 8, {enter_hover_sounds, 0}, 0u, 4, 1, 1, 0},
    {"enter", {enter_hover_button, 0}, 5, 8, {enter_hover_sounds, 0}, 0u, 5, 1, 1, 1},
    {"over", {enter_hover_button, 0}, 6, 8, {enter_hover_sounds, 0}, 0u, 6, 2, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EnterHoverChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EnterHoverChange enter_hover_changes[] = {
    {enter_hover_button, 169, 0x01},
    {enter_hover_button, 169, 0x01},
    {enter_hover_button, 60, 0x05},
    {enter_hover_button, 169, 0x01},
    {enter_hover_button, 169, 0x01},
    {enter_hover_button, 169, 0x01},
    {enter_hover_button, 60, 0x05},
    {enter_hover_button, 169, 0x01},
};

enum EnterHoverCalled : uint8_t { enter_hover_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EnterHoverCall {
    EnterHoverCalled called{};
    uint8_t argument_count{};
    EnterHoverRef arguments[1]{};
    EnterHoverRef result{};
};

inline constexpr EnterHoverCall enter_hover_calls[] = {
    {enter_hover_calls_play, 1, {{-1, 165}}, {-1, 0}},
    {enter_hover_calls_play, 1, {{-1, 165}}, {-1, 0}},
    {enter_hover_calls_play, 1, {{-1, 165}}, {-1, 0}},
};
// End of reference cases jywgpmsmnr.

// Reference cases, generated: set srjvhjrtmt, 3 cases. Do not edit by hand.
enum HelpDestroyBuffer : int8_t { help_destroy_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HelpDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HelpDestroyCase {
    const char* name{};
    HelpDestroyRef self{};
    int32_t reload{};
    bool reload_written{};
    int32_t reload_after{};
    /// Index into help_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into help_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HelpDestroyCase help_destroy_cases[] = {
    {"five", {help_destroy_widget, 0}, 5, true, 4, 0, 3, 0, 1},
    {"zero", {help_destroy_widget, 0}, 0, true, -1, 3, 3, 1, 1},
    {"negative", {help_destroy_widget, 0}, -2, true, -3, 6, 3, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HelpDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HelpDestroyChange help_destroy_changes[] = {
    {help_destroy_widget, 0, 0x10},
    {help_destroy_widget, 1, 0x3d},
    {help_destroy_widget, 2, 0xcd},
    {help_destroy_widget, 0, 0x10},
    {help_destroy_widget, 1, 0x3d},
    {help_destroy_widget, 2, 0xcd},
    {help_destroy_widget, 0, 0x10},
    {help_destroy_widget, 1, 0x3d},
    {help_destroy_widget, 2, 0xcd},
};

enum HelpDestroyCalled : uint8_t { help_destroy_calls_finish };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HelpDestroyCall {
    HelpDestroyCalled called{};
    uint8_t argument_count{};
    HelpDestroyRef arguments[1]{};
    HelpDestroyRef result{};
};

inline constexpr HelpDestroyCall help_destroy_calls[] = {
    {help_destroy_calls_finish, 1, {{help_destroy_widget, 0}}, {-1, 0}},
    {help_destroy_calls_finish, 1, {{help_destroy_widget, 0}}, {-1, 0}},
    {help_destroy_calls_finish, 1, {{help_destroy_widget, 0}}, {-1, 0}},
};
// End of reference cases srjvhjrtmt.

// Reference cases, generated: set xxqpnsmymk, 6 cases. Do not edit by hand.
enum HitSelfBuffer : int8_t { hit_self_button, hit_self_methods };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HitSelfRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HitSelfCase {
    const char* name{};
    HitSelfRef self{};
    int32_t x{};
    int32_t y{};
    HitSelfRef button_calls{};
    uint8_t button_enabled{};
    HitSelfRef result{};
    /// Index into hit_self_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HitSelfCase hit_self_cases[] = {
    {"miss", {hit_self_button, 0}, 3, 4, {hit_self_methods, 0}, 1u, {-1, 0}, 0, 1},
    {"high miss", {hit_self_button, 0}, 3, 4, {hit_self_methods, 0}, 1u, {-1, 0}, 1, 1},
    {"hidden", {hit_self_button, 0}, 8, 9, {hit_self_methods, 0}, 0u, {-1, 0}, 2, 1},
    {"shown high", {hit_self_button, 0}, 8, 9, {hit_self_methods, 0}, 0u, {-1, 0}, 3, 1},
    {"hit", {hit_self_button, 0}, 1, 2, {hit_self_methods, 0}, 1u, {hit_self_button, 0}, 4, 1},
    {"both high",
     {hit_self_button, 0},
     5,
     6,
     {hit_self_methods, 0},
     1u,
     {hit_self_button, 0},
     5,
     1},
};

enum HitSelfCalled : uint8_t { hit_self_calls_contains };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HitSelfCall {
    HitSelfCalled called{};
    uint8_t argument_count{};
    HitSelfRef arguments[3]{};
    HitSelfRef result{};
};

inline constexpr HitSelfCall hit_self_calls[] = {
    {hit_self_calls_contains, 3, {{hit_self_button, 0}, {-1, 3}, {-1, 4}}, {-1, 0}},
    {hit_self_calls_contains, 3, {{hit_self_button, 0}, {-1, 3}, {-1, 4}}, {-1, 256}},
    {hit_self_calls_contains, 3, {{hit_self_button, 0}, {-1, 8}, {-1, 9}}, {-1, 1}},
    {hit_self_calls_contains, 3, {{hit_self_button, 0}, {-1, 8}, {-1, 9}}, {-1, 1}},
    {hit_self_calls_contains, 3, {{hit_self_button, 0}, {-1, 1}, {-1, 2}}, {-1, 1}},
    {hit_self_calls_contains, 3, {{hit_self_button, 0}, {-1, 5}, {-1, 6}}, {-1, 257}},
};
// End of reference cases xxqpnsmymk.

// Reference cases, generated: set tzwqznvpxj, 5 cases. Do not edit by hand.
enum LeaveHoverBuffer : int8_t { leave_hover_button, leave_hover_sounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LeaveHoverRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LeaveHoverCase {
    const char* name{};
    LeaveHoverRef self{};
    int32_t button_state_index{};
    int32_t button_state_count{};
    LeaveHoverRef button_sound_begin{};
    uint8_t button_hovering{};
    /// Index into leave_hover_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into leave_hover_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LeaveHoverCase leave_hover_cases[] = {
    {"idle", {leave_hover_button, 0}, 2, 8, {leave_hover_sounds, 0}, 1u, 0, 1, 0, 0},
    {"enter", {leave_hover_button, 0}, 5, 8, {leave_hover_sounds, 0}, 1u, 1, 2, 0, 1},
    {"over", {leave_hover_button, 0}, 6, 8, {leave_hover_sounds, 0}, 1u, 3, 2, 1, 1},
    {"leave", {leave_hover_button, 0}, 7, 8, {leave_hover_sounds, 0}, 1u, 5, 1, 2, 0},
    {"press", {leave_hover_button, 0}, 3, 8, {leave_hover_sounds, 0}, 1u, 6, 1, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LeaveHoverChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LeaveHoverChange leave_hover_changes[] = {
    {leave_hover_button, 169, 0x00},
    {leave_hover_button, 60, 0x07},
    {leave_hover_button, 169, 0x00},
    {leave_hover_button, 60, 0x07},
    {leave_hover_button, 169, 0x00},
    {leave_hover_button, 169, 0x00},
    {leave_hover_button, 169, 0x00},
};

enum LeaveHoverCalled : uint8_t { leave_hover_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LeaveHoverCall {
    LeaveHoverCalled called{};
    uint8_t argument_count{};
    LeaveHoverRef arguments[1]{};
    LeaveHoverRef result{};
};

inline constexpr LeaveHoverCall leave_hover_calls[] = {
    {leave_hover_calls_play, 1, {{-1, 167}}, {-1, 0}},
    {leave_hover_calls_play, 1, {{-1, 167}}, {-1, 0}},
};
// End of reference cases tzwqznvpxj.

// Reference cases, generated: set njsqznmyvt, 7 cases. Do not edit by hand.
enum MessageBoxBuffer : int8_t {
    message_box_box,
    message_box_note,
    message_box_control,
    message_box_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MessageBoxRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MessageBoxCase {
    const char* name{};
    MessageBoxRef self{};
    MessageBoxRef notice{};
    uint8_t box_close{};
    int32_t box_result_call{};
    MessageBoxRef note_source{};
    MessageBoxRef control_title{};
    uint8_t label_text[12]{};
    /// Index into message_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into message_box_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MessageBoxCase message_box_cases[] = {
    {"ok",
     {message_box_box, 0},
     {message_box_note, 0},
     0u,
     9111312,
     {message_box_control, 0},
     {message_box_label, 0},
     {79u, 107u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     1,
     0,
     1},
    {"cancel",
     {message_box_box, 0},
     {message_box_note, 0},
     0u,
     9111312,
     {message_box_control, 0},
     {message_box_label, 0},
     {67u, 97u, 110u, 99u, 101u, 108u, 0u, 0u, 0u, 0u, 0u, 0u},
     1,
     1,
     1,
     1},
    {"yes",
     {message_box_box, 0},
     {message_box_note, 0},
     0u,
     9111312,
     {message_box_control, 0},
     {message_box_label, 0},
     {89u, 101u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     2,
     1,
     2,
     1},
    {"no",
     {message_box_box, 0},
     {message_box_note, 0},
     0u,
     9111312,
     {message_box_control, 0},
     {message_box_label, 0},
     {78u, 111u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     3,
     1,
     3,
     1},
    {"none",
     {message_box_box, 0},
     {message_box_note, 0},
     0u,
     9111312,
     {message_box_control, 0},
     {message_box_label, 0},
     {79u, 116u, 104u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     4,
     0,
     4,
     0},
    {"ok high byte",
     {message_box_box, 0},
     {message_box_note, 0},
     0u,
     9111312,
     {message_box_control, 0},
     {message_box_label, 0},
     {79u, 116u, 104u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     4,
     0,
     4,
     0},
    {"ok without call",
     {message_box_box, 0},
     {message_box_note, 0},
     0u,
     0,
     {message_box_control, 0},
     {message_box_label, 0},
     {79u, 107u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     4,
     1,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MessageBoxChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MessageBoxChange message_box_changes[] = {
    {message_box_box, 23, 0x01},
    {message_box_box, 23, 0x01},
    {message_box_box, 23, 0x01},
    {message_box_box, 23, 0x01},
    {message_box_box, 23, 0x01},
};

enum MessageBoxCalled : uint8_t { message_box_calls_result };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MessageBoxCall {
    MessageBoxCalled called{};
    uint8_t argument_count{};
    MessageBoxRef arguments[1]{};
    MessageBoxRef result{};
};

inline constexpr MessageBoxCall message_box_calls[] = {
    {message_box_calls_result, 1, {{-1, 1}}, {-1, 0}},
    {message_box_calls_result, 1, {{-1, 2}}, {-1, 0}},
    {message_box_calls_result, 1, {{-1, 4}}, {-1, 0}},
    {message_box_calls_result, 1, {{-1, 8}}, {-1, 0}},
};
// End of reference cases njsqznmyvt.

// Reference cases, generated: set ysgysrthtv, 3 cases. Do not edit by hand.
enum NotifyParentBuffer : int8_t {
    notify_parent_button,
    notify_parent_parent,
    notify_parent_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NotifyParentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NotifyParentCase {
    const char* name{};
    NotifyParentRef self{};
    int32_t ignored{};
    NotifyParentRef button_parent{};
    NotifyParentRef parent_calls{};
    int32_t result{};
    /// Index into notify_parent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NotifyParentCase notify_parent_cases[] = {
    {"no parent", {notify_parent_button, 0}, 0, {-1, 0}, {-1, 0}, 1, 0, 0},
    {"posted",
     {notify_parent_button, 0},
     0,
     {notify_parent_parent, 0},
     {notify_parent_methods, 0},
     1,
     0,
     1},
    {"high result",
     {notify_parent_button, 0},
     0,
     {notify_parent_parent, 0},
     {notify_parent_methods, 0},
     257,
     1,
     1},
};

enum NotifyParentCalled : uint8_t { notify_parent_calls_notify };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NotifyParentCall {
    NotifyParentCalled called{};
    uint8_t argument_count{};
    NotifyParentRef arguments[2]{};
    NotifyParentRef result{};
};

inline constexpr NotifyParentCall notify_parent_calls[] = {
    {notify_parent_calls_notify, 2, {{notify_parent_parent, 0}, {-2, 0}}, {-1, 0}},
    {notify_parent_calls_notify, 2, {{notify_parent_parent, 0}, {-2, 0}}, {-1, 256}},
};
// End of reference cases ysgysrthtv.

// Reference cases, generated: set hjjwqzshkk, 2 cases. Do not edit by hand.
enum NotifySecondaryBuffer : int8_t {
    notify_secondary_button,
    notify_secondary_parent,
    notify_secondary_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NotifySecondaryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NotifySecondaryCase {
    const char* name{};
    NotifySecondaryRef self{};
    int32_t ignored{};
    NotifySecondaryRef button_parent{};
    NotifySecondaryRef parent_calls{};
    int32_t result{};
    /// Index into notify_secondary_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NotifySecondaryCase notify_secondary_cases[] = {
    {"no parent", {notify_secondary_button, 0}, 0, {-1, 0}, {-1, 0}, 1, 0, 0},
    {"posted",
     {notify_secondary_button, 0},
     0,
     {notify_secondary_parent, 0},
     {notify_secondary_methods, 0},
     1,
     0,
     1},
};

enum NotifySecondaryCalled : uint8_t { notify_secondary_calls_notify };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NotifySecondaryCall {
    NotifySecondaryCalled called{};
    uint8_t argument_count{};
    NotifySecondaryRef arguments[2]{};
    NotifySecondaryRef result{};
};

inline constexpr NotifySecondaryCall notify_secondary_calls[] = {
    {notify_secondary_calls_notify, 2, {{notify_secondary_parent, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases hjjwqzshkk.

// Reference cases, generated: set kvpnmpyrjx, 5 cases. Do not edit by hand.
enum SetStateFramesBuffer : int8_t { set_state_frames_button, set_state_frames_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetStateFramesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetStateFramesCase {
    const char* name{};
    SetStateFramesRef self{};
    SetStateFramesRef title{};
    uint32_t second{};
    uint32_t third{};
    uint32_t frame{};
    int32_t button_state_count{};
    uint8_t label_text[24]{};
    int32_t result{};
    /// Index into set_state_frames_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetStateFramesCase set_state_frames_cases[] = {
    {"none",
     {set_state_frames_button, 0},
     {set_state_frames_label, 0},
     0u,
     0u,
     4u,
     0,
     {73u, 100u, 108u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     0,
     0},
    {"1 states",
     {set_state_frames_button, 0},
     {set_state_frames_label, 0},
     91u,
     27u,
     56u,
     1,
     {77u,  101u, 110u, 117u, 46u, 73u, 100u, 108u, 101u, 46u, 103u, 97u,
      102u, 0u,   0u,   0u,   0u,  0u,  0u,   0u,   0u,   0u,  0u,   0u},
     0,
     0,
     1},
    {"2 states",
     {set_state_frames_button, 0},
     {set_state_frames_label, 0},
     91u,
     27u,
     56u,
     2,
     {77u,  101u, 110u, 117u, 46u, 73u, 100u, 108u, 101u, 46u, 103u, 97u,
      102u, 0u,   0u,   0u,   0u,  0u,  0u,   0u,   0u,   0u,  0u,   0u},
     0,
     1,
     2},
    {"7 states",
     {set_state_frames_button, 0},
     {set_state_frames_label, 0},
     91u,
     27u,
     56u,
     7,
     {77u,  101u, 110u, 117u, 46u, 73u, 100u, 108u, 101u, 46u, 103u, 97u,
      102u, 0u,   0u,   0u,   0u,  0u,  0u,   0u,   0u,   0u,  0u,   0u},
     0,
     3,
     7},
    {"8 states",
     {set_state_frames_button, 0},
     {set_state_frames_label, 0},
     91u,
     27u,
     56u,
     8,
     {77u,  101u, 110u, 117u, 46u, 73u, 100u, 108u, 101u, 46u, 103u, 97u,
      102u, 0u,   0u,   0u,   0u,  0u,  0u,   0u,   0u,   0u,  0u,   0u},
     0,
     10,
     8},
};

enum SetStateFramesCalled : uint8_t { set_state_frames_calls_replace };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetStateFramesCall {
    SetStateFramesCalled called{};
    uint8_t argument_count{};
    SetStateFramesRef arguments[6]{};
    SetStateFramesRef result{};
};

inline constexpr SetStateFramesCall set_state_frames_calls[] = {
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 0},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 0},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 1},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 1}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 0},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 1},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 1}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 2},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 3},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 4},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 5},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 6},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 1}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 0},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 1},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 1}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 2},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 3},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 4},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 5},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 6},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 1}},
     {-1, 0}},
    {set_state_frames_calls_replace,
     6,
     {{set_state_frames_button, 0},
      {-1, 7},
      {set_state_frames_label, 0},
      {-2, 0},
      {-1, 56},
      {-1, 0}},
     {-1, 0}},
};
// End of reference cases kvpnmpyrjx.

// Reference cases, generated: set nypkwztspy, 4 cases. Do not edit by hand.
enum PanelTextBuffer : int8_t { panel_text_panel, panel_text_first, panel_text_last };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanelTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PanelTextCase {
    const char* name{};
    PanelTextRef self{};
    uint32_t flag{};
    PanelTextRef panel_lower{};
    int32_t panel_lower_size{};
    int32_t panel_lower_cap{};
    PanelTextRef panel_upper{};
    int32_t panel_upper_size{};
    int32_t panel_upper_cap{};
    uint8_t first_share{};
    uint8_t last_share{};
    PanelTextRef result{};
    /// Index into panel_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into panel_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PanelTextCase panel_text_cases[] = {
    {"own both",
     {panel_text_panel, 0},
     1u,
     {panel_text_first, 1},
     4,
     11,
     {panel_text_last, 1},
     7,
     14,
     0u,
     255u,
     {panel_text_panel, 0},
     0,
     10,
     0,
     4},
    {"shared",
     {panel_text_panel, 0},
     2u,
     {panel_text_first, 1},
     4,
     11,
     {panel_text_last, 1},
     7,
     14,
     1u,
     2u,
     {panel_text_panel, 0},
     10,
     12,
     4,
     1},
    {"keep panel",
     {panel_text_panel, 0},
     0u,
     {panel_text_first, 1},
     4,
     11,
     {panel_text_last, 1},
     7,
     14,
     255u,
     0u,
     {panel_text_panel, 0},
     22,
     10,
     5,
     3},
    {"empty",
     {panel_text_panel, 0},
     3u,
     {-1, 0},
     4,
     11,
     {-1, 0},
     7,
     14,
     0u,
     0u,
     {panel_text_panel, 0},
     32,
     4,
     8,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PanelTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PanelTextChange panel_text_changes[] = {
    {panel_text_panel, 125, 0x00}, {panel_text_panel, 126, 0x00}, {panel_text_panel, 128, 0x00},
    {panel_text_panel, 129, 0x00}, {panel_text_panel, 133, 0x00}, {panel_text_panel, 141, 0x00},
    {panel_text_panel, 142, 0x00}, {panel_text_panel, 144, 0x00}, {panel_text_panel, 145, 0x00},
    {panel_text_panel, 149, 0x00}, {panel_text_panel, 125, 0x00}, {panel_text_panel, 126, 0x00},
    {panel_text_panel, 128, 0x00}, {panel_text_panel, 129, 0x00}, {panel_text_panel, 133, 0x00},
    {panel_text_panel, 141, 0x00}, {panel_text_panel, 142, 0x00}, {panel_text_panel, 144, 0x00},
    {panel_text_panel, 145, 0x00}, {panel_text_panel, 149, 0x00}, {panel_text_first, 0, 0x00},
    {panel_text_last, 0, 0x01},    {panel_text_panel, 125, 0x00}, {panel_text_panel, 126, 0x00},
    {panel_text_panel, 128, 0x00}, {panel_text_panel, 129, 0x00}, {panel_text_panel, 133, 0x00},
    {panel_text_panel, 141, 0x00}, {panel_text_panel, 142, 0x00}, {panel_text_panel, 144, 0x00},
    {panel_text_panel, 145, 0x00}, {panel_text_panel, 149, 0x00}, {panel_text_panel, 129, 0x00},
    {panel_text_panel, 133, 0x00}, {panel_text_panel, 145, 0x00}, {panel_text_panel, 149, 0x00},
};

enum PanelTextCalled : uint8_t { panel_text_calls_free, panel_text_calls_finish };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanelTextCall {
    PanelTextCalled called{};
    uint8_t argument_count{};
    PanelTextRef arguments[1]{};
    PanelTextRef result{};
};

inline constexpr PanelTextCall panel_text_calls[] = {
    {panel_text_calls_free, 1, {{panel_text_last, 0}}, {-1, 0}},
    {panel_text_calls_free, 1, {{panel_text_first, 0}}, {-1, 0}},
    {panel_text_calls_finish, 1, {{panel_text_panel, 0}}, {-1, 0}},
    {panel_text_calls_free, 1, {{panel_text_panel, 0}}, {-1, 0}},
    {panel_text_calls_finish, 1, {{panel_text_panel, 0}}, {-1, 0}},
    {panel_text_calls_free, 1, {{panel_text_last, 0}}, {-1, 0}},
    {panel_text_calls_free, 1, {{panel_text_first, 0}}, {-1, 0}},
    {panel_text_calls_finish, 1, {{panel_text_panel, 0}}, {-1, 0}},
    {panel_text_calls_finish, 1, {{panel_text_panel, 0}}, {-1, 0}},
    {panel_text_calls_free, 1, {{panel_text_panel, 0}}, {-1, 0}},
};
// End of reference cases nypkwztspy.

// Reference cases, generated: set xvzzgxkxhq, 5 cases. Do not edit by hand.
struct PanelsAreOpenCase {
    const char* name{};
    int32_t presence{};
    int32_t result{};
    bool presence_written{};
    int32_t presence_after{};
};

inline constexpr PanelsAreOpenCase panels_are_open_cases[] = {
    {"none", 0, 0, false, 0},
    {"one", 1, 1, false, 0},
    {"two", 2, 1, false, 0},
    {"high byte", 256, 257, false, 0},
    {"all bits", -1, -255, false, 0},
};
// End of reference cases xvzzgxkxhq.

// Reference cases, generated: set vxwthhghgs, 5 cases. Do not edit by hand.
enum AnimPressBuffer : int8_t { anim_press_button, anim_press_sounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnimPressRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AnimPressCase {
    const char* name{};
    AnimPressRef self{};
    int32_t ignored{};
    int32_t button_state_index{};
    int32_t button_state_count{};
    AnimPressRef button_sound_begin{};
    uint8_t result{};
    /// Index into anim_press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into anim_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AnimPressCase anim_press_cases[] = {
    {"disabled", {anim_press_button, 0}, 0, 0, 8, {anim_press_sounds, 0}, 1u, 0, 0, 0, 0},
    {"selected", {anim_press_button, 0}, 0, 1, 8, {anim_press_sounds, 0}, 1u, 0, 0, 0, 0},
    {"negative", {anim_press_button, 0}, 0, -1, 8, {anim_press_sounds, 0}, 1u, 0, 0, 0, 0},
    {"idle", {anim_press_button, 0}, 0, 2, 8, {anim_press_sounds, 0}, 1u, 0, 1, 0, 2},
    {"high play", {anim_press_button, 0}, 0, 7, 8, {anim_press_sounds, 0}, 1u, 1, 1, 2, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AnimPressChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AnimPressChange anim_press_changes[] = {
    {anim_press_button, 60, 0x03},
    {anim_press_button, 60, 0x03},
};

enum AnimPressCalled : uint8_t { anim_press_calls_capture, anim_press_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AnimPressCall {
    AnimPressCalled called{};
    uint8_t argument_count{};
    AnimPressRef arguments[2]{};
    AnimPressRef result{};
};

inline constexpr AnimPressCall anim_press_calls[] = {
    {anim_press_calls_capture, 2, {{anim_press_button, 0}, {anim_press_button, 0}}, {-1, 0}},
    {anim_press_calls_play, 1, {{-1, 161}}, {-1, 0}},
    {anim_press_calls_capture, 2, {{anim_press_button, 0}, {anim_press_button, 0}}, {-1, 0}},
    {anim_press_calls_play, 1, {{-1, 161}}, {-1, 256}},
};
// End of reference cases vxwthhghgs.

// Reference cases, generated: set qsnxmvpktk, 3 cases. Do not edit by hand.
enum ProgressConstructBuffer : int8_t { progress_construct_button, progress_construct_child };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressConstructCase {
    const char* name{};
    ProgressConstructRef self{};
    uint32_t source{};
    int32_t button_left{};
    int32_t button_top{};
    int32_t button_width{};
    int32_t button_height{};
    uint8_t child_enabled{};
    uint8_t child_reverse{};
    ProgressConstructRef result{};
    /// Index into progress_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into progress_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProgressConstructCase progress_construct_cases[] = {
    {"forward",
     {progress_construct_button, 0},
     3u,
     1,
     2,
     3,
     4,
     0u,
     0u,
     {progress_construct_button, 0},
     0,
     5,
     0,
     5},
    {"already reverse",
     {progress_construct_button, 0},
     8u,
     1,
     2,
     3,
     4,
     0u,
     1u,
     {progress_construct_button, 0},
     5,
     5,
     5,
     5},
    {"other reverse",
     {progress_construct_button, 0},
     8u,
     9,
     8,
     7,
     6,
     0u,
     2u,
     {progress_construct_button, 0},
     10,
     5,
     10,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProgressConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ProgressConstructChange progress_construct_changes[] = {
    {progress_construct_button, 0, 0x10},
    {progress_construct_button, 1, 0x72},
    {progress_construct_button, 2, 0xe7},
    {progress_construct_child, 20, 0x01},
    {progress_construct_child, 133, 0x01},
    {progress_construct_button, 0, 0x10},
    {progress_construct_button, 1, 0x72},
    {progress_construct_button, 2, 0xe7},
    {progress_construct_child, 20, 0x01},
    {progress_construct_child, 133, 0x00},
    {progress_construct_button, 0, 0x10},
    {progress_construct_button, 1, 0x72},
    {progress_construct_button, 2, 0xe7},
    {progress_construct_child, 20, 0x01},
    {progress_construct_child, 133, 0x00},
};

enum ProgressConstructCalled : uint8_t {
    progress_construct_calls_load,
    progress_construct_calls_allocate,
    progress_construct_calls_create,
    progress_construct_calls_place,
    progress_construct_calls_colour
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProgressConstructCall {
    ProgressConstructCalled called{};
    uint8_t argument_count{};
    ProgressConstructRef arguments[8]{};
    ProgressConstructRef result{};
};

inline constexpr ProgressConstructCall progress_construct_calls[] = {
    {progress_construct_calls_load, 2, {{progress_construct_button, 0}, {-1, 3}}, {-1, 0}},
    {progress_construct_calls_allocate, 1, {{-1, 134}}, {progress_construct_child, 0}},
    {progress_construct_calls_create,
     1,
     {{progress_construct_child, 0}},
     {progress_construct_child, 0}},
    {progress_construct_calls_place,
     8,
     {{progress_construct_child, 0},
      {-3, 0},
      {-1, 1},
      {-1, 2},
      {-1, 3},
      {-1, 4},
      {progress_construct_button, 0},
      {-1, 0}},
     {-1, 0}},
    {progress_construct_calls_colour,
     5,
     {{progress_construct_child, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 255}},
     {-1, 0}},
    {progress_construct_calls_load, 2, {{progress_construct_button, 0}, {-1, 8}}, {-1, 0}},
    {progress_construct_calls_allocate, 1, {{-1, 134}}, {progress_construct_child, 0}},
    {progress_construct_calls_create,
     1,
     {{progress_construct_child, 0}},
     {progress_construct_child, 0}},
    {progress_construct_calls_place,
     8,
     {{progress_construct_child, 0},
      {-3, 0},
      {-1, 1},
      {-1, 2},
      {-1, 3},
      {-1, 4},
      {progress_construct_button, 0},
      {-1, 0}},
     {-1, 0}},
    {progress_construct_calls_colour,
     5,
     {{progress_construct_child, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 255}},
     {-1, 0}},
    {progress_construct_calls_load, 2, {{progress_construct_button, 0}, {-1, 8}}, {-1, 0}},
    {progress_construct_calls_allocate, 1, {{-1, 134}}, {progress_construct_child, 0}},
    {progress_construct_calls_create,
     1,
     {{progress_construct_child, 0}},
     {progress_construct_child, 0}},
    {progress_construct_calls_place,
     8,
     {{progress_construct_child, 0},
      {-3, 0},
      {-1, 9},
      {-1, 8},
      {-1, 7},
      {-1, 6},
      {progress_construct_button, 0},
      {-1, 0}},
     {-1, 0}},
    {progress_construct_calls_colour,
     5,
     {{progress_construct_child, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 255}},
     {-1, 0}},
};
// End of reference cases qsnxmvpktk.

// Reference cases, generated: set pnwwmgzxmz, 5 cases. Do not edit by hand.
enum RadioPressBuffer : int8_t { radio_press_button, radio_press_sounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioPressRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioPressCase {
    const char* name{};
    RadioPressRef self{};
    int32_t ignored{};
    int32_t button_state_index{};
    int32_t button_state_count{};
    RadioPressRef button_sound_begin{};
    uint8_t result{};
    /// Index into radio_press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioPressCase radio_press_cases[] = {
    {"disabled", {radio_press_button, 0}, 0, 0, 8, {radio_press_sounds, 0}, 1u, 0, 0, 0, 1},
    {"selected", {radio_press_button, 0}, 0, 1, 8, {radio_press_sounds, 0}, 1u, 0, 0, 1, 0},
    {"idle", {radio_press_button, 0}, 0, 2, 8, {radio_press_sounds, 0}, 1u, 0, 1, 1, 2},
    {"high play", {radio_press_button, 0}, 0, 0, 8, {radio_press_sounds, 0}, 1u, 1, 0, 3, 1},
    {"negative", {radio_press_button, 0}, 0, -1, 8, {radio_press_sounds, 0}, 1u, 1, 4, 4, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioPressChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioPressChange radio_press_changes[] = {
    {radio_press_button, 60, 0x03},
    {radio_press_button, 60, 0x03},
    {radio_press_button, 61, 0x00},
    {radio_press_button, 62, 0x00},
    {radio_press_button, 63, 0x00},
};

enum RadioPressCalled : uint8_t { radio_press_calls_capture, radio_press_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioPressCall {
    RadioPressCalled called{};
    uint8_t argument_count{};
    RadioPressRef arguments[2]{};
    RadioPressRef result{};
};

inline constexpr RadioPressCall radio_press_calls[] = {
    {radio_press_calls_play, 1, {{-1, 160}}, {-1, 0}},
    {radio_press_calls_capture, 2, {{radio_press_button, 0}, {radio_press_button, 0}}, {-1, 0}},
    {radio_press_calls_play, 1, {{-1, 161}}, {-1, 0}},
    {radio_press_calls_play, 1, {{-1, 160}}, {-1, 256}},
    {radio_press_calls_capture, 2, {{radio_press_button, 0}, {radio_press_button, 0}}, {-1, 0}},
    {radio_press_calls_play, 1, {{-1, 161}}, {-1, 0}},
};
// End of reference cases pnwwmgzxmz.

// Reference cases, generated: set gpykghrnjj, 8 cases. Do not edit by hand.
enum RadioUpBuffer : int8_t {
    radio_up_button,
    radio_up_event,
    radio_up_desk,
    radio_up_methods,
    radio_up_other
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadioUpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadioUpCase {
    const char* name{};
    RadioUpRef self{};
    RadioUpRef message{};
    RadioUpRef button_table{};
    int32_t button_state{};
    int32_t button_count{};
    int32_t event_x{};
    int32_t event_y{};
    RadioUpRef desk_captured{};
    RadioUpRef desktop{};
    uint8_t result{};
    /// Index into radio_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radio_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadioUpCase radio_up_cases[] = {
    {"no message",
     {radio_up_button, 0},
     {-1, 0},
     {radio_up_methods, 0},
     2,
     4,
     -7,
     17,
     {radio_up_button, 0},
     {radio_up_desk, 0},
     0u,
     0,
     0,
     0,
     0},
    {"disabled captured",
     {radio_up_button, 0},
     {radio_up_event, 0},
     {radio_up_methods, 0},
     0,
     4,
     -7,
     17,
     {radio_up_button, 0},
     {radio_up_desk, 0},
     1u,
     0,
     2,
     0,
     0},
    {"disabled other",
     {radio_up_button, 0},
     {radio_up_event, 0},
     {radio_up_methods, 0},
     0,
     4,
     -7,
     17,
     {radio_up_other, 0},
     {radio_up_desk, 0},
     1u,
     2,
     0,
     0,
     0},
    {"miss",
     {radio_up_button, 0},
     {radio_up_event, 0},
     {radio_up_methods, 0},
     3,
     4,
     -7,
     17,
     {radio_up_button, 0},
     {radio_up_desk, 0},
     1u,
     2,
     2,
     0,
     1},
    {"hit elsewhere",
     {radio_up_button, 0},
     {radio_up_event, 0},
     {radio_up_methods, 0},
     2,
     4,
     -7,
     17,
     {radio_up_other, 0},
     {radio_up_desk, 0},
     1u,
     4,
     2,
     1,
     1},
    {"hit",
     {radio_up_button, 0},
     {radio_up_event, 0},
     {radio_up_methods, 0},
     3,
     4,
     -7,
     17,
     {radio_up_button, 0},
     {radio_up_desk, 0},
     1u,
     6,
     3,
     2,
     2},
    {"already selected",
     {radio_up_button, 0},
     {radio_up_event, 0},
     {radio_up_methods, 0},
     1,
     4,
     -7,
     17,
     {radio_up_button, 0},
     {radio_up_desk, 0},
     1u,
     9,
     2,
     4,
     2},
    {"negative",
     {radio_up_button, 0},
     {radio_up_event, 0},
     {radio_up_methods, 0},
     -1,
     4,
     -7,
     17,
     {radio_up_button, 0},
     {radio_up_desk, 0},
     1u,
     11,
     6,
     6,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadioUpChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadioUpChange radio_up_changes[] = {
    {radio_up_desk, 21, 0x00},
    {radio_up_desk, 23, 0x00},
    {radio_up_desk, 21, 0x00},
    {radio_up_desk, 23, 0x00},
    {radio_up_desk, 21, 0x00},
    {radio_up_desk, 23, 0x00},
    {radio_up_button, 60, 0x01},
    {radio_up_desk, 21, 0x00},
    {radio_up_desk, 23, 0x00},
    {radio_up_desk, 21, 0x00},
    {radio_up_desk, 23, 0x00},
    {radio_up_button, 60, 0x01},
    {radio_up_button, 61, 0x00},
    {radio_up_button, 62, 0x00},
    {radio_up_button, 63, 0x00},
    {radio_up_desk, 21, 0x00},
    {radio_up_desk, 23, 0x00},
};

enum RadioUpCalled : uint8_t { radio_up_calls_hit, radio_up_calls_notify };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadioUpCall {
    RadioUpCalled called{};
    uint8_t argument_count{};
    RadioUpRef arguments[3]{};
    RadioUpRef result{};
};

inline constexpr RadioUpCall radio_up_calls[] = {
    {radio_up_calls_hit, 3, {{radio_up_button, 0}, {-1, 4294967289}, {-1, 17}}, {-1, 256}},
    {radio_up_calls_hit, 3, {{radio_up_button, 0}, {-1, 4294967289}, {-1, 17}}, {-1, 1}},
    {radio_up_calls_hit, 3, {{radio_up_button, 0}, {-1, 4294967289}, {-1, 17}}, {-1, 257}},
    {radio_up_calls_notify, 1, {{radio_up_button, 0}}, {-1, 0}},
    {radio_up_calls_hit, 3, {{radio_up_button, 0}, {-1, 4294967289}, {-1, 17}}, {-1, 1}},
    {radio_up_calls_notify, 1, {{radio_up_button, 0}}, {-1, 0}},
    {radio_up_calls_hit, 3, {{radio_up_button, 0}, {-1, 4294967289}, {-1, 17}}, {-1, 1}},
    {radio_up_calls_notify, 1, {{radio_up_button, 0}}, {-1, 0}},
};
// End of reference cases gpykghrnjj.

// Reference cases, generated: set snwmmqrrht, 16 cases. Do not edit by hand.
enum RefreshHelpBuffer : int8_t {
    refresh_help_widget,
    refresh_help_owner,
    refresh_help_under,
    refresh_help_desk,
    refresh_help_methods,
    refresh_help_menu,
    refresh_help_tip,
    refresh_help_lock,
    refresh_help_game,
    refresh_help_resources,
    refresh_help_middle
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RefreshHelpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RefreshHelpCase {
    const char* name{};
    RefreshHelpRef self{};
    RefreshHelpRef widget_parent{};
    RefreshHelpRef widget_table{};
    RefreshHelpRef owner_table{};
    RefreshHelpRef owner_name{};
    RefreshHelpRef under_name{};
    RefreshHelpRef under_parent{};
    int32_t under_state{};
    int32_t under_help{};
    RefreshHelpRef desk_hover{};
    int32_t game_mode{};
    RefreshHelpRef middle_parent{};
    int32_t remaining{};
    int32_t reload{};
    RefreshHelpRef desktop{};
    RefreshHelpRef world{};
    bool remaining_written{};
    int32_t remaining_after{};
    bool reload_written{};
    int32_t reload_after{};
    /// Index into refresh_help_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RefreshHelpCase refresh_help_cases[] = {
    {"waiting",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {refresh_help_owner, 0},
     2,
     76,
     {refresh_help_under, 0},
     1,
     {-1, 0},
     2,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     1,
     false,
     0,
     0,
     1},
    {"late",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {refresh_help_owner, 0},
     2,
     76,
     {refresh_help_under, 0},
     1,
     {-1, 0},
     0,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     -1,
     false,
     0,
     1,
     1},
    {"nothing",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {refresh_help_owner, 0},
     2,
     76,
     {-1, 0},
     1,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     7,
     false,
     0,
     2,
     1},
    {"dialog",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {refresh_help_owner, 0},
     2,
     76,
     {refresh_help_under, 0},
     1,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     7,
     false,
     0,
     3,
     8},
    {"foreign two",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     2,
     76,
     {refresh_help_under, 0},
     2,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     0,
     false,
     0,
     11,
     1},
    {"foreign three",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     2,
     76,
     {refresh_help_under, 0},
     3,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     0,
     false,
     0,
     12,
     1},
    {"not dialog",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     2,
     76,
     {refresh_help_under, 0},
     3,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     7,
     false,
     0,
     13,
     8},
    {"child named menu",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {refresh_help_menu, 0},
     {refresh_help_owner, 0},
     0,
     76,
     {refresh_help_under, 0},
     1,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     7,
     false,
     0,
     21,
     8},
    {"active menu",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {refresh_help_menu, 0},
     {-1, 0},
     {refresh_help_owner, 0},
     2,
     76,
     {refresh_help_under, 0},
     2,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     7,
     false,
     0,
     29,
     8},
    {"disabled other",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {refresh_help_owner, 0},
     0,
     76,
     {refresh_help_under, 0},
     3,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     7,
     false,
     0,
     37,
     8},
    {"other parent",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     2,
     76,
     {refresh_help_under, 0},
     4,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     0,
     false,
     0,
     45,
     0},
    {"child",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {refresh_help_owner, 0},
     2,
     76,
     {refresh_help_under, 0},
     0,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     7,
     false,
     0,
     45,
     7},
    {"owner itself",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {refresh_help_owner, 0},
     2,
     76,
     {refresh_help_owner, 0},
     4,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     7,
     false,
     0,
     52,
     7},
    {"disabled on menu",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {refresh_help_menu, 0},
     {-1, 0},
     {refresh_help_owner, 0},
     0,
     76,
     {refresh_help_under, 0},
     2,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     0,
     false,
     0,
     59,
     1},
    {"separate tree",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {refresh_help_middle, 0},
     2,
     76,
     {refresh_help_under, 0},
     0,
     {-1, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     0,
     false,
     0,
     60,
     0},
    {"nested",
     {refresh_help_widget, 0},
     {refresh_help_owner, 0},
     {refresh_help_methods, 0},
     {refresh_help_methods, 0},
     {-1, 0},
     {-1, 0},
     {refresh_help_middle, 0},
     2,
     76,
     {refresh_help_under, 0},
     0,
     {refresh_help_owner, 0},
     1,
     7,
     {refresh_help_desk, 0},
     {refresh_help_game, 0},
     true,
     7,
     false,
     0,
     60,
     7},
};

enum RefreshHelpCalled : uint8_t {
    refresh_help_calls_caption,
    refresh_help_calls_dialog,
    refresh_help_calls_open,
    refresh_help_calls_read,
    refresh_help_calls_copy,
    refresh_help_calls_free,
    refresh_help_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RefreshHelpCall {
    RefreshHelpCalled called{};
    uint8_t argument_count{};
    RefreshHelpRef arguments[3]{};
    RefreshHelpRef result{};
};

inline constexpr RefreshHelpCall refresh_help_calls[] = {
    {refresh_help_calls_caption, 3, {{refresh_help_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {refresh_help_calls_caption, 3, {{refresh_help_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {refresh_help_calls_caption, 3, {{refresh_help_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {refresh_help_calls_dialog, 2, {{refresh_help_owner, 0}, {-3, 0}}, {-1, 1}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_read, 1, {{refresh_help_lock, 0}}, {refresh_help_resources, 0}},
    {refresh_help_calls_copy,
     3,
     {{refresh_help_resources, 0}, {-1, 76}, {-2, 0}},
     {refresh_help_tip, 0}},
    {refresh_help_calls_caption,
     3,
     {{refresh_help_widget, 0}, {refresh_help_tip, 0}, {-1, 16}},
     {-1, 0}},
    {refresh_help_calls_free, 1, {{refresh_help_tip, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_close, 1, {{refresh_help_lock, 0}}, {-1, 0}},
    {refresh_help_calls_dialog, 2, {{refresh_help_owner, 0}, {-3, 0}}, {-1, 1}},
    {refresh_help_calls_dialog, 2, {{refresh_help_owner, 0}, {-3, 0}}, {-1, 1}},
    {refresh_help_calls_dialog, 2, {{refresh_help_owner, 0}, {-3, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_read, 1, {{refresh_help_lock, 0}}, {refresh_help_resources, 0}},
    {refresh_help_calls_copy,
     3,
     {{refresh_help_resources, 0}, {-1, 76}, {-2, 0}},
     {refresh_help_tip, 0}},
    {refresh_help_calls_caption,
     3,
     {{refresh_help_widget, 0}, {refresh_help_tip, 0}, {-1, 16}},
     {-1, 0}},
    {refresh_help_calls_free, 1, {{refresh_help_tip, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_close, 1, {{refresh_help_lock, 0}}, {-1, 0}},
    {refresh_help_calls_dialog, 2, {{refresh_help_owner, 0}, {-3, 0}}, {-1, 1}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_read, 1, {{refresh_help_lock, 0}}, {refresh_help_resources, 0}},
    {refresh_help_calls_copy,
     3,
     {{refresh_help_resources, 0}, {-1, 76}, {-2, 0}},
     {refresh_help_tip, 0}},
    {refresh_help_calls_caption,
     3,
     {{refresh_help_widget, 0}, {refresh_help_tip, 0}, {-1, 16}},
     {-1, 0}},
    {refresh_help_calls_free, 1, {{refresh_help_tip, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_close, 1, {{refresh_help_lock, 0}}, {-1, 0}},
    {refresh_help_calls_dialog, 2, {{refresh_help_owner, 0}, {-3, 0}}, {-1, 1}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_read, 1, {{refresh_help_lock, 0}}, {refresh_help_resources, 0}},
    {refresh_help_calls_copy,
     3,
     {{refresh_help_resources, 0}, {-1, 76}, {-2, 0}},
     {refresh_help_tip, 0}},
    {refresh_help_calls_caption,
     3,
     {{refresh_help_widget, 0}, {refresh_help_tip, 0}, {-1, 16}},
     {-1, 0}},
    {refresh_help_calls_free, 1, {{refresh_help_tip, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_close, 1, {{refresh_help_lock, 0}}, {-1, 0}},
    {refresh_help_calls_dialog, 2, {{refresh_help_owner, 0}, {-3, 0}}, {-1, 1}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_read, 1, {{refresh_help_lock, 0}}, {refresh_help_resources, 0}},
    {refresh_help_calls_copy,
     3,
     {{refresh_help_resources, 0}, {-1, 76}, {-2, 0}},
     {refresh_help_tip, 0}},
    {refresh_help_calls_caption,
     3,
     {{refresh_help_widget, 0}, {refresh_help_tip, 0}, {-1, 16}},
     {-1, 0}},
    {refresh_help_calls_free, 1, {{refresh_help_tip, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_close, 1, {{refresh_help_lock, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_read, 1, {{refresh_help_lock, 0}}, {refresh_help_resources, 0}},
    {refresh_help_calls_copy,
     3,
     {{refresh_help_resources, 0}, {-1, 76}, {-2, 0}},
     {refresh_help_tip, 0}},
    {refresh_help_calls_caption,
     3,
     {{refresh_help_widget, 0}, {refresh_help_tip, 0}, {-1, 16}},
     {-1, 0}},
    {refresh_help_calls_free, 1, {{refresh_help_tip, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_close, 1, {{refresh_help_lock, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_read, 1, {{refresh_help_lock, 0}}, {refresh_help_resources, 0}},
    {refresh_help_calls_copy,
     3,
     {{refresh_help_resources, 0}, {-1, 0}, {-2, 0}},
     {refresh_help_tip, 0}},
    {refresh_help_calls_caption,
     3,
     {{refresh_help_widget, 0}, {refresh_help_tip, 0}, {-1, 16}},
     {-1, 0}},
    {refresh_help_calls_free, 1, {{refresh_help_tip, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_close, 1, {{refresh_help_lock, 0}}, {-1, 0}},
    {refresh_help_calls_dialog, 2, {{refresh_help_owner, 0}, {-3, 0}}, {-1, 1}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_read, 1, {{refresh_help_lock, 0}}, {refresh_help_resources, 0}},
    {refresh_help_calls_copy,
     3,
     {{refresh_help_resources, 0}, {-1, 76}, {-2, 0}},
     {refresh_help_tip, 0}},
    {refresh_help_calls_caption,
     3,
     {{refresh_help_widget, 0}, {refresh_help_tip, 0}, {-1, 16}},
     {-1, 0}},
    {refresh_help_calls_free, 1, {{refresh_help_tip, 0}}, {-1, 0}},
    {refresh_help_calls_open, 0, {}, {refresh_help_lock, 0}},
    {refresh_help_calls_close, 1, {{refresh_help_lock, 0}}, {-1, 0}},
};
// End of reference cases snwmmqrrht.

// Reference cases, generated: set pwqskyyjxs, 3 cases. Do not edit by hand.
enum RelayCommandBuffer : int8_t {
    relay_command_button,
    relay_command_parent,
    relay_command_methods,
    relay_command_note
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RelayCommandRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RelayCommandCase {
    const char* name{};
    RelayCommandRef self{};
    RelayCommandRef message{};
    RelayCommandRef button_parent{};
    RelayCommandRef parent_calls{};
    int32_t note_code{};
    int32_t note_source{};
    int32_t note_value{};
    /// Index into relay_command_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into relay_command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RelayCommandCase relay_command_cases[] = {
    {"null notice",
     {relay_command_button, 0},
     {-1, 0},
     {relay_command_parent, 0},
     {-1, 0},
     0,
     0,
     0,
     0,
     0,
     0,
     0},
    {"no parent",
     {relay_command_button, 0},
     {relay_command_note, 0},
     {-1, 0},
     {-1, 0},
     9,
     3,
     4,
     0,
     0,
     0,
     0},
    {"posted",
     {relay_command_button, 0},
     {relay_command_note, 0},
     {relay_command_parent, 0},
     {relay_command_methods, 0},
     9,
     3,
     4,
     0,
     3,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RelayCommandChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RelayCommandChange relay_command_changes[] = {
    {relay_command_note, 4, 0x00},
    {relay_command_note, 5, 0x10},
    {relay_command_note, 7, 0x38},
};

enum RelayCommandCalled : uint8_t { relay_command_calls_notify };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RelayCommandCall {
    RelayCommandCalled called{};
    uint8_t argument_count{};
    RelayCommandRef arguments[2]{};
    RelayCommandRef result{};
};

inline constexpr RelayCommandCall relay_command_calls[] = {
    {relay_command_calls_notify, 2, {{relay_command_parent, 0}, {relay_command_note, 0}}, {-1, 0}},
};
// End of reference cases pwqskyyjxs.

// Reference cases, generated: set kvtgmsnnpj, 8 cases. Do not edit by hand.
enum AnimButtonReleaseBuffer : int8_t {
    anim_button_release_button,
    anim_button_release_table,
    anim_button_release_parent,
    anim_button_release_ptable,
    anim_button_release_sounds,
    anim_button_release_msg
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnimButtonReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AnimButtonReleaseCase {
    const char* name{};
    AnimButtonReleaseRef self{};
    AnimButtonReleaseRef msg_ref{};
    AnimButtonReleaseRef button_calls{};
    AnimButtonReleaseRef button_parent{};
    int32_t button_state{};
    int32_t button_count{};
    AnimButtonReleaseRef button_sounds{};
    uint32_t table_contains{};
    AnimButtonReleaseRef parent_calls{};
    uint32_t ptable_notify{};
    int32_t sounds_handles[4]{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into anim_button_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into anim_button_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AnimButtonReleaseCase anim_button_release_cases[] = {
    {"pressed 1, released inside",
     {anim_button_release_button, 0},
     {anim_button_release_msg, 0},
     {anim_button_release_table, 0},
     {anim_button_release_parent, 0},
     1,
     5,
     {anim_button_release_sounds, 0},
     8900624u,
     {anim_button_release_ptable, 0},
     15416336u,
     {70, 71, 72, 73},
     11,
     12,
     1u,
     0,
     1,
     0,
     4},
    {"pressed 3, released outside",
     {anim_button_release_button, 0},
     {anim_button_release_msg, 0},
     {anim_button_release_table, 0},
     {anim_button_release_parent, 0},
     3,
     5,
     {anim_button_release_sounds, 0},
     8900624u,
     {anim_button_release_ptable, 0},
     15416336u,
     {70, 71, 72, 73},
     11,
     12,
     1u,
     1,
     1,
     4,
     2},
    {"state 2 is not pressed",
     {anim_button_release_button, 0},
     {anim_button_release_msg, 0},
     {anim_button_release_table, 0},
     {anim_button_release_parent, 0},
     2,
     5,
     {anim_button_release_sounds, 0},
     8900624u,
     {anim_button_release_ptable, 0},
     15416336u,
     {70, 71, 72, 73},
     11,
     12,
     1u,
     2,
     0,
     6,
     1},
    {"state 4 is not pressed",
     {anim_button_release_button, 0},
     {anim_button_release_msg, 0},
     {anim_button_release_table, 0},
     {anim_button_release_parent, 0},
     4,
     5,
     {anim_button_release_sounds, 0},
     8900624u,
     {anim_button_release_ptable, 0},
     15416336u,
     {70, 71, 72, 73},
     11,
     12,
     1u,
     2,
     0,
     7,
     1},
    {"no message",
     {anim_button_release_button, 0},
     {-1, 0},
     {anim_button_release_table, 0},
     {anim_button_release_parent, 0},
     1,
     5,
     {anim_button_release_sounds, 0},
     8900624u,
     {anim_button_release_ptable, 0},
     15416336u,
     {70, 71, 72, 73},
     11,
     12,
     0u,
     2,
     0,
     8,
     0},
    {"state 0 hit 1",
     {anim_button_release_button, 0},
     {anim_button_release_msg, 0},
     {anim_button_release_table, 0},
     {anim_button_release_parent, 0},
     0,
     5,
     {anim_button_release_sounds, 0},
     8900624u,
     {anim_button_release_ptable, 0},
     15416336u,
     {70, 71, 72, 73},
     11,
     12,
     1u,
     2,
     0,
     8,
     1},
    {"state 1 hit 0",
     {anim_button_release_button, 0},
     {anim_button_release_msg, 0},
     {anim_button_release_table, 0},
     {anim_button_release_parent, 0},
     1,
     5,
     {anim_button_release_sounds, 0},
     8900624u,
     {anim_button_release_ptable, 0},
     15416336u,
     {70, 71, 72, 73},
     11,
     12,
     1u,
     2,
     1,
     9,
     2},
    {"state 3 hit 1",
     {anim_button_release_button, 0},
     {anim_button_release_msg, 0},
     {anim_button_release_table, 0},
     {anim_button_release_parent, 0},
     3,
     5,
     {anim_button_release_sounds, 0},
     8900624u,
     {anim_button_release_ptable, 0},
     15416336u,
     {70, 71, 72, 73},
     11,
     12,
     1u,
     3,
     1,
     11,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AnimButtonReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AnimButtonReleaseChange anim_button_release_changes[] = {
    {anim_button_release_button, 60, 0x04},
    {anim_button_release_button, 60, 0x04},
    {anim_button_release_button, 60, 0x04},
    {anim_button_release_button, 60, 0x04},
};

enum AnimButtonReleaseCalled : uint8_t {
    anim_button_release_calls_release_capture,
    anim_button_release_calls_contains,
    anim_button_release_calls_play_sound,
    anim_button_release_calls_parent_notify
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AnimButtonReleaseCall {
    AnimButtonReleaseCalled called{};
    uint8_t argument_count{};
    AnimButtonReleaseRef arguments[3]{};
    AnimButtonReleaseRef result{};
};

inline constexpr AnimButtonReleaseCall anim_button_release_calls[] = {
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_contains,
     3,
     {{anim_button_release_button, 0}, {-1, 11}, {-1, 12}},
     {-1, 1}},
    {anim_button_release_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
    {anim_button_release_calls_parent_notify,
     2,
     {{anim_button_release_parent, 0}, {-2, 0}},
     {-1, 0}},
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_contains,
     3,
     {{anim_button_release_button, 0}, {-1, 11}, {-1, 12}},
     {-1, 0}},
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_contains,
     3,
     {{anim_button_release_button, 0}, {-1, 11}, {-1, 12}},
     {-1, 0}},
    {anim_button_release_calls_release_capture, 0, {}, {-1, 0}},
    {anim_button_release_calls_contains,
     3,
     {{anim_button_release_button, 0}, {-1, 11}, {-1, 12}},
     {-1, 1}},
    {anim_button_release_calls_play_sound, 1, {{-1, 72}}, {-1, 0}},
    {anim_button_release_calls_parent_notify,
     2,
     {{anim_button_release_parent, 0}, {-2, 0}},
     {-1, 0}},
};
// End of reference cases kvtgmsnnpj.

// Reference cases, generated: set tnvhgjkytp, 9 cases. Do not edit by hand.
enum ReplaceRowBuffer : int8_t {
    replace_row_button,
    replace_row_rows,
    replace_row_flags,
    replace_row_frames,
    replace_row_base,
    replace_row_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReplaceRowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReplaceRowCase {
    const char* name{};
    ReplaceRowRef self{};
    uint32_t index{};
    ReplaceRowRef original{};
    ReplaceRowRef indexed{};
    uint32_t param{};
    uint32_t flag{};
    ReplaceRowRef button_rows{};
    ReplaceRowRef button_end{};
    ReplaceRowRef button_capacity{};
    ReplaceRowRef button_flags{};
    ReplaceRowRef button_flags_end{};
    ReplaceRowRef button_flags_cap{};
    int32_t button_count{};
    ReplaceRowRef rows_first[3]{};
    ReplaceRowRef rows_second[3]{};
    uint32_t flags_value[3]{};
    int32_t frames_value[6]{};
    /// Index into replace_row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReplaceRowCase replace_row_cases[] = {
    {"three",
     {replace_row_button, 0},
     1u,
     {replace_row_base, 0},
     {replace_row_label, 0},
     91u,
     23u,
     {replace_row_rows, 0},
     {replace_row_rows, 32},
     {replace_row_rows, 48},
     {replace_row_flags, 0},
     {replace_row_flags, 8},
     {replace_row_flags, 12},
     2,
     {{replace_row_frames, 0}, {replace_row_frames, 4}, {replace_row_frames, 4}},
     {{replace_row_frames, 4}, {replace_row_frames, 12}, {replace_row_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     0,
     8,
     0,
     6},
    {"missing",
     {replace_row_button, 0},
     1u,
     {replace_row_base, 0},
     {replace_row_label, 0},
     91u,
     23u,
     {replace_row_rows, 0},
     {replace_row_rows, 32},
     {replace_row_rows, 48},
     {replace_row_flags, 0},
     {replace_row_flags, 8},
     {replace_row_flags, 12},
     2,
     {{replace_row_frames, 0}, {replace_row_frames, 4}, {replace_row_frames, 4}},
     {{replace_row_frames, 4}, {replace_row_frames, 12}, {replace_row_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     8,
     6,
     6,
     3},
    {"negative",
     {replace_row_button, 0},
     1u,
     {replace_row_base, 0},
     {replace_row_label, 0},
     91u,
     23u,
     {replace_row_rows, 0},
     {replace_row_rows, 32},
     {replace_row_rows, 48},
     {replace_row_flags, 0},
     {replace_row_flags, 8},
     {replace_row_flags, 12},
     2,
     {{replace_row_frames, 0}, {replace_row_frames, 4}, {replace_row_frames, 4}},
     {{replace_row_frames, 4}, {replace_row_frames, 12}, {replace_row_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     14,
     2,
     9,
     3},
    {"count",
     {replace_row_button, 0},
     1u,
     {replace_row_base, 0},
     {replace_row_label, 0},
     91u,
     23u,
     {replace_row_rows, 0},
     {replace_row_rows, 32},
     {replace_row_rows, 48},
     {replace_row_flags, 0},
     {replace_row_flags, 8},
     {replace_row_flags, 12},
     1,
     {{replace_row_frames, 0}, {replace_row_frames, 4}, {replace_row_frames, 4}},
     {{replace_row_frames, 4}, {replace_row_frames, 12}, {replace_row_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     16,
     0,
     12,
     0},
    {"end",
     {replace_row_button, 0},
     2u,
     {replace_row_base, 0},
     {replace_row_label, 0},
     91u,
     23u,
     {replace_row_rows, 0},
     {replace_row_rows, 32},
     {replace_row_rows, 48},
     {replace_row_flags, 0},
     {replace_row_flags, 8},
     {replace_row_flags, 12},
     3,
     {{replace_row_frames, 0}, {replace_row_frames, 4}, {replace_row_frames, 4}},
     {{replace_row_frames, 4}, {replace_row_frames, 12}, {replace_row_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     16,
     0,
     12,
     0},
    {"negative index",
     {replace_row_button, 0},
     4294967295u,
     {replace_row_base, 0},
     {replace_row_label, 0},
     91u,
     23u,
     {replace_row_rows, 0},
     {replace_row_rows, 32},
     {replace_row_rows, 48},
     {replace_row_flags, 0},
     {replace_row_flags, 8},
     {replace_row_flags, 12},
     2,
     {{replace_row_frames, 0}, {replace_row_frames, 4}, {replace_row_frames, 4}},
     {{replace_row_frames, 4}, {replace_row_frames, 12}, {replace_row_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     16,
     0,
     12,
     0},
    {"no base",
     {replace_row_button, 0},
     1u,
     {-1, 0},
     {replace_row_label, 0},
     91u,
     23u,
     {replace_row_rows, 0},
     {replace_row_rows, 32},
     {replace_row_rows, 48},
     {replace_row_flags, 0},
     {replace_row_flags, 8},
     {replace_row_flags, 12},
     2,
     {{replace_row_frames, 0}, {replace_row_frames, 4}, {replace_row_frames, 4}},
     {{replace_row_frames, 4}, {replace_row_frames, 12}, {replace_row_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     16,
     0,
     12,
     0},
    {"no label",
     {replace_row_button, 0},
     1u,
     {replace_row_base, 0},
     {-1, 0},
     91u,
     23u,
     {replace_row_rows, 0},
     {replace_row_rows, 32},
     {replace_row_rows, 48},
     {replace_row_flags, 0},
     {replace_row_flags, 8},
     {replace_row_flags, 12},
     2,
     {{replace_row_frames, 0}, {replace_row_frames, 4}, {replace_row_frames, 4}},
     {{replace_row_frames, 4}, {replace_row_frames, 12}, {replace_row_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     16,
     0,
     12,
     0},
    {"first",
     {replace_row_button, 0},
     0u,
     {replace_row_base, 0},
     {replace_row_label, 0},
     91u,
     23u,
     {replace_row_rows, 0},
     {replace_row_rows, 32},
     {replace_row_rows, 48},
     {replace_row_flags, 0},
     {replace_row_flags, 8},
     {replace_row_flags, 12},
     2,
     {{replace_row_frames, 0}, {replace_row_frames, 4}, {replace_row_frames, 4}},
     {{replace_row_frames, 4}, {replace_row_frames, 12}, {replace_row_frames, 24}},
     {7u, 8u, 9u},
     {11, 22, -1, 44, 55, 66},
     16,
     2,
     12,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReplaceRowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReplaceRowChange replace_row_changes[] = {
    {replace_row_rows, 24, 0x10},
    {replace_row_flags, 4, 0x17},
    {replace_row_frames, 4, 0x65},
    {replace_row_frames, 8, 0x66},
    {replace_row_frames, 9, 0x00},
    {replace_row_frames, 10, 0x00},
    {replace_row_frames, 11, 0x00},
    {replace_row_frames, 12, 0x67},
    {replace_row_rows, 24, 0x08},
    {replace_row_flags, 4, 0x17},
    {replace_row_frames, 4, 0xff},
    {replace_row_frames, 5, 0xff},
    {replace_row_frames, 6, 0xff},
    {replace_row_frames, 7, 0xff},
    {replace_row_rows, 24, 0x04},
    {replace_row_flags, 4, 0x17},
    {replace_row_flags, 0, 0x17},
    {replace_row_frames, 0, 0x65},
};

enum ReplaceRowCalled : uint8_t {
    replace_row_calls_drop,
    replace_row_calls_count,
    replace_row_calls_frame
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReplaceRowCall {
    ReplaceRowCalled called{};
    uint8_t argument_count{};
    ReplaceRowRef arguments[4]{};
    ReplaceRowRef result{};
};

inline constexpr ReplaceRowCall replace_row_calls[] = {
    {replace_row_calls_drop, 1, {{-1, 22}}, {-1, 0}},
    {replace_row_calls_drop, 1, {{-1, 4294967295}}, {-1, 0}},
    {replace_row_calls_count, 3, {{replace_row_base, 0}, {replace_row_label, 0}, {-1, 0}}, {-1, 3}},
    {replace_row_calls_frame,
     4,
     {{replace_row_base, 0}, {replace_row_label, 0}, {-1, 0}, {-1, 91}},
     {-1, 101}},
    {replace_row_calls_frame,
     4,
     {{replace_row_base, 0}, {replace_row_label, 0}, {-1, 1}, {-1, 91}},
     {-1, 102}},
    {replace_row_calls_frame,
     4,
     {{replace_row_base, 0}, {replace_row_label, 0}, {-1, 2}, {-1, 91}},
     {-1, 103}},
    {replace_row_calls_drop, 1, {{-1, 22}}, {-1, 0}},
    {replace_row_calls_drop, 1, {{-1, 4294967295}}, {-1, 0}},
    {replace_row_calls_count, 3, {{replace_row_base, 0}, {replace_row_label, 0}, {-1, 0}}, {-1, 0}},
    {replace_row_calls_drop, 1, {{-1, 22}}, {-1, 0}},
    {replace_row_calls_drop, 1, {{-1, 4294967295}}, {-1, 0}},
    {replace_row_calls_count,
     3,
     {{replace_row_base, 0}, {replace_row_label, 0}, {-1, 0}},
     {-1, 4294967295}},
    {replace_row_calls_drop, 1, {{-1, 11}}, {-1, 0}},
    {replace_row_calls_count, 3, {{replace_row_base, 0}, {replace_row_label, 0}, {-1, 0}}, {-1, 1}},
    {replace_row_calls_frame,
     4,
     {{replace_row_base, 0}, {replace_row_label, 0}, {-1, 0}, {-1, 91}},
     {-1, 101}},
};
// End of reference cases tnvhgjkytp.

// Reference cases, generated: set pnjqgrwhgp, 5 cases. Do not edit by hand.
enum SetCursorOnChildrenBuffer : int8_t {
    set_cursor_on_children_phantom,
    set_cursor_on_children_node,
    set_cursor_on_children_child,
    set_cursor_on_children_kids,
    set_cursor_on_children_group_text,
    set_cursor_on_children_cursor_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetCursorOnChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetCursorOnChildrenCase {
    const char* name{};
    SetCursorOnChildrenRef owner{};
    SetCursorOnChildrenRef window{};
    SetCursorOnChildrenRef group{};
    SetCursorOnChildrenRef cursor{};
    uint8_t node_hittable{};
    SetCursorOnChildrenRef node_children_begin{};
    SetCursorOnChildrenRef node_children_end{};
    uint8_t child_hittable{};
    SetCursorOnChildrenRef child_children_begin{};
    SetCursorOnChildrenRef child_children_end{};
    SetCursorOnChildrenRef kids_first{};
    /// Index into set_cursor_on_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetCursorOnChildrenCase set_cursor_on_children_cases[] = {
    {"null window",
     {set_cursor_on_children_phantom, 0},
     {-1, 0},
     {set_cursor_on_children_group_text, 0},
     {set_cursor_on_children_cursor_text, 0},
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0},
    {"null group",
     {set_cursor_on_children_phantom, 0},
     {set_cursor_on_children_node, 0},
     {-1, 0},
     {set_cursor_on_children_cursor_text, 0},
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0},
    {"null cursor",
     {set_cursor_on_children_phantom, 0},
     {set_cursor_on_children_node, 0},
     {set_cursor_on_children_group_text, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0},
    {"one",
     {set_cursor_on_children_phantom, 0},
     {set_cursor_on_children_node, 0},
     {set_cursor_on_children_group_text, 0},
     {set_cursor_on_children_cursor_text, 0},
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     1},
    {"child",
     {set_cursor_on_children_phantom, 0},
     {set_cursor_on_children_node, 0},
     {set_cursor_on_children_group_text, 0},
     {set_cursor_on_children_cursor_text, 0},
     0u,
     {set_cursor_on_children_kids, 0},
     {set_cursor_on_children_kids, 4},
     0u,
     {-1, 0},
     {-1, 0},
     {set_cursor_on_children_child, 0},
     1,
     2},
};

enum SetCursorOnChildrenCalled : uint8_t { set_cursor_on_children_calls_cursor };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetCursorOnChildrenCall {
    SetCursorOnChildrenCalled called{};
    uint8_t argument_count{};
    SetCursorOnChildrenRef arguments[3]{};
    SetCursorOnChildrenRef result{};
};

inline constexpr SetCursorOnChildrenCall set_cursor_on_children_calls[] = {
    {set_cursor_on_children_calls_cursor,
     3,
     {{set_cursor_on_children_node, 0},
      {set_cursor_on_children_group_text, 0},
      {set_cursor_on_children_cursor_text, 0}},
     {-1, 0}},
    {set_cursor_on_children_calls_cursor,
     3,
     {{set_cursor_on_children_node, 0},
      {set_cursor_on_children_group_text, 0},
      {set_cursor_on_children_cursor_text, 0}},
     {-1, 0}},
    {set_cursor_on_children_calls_cursor,
     3,
     {{set_cursor_on_children_child, 0},
      {set_cursor_on_children_group_text, 0},
      {set_cursor_on_children_cursor_text, 0}},
     {-1, 0}},
};
// End of reference cases pnjqgrwhgp.

// Reference cases, generated: set qqvgrjzgww, 4 cases. Do not edit by hand.
enum ShowHotBuffer : int8_t { show_hot_button, show_hot_sounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShowHotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShowHotCase {
    const char* name{};
    ShowHotRef self{};
    int32_t button_state_index{};
    int32_t button_state_count{};
    ShowHotRef button_sound_begin{};
    uint8_t button_hot{};
    int32_t button_shown{};
    /// Index into show_hot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into show_hot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShowHotCase show_hot_cases[] = {
    {"disabled", {show_hot_button, 0}, 0, 8, {show_hot_sounds, 0}, 0u, 0, 0, 1, 0, 0},
    {"selected", {show_hot_button, 0}, 1, 8, {show_hot_sounds, 0}, 0u, 0, 1, 1, 0, 0},
    {"idle", {show_hot_button, 0}, 2, 8, {show_hot_sounds, 0}, 0u, 0, 2, 2, 0, 2},
    {"over", {show_hot_button, 0}, 6, 8, {show_hot_sounds, 0}, 0u, 0, 4, 1, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShowHotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShowHotChange show_hot_changes[] = {
    {show_hot_button, 313, 0x01},
    {show_hot_button, 313, 0x01},
    {show_hot_button, 60, 0x05},
    {show_hot_button, 313, 0x01},
    {show_hot_button, 313, 0x01},
};

enum ShowHotCalled : uint8_t { show_hot_calls_play, show_hot_calls_seek };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShowHotCall {
    ShowHotCalled called{};
    uint8_t argument_count{};
    ShowHotRef arguments[2]{};
    ShowHotRef result{};
};

inline constexpr ShowHotCall show_hot_calls[] = {
    {show_hot_calls_play, 1, {{-1, 165}}, {-1, 0}},
    {show_hot_calls_seek, 2, {{show_hot_button, 241}, {-1, 1}}, {-1, 0}},
};
// End of reference cases qqvgrjzgww.

// Reference cases, generated: set rvyymqhvxg, 5 cases. Do not edit by hand.
struct SnapshotOpenPanelsCase {
    const char* name{};
    int32_t snapshot{};
    int32_t current{};
    bool snapshot_written{};
    int32_t snapshot_after{};
    bool current_written{};
    int32_t current_after{};
};

inline constexpr SnapshotOpenPanelsCase snapshot_open_panels_cases[] = {
    {"zero", 7, 0, true, 0, false, 0},
    {"one", 7, 1, true, 1, false, 0},
    {"high", 7, 256, true, 256, false, 0},
    {"all bits", 7, -1, true, -1, false, 0},
    {"same", 4, 4, false, 0, false, 0},
};
// End of reference cases rvyymqhvxg.

// Reference cases, generated: set krgxxrznpk, 13 cases. Do not edit by hand.
enum StateIndexForNameBuffer : int8_t { state_index_for_name_button, state_index_for_name_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StateIndexForNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StateIndexForNameCase {
    const char* name{};
    StateIndexForNameRef self{};
    StateIndexForNameRef sought{};
    int32_t button_state_count{};
    uint8_t label_text[24]{};
    int32_t result{};
};

inline constexpr StateIndexForNameCase state_index_for_name_cases[] = {
    {"Disabled",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,  0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u},
     0},
    {"Pressed",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {80u, 114u, 101u, 115u, 115u, 101u, 100u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u},
     1},
    {"Unpressed",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {85u, 110u, 112u, 114u, 101u, 115u, 115u, 101u, 100u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u},
     2},
    {"Press",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {80u, 114u, 101u, 115u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u},
     3},
    {"Release",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {82u, 101u, 108u, 101u, 97u, 115u, 101u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u},
     4},
    {"MouseEnter",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {77u, 111u, 117u, 115u, 101u, 69u, 110u, 116u, 101u, 114u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u,   0u, 0u},
     5},
    {"MouseOver",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {77u, 111u, 117u, 115u, 101u, 79u, 118u, 101u, 114u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u, 0u, 0u},
     6},
    {"MouseLeave",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {77u, 111u, 117u, 115u, 101u, 76u, 101u, 97u, 118u, 101u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,  0u,   0u,  0u,   0u,   0u, 0u},
     7},
    {"Absent",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {65u, 98u, 115u, 101u, 110u, 116u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u},
     -1},
    {"empty",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     8,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     -1},
    {"no states",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     0,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,  0u,  0u,   0u,   0u,   0u, 0u, 0u, 0u},
     -1},
    {"only first",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     1,
     {80u, 114u, 101u, 115u, 115u, 101u, 100u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u},
     -1},
    {"last excluded",
     {state_index_for_name_button, 0},
     {state_index_for_name_label, 0},
     7,
     {77u, 111u, 117u, 115u, 101u, 76u, 101u, 97u, 118u, 101u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,  0u,   0u,  0u,   0u,   0u, 0u},
     -1},
};
// End of reference cases krgxxrznpk.

// Reference cases, generated: set qwvnmktgtk, 13 cases. Do not edit by hand.
enum StateNameBuffer : int8_t { state_name_button };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StateNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StateNameCase {
    const char* name{};
    StateNameRef self{};
    int32_t index{};
    int32_t button_state_count{};
    StateNameRef result{};
};

inline constexpr StateNameCase state_name_cases[] = {
    {"Disabled", {state_name_button, 0}, 0, 8, {-3, 0}},
    {"Pressed", {state_name_button, 0}, 1, 8, {-3, 0}},
    {"Unpressed", {state_name_button, 0}, 2, 8, {-3, 0}},
    {"Press", {state_name_button, 0}, 3, 8, {-3, 0}},
    {"Release", {state_name_button, 0}, 4, 8, {-3, 0}},
    {"MouseEnter", {state_name_button, 0}, 5, 8, {-3, 0}},
    {"MouseOver", {state_name_button, 0}, 6, 8, {-3, 0}},
    {"MouseLeave", {state_name_button, 0}, 7, 8, {-3, 0}},
    {"negative", {state_name_button, 0}, -1, 8, {-1, 0}},
    {"past count", {state_name_button, 0}, 8, 8, {-1, 0}},
    {"last excluded", {state_name_button, 0}, 7, 7, {-1, 0}},
    {"only first", {state_name_button, 0}, 0, 1, {-3, 0}},
    {"second of one", {state_name_button, 0}, 1, 1, {-1, 0}},
};
// End of reference cases qwvnmktgtk.

// Reference cases, generated: set mrmjqktrzx, 11 cases. Do not edit by hand.
enum SyncMovieBuffer : int8_t { sync_movie_button };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SyncMovieRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SyncMovieCase {
    const char* name{};
    SyncMovieRef self{};
    int32_t button_state_index{};
    int32_t button_state_count{};
    SyncMovieRef button_sound_begin{};
    uint8_t button_hot{};
    int32_t button_shown{};
    /// Index into sync_movie_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sync_movie_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SyncMovieCase sync_movie_cases[] = {
    {"cold press", {sync_movie_button, 0}, 3, 8, {-1, 0}, 0u, 9, 0, 2, 0, 3},
    {"release cold", {sync_movie_button, 0}, 4, 8, {-1, 0}, 0u, 9, 2, 2, 3, 3},
    {"release hot", {sync_movie_button, 0}, 4, 8, {-1, 0}, 1u, 9, 4, 2, 6, 4},
    {"enter", {sync_movie_button, 0}, 5, 8, {-1, 0}, 0u, 9, 6, 2, 10, 3},
    {"over stays", {sync_movie_button, 0}, 6, 8, {-1, 0}, 0u, 6, 8, 0, 13, 2},
    {"leave", {sync_movie_button, 0}, 7, 8, {-1, 0}, 0u, 9, 8, 2, 15, 3},
    {"idle stays", {sync_movie_button, 0}, 2, 8, {-1, 0}, 0u, 2, 10, 0, 18, 2},
    {"not finished", {sync_movie_button, 0}, 3, 8, {-1, 0}, 0u, 3, 10, 0, 20, 2},
    {"hot over other", {sync_movie_button, 0}, 6, 8, {-1, 0}, 1u, 9, 10, 3, 22, 5},
    {"hot over self", {sync_movie_button, 0}, 6, 8, {-1, 0}, 1u, 6, 13, 0, 27, 3},
    {"disabled", {sync_movie_button, 0}, 0, 8, {-1, 0}, 0u, 0, 13, 0, 30, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SyncMovieChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SyncMovieChange sync_movie_changes[] = {
    {sync_movie_button, 60, 0x01},
    {sync_movie_button, 314, 0x01},
    {sync_movie_button, 60, 0x02},
    {sync_movie_button, 314, 0x02},
    {sync_movie_button, 60, 0x06},
    {sync_movie_button, 314, 0x06},
    {sync_movie_button, 60, 0x06},
    {sync_movie_button, 314, 0x06},
    {sync_movie_button, 60, 0x02},
    {sync_movie_button, 314, 0x02},
    {sync_movie_button, 60, 0x02},
    {sync_movie_button, 313, 0x00},
    {sync_movie_button, 314, 0x02},
};

enum SyncMovieCalled : uint8_t {
    sync_movie_calls_hover,
    sync_movie_calls_seek,
    sync_movie_calls_span,
    sync_movie_calls_place
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SyncMovieCall {
    SyncMovieCalled called{};
    uint8_t argument_count{};
    SyncMovieRef arguments[2]{};
    SyncMovieRef result{};
};

inline constexpr SyncMovieCall sync_movie_calls[] = {
    {sync_movie_calls_span, 1, {{sync_movie_button, 193}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 193}}, {-1, 1}},
    {sync_movie_calls_seek, 2, {{sync_movie_button, 145}, {-1, 1}}, {-1, 0}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 217}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 217}}, {-1, 1}},
    {sync_movie_calls_seek, 2, {{sync_movie_button, 169}, {-1, 1}}, {-1, 0}},
    {sync_movie_calls_hover, 0, {}, {-1, 0}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 217}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 217}}, {-1, 1}},
    {sync_movie_calls_seek, 2, {{sync_movie_button, 265}, {-1, 1}}, {-1, 0}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 241}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 241}}, {-1, 1}},
    {sync_movie_calls_seek, 2, {{sync_movie_button, 265}, {-1, 1}}, {-1, 0}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 265}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 265}}, {-1, 1}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 289}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 289}}, {-1, 1}},
    {sync_movie_calls_seek, 2, {{sync_movie_button, 169}, {-1, 1}}, {-1, 0}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 169}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 169}}, {-1, 1}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 193}}, {-1, 5}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 193}}, {-1, 1}},
    {sync_movie_calls_hover, 0, {}, {-1, 0}},
    {sync_movie_calls_seek, 2, {{sync_movie_button, 289}, {-1, 1}}, {-1, 0}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 289}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 289}}, {-1, 1}},
    {sync_movie_calls_seek, 2, {{sync_movie_button, 169}, {-1, 1}}, {-1, 0}},
    {sync_movie_calls_hover, 0, {}, {sync_movie_button, 0}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 265}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 265}}, {-1, 1}},
    {sync_movie_calls_span, 1, {{sync_movie_button, 121}}, {-1, 1}},
    {sync_movie_calls_place, 1, {{sync_movie_button, 121}}, {-1, 1}},
};
// End of reference cases mrmjqktrzx.

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Label bytes from the case descriptions, kept outside the generated blocks.
const char* const state_labels[] = {
    "Disabled",
    "Pressed",
    "Unpressed",
    "Press",
    "Release",
    "MouseEnter",
    "MouseOver",
    "MouseLeave",
};
// Posted notice codes from the recorded call bytes.
constexpr int32_t posted_code = 1;
constexpr int32_t secondary_code = 2;

template <class T, std::size_t N>
constexpr std::size_t count_of(const T (&)[N]) {
    return N;
}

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

template <class Call>
int32_t returned(const Call& call) {
    return int32_t(call.result.offset);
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

int32_t slot_offset(const BinkAnimButton& button, const MovieSlot& slot) {
    return int32_t(reinterpret_cast<const char*>(&slot) - reinterpret_cast<const char*>(&button));
}

template <class Fn>
void expect_end(const char* name, Fn fn) {
#ifndef _WIN32
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        fn();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[160];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    if (std::strcmp(buffer, expected) != 0) {
        std::fprintf(stderr, "end %s saw [%s]\n", name, buffer);
    }
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
#else
    (void)name;
    (void)fn;
#endif
}

void check_panels() {
    for (const auto& c : panels_are_open_cases) {
        OA_CHECK(gui_panels_are_open(c.presence) == c.result);
        OA_CHECK(!c.presence_written);
    }
}

void check_snapshot() {
    for (const auto& c : snapshot_open_panels_cases) {
        OpenPanelCount panels{c.snapshot, c.current, 0};
        gui_snapshot_open_panel_count(panels);
        OA_CHECK(panels.snapshot == (c.snapshot_written ? c.snapshot_after : c.snapshot));
        OA_CHECK(panels.current == c.current);
        OA_CHECK(!c.current_written);
    }
}

void check_contains() {
    for (const auto& c : contains_point_cases) {
        BinkAnimButton button{};
        button.window.left = c.button_left;
        button.window.top = c.button_top;
        button.window.width = c.button_width;
        button.window.height = c.button_height;
        button.hit_left = c.button_hit_left;
        button.hit_top = c.button_hit_top;
        button.hit_width = c.button_hit_width;
        button.hit_height = c.button_hit_height;
        const int32_t got = bink_anim_button_contains_point(button, c.x, c.y);
        if (got != c.result) {
            std::fprintf(stderr, "contains %s\n", c.name);
        }
        OA_CHECK(got == c.result);
    }
}

template <class Case>
const char* sought_name(const Case& c) {
    return c.sought.buffer < 0 ? nullptr : reinterpret_cast<const char*>(c.label_text);
}

void check_class_names() {
    for (const auto& c : anim_class_name_cases)
        OA_CHECK(static_cast<uint8_t>(anim_button_class_name_is(sought_name(c))) == c.result);
    for (const auto& c : progress_class_name_cases)
        OA_CHECK(static_cast<uint8_t>(anim_progress_bar_class_name_is(sought_name(c))) == c.result);
}

void check_state_names() {
    for (const auto& c : state_index_for_name_cases) {
        AnimButton button{};
        button.animation.window.state_count = c.button_state_count;
        OA_CHECK(anim_button_state_index_for_name(button, sought_name(c)) == c.result);
    }
    AnimButton button{};
    button.animation.window.state_count = 8;
    OA_CHECK(anim_button_state_index_for_name(button, nullptr) == -1);
    for (const auto& c : state_name_cases) {
        AnimButton named{};
        named.animation.window.state_count = c.button_state_count;
        const char* got = anim_button_state_name(named, c.index);
        if (c.result.buffer == -1) {
            OA_CHECK(got == nullptr);
        } else {
            OA_CHECK(got != nullptr);
            OA_CHECK(c.index >= 0 && c.index < int(count_of(state_labels)));
            if (got != nullptr && c.index >= 0 && c.index < int(count_of(state_labels))) {
                OA_CHECK(std::strcmp(got, state_labels[c.index]) == 0);
            }
            OA_CHECK(anim_button_state_index_for_name(named, got) == c.index);
        }
    }
}

struct SoundScreen {
    KingdomsUiBlock desk{};
    KingdomsWindow parent{};
    KingdomsWindow* button{};
    int32_t sounds[8]{160, 161, 162, 163, 164, 165, 166, 167};
    int32_t played[4]{};
    int32_t during[4]{};
    int count{};
    ToolkitHooks tk{};
    Cursor<AnimButtonReleaseCall> release{};

    oa::boneyards::SoundService service{};
    oa::boneyards::Services previous{};

    ~SoundScreen() { oa::boneyards::services_install(previous); }

    WidgetHooks bind(KingdomsWindow& window) {
        button = &window;
        window.sound_begin = 100;
        WidgetHooks hooks{};
        hooks.store.context = this;
        hooks.store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& ctx = *static_cast<SoundScreen*>(p);
            if (ref == 10)
                return reinterpret_cast<uint8_t*>(&ctx.desk);
            if (ref == 20)
                return reinterpret_cast<uint8_t*>(&ctx.parent);
            OA_CHECK(ref >= 100 && ref < 132);
            return reinterpret_cast<uint8_t*>(ctx.sounds) + (ref - 100);
        };
        hooks.store.reference_of = [](void* p, const void* ptr) -> oa_ref32 {
            auto& ctx = *static_cast<SoundScreen*>(p);
            if (ptr == &ctx.parent)
                return 20;
            OA_CHECK(ptr == ctx.button);
            return 30;
        };
        hooks.desktop = 10;
        hooks.toolkit = &tk;
        tk.context = this;
        tk.play_sound = [](void* p, int32_t handle) {
            auto& ctx = *static_cast<SoundScreen*>(p);
            if (ctx.release.base) {
                const auto* call = ctx.release.take(anim_button_release_calls_play_sound);
                OA_CHECK(call && handle == plain(*call));
            }
            OA_CHECK(ctx.count < 4);
            if (ctx.count < 4) {
                ctx.during[ctx.count] = ctx.desk.leading[5];
                ctx.played[ctx.count++] = handle;
            }
        };
        service.self = this;
        service.play = tk.play_sound;
        oa::boneyards::Services current{};
        current.sounds = &service;
        previous = oa::boneyards::services_install(current);
        return hooks;
    }
};

template <class Case, class Call, class Record, class Change, class Run>
void run_sound(
    const Case& c,
    const Call* calls,
    Record& record,
    KingdomsWindow& window,
    const Change* changes,
    int play,
    int capture,
    int release,
    Run run
) {
    SoundScreen ctx{};
    WidgetHooks hooks = ctx.bind(window);
    window.state_count = c.button_state_count;
    window.state_index = c.button_state_index;
    const auto before = record;
    run(hooks);
    int held = 0;
    int plays = 0;
    for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
        const auto& call = calls[i];
        if (int(call.called) == capture)
            held = 30;
        else if (int(call.called) == release)
            held = 0;
        else {
            OA_CHECK(int(call.called) == play);
            OA_CHECK(ctx.played[plays] == plain(call));
            OA_CHECK(ctx.during[plays] == held);
            ++plays;
        }
    }
    OA_CHECK(ctx.count == plays);
    OA_CHECK(ctx.desk.leading[5] == held);
    same(record, edited(before, changes, c.first_change, c.change_count, 0));
}

void check_press() {
    for (const auto& c : anim_press_cases) {
        AnimButton b{};
        run_sound(
            c,
            anim_press_calls,
            b,
            b.animation.window,
            anim_press_changes,
            anim_press_calls_play,
            anim_press_calls_capture,
            -1,
            [&](WidgetHooks& h) {
                OA_CHECK(static_cast<uint8_t>(anim_button_press(b, h)) == c.result);
            }
        );
    }
}

void check_radio_press() {
    for (const auto& c : radio_press_cases) {
        KingdomsWindow b{};
        run_sound(
            c,
            radio_press_calls,
            b,
            b,
            radio_press_changes,
            radio_press_calls_play,
            radio_press_calls_capture,
            -1,
            [&](WidgetHooks& h) {
                OA_CHECK(static_cast<uint8_t>(active_radio_button_press(b, h)) == c.result);
            }
        );
    }
}

void check_activate() {
    for (const auto& c : bink_activate_cases) {
        BinkAnimButton b{};
        run_sound(
            c,
            bink_activate_calls,
            b,
            b.window,
            bink_activate_changes,
            bink_activate_calls_play,
            bink_activate_calls_capture,
            bink_activate_calls_release,
            [&](WidgetHooks& h) {
                OA_CHECK(static_cast<uint8_t>(bink_anim_button_activate(b, h)) == c.result);
            }
        );
    }
}

void check_enter() {
    for (const auto& c : enter_hover_cases) {
        AnimButton b{};
        b.pressed = c.button_hovering;
        run_sound(
            c,
            enter_hover_calls,
            b,
            b.animation.window,
            enter_hover_changes,
            enter_hover_calls_play,
            -1,
            -1,
            [&](WidgetHooks& h) { anim_button_enter_hover(b, h); }
        );
    }
}

void check_leave() {
    for (const auto& c : leave_hover_cases) {
        AnimButton b{};
        b.pressed = c.button_hovering;
        run_sound(
            c,
            leave_hover_calls,
            b,
            b.animation.window,
            leave_hover_changes,
            leave_hover_calls_play,
            -1,
            -1,
            [&](WidgetHooks& h) { anim_button_leave_hover(b, h); }
        );
    }
}

void check_button_release() {
    for (const auto& c : anim_button_release_cases) {
        SoundScreen ctx{};
        AnimButton b{};
        auto& w = b.animation.window;
        auto hooks = ctx.bind(w);
        w.state_count = c.button_count;
        w.state_index = c.button_state;
        w.parent = 20;
        std::memcpy(ctx.sounds, c.sounds_handles, sizeof(c.sounds_handles));
        ctx.desk.leading[5] = 30;
        ctx.release = {anim_button_release_calls + c.first_call, 0, c.call_count, c.name};
        ctx.tk.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
            auto& ctx = *static_cast<SoundScreen*>(p);
            OA_CHECK(ref == 30 && ctx.desk.leading[5] == 0 && ctx.button->state_index == 4);
            auto* call = ctx.release.take(anim_button_release_calls_contains);
            OA_CHECK(call && plain_at(*call, 0) == x && plain_at(*call, 1) == y);
            return call && returned(*call) != 0;
        };
        ctx.tk.notify = [](void* p, oa_ref32 ref, const WindowNotify* n) {
            static_cast<SoundScreen*>(p)->release.take(anim_button_release_calls_parent_notify);
            OA_CHECK(ref == 20 && n->code == 1 && n->source == 30 && n->value == 0);
        };
        const auto before = b;
        WindowMessage msg{};
        msg.x = c.msg_x;
        msg.y = c.msg_y;
        if (c.call_count)
            ctx.release.take(anim_button_release_calls_release_capture);
        OA_CHECK(
            static_cast<uint8_t>(
                anim_button_handle_release(b, c.msg_ref.buffer < 0 ? nullptr : &msg, hooks)
            ) == c.result
        );
        ctx.release.done();
        OA_CHECK(ctx.desk.leading[5] == (c.call_count ? 0 : 30));
        same(
            b,
            edited(
                before,
                anim_button_release_changes,
                c.first_change,
                c.change_count,
                anim_button_release_button
            )
        );
    }
}

struct HitCtx {
    Cursor<HitSelfCall> cursor{};
    int x{};
    int y{};
};

void check_hit() {
    for (const auto& c : hit_self_cases) {
        KingdomsWindow button{};
        HitCtx ctx{{hit_self_calls + c.first_call, 0, c.call_count, c.name}, c.x, c.y};
        WidgetHooks hooks{};
        hooks.context = &ctx;
        hooks.contains = [](void* p, const KingdomsWindow&, int32_t x, int32_t y) {
            auto* ctx = static_cast<HitCtx*>(p);
            const auto* call = ctx->cursor.take(hit_self_calls_contains);
            OA_CHECK(x == ctx->x && y == ctx->y);
            return call == nullptr ? 0 : returned(*call);
        };
        button.enabled = c.button_enabled;
        KingdomsWindow* got = group_box_hit_self(button, c.x, c.y, hooks);
        if (c.result.buffer < 0) {
            OA_CHECK(got == nullptr);
        } else {
            OA_CHECK(got == &button);
        }
        ctx.cursor.done();
    }
}

template <class Cases, class Call, class Run>
void check_post(const Cases& cases, const Call* calls, int kind, int code, Run run) {
    for (const auto& c : cases) {
        KingdomsWindow self{};
        self.parent = c.button_parent.buffer >= 0 ? 1 : 0;

        struct Post {
            Cursor<Call> cursor{};
            KingdomsWindow parent{};
            int kind{};
            int code{};
        } ctx{{calls + c.first_call, 0, c.call_count, c.name}, {}, kind, code};

        WidgetHooks hooks{};
        hooks.context = &ctx;
        hooks.window_at = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 1);
            return &static_cast<Post*>(p)->parent;
        };
        hooks.identity = [](void*, const KingdomsWindow&) { return oa_ref32{19}; };
        hooks.notify = [](void* p, KingdomsWindow& parent, WindowNotify& n) {
            auto& ctx = *static_cast<Post*>(p);
            auto* call = ctx.cursor.take(ctx.kind);
            OA_CHECK(
                &parent == &ctx.parent && n.code == ctx.code && n.source == 19 && n.value == 0
            );
            return call ? returned(*call) : 0;
        };
        OA_CHECK(run(self, hooks) == c.result);
        ctx.cursor.done();
    }
}

void check_notify() {
    check_post(
        notify_parent_cases,
        notify_parent_calls,
        notify_parent_calls_notify,
        posted_code,
        group_box_notify_parent
    );
    check_post(
        notify_secondary_cases,
        notify_secondary_calls,
        notify_secondary_calls_notify,
        secondary_code,
        group_box_notify_parent_secondary
    );
}

struct RelayCtx {
    Cursor<RelayCommandCall> cursor{};
    KingdomsWindow* parent{};
};

void check_relay() {
    for (const auto& c : relay_command_cases) {
        KingdomsWindow self{};
        KingdomsWindow parent{};
        WindowNotify note{};
        note.code = c.note_code;
        note.source = oa_ref32(c.note_source);
        note.value = c.note_value;
        if (c.button_parent.buffer >= 0) {
            self.parent = 1;
        }
        RelayCtx ctx{{relay_command_calls + c.first_call, 0, c.call_count, c.name}, &parent};
        WidgetHooks hooks{};
        hooks.context = &ctx;
        hooks.window_at = [](void* p, oa_ref32) { return static_cast<RelayCtx*>(p)->parent; };
        hooks.identity = [](void*, const KingdomsWindow&) { return oa_ref32{19}; };
        hooks.notify = [](void* p, KingdomsWindow& parent, WindowNotify& notice) {
            auto* ctx = static_cast<RelayCtx*>(p);
            const auto* call = ctx->cursor.take(relay_command_calls_notify);
            OA_CHECK(&parent == ctx->parent);
            OA_CHECK(notice.code == 9);
            OA_CHECK(notice.value == 4);
            OA_CHECK(notice.source == 19);
            return call == nullptr ? 0 : returned(*call);
        };
        WindowNotify* arg = c.message.buffer < 0 ? nullptr : &note;
        group_box_relay_command(self, arg, hooks);
        ctx.cursor.done();
        OA_CHECK(c.first_change + c.change_count <= count_of(relay_command_changes));
        for (uint32_t i = 0; i < c.change_count; ++i) {
            OA_CHECK(relay_command_changes[c.first_change + i].buffer == relay_command_note);
        }
        if (arg != nullptr && c.call_count == 0) {
            OA_CHECK(note.code == c.note_code);
            OA_CHECK(int32_t(note.source) == c.note_source);
            OA_CHECK(note.value == c.note_value);
        }
    }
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

struct Mem {
    uint8_t bytes[16]{};
    KingdomsWindow* child{};
    int address{1};
};

void bind_mem(WidgetHooks& hooks, Mem& mem) {
    hooks.context = &mem;
    hooks.object_address = [](void* p, const KingdomsWindow&) {
        return static_cast<Mem*>(p)->address;
    };
    hooks.load_dword = [](void* p, oa_ref32 address) {
        uint32_t value = 0;
        std::memcpy(&value, static_cast<Mem*>(p)->bytes + address, 4);
        return value;
    };
    hooks.window_at = [](void* p, oa_ref32 address) {
        OA_CHECK(address == 1);
        return static_cast<Mem*>(p)->child;
    };
}

void check_clear() {
    OA_CHECK(offsetof(KingdomsWindow, hittable) == clear_hittable_changes[0].offset);
    for (const auto& c : clear_hittable_cases) {
        if (c.window.buffer < 0) {
            WidgetHooks hooks{};
            gui_clear_hittable(nullptr, hooks);
            continue;
        }
        KingdomsWindow node{};
        KingdomsWindow child{};
        node.hittable = c.node_hittable;
        child.hittable = c.child_hittable;
        Mem mem{};
        mem.child = &child;
        if (c.node_children_begin.buffer >= 0) {
            const int32_t span = int32_t(c.node_children_end.offset - c.node_children_begin.offset);
            node.children_begin = 4;
            node.children_end = oa_ref32(4 + span);
            const uint32_t child_id = 1;
            std::memcpy(mem.bytes + 4, &child_id, 4);
        }
        const KingdomsWindow node_before = node;
        const KingdomsWindow child_before = child;
        WidgetHooks hooks{};
        bind_mem(hooks, mem);
        gui_clear_hittable(&node, hooks);
        same(
            node,
            edited(
                node_before,
                clear_hittable_changes,
                c.first_change,
                c.change_count,
                clear_hittable_node
            )
        );
        same(
            child,
            edited(
                child_before,
                clear_hittable_changes,
                c.first_change,
                c.change_count,
                clear_hittable_child
            )
        );
    }
}

struct CursorCtx {
    Cursor<SetCursorOnChildrenCall> cursor{};
    KingdomsWindow* node{};
    KingdomsWindow* child{};
    Mem mem{};
};

void check_cursor() {
    for (const auto& c : set_cursor_on_children_cases) {
        KingdomsWindow node{};
        KingdomsWindow child{};
        node.hittable = c.node_hittable;
        child.hittable = c.child_hittable;
        CursorCtx ctx{
            {set_cursor_on_children_calls + c.first_call, 0, c.call_count, c.name},
            &node,
            &child,
            {}
        };
        ctx.mem.child = &child;
        if (c.node_children_begin.buffer >= 0) {
            const int32_t span = int32_t(c.node_children_end.offset - c.node_children_begin.offset);
            node.children_begin = 4;
            node.children_end = oa_ref32(4 + span);
            const uint32_t child_id = 1;
            std::memcpy(ctx.mem.bytes + 4, &child_id, 4);
        }
        WidgetHooks hooks{};
        hooks.context = &ctx;
        hooks.object_address = [](void* p, const KingdomsWindow&) {
            return static_cast<CursorCtx*>(p)->mem.address;
        };
        hooks.load_dword = [](void* p, oa_ref32 address) {
            uint32_t value = 0;
            std::memcpy(&value, static_cast<CursorCtx*>(p)->mem.bytes + address, 4);
            return value;
        };
        hooks.window_at = [](void* p, oa_ref32 address) {
            OA_CHECK(address == 1);
            return static_cast<CursorCtx*>(p)->child;
        };
        hooks.set_cursor =
            [](void* p, KingdomsWindow& window, const char* group, const char* name) {
                auto* ctx = static_cast<CursorCtx*>(p);
                const auto* call = ctx->cursor.take(set_cursor_on_children_calls_cursor);
                OA_CHECK(std::strcmp(group, "Group") == 0);
                OA_CHECK(std::strcmp(name, "Arrow") == 0);
                if (call != nullptr && call->arguments[0].buffer == set_cursor_on_children_node) {
                    OA_CHECK(&window == ctx->node);
                }
                if (call != nullptr && call->arguments[0].buffer == set_cursor_on_children_child) {
                    OA_CHECK(&window == ctx->child);
                }
            };
        KingdomsWindow* window = c.window.buffer < 0 ? nullptr : &node;
        const char* group = c.group.buffer < 0 ? nullptr : "Group";
        const char* cursor = c.cursor.buffer < 0 ? nullptr : "Arrow";
        gui_set_cursor_on_children(window, group, cursor, hooks);
        ctx.cursor.done();
    }
}

struct HotCtx {
    Cursor<ShowHotCall> cursor{};
    BinkAnimButton* button{};
};

void check_show_hot() {
    OA_CHECK(offsetof(BinkAnimButton, hot) == show_hot_changes[0].offset);
    for (const auto& c : show_hot_cases) {
        BinkAnimButton button{};
        button.window.state_index = c.button_state_index;
        button.window.state_count = c.button_state_count;
        button.hot = c.button_hot;
        button.shown_state = c.button_shown;
        SoundScreen screen{};
        auto hooks = screen.bind(button.window);
        const BinkAnimButton before = button;
        HotCtx ctx{{show_hot_calls + c.first_call, 0, c.call_count, c.name}, &button};
        hooks.context = &ctx;
        hooks.seek_movie = [](void* p, MovieSlot& slot, int32_t frame) {
            auto* ctx = static_cast<HotCtx*>(p);
            const auto* played = ctx->cursor.take(show_hot_calls_play);
            OA_CHECK(played);
            const auto* call = ctx->cursor.take(show_hot_calls_seek);
            if (call == nullptr) {
                return;
            }
            OA_CHECK(slot_offset(*ctx->button, slot) == int32_t(call->arguments[0].offset));
            OA_CHECK(frame == plain(*call));
        };
        bink_anim_button_show_hot(button, hooks);
        OA_CHECK(screen.count == (c.call_count ? 1 : 0));
        if (c.call_count)
            OA_CHECK(screen.played[0] == plain(show_hot_calls[c.first_call]));
        ctx.cursor.done();
        same(
            button,
            edited(before, show_hot_changes, c.first_change, c.change_count, show_hot_button)
        );
    }
}

struct SyncCtx {
    Cursor<SyncMovieCall> cursor{};
    BinkAnimButton* button{};
};

void check_sync() {
    for (const auto& c : sync_movie_cases) {
        BinkAnimButton button{};
        button.window.state_index = c.button_state_index;
        button.window.state_count = c.button_state_count;
        button.hot = c.button_hot;
        button.shown_state = c.button_shown;
        const BinkAnimButton before = button;
        SyncCtx ctx{{sync_movie_calls + c.first_call, 0, c.call_count, c.name}, &button};
        WidgetHooks hooks{};
        hooks.context = &ctx;
        hooks.hover = [](void* p) -> KingdomsWindow* {
            auto* ctx = static_cast<SyncCtx*>(p);
            const auto* call = ctx->cursor.take(sync_movie_calls_hover);
            if (call != nullptr && call->result.buffer >= 0) {
                return &ctx->button->window;
            }
            return nullptr;
        };
        hooks.movie_span = [](void* p, const MovieSlot& slot) {
            auto* ctx = static_cast<SyncCtx*>(p);
            const auto* call = ctx->cursor.take(sync_movie_calls_span);
            if (call == nullptr) {
                return 0;
            }
            OA_CHECK(slot_offset(*ctx->button, slot) == int32_t(call->arguments[0].offset));
            return returned(*call);
        };
        hooks.movie_place = [](void* p, const MovieSlot& slot) {
            auto* ctx = static_cast<SyncCtx*>(p);
            const auto* call = ctx->cursor.take(sync_movie_calls_place);
            if (call == nullptr) {
                return 0;
            }
            OA_CHECK(slot_offset(*ctx->button, slot) == int32_t(call->arguments[0].offset));
            return returned(*call);
        };
        hooks.seek_movie = [](void* p, MovieSlot& slot, int32_t frame) {
            auto* ctx = static_cast<SyncCtx*>(p);
            const auto* call = ctx->cursor.take(sync_movie_calls_seek);
            if (call == nullptr) {
                return;
            }
            OA_CHECK(slot_offset(*ctx->button, slot) == int32_t(call->arguments[0].offset));
            OA_CHECK(frame == plain(*call));
        };
        bink_anim_button_sync_movie(button, hooks);
        if (ctx.cursor.at != ctx.cursor.end) {
            std::fprintf(
                stderr,
                "sync %s at %u of %u state %d\n",
                c.name,
                ctx.cursor.at,
                ctx.cursor.end,
                button.window.state_index
            );
        }
        ctx.cursor.done();
        same(
            button,
            edited(before, sync_movie_changes, c.first_change, c.change_count, sync_movie_button)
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

struct HelpCtx {
    Cursor<HelpDestroyCall> cursor{};
    KingdomsWindow* widget{};
};

void check_help_destroy() {
    for (const auto& c : help_destroy_cases) {
        KingdomsWindow widget{};
        HelpHoverClock clock{};
        clock.reload = c.reload;
        HelpCtx ctx{{help_destroy_calls + c.first_call, 0, c.call_count, c.name}, &widget};
        WidgetHooks hooks{};
        hooks.context = &ctx;
        hooks.help_method =
            method_id(help_destroy_changes, c.first_change, c.change_count, help_destroy_widget);
        hooks.finish_static = [](void* p, KingdomsWindow& window) {
            auto* ctx = static_cast<HelpCtx*>(p);
            const auto* call = ctx->cursor.take(help_destroy_calls_finish);
            OA_CHECK(&window == ctx->widget);
            OA_CHECK(call && call->arguments[0].buffer == help_destroy_widget);
        };
        help_text_static_destroy(widget, clock, hooks);
        ctx.cursor.done();
        OA_CHECK(widget.calls == hooks.help_method);
        OA_CHECK(c.reload_written && clock.reload == c.reload_after);
    }
}

void check_deaths() {
    WidgetHooks hooks{};
    AnimButton button{};
    button.animation.window.state_count = 9;
    expect_end("state-name table", [&] { (void)anim_button_state_name(button, 8); });
    expect_end("state-name table", [&] {
        (void)anim_button_state_index_for_name(button, "absent");
    });
    BinkAnimButton movie{};
    expect_end("button source", [&] { (void)bink_anim_button_construct(movie, nullptr, hooks); });
    expect_end("movie span", [&] {
        movie.window.state_index = 1;
        movie.shown_state = 1;
        bink_anim_button_sync_movie(movie, hooks);
    });
    movie.window.state_index = 8;
    expect_end("movie slot", [&] { bink_anim_button_sync_movie(movie, hooks); });
    char label[257]{};
    std::memset(label, 'A', 256);
    expect_end("state name", [&] {
        (void)anim_button_set_state_frames(button, label, 0, 0, 0, hooks);
    });
    label[255] = 0;
    expect_end("state name", [&] {
        (void)anim_button_set_state_frames(button, label, 0, 0, 0, hooks);
    });
    button.animation.window.state_count = 0;
    OA_CHECK(anim_button_set_state_frames(button, label, 0, 0, 0, hooks) == 0);
    label[255] = 'A';
    expect_end("state name", [&] {
        (void)anim_button_set_state_frames(button, label, 0, 0, 0, hooks);
    });
    KingdomsWindow marked{};
    KingdomsWindow child{};
    marked.hittable = 1;
    child.hittable = 1;
    marked.children_begin = 4;
    marked.children_end = 8;
    Mem mem{};
    mem.child = &child;
    mem.address = -44;
    const uint32_t id = 1;
    std::memcpy(mem.bytes + 4, &id, 4);
    WidgetHooks sentinel{};
    bind_mem(sentinel, mem);
    gui_clear_hittable(&marked, sentinel);
    OA_CHECK(marked.hittable == 0);
    OA_CHECK(child.hittable == 1);
}

// Panel and button lifetime cases.

/// Maps each buffer into a separate page, keeping the low byte of a reference intact.
template <class Ref>
oa_ref32 widget_ref(Ref ref) {
    return oa_ref32((ref.buffer + 1) * 512 + ref.offset);
}

/// Uses just the calls between the recorded start and end of one case.
template <class Call, class Case>
Cursor<Call> widget_calls(const Call* calls, const Case& c) {
    return {calls, c.first_call, c.first_call + c.call_count, c.name};
}

struct Pictures {
    AnimButton button{};
    std::array<AnimRange, 8> rows{};
    std::array<uint32_t, 8> flags{};
    std::array<int32_t, 8> frames{};
    oa::boneyards::ImageService images{};
    oa::boneyards::Services previous{};

    ~Pictures() { oa::boneyards::services_install(previous); }

    WidgetHooks hooks{};
    Cursor<ReplaceRowCall> replace{};
    Cursor<DestroyRowsCall> destroy{};
    Cursor<SetStateFramesCall> load{};
    const char* file{};
    const char* sequence{};
    uint32_t state{};

    Pictures() {
        hooks.context = this;
        hooks.store.context = this;
        hooks.store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& ctx = *static_cast<Pictures*>(p);
            const auto block = ref / 512;
            const auto offset = ref % 512;
            if (block == 2 && offset < sizeof(ctx.rows))
                return reinterpret_cast<uint8_t*>(ctx.rows.data()) + offset;
            if (block == 3 && offset < sizeof(ctx.flags))
                return reinterpret_cast<uint8_t*>(ctx.flags.data()) + offset;
            OA_CHECK(block == 4 && offset < sizeof(ctx.frames));
            return reinterpret_cast<uint8_t*>(ctx.frames.data()) + offset;
        };
        oa::boneyards::Services current{};
        current.images = &images;
        previous = oa::boneyards::services_install(current);
        images.self = this;
        images.release = [](void* p, int32_t handle) {
            auto& ctx = *static_cast<Pictures*>(p);
            if (ctx.replace.base) {
                const auto* call = ctx.replace.take(replace_row_calls_drop);
                OA_CHECK(call && plain(*call) == handle);
            } else {
                const auto* call = ctx.destroy.take(destroy_rows_calls_drop);
                OA_CHECK(call && plain(*call) == handle);
            }
        };
        hooks.store.release = [](void* p, oa_ref32 ref) {
            const auto* call = static_cast<Pictures*>(p)->destroy.take(destroy_rows_calls_free);
            OA_CHECK(call && widget_ref(call->arguments[0]) == ref);
        };
        hooks.finish_button = [](void* p, KingdomsWindow& window) {
            auto& ctx = *static_cast<Pictures*>(p);
            ctx.destroy.take(destroy_rows_calls_finish);
            OA_CHECK(&window == &ctx.button.animation.window);
            OA_CHECK(!ctx.button.animation.sequences.begin && !ctx.button.animation.flags.begin);
        };
        images.frame_count = [](void* p, const char* name, const char* indexed, int32_t zero) {
            auto& ctx = *static_cast<Pictures*>(p);
            OA_CHECK(name == ctx.file);
            if (ctx.load.base) {
                const auto* call = ctx.load.take(set_state_frames_calls_replace);
                if (!call)
                    return 0;
                ctx.state = uint32_t(plain(*call));
                OA_CHECK(ctx.state < 8);
                // Sequence names logged with the row replacements.
                const char* const names[] = {
                    "Menu.Idle0",
                    "Menu.Idle1",
                    "Menu.Idle2",
                    "Menu.Idle3",
                    "Menu.Idle4",
                    "Menu.Idle5",
                    "Menu.Idle6",
                    "Menu.Idle7"
                };
                OA_CHECK(ctx.state < 8 && std::strcmp(indexed, names[ctx.state]) == 0);
                OA_CHECK(zero == 0);
                return 1;
            }
            OA_CHECK(ctx.sequence == indexed);
            auto* call = ctx.replace.take(replace_row_calls_count);
            OA_CHECK(call && plain(*call) == zero);
            return call ? returned(*call) : 0;
        };
        images.load = [](void* p,
                         const char* name,
                         const char* indexed,
                         int32_t frame,
                         int32_t param) -> int32_t {
            auto& ctx = *static_cast<Pictures*>(p);
            OA_CHECK(ctx.file == name);
            if (ctx.load.base) {
                const auto& call = ctx.load.base[ctx.load.at - 1];
                OA_CHECK(frame == 0 && param == plain_at(call, 1));
                return int32_t(ctx.state);
            }
            OA_CHECK(ctx.sequence == indexed);
            auto* call = ctx.replace.take(replace_row_calls_frame);
            OA_CHECK(call && frame == plain(*call) && param == plain_at(*call, 1));
            return call ? returned(*call) : 0;
        };
    }

    template <class Case>
    void fill(const Case& c) {
        auto& a = button.animation;
        a.sequences = {
            0,
            {},
            widget_ref(c.button_rows),
            widget_ref(c.button_end),
            widget_ref(c.button_capacity)
        };
        a.flags = {
            0,
            {},
            widget_ref(c.button_flags),
            widget_ref(c.button_flags_end),
            widget_ref(c.button_flags_cap)
        };
        rows[0] = {
            0,
            {},
            widget_ref(c.rows_first[0]),
            widget_ref(c.rows_first[1]),
            widget_ref(c.rows_first[2])
        };
        rows[1] = {
            0,
            {},
            widget_ref(c.rows_second[0]),
            widget_ref(c.rows_second[1]),
            widget_ref(c.rows_second[2])
        };
        std::memcpy(flags.data(), c.flags_value, sizeof(c.flags_value));
        std::memcpy(frames.data(), c.frames_value, sizeof(c.frames_value));
    }
};

void check_frames() {
    expect_end("animation frames", [] {
        Pictures p;
        auto& a = p.button.animation;
        a.window.state_count = 1;
        a.sequences = {0, {}, 1024, 1040, 1040};
        p.rows[0] = {0, {}, 2048, 2048, 2048};
        p.images.frame_count = [](void*, const char*, const char*, int32_t) { return 0; };
        gui_replace_row_ids(p.button, 0, "Foo", "Foo0", 0, 0, p.hooks);
    });
    for (const auto& c : replace_row_cases) {
        Pictures p;
        p.fill(c);
        p.button.animation.window.state_count = c.button_count;
        p.replace = widget_calls(replace_row_calls, c);
        p.file = c.original.buffer < 0 ? nullptr : "Foo";
        p.sequence = c.indexed.buffer < 0 ? nullptr : c.index == 0 ? "Foo0" : "Foo1";
        const auto expected = p.button;
        const auto rows =
            edited(p.rows, replace_row_changes, c.first_change, c.change_count, replace_row_rows);
        const auto flags =
            edited(p.flags, replace_row_changes, c.first_change, c.change_count, replace_row_flags);
        const auto frames = edited(
            p.frames, replace_row_changes, c.first_change, c.change_count, replace_row_frames
        );
        gui_replace_row_ids(p.button, c.index, p.file, p.sequence, c.param, c.flag, p.hooks);
        p.replace.done();
        same(p.button, expected);
        same(p.rows, rows);
        same(p.flags, flags);
        same(p.frames, frames);
    }
}

void check_destroy() {
    for (const auto& c : destroy_rows_cases) {
        Pictures p;
        p.fill(c);
        p.destroy = widget_calls(destroy_rows_calls, c);
        p.hooks.anim_method =
            method_id(destroy_rows_changes, c.first_change, c.change_count, destroy_rows_button);
        const auto button = edited(
            p.button, destroy_rows_changes, c.first_change, c.change_count, destroy_rows_button
        );
        const auto rows =
            edited(p.rows, destroy_rows_changes, c.first_change, c.change_count, destroy_rows_rows);
        anim_button_destroy(p.button, p.hooks);
        p.destroy.done();
        same(p.button, button);
        same(p.rows, rows);
    }
}

void check_open_frames() {
    for (const auto& c : set_state_frames_cases) {
        Pictures p;
        p.load = widget_calls(set_state_frames_calls, c);
        p.file = reinterpret_cast<const char*>(c.label_text);
        auto& a = p.button.animation;
        a.window.state_count = c.button_state_count;
        a.sequences = {0, {}, 1024, 1152, 1152};
        a.flags = {0, {}, 1536, 1568, 1568};
        p.flags.fill(99);
        p.frames.fill(-1);
        for (uint32_t i = 0; i < 8; ++i) {
            const oa_ref32 base = 2048 + i * 4;
            p.rows[i] = {0, {}, base, base, base + 4};
        }
        OA_CHECK(
            anim_button_set_state_frames(p.button, p.file, c.second, c.third, c.frame, p.hooks) ==
            c.result
        );
        p.load.done();
        for (uint32_t i = 0; i < 8; ++i) {
            if (i < c.call_count) {
                const auto& call = set_state_frames_calls[c.first_call + i];
                OA_CHECK(p.frames[i] == plain(call));
                OA_CHECK(p.flags[i] == uint32_t(plain_at(call, 2)));
            } else {
                OA_CHECK(p.frames[i] == -1 && p.flags[i] == 99);
            }
        }
    }
}

void check_release() {
    for (const auto& c : panel_text_cases) {
        struct PanelCase {
            Cursor<PanelTextCall> calls{};
            PanelText panel{};
            char first[16]{};
            char last[16]{};
        } p{};

        p.calls = widget_calls(panel_text_calls, c);
        p.first[0] = char(c.first_share);
        p.last[0] = char(c.last_share);
        p.panel.lower.characters = widget_ref(c.panel_lower);
        p.panel.lower.length = uint32_t(c.panel_lower_size);
        p.panel.lower.capacity = uint32_t(c.panel_lower_cap);
        p.panel.upper.characters = widget_ref(c.panel_upper);
        p.panel.upper.length = uint32_t(c.panel_upper_size);
        p.panel.upper.capacity = uint32_t(c.panel_upper_cap);
        const auto expected =
            edited(p.panel, panel_text_changes, c.first_change, c.change_count, panel_text_panel);
        WidgetHooks hooks{};
        hooks.context = &p;
        hooks.text_chars = [](void* context, oa_ref32 ref) {
            auto& data = *static_cast<PanelCase*>(context);
            if (ref == widget_ref(PanelTextRef{panel_text_first, 1})) {
                return data.first + 1;
            }
            OA_CHECK(ref == widget_ref(PanelTextRef{panel_text_last, 1}));
            return data.last + 1;
        };
        hooks.object_address = [](void* context, const KingdomsWindow& window) {
            OA_CHECK(&window == &static_cast<PanelCase*>(context)->panel.window);
            return int32_t(widget_ref(PanelTextRef{panel_text_panel, 0}));
        };
        hooks.release_memory = [](void* context, uintptr_t token) {
            auto& data = *static_cast<PanelCase*>(context);
            const auto* call = data.calls.take(panel_text_calls_free);
            OA_CHECK(call && token == widget_ref(call->arguments[0]));
        };
        hooks.finish_panel = [](void* context, KingdomsWindow& window) {
            auto& data = *static_cast<PanelCase*>(context);
            const auto* call = data.calls.take(panel_text_calls_finish);
            OA_CHECK(call && call->arguments[0].buffer == panel_text_panel);
            OA_CHECK(&window == &data.panel.window);
            OA_CHECK(data.panel.lower.characters == 0 && data.panel.upper.characters == 0);
        };
        OA_CHECK(panel_release_text(p.panel, c.flag, hooks) == &p.panel);
        OA_CHECK(c.result.buffer == c.self.buffer);
        p.calls.done();
        same(expected, p.panel);
        OA_CHECK(
            uint8_t(p.first[0]) ==
            edited(
                c.first_share, panel_text_changes, c.first_change, c.change_count, panel_text_first
            )
        );
        OA_CHECK(
            uint8_t(p.last[0]) ==
            edited(
                c.last_share, panel_text_changes, c.first_change, c.change_count, panel_text_last
            )
        );
    }
}

void check_movies() {
    for (const auto& c : close_movies_cases) {
        struct MovieCase {
            Cursor<CloseMoviesCall> calls{};
            BinkAnimButton button{};
            oa_ref32 method{};
        } m{};

        m.calls = widget_calls(close_movies_calls, c);
        m.method =
            method_id(close_movies_changes, c.first_change, c.change_count, close_movies_button);
        const auto expected = edited(
            m.button, close_movies_changes, c.first_change, c.change_count, close_movies_button
        );
        WidgetHooks hooks{};
        hooks.context = &m;
        hooks.bink_method = m.method;
        hooks.close_movie = [](void* context, MovieSlot& slot) {
            auto& data = *static_cast<MovieCase*>(context);
            OA_CHECK(data.button.window.calls == data.method);
            const auto* call = data.calls.take(close_movies_calls_close);
            OA_CHECK(call && call->arguments[0].offset == slot_offset(data.button, slot));
        };
        hooks.finish_button = [](void* context, KingdomsWindow& window) {
            auto& data = *static_cast<MovieCase*>(context);
            OA_CHECK(&window == &data.button.window);
            data.calls.take(close_movies_calls_finish);
        };
        bink_anim_button_destroy(m.button, hooks);
        m.calls.done();
        same(m.button, expected);
    }
}

void check_left_up() {
    for (const auto& c : radio_up_cases) {
        struct RadioCase {
            Cursor<RadioUpCall> calls{};
            KingdomsWindow button{};
            KingdomsWindow other{};
            KingdomsUiBlock desk{};
        } r{};

        r.calls = widget_calls(radio_up_calls, c);
        r.button.calls = widget_ref(c.button_table);
        r.button.state_count = c.button_count;
        r.button.state_index = c.button_state;
        r.desk.leading[5] = int32_t(widget_ref(c.desk_captured));
        const auto button =
            edited(r.button, radio_up_changes, c.first_change, c.change_count, radio_up_button);
        const auto desk =
            edited(r.desk, radio_up_changes, c.first_change, c.change_count, radio_up_desk);
        ToolkitHooks toolkit{};
        WidgetHooks hooks{};
        hooks.context = &r;
        hooks.toolkit = &toolkit;
        hooks.desktop = widget_ref(c.desktop);
        hooks.store.context = &r;
        hooks.store.bytes = [](void* context, oa_ref32 ref) {
            auto& data = *static_cast<RadioCase*>(context);
            if (ref == widget_ref(RadioUpRef{radio_up_desk, 0})) {
                return reinterpret_cast<uint8_t*>(&data.desk);
            }
            if (ref == widget_ref(RadioUpRef{radio_up_other, 0})) {
                return reinterpret_cast<uint8_t*>(&data.other);
            }
            OA_CHECK(ref == widget_ref(RadioUpRef{radio_up_button, 0}));
            return reinterpret_cast<uint8_t*>(&data.button);
        };
        hooks.contains = [](void* context, const KingdomsWindow& window, int32_t x, int32_t y) {
            auto& data = *static_cast<RadioCase*>(context);
            const auto* call = data.calls.take(radio_up_calls_hit);
            OA_CHECK(&window == &data.button);
            OA_CHECK(
                call && x == int32_t(call->arguments[1].offset) &&
                y == int32_t(call->arguments[2].offset)
            );
            return call ? returned(*call) : int32_t{0};
        };
        hooks.notify_radios = [](void* context, KingdomsWindow& window) {
            auto& data = *static_cast<RadioCase*>(context);
            const auto* call = data.calls.take(radio_up_calls_notify);
            OA_CHECK(call && data.desk.leading[5] == int32_t(widget_ref(call->arguments[0])));
            OA_CHECK(&window == &data.button && window.state_index == 1);
        };
        const WindowMessage message{0, 0, c.event_x, c.event_y, 0};
        OA_CHECK(
            static_cast<uint8_t>(active_radio_button_left_up(
                r.button, c.message.buffer < 0 ? nullptr : &message, hooks
            )) == c.result
        );
        same(button, r.button);
        same(desk, r.desk);
        r.calls.done();
    }
}

void check_refresh() {
    for (const auto& c : refresh_help_cases) {
        struct HelpCase {
            Cursor<RefreshHelpCall> calls{};
            KingdomsWindow widget{};
            KingdomsWindow owner{};
            KingdomsWindow middle{};
            KingdomsWindow under{};
            KingdomsWindow* hover{};
            char menu[9]{"UnitMenu"};
            int32_t mode{};
        } h{};

        h.calls = widget_calls(refresh_help_calls, c);
        h.mode = c.game_mode;
        h.widget.parent = widget_ref(c.widget_parent);
        h.widget.calls = widget_ref(c.widget_table);
        h.owner.calls = widget_ref(c.owner_table);
        h.owner.name = widget_ref(c.owner_name);
        h.middle.parent = widget_ref(c.middle_parent);
        h.under.parent = widget_ref(c.under_parent);
        h.under.state_index = c.under_state;
        h.under.help_text = c.under_help;
        h.under.name = widget_ref(c.under_name);
        if (c.desk_hover.buffer >= 0) {
            h.hover = c.desk_hover.buffer == refresh_help_under ? &h.under : &h.owner;
        }
        ToolkitHooks toolkit{};
        WidgetHooks hooks{};
        hooks.context = &h;
        hooks.toolkit = &toolkit;
        hooks.store.context = &h;
        hooks.store.name_text = [](void* context, oa_ref32 ref) {
            OA_CHECK(ref == widget_ref(RefreshHelpRef{refresh_help_menu, 0}));
            return static_cast<HelpCase*>(context)->menu;
        };
        hooks.window_at = [](void* context, oa_ref32 ref) {
            if (ref == widget_ref(RefreshHelpRef{refresh_help_middle, 0}))
                return &static_cast<HelpCase*>(context)->middle;
            OA_CHECK(ref == widget_ref(RefreshHelpRef{refresh_help_owner, 0}));
            return &static_cast<HelpCase*>(context)->owner;
        };
        hooks.hover = [](void* context) { return static_cast<HelpCase*>(context)->hover; };
        hooks.game_mode = [](void* context) { return static_cast<HelpCase*>(context)->mode; };
        hooks.is_class = [](void* context, const KingdomsWindow& window, const char* name) {
            auto& data = *static_cast<HelpCase*>(context);
            const auto* call = data.calls.take(refresh_help_calls_dialog);
            OA_CHECK(&window == &data.owner && std::strcmp(name, "Dialog") == 0);
            return call ? returned(*call) : int32_t{0};
        };
        hooks.interface_open = [](void* context) {
            static_cast<HelpCase*>(context)->calls.take(refresh_help_calls_open);
        };
        hooks.interface_read = [](void* context) {
            static_cast<HelpCase*>(context)->calls.take(refresh_help_calls_read);
        };
        hooks.copy_help = [](void* context, int32_t id, uint32_t* scratch, uintptr_t* token) {
            auto& data = *static_cast<HelpCase*>(context);
            const auto* call = data.calls.take(refresh_help_calls_copy);
            OA_CHECK(call && id == call->arguments[1].offset);
            *scratch = 3;
            *token = call ? widget_ref(call->result) : 0;
            return "Tip";
        };
        hooks.set_caption =
            [](void* context, KingdomsWindow& window, const char* text, int32_t style) {
                auto& data = *static_cast<HelpCase*>(context);
                const auto* call = data.calls.take(refresh_help_calls_caption);
                OA_CHECK(&window == &data.widget);
                OA_CHECK(call && style == call->arguments[2].offset);
                OA_CHECK(
                    call && std::strcmp(
                                text, call->arguments[1].buffer == refresh_help_tip ? "Tip" : "Idle"
                            ) == 0
                );
            };
        hooks.release_memory = [](void* context, uintptr_t token) {
            const auto* call = static_cast<HelpCase*>(context)->calls.take(refresh_help_calls_free);
            OA_CHECK(call && token == widget_ref(call->arguments[0]));
        };
        hooks.interface_close = [](void* context) {
            static_cast<HelpCase*>(context)->calls.take(refresh_help_calls_close);
        };
        HelpHoverClock clock{c.remaining, c.reload};
        const auto before = h.widget;
        help_text_static_refresh(h.widget, clock, "Idle", hooks);
        OA_CHECK(clock.remaining == (c.remaining_written ? c.remaining_after : c.remaining));
        OA_CHECK(clock.reload == (c.reload_written ? c.reload_after : c.reload));
        same(h.widget, before);
        h.calls.done();
    }
}

/// Provides storage for the three state rows a button allocates at each size.
template <class Call>
struct ButtonCopy {
    Cursor<Call> calls{};
    KingdomsWindow* target{};
    KingdomsWindow source{};
    uint8_t rows[256]{};
    uint32_t used{};
    uint32_t freed{};
    int32_t handles[3]{};
    oa_ref32 self_ref{};
    oa_ref32 handles_ref{};
    oa_ref32 method{};
    int base{};
    int stream{};
    int write{};
    int read{};
    int load{};
    int resize{};
    int state{};
    int attach{};
    bool wrote{};

    WidgetHooks bind(ToolkitHooks& toolkit) {
        WidgetHooks hooks{};
        hooks.context = this;
        hooks.toolkit = &toolkit;
        toolkit.context = this;
        toolkit.construct_window = [](void* context, oa_ref32 ref) {
            auto& data = *static_cast<ButtonCopy*>(context);
            const auto* call = data.calls.take(data.base);
            OA_CHECK(call && ref == widget_ref(call->arguments[0]));
        };
        hooks.store.context = this;
        hooks.store.reference_of = [](void* context, const void* ptr) {
            auto& data = *static_cast<ButtonCopy*>(context);
            OA_CHECK(ptr == data.target);
            return data.self_ref;
        };
        hooks.store.bytes = [](void* context, oa_ref32 ref) {
            auto& data = *static_cast<ButtonCopy*>(context);
            if (ref >= data.handles_ref && ref - data.handles_ref < sizeof data.handles) {
                return reinterpret_cast<uint8_t*>(data.handles) + (ref - data.handles_ref);
            }
            OA_CHECK(ref > 0 && ref <= data.used);
            return data.rows + (ref <= data.used ? ref : 0);
        };
        hooks.store.allocate = [](void* context, uint32_t bytes) {
            auto& data = *static_cast<ButtonCopy*>(context);
            if (bytes >= sizeof data.rows - data.used) {
                OA_CHECK(false);
                return oa_ref32{0};
            }
            const oa_ref32 ref = data.used + 1;
            data.used += bytes;
            return ref;
        };
        hooks.store.release = [](void* context, oa_ref32 ref) {
            auto& data = *static_cast<ButtonCopy*>(context);
            OA_CHECK(ref > 0 && ref <= data.used);
            ++data.freed;
        };
        hooks.transfer.context = this;
        hooks.transfer.type_code = [](void* context, const KingdomsWindow& source) {
            auto& data = *static_cast<ButtonCopy*>(context);
            OA_CHECK(&source == &data.source);
            const auto* call = data.calls.take(data.stream);
            OA_CHECK(call && call->arguments[1].offset == 0);
            return int32_t{11};
        };
        hooks.transfer.write_record =
            [](void* context, const KingdomsWindow& source, ControlText& text) {
                auto& data = *static_cast<ButtonCopy*>(context);
                OA_CHECK(&source == &data.source && text.size == 3);
                data.calls.take(data.write);
                append_control_byte(text, 'X');
                data.wrote = true;
            };
        hooks.transfer.load_record = [](void* context, KingdomsWindow& window, ControlText& text) {
            auto& data = *static_cast<ButtonCopy*>(context);
            data.calls.take(data.read);
            data.calls.take(data.load);
            OA_CHECK(data.wrote && &window == data.target);
            OA_CHECK(text.position == 2 && text.bytes[3] == 'X');
            OA_CHECK(window.calls == data.method);
            OA_CHECK(window.state_count == 3 && window.state_index == 2);
            window.state_index = 0;
        };
        hooks.reparent = [](void* context, KingdomsWindow& window, oa_ref32 parent) {
            auto& data = *static_cast<ButtonCopy*>(context);
            const auto* count = data.calls.take(data.resize);
            const auto* selected = data.calls.take(data.state);
            const auto* attached = data.calls.take(data.attach);
            OA_CHECK(&window == data.target && data.freed == 3);
            OA_CHECK(count && window.state_count == count->arguments[1].offset);
            OA_CHECK(selected && window.state_index == selected->arguments[1].offset);
            OA_CHECK(attached && parent == widget_ref(attached->arguments[1]));
            window.parent = parent;
        };
        return hooks;
    }
};

void check_constructs() {
    for (const auto& c : build_movie_cases) {
        BinkAnimButton movie{};
        movie.hot = c.button_hot;
        movie.shown_state = c.button_shown;
        movie.hit_left = c.button_x;
        movie.hit_top = c.button_y;
        movie.hit_width = c.button_width;
        movie.hit_height = c.button_height;
        using Copy = ButtonCopy<BuildMovieCall>;
        Copy data{};
        data.calls = widget_calls(build_movie_calls, c);
        data.target = &movie.window;
        data.source.parent = widget_ref(c.source_parent);
        data.source.sound_begin = widget_ref(c.source_sounds);
        data.handles_ref = data.source.sound_begin;
        data.self_ref = widget_ref(c.self);
        std::memcpy(data.handles, c.handles_value, sizeof data.handles);
        data.method =
            method_id(build_movie_changes, c.first_change, c.change_count, build_movie_button);
        data.base = build_movie_calls_base;
        data.stream = build_movie_calls_stream;
        data.write = build_movie_calls_write;
        data.read = build_movie_calls_read;
        data.load = build_movie_calls_load;
        data.resize = build_movie_calls_resize;
        data.state = build_movie_calls_state;
        data.attach = build_movie_calls_attach;
        ToolkitHooks toolkit{};
        WidgetHooks hooks = data.bind(toolkit);
        hooks.bink_method = data.method;
        const auto& base = button_base_cases[0];
        hooks.base_button_method = method_id(
            button_base_changes, base.first_change, base.change_count, button_base_button
        );
        OA_CHECK(base.result.buffer == base.self.buffer);
        hooks.open_movie = [](void* context, MovieSlot& slot) {
            auto& copy = *static_cast<Copy*>(context);
            const auto* call = copy.calls.take(build_movie_calls_open);
            const auto* button = reinterpret_cast<const BinkAnimButton*>(copy.target);
            const auto& base = button_base_cases[0];
            auto start = widget_calls(button_base_calls, base);
            const auto* created = start.take(button_base_calls_window);
            const auto* count = start.take(button_base_calls_resize);
            const auto* state = start.take(button_base_calls_state);
            OA_CHECK(created && created->arguments[0].buffer == base.self.buffer);
            OA_CHECK(count && button->window.state_count == count->arguments[1].offset);
            OA_CHECK(state && button->window.state_index == state->arguments[1].offset);
            OA_CHECK(
                button->window.calls ==
                method_id(
                    button_base_changes, base.first_change, base.change_count, button_base_button
                )
            );
            start.done();
            OA_CHECK(call && call->arguments[0].offset == slot_offset(*button, slot));
        };
        KingdomsSoundHandler sounds{};
        hooks.sounds = &sounds;
        hooks.services.context = &data;
        hooks.services.add_sound_ref = [](void* context, KingdomsSoundHandler&, int32_t sound) {
            auto& copy = *static_cast<Copy*>(context);
            const auto* set = copy.calls.take(build_movie_calls_sound);
            const auto* retain = copy.calls.take(build_movie_calls_retain);
            OA_CHECK(retain && sound == retain->arguments[0].offset);
            OA_CHECK(set && sound == set->arguments[2].offset);
            if (set) {
                const auto index = uint32_t(set->arguments[1].offset);
                int32_t stored{};
                std::memcpy(
                    &stored, copy.rows + copy.target->sound_begin + index * 4, sizeof stored
                );
                OA_CHECK(stored == sound);
            }
        };
        const auto expected =
            edited(movie, build_movie_changes, c.first_change, c.change_count, build_movie_button);
        const auto source = edited(
            data.source, build_movie_changes, c.first_change, c.change_count, build_movie_source
        );
        OA_CHECK(bink_anim_button_construct(movie, &data.source, hooks) == &movie);
        OA_CHECK(c.result.buffer == c.self.buffer);
        data.calls.take(build_movie_calls_close);
        data.calls.take(build_movie_calls_finish);
        data.calls.done();
        same(source, data.source);
        OA_CHECK(movie.window.calls == expected.window.calls);
        OA_CHECK(movie.window.state_index == expected.window.state_index);
        OA_CHECK(movie.window.state_count == expected.window.state_count);
        OA_CHECK(movie.window.parent == widget_ref(c.source_parent));
        OA_CHECK(movie.hot == expected.hot && movie.shown_state == expected.shown_state);
        OA_CHECK(movie.hit_left == expected.hit_left && movie.hit_top == expected.hit_top);
        OA_CHECK(movie.hit_width == expected.hit_width && movie.hit_height == expected.hit_height);
    }
    for (const auto& c : build_radio_cases) {
        KingdomsWindow radio{};
        using Copy = ButtonCopy<BuildRadioCall>;
        Copy data{};
        data.calls = widget_calls(build_radio_calls, c);
        data.target = &radio;
        data.source.parent = widget_ref(c.source_parent);
        data.source.frame_begin = widget_ref(c.source_frames);
        data.source.calls = widget_ref(c.source_table);
        data.handles_ref = data.source.frame_begin;
        data.self_ref = widget_ref(c.self);
        data.handles[0] = c.handles_value;
        data.method =
            method_id(build_radio_changes, c.first_change, c.change_count, build_radio_button);
        data.base = build_radio_calls_base;
        data.stream = build_radio_calls_stream;
        data.write = build_radio_calls_write;
        data.read = build_radio_calls_read;
        data.load = build_radio_calls_load;
        data.resize = build_radio_calls_resize;
        data.state = build_radio_calls_state;
        data.attach = build_radio_calls_attach;
        ToolkitHooks toolkit{};
        WidgetHooks hooks = data.bind(toolkit);
        hooks.radio_method = data.method;
        hooks.base_radio_method = 42;
        KingdomsUi ui{};
        ui.image_handler = widget_ref(BuildRadioRef{build_radio_resources, 0});
        hooks.ui = &ui;
        hooks.interface_open = [](void* context) {
            static_cast<Copy*>(context)->calls.take(build_radio_calls_open);
        };
        hooks.interface_read = [](void* context) {
            static_cast<Copy*>(context)->calls.take(build_radio_calls_acquire);
        };
        hooks.images.context = &data;
        hooks.images.copy_indexed_strings = [](void* context,
                                               oa_ref32 handler,
                                               int32_t id,
                                               oa_ref32& file,
                                               oa_ref32& label,
                                               uint32_t& tag,
                                               uint32_t& kind) {
            auto& copy = *static_cast<Copy*>(context);
            const auto* call = copy.calls.take(build_radio_calls_info);
            OA_CHECK(call && handler == widget_ref(call->arguments[0]));
            OA_CHECK(call && id == call->arguments[1].offset);
            file = widget_ref(BuildRadioRef{build_radio_file, 0});
            label = widget_ref(BuildRadioRef{build_radio_sequence, 0});
            tag = 12;
            kind = 18;
        };
        hooks.bind_images = [](void* context,
                               KingdomsWindow& window,
                               oa_ref32 file,
                               oa_ref32 sequence,
                               uint32_t index,
                               uint32_t options) {
            auto& copy = *static_cast<Copy*>(context);
            const auto* call = copy.calls.take(build_radio_calls_images);
            OA_CHECK(&window == copy.target);
            OA_CHECK(
                call && file == widget_ref(call->arguments[1]) &&
                sequence == widget_ref(call->arguments[2])
            );
            OA_CHECK(
                call && index == call->arguments[3].offset && options == call->arguments[4].offset
            );
        };
        hooks.release_memory = [](void* context, uintptr_t token) {
            const auto* call = static_cast<Copy*>(context)->calls.take(build_radio_calls_free);
            OA_CHECK(call && token == widget_ref(call->arguments[0]));
        };
        hooks.detach = [](void* context, KingdomsWindow& source) {
            auto& copy = *static_cast<Copy*>(context);
            copy.calls.take(build_radio_calls_detach);
            OA_CHECK(&source == &copy.source);
            source.parent = 0;
        };
        hooks.destroy_source = [](void* context, KingdomsWindow& source, uint32_t flag) {
            auto& copy = *static_cast<Copy*>(context);
            const auto* call = copy.calls.take(build_radio_calls_dispose);
            OA_CHECK(&source == &copy.source && source.parent == 0);
            OA_CHECK(call && flag == call->arguments[1].offset);
        };
        hooks.interface_close = [](void* context) {
            static_cast<Copy*>(context)->calls.take(build_radio_calls_unlock);
        };
        const auto expected =
            edited(radio, build_radio_changes, c.first_change, c.change_count, build_radio_button);
        OA_CHECK(active_radio_button_construct(radio, &data.source, hooks) == &radio);
        OA_CHECK(c.result.buffer == c.self.buffer);
        data.calls.take(build_radio_calls_close);
        data.calls.take(build_radio_calls_finish);
        data.calls.done();
        OA_CHECK(radio.calls == expected.calls && radio.parent == widget_ref(c.source_parent));
        OA_CHECK(
            radio.state_index == expected.state_index && radio.state_count == expected.state_count
        );
    }
}

} // namespace

int main() {
    OA_CHECK(not_implemented_anim_buttons().empty());
    check_panels();
    check_snapshot();
    check_contains();
    check_class_names();
    check_state_names();
    check_press();
    check_button_release();
    check_movies();
    check_enter();
    check_leave();
    check_activate();
    check_radio_press();
    check_hit();
    check_notify();
    check_relay();
    check_message();
    check_clear();
    check_cursor();
    check_show_hot();
    check_sync();
    check_progress();
    check_help_destroy();
    check_open_frames();
    check_frames();
    check_destroy();
    check_constructs();
    check_release();
    check_left_up();
    check_refresh();
    check_deaths();
    return oa::test::check_exit_status();
}
