# Campaign files

`oa-data-campaign-file` provides `oa/data/campaign_file.hpp` in
`oa::data::campaign_file`. The game supplies the record and a source.
`construct` applies the source's defaults and opens an empty campaign.
`load_file` replaces the document, copies the name and clears all resolved
paths and the size associated with the mission path. The source chooses
the campaign slot, resolves the name, reads the document, reports a
missing file and binds mission zero on success. A missing file unloads
the campaign. A missing first mission leaves its campaign loaded.

The record supplies its own name and path arrays. The source's
`pad_strings` selects whether bytes past the terminator are cleared.
The document and owned briefing pointer are native storage. A game with
packed records can expose the arrays through a view and keep that
storage with the owner. Mission lists and schema tables stay in
[mission-table](../mission-table/README.md) and
[mission-bind](../mission-bind/README.md).

`description` and `briefing_text` return the stored texts.
`load_briefing_text` can replace the text at mission bind, with a language
pack taking priority, or refresh it when the panel opens. A refresh
keeps the old text when there is no file and trims trailing spaces and
line endings down to one remaining byte. It uses the file size, with
any unread tail cleared. A bind uses the number of bytes read and
limits files to the maximum document size. The owner frees the final text
with `std::free`.

`count_files` takes a wildcard and an optional existing count. Suppressing
expansions skips the search. The picker owns its threshold and any cached
answer.

`data-campaign-file` exercises both string policies on a short record with
six paths, missing files, repeated briefing reads and the picker count.
