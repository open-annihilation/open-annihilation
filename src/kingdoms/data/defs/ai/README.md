# Kingdoms computer-player profiles

A profile is the `weight` and `limit` lines in `ai/*.txt`, in the order the file states them. Those commands are matched ignoring ASCII case. A blank line, a `#` comment and any other command are left out. A word is kept as written, including one that begins with a percent sign. A `plan` line does not drop the weights and limits around it. The line split is shared (`oa/data/profile_lines.hpp`): this table keeps 128 words on a line, and the other game's walk keeps 20 and lets a plan line decide.

Target `oa-kingdoms-data-defs-ai`, header `oa/kingdoms/data/defs_ai.hpp`, namespace `oa::kingdoms::data::defs_ai`.

`parse_profile` reads one profile. The test `kingdoms-data-defs-ai` checks the line rules. `kingdoms-data-ai-profiles-data` reads every profile in the Kingdoms installation.
