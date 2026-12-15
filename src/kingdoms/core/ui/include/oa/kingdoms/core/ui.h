// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Kingdoms interface and renderer records: controls, the interface object,
 * picture and sound handlers, parsed image files, the movie player, and the
 * renderer objects. An object that has calls keeps one 32-bit slot named
 * calls. The engine does not call through that table, and no save or wire
 * record holds one, so the table is not declared here.
 *
 * Every object is packed. Each object's size and each field's offset are
 * pinned. The header compiles as C11 and as C++20. In C++ the types live in
 * namespace oa::kingdoms. The struct tags carry a Kingdoms prefix, so one
 * program can include both games' records. Fields hold the stored
 * little-endian values.
 *
 * A reference to another record is a 32-bit slot. A block between named
 * fields is bytes the record carries. A '?' at the start of a comment marks
 * a tentative name. A control whose bytes are the window record is that
 * record; a larger control begins with the window record.
 */
#ifndef OA_KINGDOMS_CORE_UI_H
#define OA_KINGDOMS_CORE_UI_H

#include "oa/base/layout.h"

#include <stdint.h>

/* This header does not include the other game. The size and offset checks
 * come from the shared layout header, so a translation unit that includes
 * both games sees one definition. */

#ifndef OA_KINGDOMS_BEGIN
#ifdef __cplusplus
#define OA_KINGDOMS_BEGIN                                                                          \
    namespace oa {                                                                                 \
    namespace kingdoms {
#define OA_KINGDOMS_END                                                                            \
    }                                                                                              \
    }
#else
#define OA_KINGDOMS_BEGIN
#define OA_KINGDOMS_END
#endif
#endif

/* Constructed window states. Index 1 is the ordinary state. */
#define OA_KINGDOMS_WINDOW_STATES 2

/* Control type numbers the factory selects. */
#define OA_KINGDOMS_WIDGET_WINDOW 0
#define OA_KINGDOMS_WIDGET_DIALOG 1
#define OA_KINGDOMS_WIDGET_PANEL 2
#define OA_KINGDOMS_WIDGET_GADGET 3
#define OA_KINGDOMS_WIDGET_BUTTON 4
#define OA_KINGDOMS_WIDGET_CHECK_BOX 5
#define OA_KINGDOMS_WIDGET_DOCK_BAR 6
#define OA_KINGDOMS_WIDGET_EDIT_BOX 7
#define OA_KINGDOMS_WIDGET_GRID_BOX 8
#define OA_KINGDOMS_WIDGET_GROUP_BOX 9
#define OA_KINGDOMS_WIDGET_IWINDOW 10
#define OA_KINGDOMS_WIDGET_IWND 11
#define OA_KINGDOMS_WIDGET_SLIDER 12
#define OA_KINGDOMS_WIDGET_NO_FOCUS_BUTTON 13
#define OA_KINGDOMS_WIDGET_SBUTTON 14
#define OA_KINGDOMS_WIDGET_LIST_BOX 15
#define OA_KINGDOMS_WIDGET_PROGRESS 16
#define OA_KINGDOMS_WIDGET_RADIO_BUTTON 17
#define OA_KINGDOMS_WIDGET_STAGE_BUTTON 18
#define OA_KINGDOMS_WIDGET_STATIC 19
#define OA_KINGDOMS_WIDGET_PAGE_CONTROL 20
#define OA_KINGDOMS_WIDGET_SINGLE_EDIT 21
#define OA_KINGDOMS_WIDGET_TYPE_COUNT 22

/* Renderer registration. Software, software with the wide integer path, the
 * windowed card renderer, and the full-screen renderer. */
#define OA_KINGDOMS_RENDERER_SOFTWARE 1
#define OA_KINGDOMS_RENDERER_SOFTWARE_MMX 2
#define OA_KINGDOMS_RENDERER_CARD 3
#define OA_KINGDOMS_RENDERER_FULL_SCREEN 4

/* Movie result. -1 before any movie has played, 1 when a movie played or
 * could not be opened, and 2 when the player's key stopped it. A caller that
 * sees the interrupted value skips the movies that follow. */
#define OA_KINGDOMS_MOVIE_NOT_PLAYED (-1)
#define OA_KINGDOMS_MOVIE_PLAYED 1
#define OA_KINGDOMS_MOVIE_INTERRUPTED 2

/* Object sizes and the counts stored in them. */
#define OA_KINGDOMS_WINDOW_BYTES 0x79
#define OA_KINGDOMS_CHECK_BOX_BYTES 0x7d
#define OA_KINGDOMS_DOCK_BAR_BYTES 0xb2
#define OA_KINGDOMS_EDIT_BOX_BYTES 0x8d
#define OA_KINGDOMS_GRID_BOX_BYTES 0xad
#define OA_KINGDOMS_IWINDOW_BYTES 0x9a
#define OA_KINGDOMS_IWND_BYTES 0xa3
#define OA_KINGDOMS_SLIDER_BYTES 0x95
#define OA_KINGDOMS_LIST_BOX_BYTES 0x98
#define OA_KINGDOMS_PROGRESS_BYTES 0x86
#define OA_KINGDOMS_STAGE_BUTTON_BYTES 0x81
#define OA_KINGDOMS_PAGE_CONTROL_BYTES 0x8d
#define OA_KINGDOMS_SINGLE_EDIT_BYTES 0xc6
/* Buffer an edit box's text reference addresses. A copy stops at 127. */
#define OA_KINGDOMS_EDIT_TEXT_BYTES 0x80
/* One grid cell: a string, one integer and three frames. */
#define OA_KINGDOMS_GRID_CELL_BYTES 0x14
/* Text object a single-line edit holds. */
#define OA_KINGDOMS_STRING_OBJECT_BYTES 0x10
#define OA_KINGDOMS_UI_BYTES 0x38
#define OA_KINGDOMS_UI_BLOCK_BYTES 0x30
#define OA_KINGDOMS_UI_BLOCK_LEADING 7
#define OA_KINGDOMS_GRAPHICS_HANDLER_BYTES 0x9
#define OA_KINGDOMS_FIRE_NODES 0x1100
#define OA_KINGDOMS_FIRE_NODE_BYTES 0x1c
#define OA_KINGDOMS_FIRE_TAILS 0x100
#define OA_KINGDOMS_FIRE_SURFACE_BYTES 0x1e011
#define OA_KINGDOMS_FIRE_STORED_LIMIT 0x4000
#define OA_KINGDOMS_IMAGE_SLOTS 0x400
#define OA_KINGDOMS_IMAGE_SLOT_BYTES 0x118
#define OA_KINGDOMS_IMAGE_HANDLER_BYTES 0x4600c
#define OA_KINGDOMS_HAPI_NODES 0x200
#define OA_KINGDOMS_HAPI_NODE_BYTES 0x0d
#define OA_KINGDOMS_HAPI_GROUPS 4
#define OA_KINGDOMS_HAPI_SURFACE_BYTES 0x1a50
#define OA_KINGDOMS_SOUND_CHANNELS 0x80
#define OA_KINGDOMS_SOUND_HANDLER_BYTES 0x60c
#define OA_KINGDOMS_GAF_FILE_BYTES 0x18
#define OA_KINGDOMS_GAF_PALETTE_BYTES 0x400
#define OA_KINGDOMS_GAF_IMAGE_BYTES 0x10
#define OA_KINGDOMS_GAF_SEQUENCE_BYTES 0x30
#define OA_KINGDOMS_GAF_FRAME_ENTRY_BYTES 8
#define OA_KINGDOMS_GAF_FRAME_BYTES 0x14
#define OA_KINGDOMS_GAF_LAYER_BYTES 8
#define OA_KINGDOMS_MOVIE_PLAYER_BYTES 0x1c
#define OA_KINGDOMS_DRAW_HOLDER_BYTES 0x0c
#define OA_KINGDOMS_DRAW_PREFIX_BYTES 0x3c
#define OA_KINGDOMS_DRAW_WORDS 7
#define OA_KINGDOMS_SOFTWARE_BACKEND_BYTES 0x23c
#define OA_KINGDOMS_CARD_BACKEND_BYTES 0x8b
#define OA_KINGDOMS_FULL_SCREEN_BACKEND_BYTES 0x1fc
#define OA_KINGDOMS_FACTORY_BYTES 0x24
#define OA_KINGDOMS_TEXT_HANDLER_BYTES 0x4658
#define OA_KINGDOMS_FONT_HANDLER_BYTES 0xf1f0
#define OA_KINGDOMS_INPUT_HANDLER_BYTES 0x10
#define OA_KINGDOMS_BRUSH_HANDLER_BYTES 0x14
#define OA_KINGDOMS_CURSOR_HANDLER_BYTES 0x415
#define OA_KINGDOMS_PICTURE_FILE_BYTES 0x14
#define OA_KINGDOMS_PNG_FILE_BYTES 0x1c

OA_KINGDOMS_BEGIN

/* A 32-bit slot by which a record refers to another. */
typedef uint32_t oa_ref32;

#pragma pack(push, 1)

/* One control. Dialog, panel, gadget, button, group box, focus-free button,
 * script button, radio button and static text are this size and these fields. */
typedef struct KingdomsWindow {
    oa_ref32 calls;
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
    uint8_t enabled;  /* read on its own when there is no parent */
    uint8_t hittable; /* a hit returns this control only when this byte is set */
    uint8_t active;   /* when set after the children are read, this control is the current window */
    uint8_t close;    /* the loader stores 0; a parent destroys the children whose byte is set */
    int32_t brush_id; /* -1 when none has been chosen */
    int32_t cursor_id;       /* -1 when none has been chosen */
    int32_t font_id;         /* -1 when none has been chosen; a parent can fill that */
    oa_ref32 name;           /* control name; 0 when the control has none */
    oa_ref32 parent;         /* 0 when the control has no parent */
    uint8_t children_vector; /* leading byte of the child vector */
    uint8_t block_after_children_vector[3]; /* padding so the pointers follow */
    oa_ref32 children_begin;                /* first child pointer */
    oa_ref32 children_end;
    oa_ref32 children_cap;
    int32_t state_index;  /* inside state_count; the constructed value is the ordinary state */
    int32_t state_count;  /* constructed as OA_KINGDOMS_WINDOW_STATES */
    uint8_t frame_vector; /* leading byte of the frame vector */
    uint8_t block_after_frame_vector[3]; /* padding so the pointers follow */
    oa_ref32 frame_begin;                /* one frame entry per state */
    oa_ref32 frame_end;
    oa_ref32 frame_cap;
    uint8_t text_vector;                /* leading byte of the text vector */
    uint8_t block_after_text_vector[3]; /* padding so the pointers follow */
    oa_ref32 text_begin;                /* one text entry per state */
    oa_ref32 text_end;
    oa_ref32 text_cap;
    uint8_t sound_vector;                /* leading byte of the sound vector */
    uint8_t block_after_sound_vector[3]; /* padding so the pointers follow */
    oa_ref32 sound_begin;                /* one sound entry per state */
    oa_ref32 sound_end;
    oa_ref32 sound_cap;
    int32_t help_text;      /* -1 when the record carries none */
    uint8_t write_children; /* when set, a write includes the children */
} KingdomsWindow;

typedef KingdomsWindow KingdomsDialog;
typedef KingdomsWindow KingdomsPanel;
typedef KingdomsWindow KingdomsGadget;
typedef KingdomsWindow KingdomsButton;
typedef KingdomsWindow KingdomsGroupBox;
typedef KingdomsWindow KingdomsNoFocusButton;
typedef KingdomsWindow KingdomsSButton;
typedef KingdomsWindow KingdomsRadioButton;
typedef KingdomsWindow KingdomsStatic;

/* Larger controls. Fields past the window are what the control reads or what
 * the loader writes. A '?' marks a tentative name. */
typedef struct KingdomsCheckBox {
    KingdomsWindow window;
    int32_t caption_inset; /* extra x of the caption; constructed as 6 */
} KingdomsCheckBox;

typedef struct KingdomsDockBar {
    KingdomsWindow window;
    int32_t spare_lead;   /* ? the saver writes it */
    int32_t place_sent;   /* 1, 2, 4 or 8 place the children; sent to the parent */
    int32_t place_stored; /* copied into place_sent before that layout */
    uint8_t draw_frame;   /* when set, the draw paints the rectangle */
    int32_t rect_left;    /* ? left of that rectangle */
    int32_t rect_top;     /* ? */
    int32_t rect_width;   /* ? */
    int32_t rect_height;  /* ? */
    int32_t spare_first;  /* ? the saver writes it */
    int32_t spare_second; /* ? the saver writes it */
    int32_t spare_third;  /* ? the saver writes it */
    int32_t spare_fourth; /* ? the saver writes it */
    int32_t point_x;      /* the file supplies the point; a caller may replace it */
    int32_t point_y;
    int32_t child_gap; /* extra pixels around a child; constructed as 5 */
} KingdomsDockBar;

typedef struct KingdomsEditBox {
    KingdomsWindow window;
    oa_ref32 text;       /* buffer of OA_KINGDOMS_EDIT_TEXT_BYTES */
    int32_t limit_index; /* the moving index is clamped to this */
    int32_t moving_index;
    int32_t pixel_measure;
    int32_t inset; /* horizontal inset of the text */
} KingdomsEditBox;

/* Cells are OA_KINGDOMS_GRID_CELL_BYTES: a string, one integer and three frames. */
typedef struct KingdomsGridBox {
    KingdomsWindow window;
    int32_t cell_width;
    int32_t cell_height;
    uint8_t cells_vector;                /* leading byte of the cell vector */
    uint8_t block_after_cells_vector[3]; /* padding so the pointers follow */
    oa_ref32 cells_begin;
    oa_ref32 cells_end;
    oa_ref32 cells_cap;
    int32_t row_count;    /* scales y */
    int32_t column_count; /* scales x */
    int32_t cell_spare;   /* ? the saver writes it; the grid does not read it */
    int32_t frame;
    int32_t sound_first;
    int32_t sound_second;
    int32_t sound_third;
} KingdomsGridBox;

typedef struct KingdomsIWindow {
    KingdomsWindow window;
    int32_t stored[8]; /* ? the saver writes these; the draw does not read them */
    /* Clear paints the ordinary frame. Set and active fills the rectangle. */
    uint8_t filled;
} KingdomsIWindow;

typedef struct KingdomsIWnd {
    KingdomsIWindow window;
    uint8_t dragging;
    int32_t anchor_x; /* subtracted from the message point while dragging */
    int32_t anchor_y;
} KingdomsIWnd;

typedef struct KingdomsSlider {
    KingdomsWindow window;
    int32_t maximum;
    int32_t value;
    int32_t step;        /* constructed as 1 */
    int32_t track_start; /* track end supplied by the file */
    int32_t track_end;
    int32_t repeat_count; /* ticks the button or the track has been held */
    int32_t repeat_delay; /* the repeat waits until the count passes this; constructed as 30 */
} KingdomsSlider;

typedef struct KingdomsListBox {
    KingdomsWindow window;
    int32_t item_limit; /* rows kept; one more destroys the first row */
    int32_t item_count;
    int32_t first_visible; /* first visible row */
    int32_t selection;
    int32_t last_visible;     /* last visible row */
    int32_t selected_brush;   /* brush for the selected row */
    int32_t row_brush;        /* other rows; the loader supplies it */
    uint8_t rows_at_bottom;   /* when set, the rows sit on the bottom edge */
    uint8_t hide_selection;   /* when set, the draw skips the selected row */
    uint8_t hide_slider_only; /* when set, a fitting list disables only the slider */
} KingdomsListBox;

typedef struct KingdomsProgress {
    KingdomsWindow window;
    int32_t value;             /* the draw paints nothing when this is 0 */
    int32_t block_after_value; /* constructed as 1; stored and written back; the draw skips it */
    int32_t range;             /* divisor; constructed as 100 */
    uint8_t reverse;           /* when set, the fill slides to the far end */
} KingdomsProgress;

typedef struct KingdomsStageButton {
    KingdomsWindow window;
    int32_t latched_state;
    int32_t latched_text; /* text handle of the latched state */
} KingdomsStageButton;

typedef struct KingdomsPageControl {
    KingdomsWindow window;
    oa_ref32 current_page;               /* child for this page, or 0 when the index is -1 */
    uint8_t pages_vector;                /* leading byte of the page-pair vector */
    uint8_t block_after_pages_vector[3]; /* padding so the pointers follow */
    oa_ref32 pages_begin;
    oa_ref32 pages_end;
    oa_ref32 pages_cap;
} KingdomsPageControl;

/* Text a single-line edit holds: a leading byte, then the characters. */
typedef struct KingdomsStringObject {
    uint8_t lead; /* ? leading byte */
    uint8_t block_after_lead[3];
    oa_ref32 characters; /* the character bytes */
    uint32_t length;     /* characters in use */
    uint32_t capacity;   /* bytes the buffer can hold */
} KingdomsStringObject;

typedef struct KingdomsSingleEdit {
    KingdomsWindow window;
    KingdomsStringObject text;
    int32_t text_length;      /* characters in the edit; the caret stays inside it */
    int32_t selection_start;  /* one end of the selection */
    int32_t selection_end;    /* the other end */
    int32_t caret;            /* index where the next character is inserted */
    int32_t colour;           /* colour handle */
    int32_t text_size;        /* -1 means measure the text */
    int32_t colour_tail;      /* colour handle */
    int32_t selection_height; /* highlight height; -1 uses the text size */
    int32_t repeat_counter;
    int32_t inset;           /* horizontal inset of the text */
    int32_t length_limit;    /* 0 means no limit */
    int32_t repeat_period;   /* resets the counter when the counter reaches it */
    uint8_t repeat_gated;    /* when set, the repeat also waits out half the period */
    uint8_t repeat_on;       /* when set, the draw runs the repeat */
    uint8_t focus_frame;     /* when set and active, the draw adds the frame around the control */
    uint8_t notifies_typing; /* when set, a typed character runs the change call */
    uint8_t scrolls;         /* set: wide text slides; clear: wide text is cut to fit */
    int32_t visible_start;   /* first character the draw paints */
    int32_t visible_end;     /* one past the last character the draw paints */
} KingdomsSingleEdit;

/* The block the interface object keeps beside its handlers. No call table. */
typedef struct KingdomsUiBlock {
    int32_t leading[OA_KINGDOMS_UI_BLOCK_LEADING]; /* stored 0 */
    uint8_t mark;                /* ? stored when the block is created; the value is not known */
    uint8_t block_after_mark[3]; /* not written */
    oa_ref32 begin;              /* ten entries when the block grows them */
    oa_ref32 end;
    oa_ref32 cap;
    int32_t closing_value; /* stored 0 */
} KingdomsUiBlock;

/* Graphics handler. The spare dword is not aligned: it occupies the last four
 * bytes of the nine-byte object. */
typedef struct KingdomsGraphicsHandler {
    oa_ref32 calls;
    uint8_t open_flag; /* stored as 1 */
    int32_t spare;     /* stored 0 */
} KingdomsGraphicsHandler;

/* One fire-surface node, and the four-byte group stored after the nodes. */
typedef struct KingdomsFireNode {
    uint8_t mark;                /* ? stored when the node is created; the value is not known */
    uint8_t block_after_mark[3]; /* not written */
    oa_ref32 list;               /* circular list head */
    int32_t list_count;          /* stored 0 */
    int32_t cleared_first;       /* stored 0 */
    int32_t cleared_second;      /* stored 0 */
    int32_t cleared_third;       /* stored 0 */
    int32_t cleared_fourth;      /* stored 0 */
} KingdomsFireNode;

typedef struct KingdomsFireTail {
    uint8_t tag;     /* stored as 0xff */
    uint8_t rest[3]; /* stored 0 */
} KingdomsFireTail;

typedef struct KingdomsFireSurface {
    oa_ref32 calls;
    KingdomsFireNode nodes[OA_KINGDOMS_FIRE_NODES];
    KingdomsFireTail tails[OA_KINGDOMS_FIRE_TAILS];
    int32_t stored_limit;      /* ? stored as OA_KINGDOMS_FIRE_STORED_LIMIT */
    int32_t spare_after_limit; /* stored 0 */
    uint8_t tail[5];           /* stored 0; the last byte ends the object */
} KingdomsFireSurface;

/* One image-handler slot. The bytes between the mark and the name are not written. */
typedef struct KingdomsImageSlot {
    uint8_t mark;                    /* stored 0 */
    uint8_t block_before_name[0xff]; /* not written */
    oa_ref32 name;                   /* empty when the slot is created */
    int32_t name_tag;                /* ? stored as -1 */
    int32_t cleared_after_name;      /* stored 0 */
    int32_t kind_code;               /* ? stored as 9 */
    int32_t second_tag;              /* ? stored as -1 */
    int32_t tail;                    /* stored 0 */
} KingdomsImageSlot;

typedef struct KingdomsImageHandler {
    oa_ref32 calls;
    oa_ref32 prefix; /* empty when the handler is created */
    KingdomsImageSlot slots[OA_KINGDOMS_IMAGE_SLOTS];
    int32_t tail; /* stored 0 */
} KingdomsImageHandler;

/* A parsed image file handle. Also embedded in the archive surface. */
typedef struct KingdomsGafFile {
    oa_ref32 name;
    oa_ref32 parsed;     /* 0 when the open failed */
    oa_ref32 sequence;   /* current sequence, or 0 */
    oa_ref32 frame;      /* current frame, or 0 */
    int32_t layer_index; /* inside the frame's layer count */
    oa_ref32 palette;    /* 0 when the file has no palette */
} KingdomsGafFile;

/* Palette bytes a parsed image keeps. The buffer is OA_KINGDOMS_GAF_PALETTE_BYTES. */
typedef struct KingdomsGafPalette {
    uint8_t bytes[OA_KINGDOMS_GAF_PALETTE_BYTES];
} KingdomsGafPalette;

/* Fixed prefix of a parsed image. Sequence pointers are inline and begin at
 * sequences; the image holds sequence_count of them. This record pins the
 * first. Bytes before the count are carried with the image. */
typedef struct KingdomsGafImage {
    uint8_t block_before_count[4];
    int16_t sequence_count;
    uint16_t cleared_short; /* stored 0 */
    int32_t cleared_dword;  /* stored 0 */
    oa_ref32 sequences;     /* first sequence pointer */
} KingdomsGafImage;

/* One frame pointer in a sequence, and the sequence through its first frame. */
typedef struct KingdomsGafFrameEntry {
    oa_ref32 frame; /* the frame this entry points at */
    uint32_t rest;  /* left as the file stored it */
} KingdomsGafFrameEntry;

typedef struct KingdomsGafSequence {
    uint16_t frame_count;
    uint8_t block_before_frames[0x26]; /* carried with the sequence; frame entries follow it */
    KingdomsGafFrameEntry frame_entry; /* the first frame; further frames follow */
} KingdomsGafSequence;

/* Known prefix of a frame. Bytes after the layer pointer are not in this prefix. */
typedef struct KingdomsGafFrame {
    uint8_t block_before_word[6];
    uint16_t shared_word; /* written with the same value as the chosen layer */
    uint8_t block_before_count[2];
    uint8_t layer_count;
    uint8_t block_before_layers[5];
    oa_ref32 layers;
} KingdomsGafFrame;

/* Known prefix of a layer. The layer continues past the word. */
typedef struct KingdomsGafLayer {
    uint8_t block_before_word[6];
    uint16_t shared_word;
} KingdomsGafLayer;

/* One archive-surface node, and one of the four groups that follow the nodes. */
typedef struct KingdomsHapiNode {
    int32_t head;          /* stored 0 */
    oa_ref32 owned;        /* released when release_owned is set */
    uint8_t release_owned; /* stored 0 */
    int32_t marker;        /* stored as -1; occupies the last four bytes of the node */
} KingdomsHapiNode;

typedef struct KingdomsHapiGroup {
    oa_ref32 byte_string; /* empty when the group is created */
    oa_ref32 gaf;         /* a KingdomsGafFile, released with the group */
    int32_t spare;        /* stored 0 */
} KingdomsHapiGroup;

/* Archive surface. The last stored field ends the known span. */
typedef struct KingdomsHapiSurface {
    oa_ref32 calls;
    KingdomsGafFile gaf_file;
    KingdomsHapiNode nodes[OA_KINGDOMS_HAPI_NODES];
    KingdomsHapiGroup groups[OA_KINGDOMS_HAPI_GROUPS];
    int32_t closing_value; /* stored 0 */
} KingdomsHapiSurface;

/* One sound channel, and the handler that owns the channels. */
typedef struct KingdomsSoundChannel {
    oa_ref32 name; /* empty when the channel is created; a free channel has use_count 0 */
    int32_t use_count;
    int32_t loaded; /* what the loader returned for this channel */
} KingdomsSoundChannel;

typedef struct KingdomsSoundHandler {
    oa_ref32 calls;
    oa_ref32 prefix; /* joined in front of a requested name */
    KingdomsSoundChannel channels[OA_KINGDOMS_SOUND_CHANNELS];
    oa_ref32 loader; /* loads a sound; 0 until one is stored */
} KingdomsSoundHandler;

/* Movie player. result is OA_KINGDOMS_MOVIE_NOT_PLAYED before any movie has
 * played, PLAYED when a movie played or could not be opened, and INTERRUPTED
 * when the player's key stopped it. */
typedef struct KingdomsMoviePlayer {
    oa_ref32 bink;    /* opened movie, or 0 when none is open */
    oa_ref32 pixels;  /* frame buffer, or 0 */
    int32_t surface;  /* renderer surface, or 0 */
    oa_ref32 locked;  /* locked frame, or 0 */
    int32_t lock_arg; /* byte-count factor written by the lock call */
    int32_t spare;    /* stored 0 */
    int32_t result;
} KingdomsMoviePlayer;

/* The holder that publishes the current renderer. */
typedef struct KingdomsDrawHolder {
    int32_t flag; /* set while use_count is above zero */
    int32_t use_count;
    oa_ref32 backend; /* the renderer, a draw backend */
} KingdomsDrawHolder;

/* Bytes every renderer object stores. The card, software and full-screen
 * objects begin with this prefix and then carry the rest of their allocation. */
typedef struct KingdomsDrawPrefix {
    oa_ref32 calls;
    uint8_t block_before_marks[0x18];             /* carried with the renderer */
    uint8_t argument_byte;                        /* low byte stored for the draw */
    uint8_t block_between_marks[2];               /* carried with the renderer */
    uint8_t draw_mark;                            /* set while the draw is marked */
    int32_t stored_words[OA_KINGDOMS_DRAW_WORDS]; /* seven words stored together */
} KingdomsDrawPrefix;

typedef struct KingdomsSoftwareBackend {
    KingdomsDrawPrefix draw;
    uint8_t block_after_words[0xe8];
    uint32_t blend_enabled;
    uint32_t weighted_blend;
    uint8_t key_enabled;
    uint8_t index_key;
    uint16_t sample_key;
    uint8_t block_after_sample_key[0x10c];
} KingdomsSoftwareBackend;

typedef KingdomsSoftwareBackend KingdomsSoftwareMmxBackend;

typedef struct KingdomsCardBackend {
    KingdomsDrawPrefix draw;
    uint8_t block_after_words[OA_KINGDOMS_CARD_BACKEND_BYTES - OA_KINGDOMS_DRAW_PREFIX_BYTES];
} KingdomsCardBackend;

typedef struct KingdomsFullScreenBackend {
    KingdomsDrawPrefix draw;
    uint8_t
        block_after_words[OA_KINGDOMS_FULL_SCREEN_BACKEND_BYTES - OA_KINGDOMS_DRAW_PREFIX_BYTES];
} KingdomsFullScreenBackend;

/* Renderer factory. The mode tables are indexed by mode_index. */
typedef struct KingdomsRendererFactory {
    oa_ref32 calls;
    uint32_t mask; /* a mode matches when its flags include every set bit */
    oa_ref32 mode_types;
    oa_ref32 mode_names;
    oa_ref32 mode_texts;
    oa_ref32 mode_flags;
    int32_t mode_limit;           /* the walk stops when the index reaches this */
    int32_t mode_index;           /* set to -1 when the mask is stored, then advanced */
    uint8_t block_after_index[4]; /* carried with the factory */
} KingdomsRendererFactory;

/* Still-image file, and the portable-network picture that adds two owned blocks. */
typedef struct KingdomsPictureFile {
    oa_ref32 calls;
    uint8_t block_before_text[4]; /* not written by the teardown */
    oa_ref32 text;                /* released by the teardown */
    int32_t cleared_after_text;   /* stored 0 by the teardown */
    int32_t cleared_tail;         /* stored 0 by the teardown */
} KingdomsPictureFile;

typedef struct KingdomsPngFile {
    KingdomsPictureFile file;
    oa_ref32 owned_first;  /* released by the teardown */
    oa_ref32 owned_second; /* released by the teardown */
} KingdomsPngFile;

/* Handlers whose allocation size is known. Each begins with the calls slot.
 * The bytes after it stay one block. */
typedef struct KingdomsTextHandler {
    oa_ref32 calls;
    uint8_t block_after_calls[OA_KINGDOMS_TEXT_HANDLER_BYTES - sizeof(oa_ref32)];
} KingdomsTextHandler;

typedef struct KingdomsFontHandler {
    oa_ref32 calls;
    uint8_t block_after_calls[OA_KINGDOMS_FONT_HANDLER_BYTES - sizeof(oa_ref32)];
} KingdomsFontHandler;

typedef struct KingdomsInputHandler {
    oa_ref32 calls;
    uint8_t block_after_calls[OA_KINGDOMS_INPUT_HANDLER_BYTES - sizeof(oa_ref32)];
} KingdomsInputHandler;

typedef struct KingdomsBrushHandler {
    oa_ref32 calls;
    uint8_t block_after_calls[OA_KINGDOMS_BRUSH_HANDLER_BYTES - sizeof(oa_ref32)];
} KingdomsBrushHandler;

typedef struct KingdomsCursorHandler {
    oa_ref32 calls;
    uint8_t block_after_calls[OA_KINGDOMS_CURSOR_HANDLER_BYTES - sizeof(oa_ref32)];
} KingdomsCursorHandler;

/* Interface object. The handlers are the objects above; a failed allocation
 * stores 0. */
typedef struct KingdomsUi {
    oa_ref32 calls;
    int32_t marker;                   /* stored as -1 */
    uint8_t block_before_handlers[4]; /* not written */
    oa_ref32 block;                   /* KingdomsUiBlock */
    oa_ref32 firesurf;                /* KingdomsFireSurface */
    oa_ref32 image_handler;           /* KingdomsImageHandler */
    oa_ref32 font_handler;            /* KingdomsFontHandler */
    oa_ref32 text_handler;            /* KingdomsTextHandler */
    oa_ref32 input_handler;           /* KingdomsInputHandler */
    oa_ref32 cursor_handler;          /* KingdomsCursorHandler */
    oa_ref32 sound_handler;           /* KingdomsSoundHandler */
    oa_ref32 brush_handler;           /* KingdomsBrushHandler */
    oa_ref32 graphics_handler;        /* KingdomsGraphicsHandler */
    oa_ref32 closing_object;          /* ? stored when the interface object is created */
} KingdomsUi;

#pragma pack(pop)

OA_ASSERT_SIZE(KingdomsWindow, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_OFFSET(KingdomsWindow, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsWindow, left, 0x4);
OA_ASSERT_OFFSET(KingdomsWindow, top, 0x8);
OA_ASSERT_OFFSET(KingdomsWindow, width, 0xc);
OA_ASSERT_OFFSET(KingdomsWindow, height, 0x10);
OA_ASSERT_OFFSET(KingdomsWindow, enabled, 0x14);
OA_ASSERT_OFFSET(KingdomsWindow, hittable, 0x15);
OA_ASSERT_OFFSET(KingdomsWindow, active, 0x16);
OA_ASSERT_OFFSET(KingdomsWindow, close, 0x17);
OA_ASSERT_OFFSET(KingdomsWindow, brush_id, 0x18);
OA_ASSERT_OFFSET(KingdomsWindow, cursor_id, 0x1c);
OA_ASSERT_OFFSET(KingdomsWindow, font_id, 0x20);
OA_ASSERT_OFFSET(KingdomsWindow, name, 0x24);
OA_ASSERT_OFFSET(KingdomsWindow, parent, 0x28);
OA_ASSERT_OFFSET(KingdomsWindow, children_vector, 0x2c);
OA_ASSERT_OFFSET(KingdomsWindow, block_after_children_vector, 0x2d);
OA_ASSERT_OFFSET(KingdomsWindow, children_begin, 0x30);
OA_ASSERT_OFFSET(KingdomsWindow, children_end, 0x34);
OA_ASSERT_OFFSET(KingdomsWindow, children_cap, 0x38);
OA_ASSERT_OFFSET(KingdomsWindow, state_index, 0x3c);
OA_ASSERT_OFFSET(KingdomsWindow, state_count, 0x40);
OA_ASSERT_OFFSET(KingdomsWindow, frame_vector, 0x44);
OA_ASSERT_OFFSET(KingdomsWindow, block_after_frame_vector, 0x45);
OA_ASSERT_OFFSET(KingdomsWindow, frame_begin, 0x48);
OA_ASSERT_OFFSET(KingdomsWindow, frame_end, 0x4c);
OA_ASSERT_OFFSET(KingdomsWindow, frame_cap, 0x50);
OA_ASSERT_OFFSET(KingdomsWindow, text_vector, 0x54);
OA_ASSERT_OFFSET(KingdomsWindow, block_after_text_vector, 0x55);
OA_ASSERT_OFFSET(KingdomsWindow, text_begin, 0x58);
OA_ASSERT_OFFSET(KingdomsWindow, text_end, 0x5c);
OA_ASSERT_OFFSET(KingdomsWindow, text_cap, 0x60);
OA_ASSERT_OFFSET(KingdomsWindow, sound_vector, 0x64);
OA_ASSERT_OFFSET(KingdomsWindow, block_after_sound_vector, 0x65);
OA_ASSERT_OFFSET(KingdomsWindow, sound_begin, 0x68);
OA_ASSERT_OFFSET(KingdomsWindow, sound_end, 0x6c);
OA_ASSERT_OFFSET(KingdomsWindow, sound_cap, 0x70);
OA_ASSERT_OFFSET(KingdomsWindow, help_text, 0x74);
OA_ASSERT_OFFSET(KingdomsWindow, write_children, 0x78);

OA_ASSERT_SIZE(KingdomsDialog, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_SIZE(KingdomsPanel, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_SIZE(KingdomsGadget, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_SIZE(KingdomsButton, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_SIZE(KingdomsGroupBox, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_SIZE(KingdomsNoFocusButton, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_SIZE(KingdomsSButton, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_SIZE(KingdomsRadioButton, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_SIZE(KingdomsStatic, OA_KINGDOMS_WINDOW_BYTES);
OA_ASSERT_OFFSET(KingdomsDialog, left, 0x4);
OA_ASSERT_OFFSET(KingdomsButton, write_children, 0x78);

OA_ASSERT_SIZE(KingdomsCheckBox, OA_KINGDOMS_CHECK_BOX_BYTES);
OA_ASSERT_OFFSET(KingdomsCheckBox, window, 0x0);
OA_ASSERT_OFFSET(KingdomsCheckBox, window.enabled, 0x14);
OA_ASSERT_OFFSET(KingdomsCheckBox, caption_inset, 0x79);

OA_ASSERT_SIZE(KingdomsDockBar, OA_KINGDOMS_DOCK_BAR_BYTES);
OA_ASSERT_OFFSET(KingdomsDockBar, window, 0x0);
OA_ASSERT_OFFSET(KingdomsDockBar, spare_lead, 0x79);
OA_ASSERT_OFFSET(KingdomsDockBar, place_sent, 0x7d);
OA_ASSERT_OFFSET(KingdomsDockBar, place_stored, 0x81);
OA_ASSERT_OFFSET(KingdomsDockBar, draw_frame, 0x85);
OA_ASSERT_OFFSET(KingdomsDockBar, rect_left, 0x86);
OA_ASSERT_OFFSET(KingdomsDockBar, rect_top, 0x8a);
OA_ASSERT_OFFSET(KingdomsDockBar, rect_width, 0x8e);
OA_ASSERT_OFFSET(KingdomsDockBar, rect_height, 0x92);
OA_ASSERT_OFFSET(KingdomsDockBar, spare_first, 0x96);
OA_ASSERT_OFFSET(KingdomsDockBar, spare_second, 0x9a);
OA_ASSERT_OFFSET(KingdomsDockBar, spare_third, 0x9e);
OA_ASSERT_OFFSET(KingdomsDockBar, spare_fourth, 0xa2);
OA_ASSERT_OFFSET(KingdomsDockBar, point_x, 0xa6);
OA_ASSERT_OFFSET(KingdomsDockBar, point_y, 0xaa);
OA_ASSERT_OFFSET(KingdomsDockBar, child_gap, 0xae);

OA_ASSERT_SIZE(KingdomsEditBox, OA_KINGDOMS_EDIT_BOX_BYTES);
OA_ASSERT_OFFSET(KingdomsEditBox, window, 0x0);
OA_ASSERT_OFFSET(KingdomsEditBox, text, 0x79);
OA_ASSERT_OFFSET(KingdomsEditBox, limit_index, 0x7d);
OA_ASSERT_OFFSET(KingdomsEditBox, moving_index, 0x81);
OA_ASSERT_OFFSET(KingdomsEditBox, pixel_measure, 0x85);
OA_ASSERT_OFFSET(KingdomsEditBox, inset, 0x89);

OA_ASSERT_SIZE(KingdomsGridBox, OA_KINGDOMS_GRID_BOX_BYTES);
OA_ASSERT_OFFSET(KingdomsGridBox, window, 0x0);
OA_ASSERT_OFFSET(KingdomsGridBox, cell_width, 0x79);
OA_ASSERT_OFFSET(KingdomsGridBox, cell_height, 0x7d);
OA_ASSERT_OFFSET(KingdomsGridBox, cells_vector, 0x81);
OA_ASSERT_OFFSET(KingdomsGridBox, block_after_cells_vector, 0x82);
OA_ASSERT_OFFSET(KingdomsGridBox, cells_begin, 0x85);
OA_ASSERT_OFFSET(KingdomsGridBox, cells_end, 0x89);
OA_ASSERT_OFFSET(KingdomsGridBox, cells_cap, 0x8d);
OA_ASSERT_OFFSET(KingdomsGridBox, row_count, 0x91);
OA_ASSERT_OFFSET(KingdomsGridBox, column_count, 0x95);
OA_ASSERT_OFFSET(KingdomsGridBox, cell_spare, 0x99);
OA_ASSERT_OFFSET(KingdomsGridBox, frame, 0x9d);
OA_ASSERT_OFFSET(KingdomsGridBox, sound_first, 0xa1);
OA_ASSERT_OFFSET(KingdomsGridBox, sound_second, 0xa5);
OA_ASSERT_OFFSET(KingdomsGridBox, sound_third, 0xa9);

OA_ASSERT_SIZE(KingdomsIWindow, OA_KINGDOMS_IWINDOW_BYTES);
OA_ASSERT_OFFSET(KingdomsIWindow, window, 0x0);
OA_ASSERT_OFFSET(KingdomsIWindow, stored, 0x79);
OA_ASSERT_OFFSET(KingdomsIWindow, filled, 0x99);
OA_ASSERT_SIZE(KingdomsIWnd, OA_KINGDOMS_IWND_BYTES);
OA_ASSERT_OFFSET(KingdomsIWnd, window, 0x0);
OA_ASSERT_OFFSET(KingdomsIWnd, window.window.left, 0x4);
OA_ASSERT_OFFSET(KingdomsIWnd, dragging, 0x9a);
OA_ASSERT_OFFSET(KingdomsIWnd, anchor_x, 0x9b);
OA_ASSERT_OFFSET(KingdomsIWnd, anchor_y, 0x9f);

OA_ASSERT_SIZE(KingdomsSlider, OA_KINGDOMS_SLIDER_BYTES);
OA_ASSERT_OFFSET(KingdomsSlider, window, 0x0);
OA_ASSERT_OFFSET(KingdomsSlider, maximum, 0x79);
OA_ASSERT_OFFSET(KingdomsSlider, value, 0x7d);
OA_ASSERT_OFFSET(KingdomsSlider, step, 0x81);
OA_ASSERT_OFFSET(KingdomsSlider, track_start, 0x85);
OA_ASSERT_OFFSET(KingdomsSlider, track_end, 0x89);
OA_ASSERT_OFFSET(KingdomsSlider, repeat_count, 0x8d);
OA_ASSERT_OFFSET(KingdomsSlider, repeat_delay, 0x91);
OA_ASSERT_SIZE(KingdomsListBox, OA_KINGDOMS_LIST_BOX_BYTES);
OA_ASSERT_OFFSET(KingdomsListBox, window, 0x0);
OA_ASSERT_OFFSET(KingdomsListBox, item_limit, 0x79);
OA_ASSERT_OFFSET(KingdomsListBox, item_count, 0x7d);
OA_ASSERT_OFFSET(KingdomsListBox, first_visible, 0x81);
OA_ASSERT_OFFSET(KingdomsListBox, selection, 0x85);
OA_ASSERT_OFFSET(KingdomsListBox, last_visible, 0x89);
OA_ASSERT_OFFSET(KingdomsListBox, selected_brush, 0x8d);
OA_ASSERT_OFFSET(KingdomsListBox, row_brush, 0x91);
OA_ASSERT_OFFSET(KingdomsListBox, rows_at_bottom, 0x95);
OA_ASSERT_OFFSET(KingdomsListBox, hide_selection, 0x96);
OA_ASSERT_OFFSET(KingdomsListBox, hide_slider_only, 0x97);
OA_ASSERT_SIZE(KingdomsProgress, OA_KINGDOMS_PROGRESS_BYTES);
OA_ASSERT_OFFSET(KingdomsProgress, window, 0x0);
OA_ASSERT_OFFSET(KingdomsProgress, value, 0x79);
OA_ASSERT_OFFSET(KingdomsProgress, block_after_value, 0x7d);
OA_ASSERT_OFFSET(KingdomsProgress, range, 0x81);
OA_ASSERT_OFFSET(KingdomsProgress, reverse, 0x85);
OA_ASSERT_SIZE(KingdomsStageButton, OA_KINGDOMS_STAGE_BUTTON_BYTES);
OA_ASSERT_OFFSET(KingdomsStageButton, window, 0x0);
OA_ASSERT_OFFSET(KingdomsStageButton, latched_state, 0x79);
OA_ASSERT_OFFSET(KingdomsStageButton, latched_text, 0x7d);

OA_ASSERT_SIZE(KingdomsPageControl, OA_KINGDOMS_PAGE_CONTROL_BYTES);
OA_ASSERT_OFFSET(KingdomsPageControl, window, 0x0);
OA_ASSERT_OFFSET(KingdomsPageControl, current_page, 0x79);
OA_ASSERT_OFFSET(KingdomsPageControl, pages_vector, 0x7d);
OA_ASSERT_OFFSET(KingdomsPageControl, block_after_pages_vector, 0x7e);
OA_ASSERT_OFFSET(KingdomsPageControl, pages_begin, 0x81);
OA_ASSERT_OFFSET(KingdomsPageControl, pages_end, 0x85);
OA_ASSERT_OFFSET(KingdomsPageControl, pages_cap, 0x89);

OA_ASSERT_SIZE(KingdomsStringObject, OA_KINGDOMS_STRING_OBJECT_BYTES);
OA_ASSERT_OFFSET(KingdomsStringObject, lead, 0x0);
OA_ASSERT_OFFSET(KingdomsStringObject, block_after_lead, 0x1);
OA_ASSERT_OFFSET(KingdomsStringObject, characters, 0x4);
OA_ASSERT_OFFSET(KingdomsStringObject, length, 0x8);
OA_ASSERT_OFFSET(KingdomsStringObject, capacity, 0xc);

OA_ASSERT_SIZE(KingdomsSingleEdit, OA_KINGDOMS_SINGLE_EDIT_BYTES);
OA_ASSERT_OFFSET(KingdomsSingleEdit, window, 0x0);
OA_ASSERT_OFFSET(KingdomsSingleEdit, text, 0x79);
OA_ASSERT_OFFSET(KingdomsSingleEdit, text.lead, 0x79);
OA_ASSERT_OFFSET(KingdomsSingleEdit, text.block_after_lead, 0x7a);
OA_ASSERT_OFFSET(KingdomsSingleEdit, text.characters, 0x7d);
OA_ASSERT_OFFSET(KingdomsSingleEdit, text.length, 0x81);
OA_ASSERT_OFFSET(KingdomsSingleEdit, text.capacity, 0x85);
OA_ASSERT_OFFSET(KingdomsSingleEdit, text_length, 0x89);
OA_ASSERT_OFFSET(KingdomsSingleEdit, selection_start, 0x8d);
OA_ASSERT_OFFSET(KingdomsSingleEdit, selection_end, 0x91);
OA_ASSERT_OFFSET(KingdomsSingleEdit, caret, 0x95);
OA_ASSERT_OFFSET(KingdomsSingleEdit, colour, 0x99);
OA_ASSERT_OFFSET(KingdomsSingleEdit, text_size, 0x9d);
OA_ASSERT_OFFSET(KingdomsSingleEdit, colour_tail, 0xa1);
OA_ASSERT_OFFSET(KingdomsSingleEdit, selection_height, 0xa5);
OA_ASSERT_OFFSET(KingdomsSingleEdit, repeat_counter, 0xa9);
OA_ASSERT_OFFSET(KingdomsSingleEdit, inset, 0xad);
OA_ASSERT_OFFSET(KingdomsSingleEdit, length_limit, 0xb1);
OA_ASSERT_OFFSET(KingdomsSingleEdit, repeat_period, 0xb5);
OA_ASSERT_OFFSET(KingdomsSingleEdit, repeat_gated, 0xb9);
OA_ASSERT_OFFSET(KingdomsSingleEdit, repeat_on, 0xba);
OA_ASSERT_OFFSET(KingdomsSingleEdit, focus_frame, 0xbb);
OA_ASSERT_OFFSET(KingdomsSingleEdit, notifies_typing, 0xbc);
OA_ASSERT_OFFSET(KingdomsSingleEdit, scrolls, 0xbd);
OA_ASSERT_OFFSET(KingdomsSingleEdit, visible_start, 0xbe);
OA_ASSERT_OFFSET(KingdomsSingleEdit, visible_end, 0xc2);

OA_ASSERT_SIZE(KingdomsUiBlock, OA_KINGDOMS_UI_BLOCK_BYTES);
OA_ASSERT_OFFSET(KingdomsUiBlock, leading, 0x0);
OA_ASSERT_OFFSET(KingdomsUiBlock, mark, 0x1c);
OA_ASSERT_OFFSET(KingdomsUiBlock, block_after_mark, 0x1d);
OA_ASSERT_OFFSET(KingdomsUiBlock, begin, 0x20);
OA_ASSERT_OFFSET(KingdomsUiBlock, end, 0x24);
OA_ASSERT_OFFSET(KingdomsUiBlock, cap, 0x28);
OA_ASSERT_OFFSET(KingdomsUiBlock, closing_value, 0x2c);

OA_ASSERT_SIZE(KingdomsGraphicsHandler, OA_KINGDOMS_GRAPHICS_HANDLER_BYTES);
OA_ASSERT_OFFSET(KingdomsGraphicsHandler, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsGraphicsHandler, open_flag, 0x4);
OA_ASSERT_OFFSET(KingdomsGraphicsHandler, spare, 0x5);

OA_ASSERT_SIZE(KingdomsFireNode, OA_KINGDOMS_FIRE_NODE_BYTES);
OA_ASSERT_OFFSET(KingdomsFireNode, mark, 0x0);
OA_ASSERT_OFFSET(KingdomsFireNode, block_after_mark, 0x1);
OA_ASSERT_OFFSET(KingdomsFireNode, list, 0x4);
OA_ASSERT_OFFSET(KingdomsFireNode, list_count, 0x8);
OA_ASSERT_OFFSET(KingdomsFireNode, cleared_first, 0xc);
OA_ASSERT_OFFSET(KingdomsFireNode, cleared_second, 0x10);
OA_ASSERT_OFFSET(KingdomsFireNode, cleared_third, 0x14);
OA_ASSERT_OFFSET(KingdomsFireNode, cleared_fourth, 0x18);
OA_ASSERT_SIZE(KingdomsFireTail, 4);
OA_ASSERT_OFFSET(KingdomsFireTail, tag, 0x0);
OA_ASSERT_OFFSET(KingdomsFireTail, rest, 0x1);

OA_ASSERT_SIZE(KingdomsFireSurface, OA_KINGDOMS_FIRE_SURFACE_BYTES);
OA_ASSERT_OFFSET(KingdomsFireSurface, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsFireSurface, nodes, 0x4);
OA_ASSERT_OFFSET(KingdomsFireSurface, tails, 0x1dc04);
OA_ASSERT_OFFSET(KingdomsFireSurface, stored_limit, 0x1e004);
OA_ASSERT_OFFSET(KingdomsFireSurface, spare_after_limit, 0x1e008);
OA_ASSERT_OFFSET(KingdomsFireSurface, tail, 0x1e00c);

OA_ASSERT_SIZE(KingdomsImageSlot, OA_KINGDOMS_IMAGE_SLOT_BYTES);
OA_ASSERT_OFFSET(KingdomsImageSlot, mark, 0x0);
OA_ASSERT_OFFSET(KingdomsImageSlot, block_before_name, 0x1);
OA_ASSERT_OFFSET(KingdomsImageSlot, name, 0x100);
OA_ASSERT_OFFSET(KingdomsImageSlot, name_tag, 0x104);
OA_ASSERT_OFFSET(KingdomsImageSlot, cleared_after_name, 0x108);
OA_ASSERT_OFFSET(KingdomsImageSlot, kind_code, 0x10c);
OA_ASSERT_OFFSET(KingdomsImageSlot, second_tag, 0x110);
OA_ASSERT_OFFSET(KingdomsImageSlot, tail, 0x114);

OA_ASSERT_SIZE(KingdomsImageHandler, OA_KINGDOMS_IMAGE_HANDLER_BYTES);
OA_ASSERT_OFFSET(KingdomsImageHandler, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsImageHandler, prefix, 0x4);
OA_ASSERT_OFFSET(KingdomsImageHandler, slots, 0x8);
OA_ASSERT_OFFSET(KingdomsImageHandler, tail, 0x46008);

OA_ASSERT_SIZE(KingdomsGafFile, OA_KINGDOMS_GAF_FILE_BYTES);
OA_ASSERT_OFFSET(KingdomsGafFile, name, 0x0);
OA_ASSERT_OFFSET(KingdomsGafFile, parsed, 0x4);
OA_ASSERT_OFFSET(KingdomsGafFile, sequence, 0x8);
OA_ASSERT_OFFSET(KingdomsGafFile, frame, 0xc);
OA_ASSERT_OFFSET(KingdomsGafFile, layer_index, 0x10);
OA_ASSERT_OFFSET(KingdomsGafFile, palette, 0x14);
OA_ASSERT_SIZE(KingdomsGafPalette, OA_KINGDOMS_GAF_PALETTE_BYTES);
OA_ASSERT_OFFSET(KingdomsGafPalette, bytes, 0x0);

OA_ASSERT_SIZE(KingdomsGafImage, OA_KINGDOMS_GAF_IMAGE_BYTES);
OA_ASSERT_OFFSET(KingdomsGafImage, block_before_count, 0x0);
OA_ASSERT_OFFSET(KingdomsGafImage, sequence_count, 0x4);
OA_ASSERT_OFFSET(KingdomsGafImage, cleared_short, 0x6);
OA_ASSERT_OFFSET(KingdomsGafImage, cleared_dword, 0x8);
OA_ASSERT_OFFSET(KingdomsGafImage, sequences, 0xc);

OA_ASSERT_SIZE(KingdomsGafFrameEntry, OA_KINGDOMS_GAF_FRAME_ENTRY_BYTES);
OA_ASSERT_OFFSET(KingdomsGafFrameEntry, frame, 0x0);
OA_ASSERT_OFFSET(KingdomsGafFrameEntry, rest, 0x4);
OA_ASSERT_SIZE(KingdomsGafSequence, OA_KINGDOMS_GAF_SEQUENCE_BYTES);
OA_ASSERT_OFFSET(KingdomsGafSequence, frame_count, 0x0);
OA_ASSERT_OFFSET(KingdomsGafSequence, block_before_frames, 0x2);
OA_ASSERT_OFFSET(KingdomsGafSequence, frame_entry, 0x28);

OA_ASSERT_SIZE(KingdomsGafFrame, OA_KINGDOMS_GAF_FRAME_BYTES);
OA_ASSERT_OFFSET(KingdomsGafFrame, block_before_word, 0x0);
OA_ASSERT_OFFSET(KingdomsGafFrame, shared_word, 0x6);
OA_ASSERT_OFFSET(KingdomsGafFrame, block_before_count, 0x8);
OA_ASSERT_OFFSET(KingdomsGafFrame, layer_count, 0xa);
OA_ASSERT_OFFSET(KingdomsGafFrame, block_before_layers, 0xb);
OA_ASSERT_OFFSET(KingdomsGafFrame, layers, 0x10);

OA_ASSERT_SIZE(KingdomsGafLayer, OA_KINGDOMS_GAF_LAYER_BYTES);
OA_ASSERT_OFFSET(KingdomsGafLayer, block_before_word, 0x0);
OA_ASSERT_OFFSET(KingdomsGafLayer, shared_word, 0x6);

OA_ASSERT_SIZE(KingdomsHapiNode, OA_KINGDOMS_HAPI_NODE_BYTES);
OA_ASSERT_OFFSET(KingdomsHapiNode, head, 0x0);
OA_ASSERT_OFFSET(KingdomsHapiNode, owned, 0x4);
OA_ASSERT_OFFSET(KingdomsHapiNode, release_owned, 0x8);
OA_ASSERT_OFFSET(KingdomsHapiNode, marker, 0x9);
OA_ASSERT_SIZE(KingdomsHapiGroup, 12);
OA_ASSERT_OFFSET(KingdomsHapiGroup, byte_string, 0x0);
OA_ASSERT_OFFSET(KingdomsHapiGroup, gaf, 0x4);
OA_ASSERT_OFFSET(KingdomsHapiGroup, spare, 0x8);

OA_ASSERT_SIZE(KingdomsHapiSurface, OA_KINGDOMS_HAPI_SURFACE_BYTES);
OA_ASSERT_OFFSET(KingdomsHapiSurface, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsHapiSurface, gaf_file, 0x4);
OA_ASSERT_OFFSET(KingdomsHapiSurface, nodes, 0x1c);
OA_ASSERT_OFFSET(KingdomsHapiSurface, groups, 0x1a1c);
OA_ASSERT_OFFSET(KingdomsHapiSurface, closing_value, 0x1a4c);

OA_ASSERT_SIZE(KingdomsSoundChannel, 12);
OA_ASSERT_OFFSET(KingdomsSoundChannel, name, 0x0);
OA_ASSERT_OFFSET(KingdomsSoundChannel, use_count, 0x4);
OA_ASSERT_OFFSET(KingdomsSoundChannel, loaded, 0x8);
OA_ASSERT_SIZE(KingdomsSoundHandler, OA_KINGDOMS_SOUND_HANDLER_BYTES);
OA_ASSERT_OFFSET(KingdomsSoundHandler, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsSoundHandler, prefix, 0x4);
OA_ASSERT_OFFSET(KingdomsSoundHandler, channels, 0x8);
OA_ASSERT_OFFSET(KingdomsSoundHandler, loader, 0x608);

OA_ASSERT_SIZE(KingdomsMoviePlayer, OA_KINGDOMS_MOVIE_PLAYER_BYTES);
OA_ASSERT_OFFSET(KingdomsMoviePlayer, bink, 0x0);
OA_ASSERT_OFFSET(KingdomsMoviePlayer, pixels, 0x4);
OA_ASSERT_OFFSET(KingdomsMoviePlayer, surface, 0x8);
OA_ASSERT_OFFSET(KingdomsMoviePlayer, locked, 0xc);
OA_ASSERT_OFFSET(KingdomsMoviePlayer, lock_arg, 0x10);
OA_ASSERT_OFFSET(KingdomsMoviePlayer, spare, 0x14);
OA_ASSERT_OFFSET(KingdomsMoviePlayer, result, 0x18);

OA_ASSERT_SIZE(KingdomsDrawHolder, OA_KINGDOMS_DRAW_HOLDER_BYTES);
OA_ASSERT_OFFSET(KingdomsDrawHolder, flag, 0x0);
OA_ASSERT_OFFSET(KingdomsDrawHolder, use_count, 0x4);
OA_ASSERT_OFFSET(KingdomsDrawHolder, backend, 0x8);

OA_ASSERT_SIZE(KingdomsDrawPrefix, OA_KINGDOMS_DRAW_PREFIX_BYTES);
OA_ASSERT_OFFSET(KingdomsDrawPrefix, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsDrawPrefix, block_before_marks, 0x4);
OA_ASSERT_OFFSET(KingdomsDrawPrefix, argument_byte, 0x1c);
OA_ASSERT_OFFSET(KingdomsDrawPrefix, block_between_marks, 0x1d);
OA_ASSERT_OFFSET(KingdomsDrawPrefix, draw_mark, 0x1f);
OA_ASSERT_OFFSET(KingdomsDrawPrefix, stored_words, 0x20);

OA_ASSERT_SIZE(KingdomsSoftwareBackend, OA_KINGDOMS_SOFTWARE_BACKEND_BYTES);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, draw, 0x0);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, draw.draw_mark, 0x1f);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, draw.stored_words, 0x20);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, block_after_words, 0x3c);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, blend_enabled, 0x124);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, weighted_blend, 0x128);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, key_enabled, 0x12c);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, index_key, 0x12d);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, sample_key, 0x12e);
OA_ASSERT_OFFSET(KingdomsSoftwareBackend, block_after_sample_key, 0x130);
OA_ASSERT_SIZE(KingdomsSoftwareMmxBackend, OA_KINGDOMS_SOFTWARE_BACKEND_BYTES);
OA_ASSERT_OFFSET(KingdomsSoftwareMmxBackend, draw.argument_byte, 0x1c);

OA_ASSERT_SIZE(KingdomsCardBackend, OA_KINGDOMS_CARD_BACKEND_BYTES);
OA_ASSERT_OFFSET(KingdomsCardBackend, draw, 0x0);
OA_ASSERT_OFFSET(KingdomsCardBackend, draw.calls, 0x0);
OA_ASSERT_OFFSET(KingdomsCardBackend, block_after_words, 0x3c);
OA_ASSERT_SIZE(KingdomsFullScreenBackend, OA_KINGDOMS_FULL_SCREEN_BACKEND_BYTES);
OA_ASSERT_OFFSET(KingdomsFullScreenBackend, draw, 0x0);
OA_ASSERT_OFFSET(KingdomsFullScreenBackend, draw.stored_words, 0x20);
OA_ASSERT_OFFSET(KingdomsFullScreenBackend, block_after_words, 0x3c);

OA_ASSERT_SIZE(KingdomsRendererFactory, OA_KINGDOMS_FACTORY_BYTES);
OA_ASSERT_OFFSET(KingdomsRendererFactory, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsRendererFactory, mask, 0x4);
OA_ASSERT_OFFSET(KingdomsRendererFactory, mode_types, 0x8);
OA_ASSERT_OFFSET(KingdomsRendererFactory, mode_names, 0xc);
OA_ASSERT_OFFSET(KingdomsRendererFactory, mode_texts, 0x10);
OA_ASSERT_OFFSET(KingdomsRendererFactory, mode_flags, 0x14);
OA_ASSERT_OFFSET(KingdomsRendererFactory, mode_limit, 0x18);
OA_ASSERT_OFFSET(KingdomsRendererFactory, mode_index, 0x1c);
OA_ASSERT_OFFSET(KingdomsRendererFactory, block_after_index, 0x20);

OA_ASSERT_SIZE(KingdomsPictureFile, OA_KINGDOMS_PICTURE_FILE_BYTES);
OA_ASSERT_OFFSET(KingdomsPictureFile, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsPictureFile, block_before_text, 0x4);
OA_ASSERT_OFFSET(KingdomsPictureFile, text, 0x8);
OA_ASSERT_OFFSET(KingdomsPictureFile, cleared_after_text, 0xc);
OA_ASSERT_OFFSET(KingdomsPictureFile, cleared_tail, 0x10);
OA_ASSERT_SIZE(KingdomsPngFile, OA_KINGDOMS_PNG_FILE_BYTES);
OA_ASSERT_OFFSET(KingdomsPngFile, file, 0x0);
OA_ASSERT_OFFSET(KingdomsPngFile, owned_first, 0x14);
OA_ASSERT_OFFSET(KingdomsPngFile, owned_second, 0x18);

OA_ASSERT_SIZE(KingdomsTextHandler, OA_KINGDOMS_TEXT_HANDLER_BYTES);
OA_ASSERT_OFFSET(KingdomsTextHandler, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsTextHandler, block_after_calls, 0x4);
OA_ASSERT_SIZE(KingdomsFontHandler, OA_KINGDOMS_FONT_HANDLER_BYTES);
OA_ASSERT_OFFSET(KingdomsFontHandler, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsFontHandler, block_after_calls, 0x4);
OA_ASSERT_SIZE(KingdomsInputHandler, OA_KINGDOMS_INPUT_HANDLER_BYTES);
OA_ASSERT_OFFSET(KingdomsInputHandler, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsInputHandler, block_after_calls, 0x4);
OA_ASSERT_SIZE(KingdomsBrushHandler, OA_KINGDOMS_BRUSH_HANDLER_BYTES);
OA_ASSERT_OFFSET(KingdomsBrushHandler, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsBrushHandler, block_after_calls, 0x4);
OA_ASSERT_SIZE(KingdomsCursorHandler, OA_KINGDOMS_CURSOR_HANDLER_BYTES);
OA_ASSERT_OFFSET(KingdomsCursorHandler, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsCursorHandler, block_after_calls, 0x4);

OA_ASSERT_SIZE(KingdomsUi, OA_KINGDOMS_UI_BYTES);
OA_ASSERT_OFFSET(KingdomsUi, calls, 0x0);
OA_ASSERT_OFFSET(KingdomsUi, marker, 0x4);
OA_ASSERT_OFFSET(KingdomsUi, block_before_handlers, 0x8);
OA_ASSERT_OFFSET(KingdomsUi, block, 0xc);
OA_ASSERT_OFFSET(KingdomsUi, firesurf, 0x10);
OA_ASSERT_OFFSET(KingdomsUi, image_handler, 0x14);
OA_ASSERT_OFFSET(KingdomsUi, font_handler, 0x18);
OA_ASSERT_OFFSET(KingdomsUi, text_handler, 0x1c);
OA_ASSERT_OFFSET(KingdomsUi, input_handler, 0x20);
OA_ASSERT_OFFSET(KingdomsUi, cursor_handler, 0x24);
OA_ASSERT_OFFSET(KingdomsUi, sound_handler, 0x28);
OA_ASSERT_OFFSET(KingdomsUi, brush_handler, 0x2c);
OA_ASSERT_OFFSET(KingdomsUi, graphics_handler, 0x30);
OA_ASSERT_OFFSET(KingdomsUi, closing_object, 0x34);

OA_KINGDOMS_END

#endif
