// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#ifndef OA_KINGDOMS_CORE_COMBAT_MODEL_H
#define OA_KINGDOMS_CORE_COMBAT_MODEL_H

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/point.h"

#ifdef __cplusplus
namespace oa::kingdoms {
#endif

#pragma pack(push, 1)

/* A loaded 3DO object. Links refer to nodes. X and Z are in the loaded orientation. */
typedef struct KingdomsModelNode {
    int32_t version_signature;
    int32_t vertex_count;
    int32_t face_count;
    int32_t selection_face; /* -1 for none */
    KingdomsPoint offset;   /* from the parent */
    oa_ref32 name;
    oa_ref32 secondary_string; /* optional, NUL terminated */
    oa_ref32 vertices;         /* KingdomsPoint array */
    oa_ref32 faces;            /* KingdomsModelFace array */
    oa_ref32 sibling;
    oa_ref32 child;
} KingdomsModelNode;

OA_ASSERT_SIZE(KingdomsModelNode, 0x34);
OA_ASSERT_OFFSET(KingdomsModelNode, version_signature, 0x0);
OA_ASSERT_OFFSET(KingdomsModelNode, vertex_count, 0x4);
OA_ASSERT_OFFSET(KingdomsModelNode, face_count, 0x8);
OA_ASSERT_OFFSET(KingdomsModelNode, selection_face, 0xc);
OA_ASSERT_OFFSET(KingdomsModelNode, offset, 0x10);
OA_ASSERT_OFFSET(KingdomsModelNode, name, 0x1c);
OA_ASSERT_OFFSET(KingdomsModelNode, secondary_string, 0x20);
OA_ASSERT_OFFSET(KingdomsModelNode, vertices, 0x24);
OA_ASSERT_OFFSET(KingdomsModelNode, faces, 0x28);
OA_ASSERT_OFFSET(KingdomsModelNode, sibling, 0x2c);
OA_ASSERT_OFFSET(KingdomsModelNode, child, 0x30);

/* A name becomes a picture for a single frame. Both trailing words stay with the face. */
typedef struct KingdomsModelTextureSource {
    oa_ref32 name_or_picture;
    int32_t word_after_texture_name;
    int32_t word_before_flags;
} KingdomsModelTextureSource;

OA_ASSERT_SIZE(KingdomsModelTextureSource, 0xc);
OA_ASSERT_OFFSET(KingdomsModelTextureSource, name_or_picture, 0x0);
OA_ASSERT_OFFSET(KingdomsModelTextureSource, word_after_texture_name, 0x4);
OA_ASSERT_OFFSET(KingdomsModelTextureSource, word_before_flags, 0x8);

/* An animated texture uses this same storage for the running sequence. */
typedef union KingdomsModelTexture {
    KingdomsModelTextureSource source;
    KingdomsFeatureCursor animation;
} KingdomsModelTexture;

OA_ASSERT_SIZE(KingdomsModelTexture, 0xc);
OA_ASSERT_OFFSET(KingdomsModelTexture, source, 0x0);
OA_ASSERT_OFFSET(KingdomsModelTexture, animation, 0x0);

/* One face. Sorting moves the whole record, including the texture storage. */
typedef struct KingdomsModelFace {
    int32_t colour_index;
    int32_t index_count;
    oa_ref32 corner_words;   /* optional, one 32-bit word per index */
    oa_ref32 vertex_indices; /* unsigned 16-bit indices */
    KingdomsModelTexture texture;
    uint32_t flags; /* solid colour, animated texture and player colour */
} KingdomsModelFace;

OA_ASSERT_SIZE(KingdomsModelFace, 0x20);
OA_ASSERT_OFFSET(KingdomsModelFace, colour_index, 0x0);
OA_ASSERT_OFFSET(KingdomsModelFace, index_count, 0x4);
OA_ASSERT_OFFSET(KingdomsModelFace, corner_words, 0x8);
OA_ASSERT_OFFSET(KingdomsModelFace, vertex_indices, 0xc);
OA_ASSERT_OFFSET(KingdomsModelFace, texture, 0x10);
OA_ASSERT_OFFSET(KingdomsModelFace, flags, 0x1c);

/* One live piece. Its three links refer to live pieces, independent of script order. */
typedef struct KingdomsModelPiece {
    oa_ref32 model;       /* KingdomsModelNode */
    KingdomsPoint offset; /* script displacement added to the node offset */
    int16_t pitch;
    int16_t heading;
    int16_t bank;
    uint8_t block_after_bank[2]; /* cleared on creation, copied with the piece */
    KingdomsPoint centre;        /* transformed origin, or the centre of a detached piece */
    oa_ref32 vertices;           /* private array of transformed KingdomsPoint values */
    uint16_t transform_stamp;    /* zero requests a fresh transform */
    uint16_t flags;              /* visibility, caching, shading and shadow */
    oa_ref32 sibling;
    oa_ref32 child;
    oa_ref32 parent;
} KingdomsModelPiece;

OA_ASSERT_SIZE(KingdomsModelPiece, 0x38);
OA_ASSERT_OFFSET(KingdomsModelPiece, model, 0x0);
OA_ASSERT_OFFSET(KingdomsModelPiece, offset, 0x4);
OA_ASSERT_OFFSET(KingdomsModelPiece, pitch, 0x10);
OA_ASSERT_OFFSET(KingdomsModelPiece, heading, 0x12);
OA_ASSERT_OFFSET(KingdomsModelPiece, bank, 0x14);
OA_ASSERT_OFFSET(KingdomsModelPiece, block_after_bank, 0x16);
OA_ASSERT_OFFSET(KingdomsModelPiece, centre, 0x18);
OA_ASSERT_OFFSET(KingdomsModelPiece, vertices, 0x24);
OA_ASSERT_OFFSET(KingdomsModelPiece, transform_stamp, 0x28);
OA_ASSERT_OFFSET(KingdomsModelPiece, flags, 0x2a);
OA_ASSERT_OFFSET(KingdomsModelPiece, sibling, 0x2c);
OA_ASSERT_OFFSET(KingdomsModelPiece, child, 0x30);
OA_ASSERT_OFFSET(KingdomsModelPiece, parent, 0x34);

/* A cached picture and its texture. The body layers keep their projected bounds here. */
typedef struct KingdomsModelLayer {
    int32_t width;
    int32_t height;
    oa_ref32 picture;
    int32_t picture_width;
    int32_t picture_height;
    int32_t refresh_countdown;
    uint8_t detail_divisor;
    uint8_t silhouette;
    uint8_t block_after_silhouette[2]; /* cleared with the cache */
    oa_ref32 resource;                 /* device surface */
    int32_t texture_width;
    int32_t texture_height;
    int32_t uploaded_width;
    int32_t uploaded_height;
    oa_ref32 pixels;
    oa_ref32 uploaded_pixels;
    uint8_t block_after_uploaded_pixels[4]; /* cleared with the cache */
    oa_ref32 uploaded_palette;
    int32_t water_tint;
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} KingdomsModelLayer;

OA_ASSERT_SIZE(KingdomsModelLayer, 0x54);
OA_ASSERT_OFFSET(KingdomsModelLayer, width, 0x0);
OA_ASSERT_OFFSET(KingdomsModelLayer, height, 0x4);
OA_ASSERT_OFFSET(KingdomsModelLayer, picture, 0x8);
OA_ASSERT_OFFSET(KingdomsModelLayer, picture_width, 0xc);
OA_ASSERT_OFFSET(KingdomsModelLayer, picture_height, 0x10);
OA_ASSERT_OFFSET(KingdomsModelLayer, refresh_countdown, 0x14);
OA_ASSERT_OFFSET(KingdomsModelLayer, detail_divisor, 0x18);
OA_ASSERT_OFFSET(KingdomsModelLayer, silhouette, 0x19);
OA_ASSERT_OFFSET(KingdomsModelLayer, block_after_silhouette, 0x1a);
OA_ASSERT_OFFSET(KingdomsModelLayer, resource, 0x1c);
OA_ASSERT_OFFSET(KingdomsModelLayer, texture_width, 0x20);
OA_ASSERT_OFFSET(KingdomsModelLayer, texture_height, 0x24);
OA_ASSERT_OFFSET(KingdomsModelLayer, uploaded_width, 0x28);
OA_ASSERT_OFFSET(KingdomsModelLayer, uploaded_height, 0x2c);
OA_ASSERT_OFFSET(KingdomsModelLayer, pixels, 0x30);
OA_ASSERT_OFFSET(KingdomsModelLayer, uploaded_pixels, 0x34);
OA_ASSERT_OFFSET(KingdomsModelLayer, block_after_uploaded_pixels, 0x38);
OA_ASSERT_OFFSET(KingdomsModelLayer, uploaded_palette, 0x3c);
OA_ASSERT_OFFSET(KingdomsModelLayer, water_tint, 0x40);
OA_ASSERT_OFFSET(KingdomsModelLayer, left, 0x44);
OA_ASSERT_OFFSET(KingdomsModelLayer, top, 0x48);
OA_ASSERT_OFFSET(KingdomsModelLayer, right, 0x4c);
OA_ASSERT_OFFSET(KingdomsModelLayer, bottom, 0x50);

/* The fixed header of a live model. Exactly piece_count KingdomsModelPiece records follow. */
typedef struct KingdomsModelObject {
    int32_t piece_count;
    uint32_t draw_count; /* cleared when the cached picture changes */
    uint32_t transform_dirty;
    oa_ref32 unit;
    uint8_t preview;
    uint8_t no_shadow;
    uint8_t use_opacity;
    uint8_t silhouette;
    uint8_t is_stone;
    uint8_t refresh_layers;
    uint8_t is_frozen;
    uint8_t block_after_is_frozen; /* cleared on creation */
    float opacity;
    oa_ref32 stone;
    oa_ref32 frozen;
    KingdomsModelLayer first_surface;  /* cached pieces */
    KingdomsModelLayer second_surface; /* uncached pieces */
    KingdomsModelLayer shadow;
    KingdomsModelLayer build_shimmer;
    oa_ref32 build_emitter;
    oa_ref32 wake_emitter;
    oa_ref32 smoke_emitter;
    oa_ref32 spray_emitter;
    oa_ref32 damage_flame_emitter;
    int32_t ring_radius;
    KingdomsFeatureCursor ring;
    KingdomsFeatureCursor foreground;
    KingdomsFeatureCursor background;
    KingdomsFeatureCursor alternate_shadow;
    oa_ref32 palette_slot; /* side palette tables */
    int16_t bank;
    int16_t heading;
    int16_t pitch;
    uint8_t block_after_pitch[2]; /* cleared on creation */
    oa_ref32 root_piece;          /* may be anywhere in the array */
} KingdomsModelObject;

OA_ASSERT_SIZE(KingdomsModelObject, 0x1cc);
OA_ASSERT_OFFSET(KingdomsModelObject, piece_count, 0x0);
OA_ASSERT_OFFSET(KingdomsModelObject, draw_count, 0x4);
OA_ASSERT_OFFSET(KingdomsModelObject, transform_dirty, 0x8);
OA_ASSERT_OFFSET(KingdomsModelObject, unit, 0xc);
OA_ASSERT_OFFSET(KingdomsModelObject, preview, 0x10);
OA_ASSERT_OFFSET(KingdomsModelObject, no_shadow, 0x11);
OA_ASSERT_OFFSET(KingdomsModelObject, use_opacity, 0x12);
OA_ASSERT_OFFSET(KingdomsModelObject, silhouette, 0x13);
OA_ASSERT_OFFSET(KingdomsModelObject, is_stone, 0x14);
OA_ASSERT_OFFSET(KingdomsModelObject, refresh_layers, 0x15);
OA_ASSERT_OFFSET(KingdomsModelObject, is_frozen, 0x16);
OA_ASSERT_OFFSET(KingdomsModelObject, block_after_is_frozen, 0x17);
OA_ASSERT_OFFSET(KingdomsModelObject, opacity, 0x18);
OA_ASSERT_OFFSET(KingdomsModelObject, stone, 0x1c);
OA_ASSERT_OFFSET(KingdomsModelObject, frozen, 0x20);
OA_ASSERT_OFFSET(KingdomsModelObject, first_surface, 0x24);
OA_ASSERT_OFFSET(KingdomsModelObject, second_surface, 0x78);
OA_ASSERT_OFFSET(KingdomsModelObject, shadow, 0xcc);
OA_ASSERT_OFFSET(KingdomsModelObject, build_shimmer, 0x120);
OA_ASSERT_OFFSET(KingdomsModelObject, build_emitter, 0x174);
OA_ASSERT_OFFSET(KingdomsModelObject, wake_emitter, 0x178);
OA_ASSERT_OFFSET(KingdomsModelObject, smoke_emitter, 0x17c);
OA_ASSERT_OFFSET(KingdomsModelObject, spray_emitter, 0x180);
OA_ASSERT_OFFSET(KingdomsModelObject, damage_flame_emitter, 0x184);
OA_ASSERT_OFFSET(KingdomsModelObject, ring_radius, 0x188);
OA_ASSERT_OFFSET(KingdomsModelObject, ring, 0x18c);
OA_ASSERT_OFFSET(KingdomsModelObject, foreground, 0x198);
OA_ASSERT_OFFSET(KingdomsModelObject, background, 0x1a4);
OA_ASSERT_OFFSET(KingdomsModelObject, alternate_shadow, 0x1b0);
OA_ASSERT_OFFSET(KingdomsModelObject, palette_slot, 0x1bc);
OA_ASSERT_OFFSET(KingdomsModelObject, bank, 0x1c0);
OA_ASSERT_OFFSET(KingdomsModelObject, heading, 0x1c2);
OA_ASSERT_OFFSET(KingdomsModelObject, pitch, 0x1c4);
OA_ASSERT_OFFSET(KingdomsModelObject, block_after_pitch, 0x1c6);
OA_ASSERT_OFFSET(KingdomsModelObject, root_piece, 0x1c8);

#pragma pack(pop)

#ifdef __cplusplus
} // namespace oa::kingdoms
#endif

#endif
