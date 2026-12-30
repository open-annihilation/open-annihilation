# Text

Copying and appending zero-terminated text in fixed-size character fields,
such as the names the canonical records hold and the engine's text
buffers. Target `oa-base-text`, header `oa/base/text.hpp`, namespace
`oa::base::text`.

- `copy_padded` copies a text's characters into a field, up to the text's
  terminating zero or the field's end, and fills the rest of the field with
  zero bytes. Text as long as the field fills it and leaves no terminating
  zero, so the field holds exactly the bytes a fixed-size record stores.
- `copy_terminated` copies as much of a text as fits in a field with a
  terminating zero after it, and leaves the bytes after that zero as they
  were.
- `append_terminated` adds as much of a text as fits to the end of the text
  a field holds, again with a terminating zero after it.

- `cut_at_last_dot` writes a terminating zero over the last '.' of a path,
  even when that dot is in a directory name, and returns the path. A path
  with no '.' is left as it is.

- `iequals` returns whether two texts are the same apart from ASCII letter
  case. Only `A` to `Z` fold; every other byte must match exactly, so texts
  of different lengths are never equal and two empty texts are.

- `convert_escaped_newlines` rewrites, in place, every backslash followed
  by `n` as a carriage return and a line feed, the line break the games'
  message texts write that way. The online client's message boxes and the
  Kingdoms message box call it.

None of them writes outside the field it is given, and `copy_padded` reads
no further into its text than the field is long. Every compiler the engine
supports accepts them as they are written: Visual Studio's C library marks
its own functions for these copies as unsafe, and the replacements it
offers are missing from the other platforms' C libraries.

`oa/base/text/line_break.hpp` holds the one rule every wrap of the
engine's text follows: where a line may break into rows. `first_row` ends
a row at a space, or between two Chinese or Japanese characters, which are
written without spaces, never starting a row with a closing mark or ending
one with an opening mark. Korean is written with spaces between its words,
so a Hangul word is kept whole, as a Latin one is, and breaks inside only
when it is wider than the row. Its test is `base-text-line-break`.

`oa/base/text/float_text.hpp` writes a float as the shortest text that
reads back as the same float, character for character as
`std::to_chars(first, last, value, std::chars_format::general)` writes it:
the fewest digits, the nearer of two spellings, fixed notation from 1e-4 to
below 1e6 and `d.ddde+XX` outside. It computes with exact integers, so the
text does not depend on the C library, and it builds where `std::to_chars`
for a float is missing: macOS before 13.3 and iOS before 16.3, while the
engine runs on macOS 11 and iOS 15. Its test, `base-text-float`, checks a
table of floats against `std::to_chars`'s text.

`oa/base/text/encoding.hpp` maps Windows-1252 bytes to Unicode and back,
reads multibyte UTF-8 sequences and appends Unicode characters to a string.
The five unassigned bytes keep their control characters.

The module is header-only. Only appending to a string can allocate.
`base-text` checks all 256 code-page bytes in both directions, text shorter
than, as long as and longer than each field, and a written line break.
