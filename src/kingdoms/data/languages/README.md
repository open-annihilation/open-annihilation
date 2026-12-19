# Kingdoms interface languages

The `translate` directory: one file per group of string ids, and in each section the wording for English, French, German, Italian and Spanish. The catalogue keeps, for the language in use, every id whose wording is non-empty. A later file replaces an earlier wording of the same id. A blank wording leaves the earlier one. A lookup that finds nothing shows the id itself.

The language comes from the interface setting. An empty setting is English. Asking for the language already loaded does not read the files again. A pack can replace a wording, and can name the installation word whose files are read, so a language the installation does not ship still shows that word's text.

Target `oa-kingdoms-data-languages`, header `oa/kingdoms/data/languages.hpp`, namespace `oa::kingdoms::data::languages`.

`translation_table_load` fills a table from file texts in directory order. `load_translation_table` reads the directory from the archives. `translate` returns the wording, and `translation_source` returns the id of a wording.
