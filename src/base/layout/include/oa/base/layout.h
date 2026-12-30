// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/* Size and offset checks for a packed record. Both games include this
 * header, so a translation unit that includes both sees one definition.
 * Including it does not change a record's layout. */
#ifndef OA_BASE_LAYOUT_H
#define OA_BASE_LAYOUT_H

#include <stddef.h>

#ifdef __cplusplus
#define OA_STATIC_ASSERT(cond, msg) static_assert(cond, msg)
#else
#define OA_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#endif

#define OA_ASSERT_SIZE(type, size) OA_STATIC_ASSERT(sizeof(type) == (size), #type " size")
#define OA_ASSERT_OFFSET(type, field, offset)                                                      \
    OA_STATIC_ASSERT(offsetof(type, field) == (offset), #type "." #field " offset")

#endif
