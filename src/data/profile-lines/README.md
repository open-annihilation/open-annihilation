# Profile lines

One split of a computer-player profile, used by both games. Words are separated by spaces, a `#` ends the line, and the words of one line share 126 bytes. The caller chooses the word limit (20 or 128) and what a `plan` line does: leave later lines accepted, or report the plan so the caller can decide.

Target `oa-data-profile-lines`, header `oa/data/profile_lines.hpp`, namespace `oa::data::profile_lines`.

`walk_profile_lines` visits every line. `walk_profile_commands` visits `plan`, `weight` and `limit`, matched ignoring ASCII case. The test `data-profile-lines` checks the word limit and both plan choices.
