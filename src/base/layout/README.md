# Record layout checks

Size and offset checks for a packed record. Target `oa-base-layout`, header
`oa/base/layout.h`. Both games include this header. A translation unit that
includes both sees one definition of the checks. The checks do not change a
record's layout.

`layout.h` compiles as C11 and as C++20. Tests `base-layout-c` and
`base-layout-cpp` compile a probe record under the checks.
