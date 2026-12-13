# Kingdoms screen descriptions

A Kingdoms screen file is a tree of controls in a whitespace-separated token stream. Whitespace is space, tab, carriage return and line feed. An integer may carry a sign. A string is a length, then every byte through the next space, then exactly that many bytes. A length of zero discards through the next space as well, except on a control's name and a grid cell's label, which have no bytes and discard nothing. A length that takes bytes and is then followed by a non-whitespace byte is refused. Bytes above 127 are kept as they are.

`parse` reads one file into `Document`. Each control carries the integers that precede its window record, both as `prefix` and as the fields of its type, then the shared window record: place and size, flags, colour, cursor, font, name, state, pictures, captions, sounds, the help caption when the record version is 2 or more, and children. For an edit box, a single-line edit and a grid, `prefix` includes each string's length and not the string's bytes. The help caption's `enter` and `esc` markers, split on `#`, name `enter_key` and `escape_key`. The first of each wins. The following piece is kept as written, including an empty piece between two `#` marks.

Where this reader is wider than a shipped screen:

- a flag is any integer, not only 0 and 1;
- a file may hold any number of roots, and an empty file has none (a shipped screen has one);
- a root's kind is its type integer (a shipped screen is opened as one known kind);
- `enter_key` and `escape_key` are filled on every control from its whole help text. A shipped screen names those keys from the root's help only, from its first 127 bytes, and skips empty pieces between `#`.

`tokens` writes that tree back in file order. An integer is its decimal spelling. A string is its length and, when the text is not empty, the text. The spelling comes from the tree, so a sign or a leading zero in the file is not kept. Joining those tokens with single spaces parses back to the same tree. `to_json` writes one compact object, `{"roots":[...]}`, with no trailing newline and no space around `:` or `,`. A string whose length token matches its text is a JSON string; otherwise it is an object with `text` and `length`. Each control, in order, carries `code`, `type`, the fields of its type, `prefix`, `record_version`, `x`, `y`, `width`, `height`, `enabled`, `hittable`, `active`, `close`, `colour`, `cursor`, `font`, `name`, `state`, `states`, `frames`, `texts`, `sounds`, `help` (`null` below record version 2), `enter`, `escape` and `children`. Bytes outside ASCII are written as `\u00xx`. A slash is not escaped.

Counts, nesting, string length and the whole file are bounded. A file that breaks a rule returns the first error and the byte offset it was found at. The library does not open files: the caller passes the bytes.

Target `oa-formats-kingdoms-gui`, header `oa/formats/kingdoms_gui.hpp`, namespace `oa::formats::kingdoms_gui`. `kingdoms-gui` checks constructed files. `kingdoms-gui-trees-data` reads the shipped screens from the install and skips, with one line and code 77, when that install is absent. For each screen that parses it checks two pins in `tests/screen_pins.inc`: how many controls of each type code from 0 through 21 the file holds, walking every root in preorder, and the SHA-256 of the UTF-8 bytes of `to_json` with no trailing newline, written as 64 lowercase hex digits. The screen `byhouse0` is not pinned. Its picture name declares a length that stops inside the token, and `parse` refuses it at offset 118.
