# Windows installer (Inno Setup 5.5.0 and 5.5.7)

Reads one Windows installer made by Inno Setup 5.5.0 or 5.5.7 (Unicode), so
the game can be copied out of it without installing it first. Target
`oa-formats-inno-setup`, header `oa/formats/inno_setup/installer.hpp`,
namespace `oa::formats::inno_setup`.

The setup loader's offset table is a resource in the program file. The
setup header that follows is LZMA-compressed and lists the installed files.
Each file is one or more pieces. A piece is stored or LZMA2 and carries a
SHA-1. Some pieces are a zlib wrapping of the bytes the player gets, undone
after the checksum. Others are the file itself once a stored address
adjustment is undone, and that adjustment is undone before the checksum.
Pieces that belong together are joined, in order, into the installed path.
A slice that is not stored in the installer file is read from a companion
beside it, named with the installer's stem, a hyphen, the slice number and
`.bin`.

## Entry points

`Reader::open` reads the offset table, the setup header and the file list.
`Reader::list` returns each installed file's path, size and modification
time. `Reader::read` streams one listed file. A checksum is checked before
any byte of a piece is handed to the caller. Lengths and offsets are
checked against the file, and a malformed file fails.

The reader does not decide whether the installer is one the game knows. The
application checks the file's size and SHA-256 before it asks for a file.

## What it keeps

Nothing of the installer is written. `open` keeps the file list and where
each piece lies. `read` opens the file again and holds one piece's bytes
while it checks them.

## Invariants

- Setup data whose version text is `Inno Setup Setup Data (5.5.0) (u)` or
  `Inno Setup Setup Data (5.5.7) (u)` is opened. Anything else fails.
- An installed path is relative, uses `/`, and has no empty part, `.` or
  `..`. A drive, a leading slash and a trailing slash are refused. A
  destination under `{app}` is that relative path. Any other `{...}`
  constant is not an installed file.
- A later entry for the same path replaces the earlier one.
- A piece that is encrypted, split across several files, or stored in a
  form this reader does not undo, fails instead of returning other bytes.
- LZMA and LZMA2 go through `oa::formats::lzma`. This module does not carry
  a second decoder.

## Tests

`oa-formats-inno-setup-test` builds a tiny 5.5.7 installer around
`tests/data/setup-body.bin` and reads it back, including a stored piece and
an LZMA2 piece that are joined, and a file that is truncated or is not this
version. It also builds a 5.5.0 installer with a stored file, a file whose
address adjustment is undone, an LZMA2 file that is not wrapped, and a file
in a companion slice. `tests/make_fixture.py` is how the 5.5.7 body was
made. The test does not run it, and the body holds no game data. The
application's `--check-installer FILE` reads a real installer and prints
each bundle and every file's SHA-256.

## Limitations

The reader opens these two versions. A piece that is encrypted, or wrapped
and also address-adjusted, is refused. A slice split across more than one
companion is refused.
