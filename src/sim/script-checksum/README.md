# Script checksum

The checksum network play compares for a unit's script file. Target
`oa-sim-script-checksum`, header `oa/sim/script_checksum.hpp`, namespace
`oa::sim::script_checksum`.

`file_hash` hashes a file's bytes into four lanes, low byte first: the sum of
the bytes, the xor of the bytes, the sum of (index xor byte), and the xor of
the low 8 bits of (index + byte). The index is taken modulo 256. An empty
file, and a file longer than a positive 32-bit length, hash to 0.

`fold_script_checksum` is a template over the caller's unit definition. The
definition provides the unit's name, the stored identity word and a way to
store a new word. The caller also passes the script version and a function
that reads the file. The version is handed to that function and is not mixed
into the hash. The bytes it returns are the bytes that are hashed, after any
correction the caller applies.

When the identity word is already set, it is left unchanged and the file is
not read. When the file is not read, the word stays 0. When the file is read,
the word is read again and stored exclusive-or the file's hash.

The test `sim-script-checksum` runs the same bytes through two record shapes
whose strides and field offsets differ.

Nothing in this module is left without a body.
