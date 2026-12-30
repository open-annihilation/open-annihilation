# Saved-game bank

The bank container and SQSH block codec both games call. `oa-data-save-bank`
(`oa/data/save_bank.hpp`, namespace `oa::data::save_bank`) holds named
accounts of integer, double and string fields and of byte blobs, reads and
writes a bank image, and packs or unpacks an SQSH block.

The caller supplies every difference. `BankLayout` gives the header size, the
magic, the version and the position and stride of each field. The description
text, the account names and the file source are arguments. This module stores
no game's description, account names or record layout. A layout whose header
is larger than 256 bytes, or whose field entry is larger than 64 bytes, is
rejected. A pool byte of zero means the pool is stored as written; any other
byte means it is packed, and the writer stores the layout's packed flag when
the packed pool is smaller.

`bank_format_audit` writes this engine's own listing, with CRLF line ends.
The block codec leaves stored and type-3 payloads unpacked, and it checks
that a payload stays inside the block. Repacking an LZ77 block with
`oa::formats::sqsh::encode_lz77` clears the bits of the stream's last flag
byte above the end marker. A block whose writer left those bits set differs
in that one byte and still unpacks to the same payload.

A named blob's id slot is not its name, and a reader ignores it.
`carry_real_name_into_blob_id` says whether a double's name offset is written
into that slot; Total Annihilation does so. `blob_id_initial` is the value
the slot starts with in each account; Total Annihilation starts at 0. An
id-addressed blob stores its id there, and a named blob after it repeats
that id. The value Kingdoms leaves before the first id-addressed blob is
leftover memory that no layout can reproduce.

`replace_save` (`oa/data/save_bank/replace.hpp`) writes a save, and the note
an application keeps beside it, over the ones that are there. Both are first
written whole under other names in the same folder, so a full disk or a failed
write leaves the old save and its note as they were. A note that may not be
written to stays, and the save is written without it. `stdio_file_sink` writes
through it, without a note.

Total Annihilation's records are `totala_bank_layout()` in
`oa/data/persist/hapibank.hpp`. Its `bank_read_file` and `bank_write_file`
pass that layout, so existing callers keep their signatures.

Tests: `save-bank-record-shape` round-trips a made-up record shape whose
strides and field positions are not Total Annihilation's.
`save-bank-overwrite` saves over an older save with too little room and with
files that cannot be written. The persistence
module's bank and squash tests keep that game's bytes.
