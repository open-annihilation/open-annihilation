# Picture captions

Words written again over the player's own pictures, in a language the art does
not show. A language pack's `pictures.tdf` names each picture and gives its
captions; [docs/languages.md](../../../docs/languages.md) tells how.

Target `oa-present-picture-captions`, namespace `oa::present`. Both games use
it as they load a picture; nothing is drawn while no pack names one.

| Header | What it holds |
| --- | --- |
| `picture_captions.hpp` | One picture: `picture_name`, `read_picture_caption`, and the drawing of a caption over an 8-bit picture (`caption_picture`, `caption_frames`). |
| `picture_captions/caption_pictures.hpp` | A GAF file: `caption_sequences` draws every caption that names one of its sequences, in the file's own colours. `CaptionFonts` holds the fonts and the lines drawn. |
