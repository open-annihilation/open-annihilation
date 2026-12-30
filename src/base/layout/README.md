# Record layout checks and small types

Size and offset checks for a packed record. Target `oa-base-layout`, header
`oa/base/layout.h`. Both games include this header. A translation unit that
includes both sees one definition of the checks. The checks do not change a
record's layout.

`oa/base/layout/types.h` holds the small types records are made of:
`oa_fixed` (16.16), `oa_angle` (65536 to a turn), `oa_ref32`, `FixedVec3` and
the inclusive `Rect32`, which every module that draws or measures shares. In
C++ they live in namespace `oa`.

Both headers compile as C11 and as C++20. Tests `base-layout-c` and
`base-layout-cpp` compile a probe record under the checks.
