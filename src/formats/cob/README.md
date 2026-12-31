# Total Annihilation COB format

`oa-formats-cob` parses the COB unit scripts of Total Annihilation 3.1c.
The header's offsets locate the tables: `+0x18` the script entry table,
`+0x1c` the script name offsets, `+0x20` the piece name offsets, `+0x24` the
code and `+0x28` the name pool. A loaded script is identified by the file's
size and hash. The parser decodes the eleven little-endian header words,
code words, script entry-word indices, absolute script-name offsets and
absolute piece-name offsets with bounded allocation and section validation.
`static_variable_count` is retained in `CobHeader` for the VM construction
layer.

The caller says which game's rules apply (`ParseLimits::rules`). Total
Annihilation never reads the two words after the header, whatever the
version, and the default is that rule, so a file it accepted still parses
and still has no strings. Its own scripts store 4. Some add-ons store 6 or
7 with the code still starting at the end of the eleven words, and those
load by the same offsets. Kingdoms refuses a version above 6. For a version
of 5 or 6 it reads the eight bytes after the header as two words: the file
offset of a string-offset table and how many strings it names. A version 5
or 6 file whose code starts inside those eight bytes is refused, because
those words would otherwise be taken as the table. Each string is a sound a
unit plays, or a command a mission script names. A file whose offsets or
tables break the bounds below is rejected whatever its version, and the unit
loader then loads the unit without a script
([unit-spawn](../../totala/sim/unit-spawn/README.md#parsed-asset-adapter)).

The section ordering and count limits are bounded parser policy; they prevent
overlapping tables and excessive allocations, and their diagnostics are the
parser's own. The string-offset table may not overlap the code or the script
and piece tables or the sound pairs. Each name and string copies its text, even where
entries share one pool string, so the bytes one file copies are bounded in
all (`ParseLimits::max_total_name_bytes`, 64 KiB). The sixth header word
counts sound pairs. Total Annihilation requires zero. Kingdoms reads that
many eight-byte pairs at the start of the name pool, keeping the first
word and resolving the second as a file offset to text after the pairs.
Some Kingdoms add-ons ship scripts whose last string has no terminating zero.
Under Kingdoms' rules that string ends with the file. Total Annihilation's
rules refuse such a file.
The format component does not depend on `script-vm`: the parsed `code` and
`entry_points` are the inputs for the integration layer to construct
`oa::sim::script_vm::Program`, while names, piece order, strings and header
metadata remain available to the game model. `assembly_listing` writes an assembly
listing of a parsed script. The interpreter lives in `src/sim/script-vm`.

Build independently:

```sh
cmake -S src/formats/cob -B /tmp/oa-script-format-build -DBUILD_TESTING=ON
cmake --build /tmp/oa-script-format-build
ctest --test-dir /tmp/oa-script-format-build --output-on-failure
```
