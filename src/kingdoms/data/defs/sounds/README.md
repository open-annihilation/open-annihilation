# Kingdoms sound definitions

Sound-class definitions and the sound-name registry they fill.

Target `oa-kingdoms-data-defs-sounds`, header `oa/kingdoms/data/defs_sounds.hpp`, namespace `oa::kingdoms::data::defs_sounds`.

`append_classes` reads each class. A class is prioritized only when its `prioritized` value is 1. Otherwise each field value is a sound name of weight 1. When it is prioritized, each field key is a sound name and the field number is the weight. Choices follow case-insensitive field order. The weight total is the float sum of the weights.

Names are registered in 32-byte slots, folding A–Z, up to 1023 entries. A full registry returns 0. Passing `defer_sounds` keeps the file name on the choice instead of registering it. Class lookup ignores ASCII case and returns the first match. Pool names stay as written.

The tests `kingdoms-data-defs-sounds` and `kingdoms-data-defs-sounds-data` cover the reader. The data test reads the installed files.
