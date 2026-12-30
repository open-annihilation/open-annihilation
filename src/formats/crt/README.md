# Kingdoms scenario files

This C++20 component reads a Kingdoms scenario file. The file opens with the
IEEE-754 value 1.0. The next word is a signed count of name records. A
positive count is that many records, each a 256-byte text and four words.
Zero or less reads none. Placed units follow as a signed count of 0x238-byte
records, with two 256-byte texts, a signed cell at offset 512, a signed cell
at offset 520, and the fourteen words that begin at offset 512. Zero or less
reads no units. Bytes after the units are player rules and named trigger
regions when that tail fits. A rule is a count of conditions, the conditions,
a count of actions and the actions. A tail that does not fit is left unread,
and `rules_unread` says so. A
56-byte multiplayer stub (no units, nine players with no rules, no triggers)
parses.

Input is capped at 64 MiB. Name, unit, player, rule, clause and trigger
counts are capped, and each count is checked against the bytes still in the
file before anything is allocated.

Target `oa-formats-crt`, header `oa/formats/crt.hpp`, namespace
`oa::formats::crt`. The test `formats-crt` covers a stub, one unit, a name
table and the refusals.
