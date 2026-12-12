# MD5

MD5 as RFC 1321 defines it. The engine uses it where a format stores a
digest of a file's bytes, and where a login sends a digest of a password.
Target `oa-base-md5`, header `oa/base/md5.hpp`, namespace `oa::base::md5`.

`digest_of` hashes a whole message. For a message read in pieces, a
default-initialised `Hasher` starts it, `update` feeds each piece, of any
size, and `finish` returns the digest of what was fed so far, working on a
copy so that the same `Hasher` can be fed further.

The code keeps the base layer's rules: it allocates nothing, throws nothing
and reads no host state. A message is shorter than 2^61 bytes.

`base-md5` checks the example messages whose digests RFC 1321 publishes
(the empty message, "a", "abc", "message digest", the alphabet, the
alphanumeric message and the 80-digit message of "1234567890" repeated),
each fed whole and in two pieces.
