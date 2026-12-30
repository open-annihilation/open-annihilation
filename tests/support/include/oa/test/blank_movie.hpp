// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

namespace oa::test {

/// A one-second, 8 by 8 Bink f picture with empty blocks on all planes.
inline constexpr char blank_movie[564] = {'B', 'I', 'K', 'f', 0, 0,  0, 0, 1, 0,  0, 0, 0,
                                          2,   0,   0,   1,   0, 0,  0, 8, 0, 0,  0, 8, 0,
                                          0,   0,   1,   0,   0, 0,  1, 0, 0, 0,  0, 0, 0,
                                          0,   0,   0,   0,   0, 52, 0, 0, 0, 52, 2, 0, 0};
} // namespace oa::test
