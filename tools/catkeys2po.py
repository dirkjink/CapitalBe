#!/usr/bin/env python3
# Copyright 2026. All rights reserved.
# Distributed under the terms of the MIT license.
"""Converts CapitalBe's Haiku catalogs (locales/*.catkeys) into gettext
catalogs for NewGUI: locales/po/<lang>.po (to edit), locales/po/capitalbe.pot
(the template, from en.catkeys) and the compiled
locale/<lang>/LC_MESSAGES/capitalbe.mo that the application loads
(BLocaleRoster::LoadCatalog("capitalbe")).

    python3 tools/catkeys2po.py            # catkeys -> po -> mo
    python3 tools/catkeys2po.py --mo-only  # po -> mo, after editing a .po

A catkeys line is "source<TAB>context<TAB>comment<TAB>translation" with C
escapes (\\n, \\t, \\\\). ICU plural messages of BStringFormat
("{0, plural,one{# x}other{# xs}}") become gettext plural messages with %d,
as the port uses B_TRANSLATE_PLURAL("%d x", "%d xs", n).

Only the standard library is used; the .mo writer follows the GNU format
(the same one msgfmt writes, without a hash table).
"""

import argparse
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CATKEYS = ROOT / "locales"
PO_DIR = ROOT / "locales" / "po"
MO_DIR = ROOT / "locale"
DOMAIN = "capitalbe"

# gettext plural rules and the ICU categories in the order of their forms
PLURALS = {
    "default": ("nplurals=2; plural=(n != 1);", ["one", "other"]),
    "fr": ("nplurals=2; plural=(n > 1);", ["one", "other"]),
    "pt_BR": ("nplurals=2; plural=(n > 1);", ["one", "other"]),
    "cs": ("nplurals=3; plural=(n==1) ? 0 : (n>=2 && n<=4) ? 1 : 2;", ["one", "few", "other"]),
    "ru": ("nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && "
           "(n%100<10 || n%100>=20) ? 1 : 2);", ["one", "few", "many"]),
    "uk": ("nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : n%10>=2 && n%10<=4 && "
           "(n%100<10 || n%100>=20) ? 1 : 2);", ["one", "few", "many"]),
}

# translators sometimes translated the keyword "plural" as well
ICU_PLURAL = re.compile(r"^\{0, *[^,{}]+, *(.*)\}$", re.S)


def unescape(text):
    out, i = [], 0
    while i < len(text):
        c = text[i]
        if c == "\\" and i + 1 < len(text):
            n = text[i + 1]
            out.append({"n": "\n", "t": "\t", "\\": "\\", '"': '"'}.get(n, "\\" + n))
            i += 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def po_quote(text):
    text = text.replace("\\", "\\\\").replace('"', '\\"').replace("\t", "\\t")
    lines = text.split("\n")
    if len(lines) == 1:
        return f'"{text}"'
    parts = [line + "\\n" for line in lines[:-1]]
    if lines[-1]:
        parts.append(lines[-1])
    return '""\n' + "\n".join(f'"{p}"' for p in parts)


def icu_forms(message):
    """{category: text with # as %d} of an ICU plural message, or None."""
    match = ICU_PLURAL.match(message)
    if not match:
        return None
    forms, body, i = {}, match.group(1), 0
    while i < len(body):
        m = re.compile(r"\s*([a-z=0-9]+)\s*\{").match(body, i)
        if not m:
            break
        depth, j = 1, m.end()
        while j < len(body) and depth:
            depth += {"{": 1, "}": -1}.get(body[j], 0)
            j += 1
        forms[m.group(1)] = body[m.end():j - 1].replace("#", "%d")
        i = j
    return forms


def read_catkeys(path):
    lines = path.read_text(encoding="utf-8").splitlines()
    language = lines[0].split("\t")[1]
    entries = []
    for line in lines[1:]:
        fields = line.split("\t")
        if len(fields) != 4:
            continue
        source, context, comment, translation = (unescape(f) for f in fields)
        entries.append((source, context, comment, translation))
    return language, entries


def write_po(path, lang, language, entries, template=False):
    rule, categories = PLURALS.get(lang, PLURALS["default"])
    out = [
        f"# {'Template' if template else language + ' translation'} of CapitalBe.",
        "# Converted from locales/" + (f"{lang}.catkeys" if not template else "en.catkeys")
        + " by tools/catkeys2po.py.",
        "# Distributed under the terms of the MIT license.",
        'msgid ""',
        'msgstr ""',
        '"Project-Id-Version: CapitalBe\\n"',
        f'"Language: {"" if template else lang}\\n"',
        '"MIME-Version: 1.0\\n"',
        '"Content-Type: text/plain; charset=UTF-8\\n"',
        '"Content-Transfer-Encoding: 8bit\\n"',
        f'"Plural-Forms: {rule}\\n"',
        "",
    ]
    for source, context, comment, translation in sorted(entries, key=lambda e: (e[1], e[0])):
        if comment:
            out.append(f"#. {comment}")
        out.append(f"msgctxt {po_quote(context)}")
        forms = icu_forms(source)
        if forms:
            target = icu_forms(translation) or {}
            out.append(f"msgid {po_quote(forms.get('one', forms.get('other', '')))}")
            out.append(f"msgid_plural {po_quote(forms.get('other', ''))}")
            for index, category in enumerate(categories):
                text = "" if template else target.get(category, target.get("other", ""))
                out.append(f"msgstr[{index}] {po_quote(text)}")
        else:
            out.append(f"msgid {po_quote(source)}")
            out.append(f"msgstr {po_quote('' if template else translation)}")
        out.append("")
    path.write_text("\n".join(out), encoding="utf-8")


def parse_po(path):
    """[(msgctxt or None, msgid, msgid_plural or None, [msgstr...])], header first."""
    entries, current, key = [], None, None

    def flush():
        if current is not None and "msgid" in current:
            entries.append(current)

    def unquote(s):
        s = s.strip()[1:-1]
        return unescape(s)

    for line in path.read_text(encoding="utf-8").splitlines() + [""]:
        line = line.strip()
        if not line or line.startswith("#"):
            if not line and current is not None and "msgid" in current and key is not None:
                flush()
                current, key = None, None
            continue
        if line.startswith('"'):
            current[key] = current.get(key, "") + unquote(line)
            continue
        word, _, rest = line.partition(" ")
        if word == "msgctxt" or (word == "msgid" and (current is None or "msgid" in current)):
            if current is not None and "msgid" in current:
                flush()
            current = {}
        if current is None:
            current = {}
        key = word
        current[key] = unquote(rest)
    flush()
    return entries


def write_mo(po_path, mo_path):
    messages = {}
    for e in parse_po(po_path):
        msgid = e["msgid"]
        if "msgid_plural" in e:
            msgid += "\0" + e["msgid_plural"]
            strs = [e[k] for k in sorted((k for k in e if k.startswith("msgstr[")),
                                         key=lambda k: int(k[7:-1]))]
            if not any(strs):
                continue
            msgstr = "\0".join(strs)
        else:
            msgstr = e.get("msgstr", "")
            if not msgstr:
                continue
        if "msgctxt" in e:
            msgid = e["msgctxt"] + "\x04" + msgid
        messages[msgid.encode("utf-8")] = msgstr.encode("utf-8")
    keys = sorted(messages)
    ids = b"".join(k + b"\0" for k in keys)
    strs = b"".join(messages[k] + b"\0" for k in keys)
    count = len(keys)
    header_size = 7 * 4
    ids_table = header_size
    strs_table = ids_table + count * 8
    ids_start = strs_table + count * 8
    strs_start = ids_start + len(ids)
    out = struct.pack("<7I", 0x950412DE, 0, count, ids_table, strs_table, 0, 0)
    offset = 0
    for k in keys:
        out += struct.pack("<2I", len(k), ids_start + offset)
        offset += len(k) + 1
    offset = 0
    for k in keys:
        out += struct.pack("<2I", len(messages[k]), strs_start + offset)
        offset += len(messages[k]) + 1
    mo_path.parent.mkdir(parents=True, exist_ok=True)
    mo_path.write_bytes(out + ids + strs)
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--mo-only", action="store_true", help="only compile the .po files")
    args = parser.parse_args()

    PO_DIR.mkdir(parents=True, exist_ok=True)
    if not args.mo_only:
        for path in sorted(CATKEYS.glob("*.catkeys")):
            lang = path.stem
            language, entries = read_catkeys(path)
            if lang == "en":
                write_po(PO_DIR / f"{DOMAIN}.pot", lang, language, entries, template=True)
            else:
                write_po(PO_DIR / f"{lang}.po", lang, language, entries)
    for po in sorted(PO_DIR.glob("*.po")):
        count = write_mo(po, MO_DIR / po.stem / "LC_MESSAGES" / f"{DOMAIN}.mo")
        print(f"{po.stem}: {count} messages")
    return 0


if __name__ == "__main__":
    sys.exit(main())
