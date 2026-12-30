# InstallShield cabinets

Reads a version 5 InstallShield cabinet: the header's file table, and the
bytes of each file in the cabinet volume. Target `oa-formats-installshield`,
header `oa/formats/installshield.hpp`, namespace `oa::formats::installshield`.
The caller passes both byte spans. This module opens no files.

## Entry points

- `file_table` reads the header and the volume and lists each file that is
  present. An entry marked absent is left out. The result has no list when
  the cabinet is rejected.
- `read_file` returns one file's expanded bytes and checks their MD5.

## State

Neither function keeps the spans. `File` holds the path, the sizes, the
cabinet offset, whether the bytes are compressed or obfuscated, and the MD5
of the expanded bytes.

## Invariants

- The signature is `ISc(`. The version is major 5, and the cabinet's version
  word matches the header's.
- One volume. The volume word is zero, the cabinet's descriptor is empty,
  and the six split fields are zero. A file marked split is rejected.
- A compressed file is a series of raw deflate chunks. Each chunk is a
  16-bit length and that many deflate bytes. The chunks are inflated
  separately and concatenated.
- Obfuscated bytes are restored before they are read as a stored file or as
  chunks. The running count starts at zero for each file.
- The expanded bytes' MD5 matches the digest in the file table.
- The directory index starts at the first byte of the file table, and the
  descriptor word for that offset is zero.
- The file index follows the directories, at the directory count times four.
  Both descriptor words hold that offset.
- A file's directory index is four bytes. An index that names no listed
  directory is rejected.
- A directory and a file name are one component: not `.` or `..`, and with
  no slash or backslash. The empty directory is the root. A file name is not
  empty. The path is the file name, or the directory, a `/`, and the name.
- Counts, names and sizes stay inside the limits named in the header. A
  header is at most 16 MiB. A file is at most 256 MiB, stored or expanded.
  A cabinet's size fits in 32 bits.

## Tests

`formats-installshield` builds a cabinet with a stored file, a file in two
deflate chunks, an obfuscated stored file, an obfuscated deflate file, a
subdirectory and an absent entry, and reads them back. It also builds an
empty cabinet. Each header, descriptor, volume and file-record field has a
malformed input.

`formats-installshield-data` reads the cabinets under the Kingdoms demo's
`installer` folder and checks `demo.hpi`. Without `OA_KINGDOMS_DEMO_DIR` that
test skips. A directory that is set and holds no `installer` folder fails it.

## Limitations

A version other than 5 is not read, and neither is a file split across
volumes. The 20 bytes of a file record between its stored size and its data
offset are not interpreted.
