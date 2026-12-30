# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Write a Kingdoms language pack of made-up words for every text of an installation.

The words are Cyrillic, one for each English word and as long, so a text with a
Latin letter in it is not the pack's. Formats, tags and fields stay as they are.
"""

from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import tempfile
import zlib

WORD = "Russian"
CONSONANTS = "бвгджзклмнпрстфхцчш"
VOWELS = "аеиоуы"
# What a wording keeps: formats, line ends, tags, entities, fields and all that is no word.
KEPT = re.compile(r"(%[-+0-9.]*l*[a-zA-Z%]|\\n|<[^<>]*>|&#?\w+;|\{[^{}]*\}|[^A-Za-z\u00c0-\u00ff%\\<&{]+|[%\\<&{])", re.S)
# The game's folders with texts, and what their files end in.
FOLDERS = {"translate": (".tdf",), "units": (".fbi",), "weapons": (".tdf",), "features": (".tdf",),
           "guis": (".gui",), "gamedata": (".tdf",), "camps": (".tdf",), "missions": (".txt", ".ota"),
           "maps": (".txt", ".ota"), "kmap": (".txt", ".ota")}
FIELDS = re.compile(r"(?im)^\s*(?:name|description|missiondescription|missionname)\s*=\s*([^;\r\n]*);")
SECTION = re.compile(r"\[([^\]\r\n]+)\]\s*\{([^{}]*)\}")
TITLE = re.compile(r"<S:(?:name|headline|description)=([^<>\[\]]+)>")
ENGLISH = re.compile(r"(?im)^\s*english\s*=\s*([^;]*);")


def made_up(text):
    """Give each word of a text letters of its own, as many as it has."""
    if (re.match(r"<[^<>]* [^<>]*>", text) or text == "<Whispered>") and not text.startswith("<BODY"):
        # A sentence of the War Room in angle brackets, and no tag.
        inner, rest = text[1:].split(">", 1)
        return f"<{made_up(inner)}>{made_up(rest)}"
    def word(old):
        seed, letters = zlib.crc32(old.lower().encode("utf-8")), []
        for at in range(len(old)):
            pool = VOWELS if (at + seed) % 2 else CONSONANTS
            seed = zlib.crc32(b"next", seed)
            letters.append(pool[seed % len(pool)])
        new = "".join(letters)
        return new.upper() if old.isupper() and len(old) > 1 else new.capitalize() if old[0].isupper() else new

    return "".join(part if KEPT.fullmatch(part) else word(part) for part in KEPT.split(text) if part)


def archives(game):
    """The installation's archives and map packages, the ones that win last."""
    def rank(path):
        name = path.name.lower()
        update = re.match(r"v(\d)rocket", name)
        return (0 if name.endswith(".kmp") else 9 if name.startswith("ip") else
                1 + int(update[1]) if update else 1, name)
    return sorted((path for path in [*game.iterdir(), *(game / "Maps").glob("*")]
                   if path.suffix.lower() in (".hpi", ".kmp")), key=rank)


def text_files(tool, game):
    """Read every file of the archives that holds texts, by its path as written."""
    def read(archive):
        listed = subprocess.run([tool, "list", archive], check=True, capture_output=True)
        found = {}
        with tempfile.TemporaryDirectory() as folder:
            for line in listed.stdout.decode("cp1252", "replace").splitlines():
                entry = line.split("\t")[0]
                path = entry.replace("\\", "/")
                top = path.lower().split("/")[0]
                if path.lower().endswith(FOLDERS.get(top, ("\n",))):
                    output = os.path.join(folder, "entry")
                    subprocess.run([tool, "extract", archive, entry, output], check=True)
                    found[path] = Path(output).read_bytes().decode("cp1252", "replace")
        return found

    files = {}
    with ThreadPoolExecutor(8) as pool:
        for found in pool.map(read, archives(game)):
            folded = {path.lower(): path for path in files}
            for path, text in found.items():
                files.pop(folded.get(path.lower()), None)
                files[path] = text
    return files


def tips_of(game):
    """The tips of the War Room's top strip, which the game reads from the installed program."""
    program = game / "KINGDOMS.icd"
    parts = program.read_bytes().partition(b"MarquiCorners\0")[2] if program.is_file() else b""
    tips, at = [], 2
    while parts and len(tips) < 21:
        end = parts.index(b"\0", at)
        tips.append(parts[at:end].decode("ascii"))
        at = at + (end + 1 - at + 3) // 4 * 4
    return tips


def ids_of(files, page, game):
    """Each string id with its English: the tables' own, what the game looks up as it is,
    those of `page`, docs/kingdoms/pack-words.md, and the titles of the Boneyards' lists."""
    ids = {}
    for block in re.findall(r"(?ms)^```\n(.*?)^```$", page.read_text(encoding="utf-8")):
        ids.update((line, line) for line in block.splitlines() if not re.match(r"\[|[{}]$|  \w+=", line))
    for path, text in sorted(files.items(), key=lambda item: item[0].lower()):
        top, name = path.lower().split("/", 1)
        if top == "translate":
            body = re.sub(r"//[^\n]*", "", re.sub(r"/\*.*?\*/", "", text, flags=re.S))
            for section in SECTION.finditer(body):
                english = ENGLISH.search(section[2])
                ids[section[1]] = english[1] if english and english[1].strip() else section[1]
        elif top == "guis":
            # A panel writes each text as its length, a space and its bytes.
            for length in re.finditer(r"(?<=\s)(\d{1,3}) ", text):
                caption = text[length.end():length.end() + int(length[1])]
                if re.search(r"[A-Za-z]", caption) and not re.search(r"[\r\n;\[\]]|//|\d+ \d+", caption):
                    ids.setdefault(caption, caption)
        elif not name.endswith(".txt"):
            for value in FIELDS.findall(text):
                if value.strip() and "]" not in value:
                    ids.setdefault(value.strip(), value.strip())
            if top in ("maps", "kmap"):
                title = name.rsplit(".", 1)[0]
                ids.setdefault(title, title)
    for path in sorted((game / "Boneyards").rglob("*.def")):
        for title in TITLE.findall(path.read_bytes().decode("cp1252", "replace")):
            ids.setdefault(title, title)
    for tip in tips_of(game):
        ids.setdefault(tip, tip)
    for side in ("Aramon", "Taros", "Veruna", "Zhon", "Creon"):
        ids.setdefault(side, side)
    return ids


def replaced_files(files, game):
    """The files a pack may hold: briefings, maps' descriptions, and the loose pages."""
    kept = {path: text for path, text in files.items()
            if path.lower().endswith(".txt") and path.lower().split("/")[0] in ("missions", "maps", "kmap")}
    for folder in game.iterdir():
        for path in folder.rglob("*") if folder.name.lower() in ("atlas", "boneyards") else ():
            if path.suffix.lower() in (".htm", ".html") or path.name.lower() == "help.def":
                kept[path.relative_to(game).as_posix()] = path.read_bytes().decode("cp1252", "replace")
    return kept


def write_pack(folder, ids, files, engine_words):
    """Write the pack; `engine_words` is the engine's own catalogue, languages/interface.tdf."""
    def table(entries, key):
        return "".join(f"[{name}]\n{{\n{key}={words};\n}}\n" for name, words in entries)

    folder.mkdir(parents=True)
    (folder / "language.yaml").write_text(
        f"oalang: 1\ntag: ru\nname: \u0412\u044b\u0434\u0443\u043c\u043a\u0430\nenglish-name: {WORD}\nword: {WORD}\n"
        'supportedGames: ["kingdoms"]\ntext: {needs: modern-fonts}\n', encoding="utf-8")
    (folder / "text.tdf").write_text(
        table(((name, made_up(english).replace(";", ",")) for name, english in ids.items()), WORD),
        encoding="utf-8")
    (folder / "speech.tdf").write_text(table([("line", made_up("English voices"))], WORD), encoding="utf-8")
    words = re.findall(r"(?m)^\[(.+)\]\s*$", engine_words.read_text(encoding="utf-8"))
    (folder / "interface.tdf").write_text(
        table(((name, made_up(name).replace(";", ",")) for name in words), "ru"), encoding="utf-8")
    for path, text in files.items():
        target = folder / "files" / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(made_up(text), encoding="utf-8")
