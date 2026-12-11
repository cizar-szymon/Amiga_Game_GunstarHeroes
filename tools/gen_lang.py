#!/usr/bin/env python3
"""gen_lang.py – napisy w innym języku dla Gunstar Heroes (opcja LANG=PL).

Czyta tools/gh_lang_pl.txt, koduje teksty w formacie gry (słowo na znak, kody $FFFA–$FFFF), sprawdza długości linii,
wyśrodkowuje linie intra / zakończenia i zapisuje game/gh_lang_pl.h: blob tekstów (od adresu GH_LANG_BASE w lustrze
ROM-u) i listę (pozycja tabeli, adres angielskiego tekstu do sprawdzenia, przesunięcie w blobie).

Bez bajtów ROM-u: adresy angielskich tekstów (ADR_EN) to tylko liczby do sprawdzenia, że łatamy właściwy ROM.

Użycie: python tools/gen_lang.py [tools/gh_lang_pl.txt] [game/gh_lang_pl.h]
"""
import re
import sys
import os

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "gh_lang_pl.txt")
DST = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "..", "game", "gh_lang_pl.h")

# Adresy tekstów w tabeli $D73E (44 pozycje po 4 B), ROM USA B813CF0D.
TABLE = 0xD73E
ADR_EN = [0xD7EE, 0xDC94, 0xD7EE, 0xD88C, 0xD954, 0xDA94, 0xDACE, 0xDB42, 0xDBBC, 0xDC34, 0xE28C, 0xE4AC,
          0xE5B6, 0xE610, 0xDCCC, 0xDD18, 0xDD5C, 0xDDA4, 0xDDEE, 0xDE22, 0xDE7A, 0xDEF2, 0xDF62, 0xDFF4,
          0xE066, 0xE08A, 0xE12E, 0xE236, 0xE236, 0xE66A, 0xE698, 0xE6CC, 0xE724, 0xE786, 0xE7E0, 0xE82E,
          0xE894, 0xE8F4, 0xE952, 0xE964, 0xE9C0, 0xEA30, 0xEAEA, 0xEB28]
BASE = 0x1F0000            # koniec lustra ROM-u (1 MB ROM w oknie 2 MB)
# Najdłuższa linia angielska (bez spacji na końcu) w polach tekstu gry – kolumna POS/NL & $7F.
FIELD_MAX = {0x10: 29, 0x16: 23, 0x1C: 23}
SCREEN_COLS = 40

CHARS = {' ': 0x0000, '-': 0x0025, '?': 0x0043, '!': 0x0044, ',': 0x0045, "'": 0x0046, '.': 0x0047, '~': 0x807B}
for i in range(10):
    CHARS[str(i)] = 1 + i
for i in range(26):
    CHARS[chr(65 + i)] = 0x0B + i

TOK = re.compile(r"\{([A-Z]+)(?: ([0-9A-F]+))?\}|([^{}])")


def parse(text):
    out = []
    for m in TOK.finditer(text):
        if m.group(3) is not None:
            c = m.group(3)
            if c not in CHARS:
                raise SystemExit("znak spoza fontu gry: %r w %r" % (c, text))
            out.append(("c", c))
        else:
            out.append((m.group(1), int(m.group(2), 16) if m.group(2) else None))
    return out


def lines_of(toks):
    """Linie (kod POS/NL, wartość, tekst) w kolejności."""
    res, cur = [], None
    for t, v in toks:
        if t in ("POS", "NL"):
            cur = [t, v, ""]
            res.append(cur)
        elif t == "c" and cur is not None:
            cur[2] += v
    return res


def check_and_center(n, toks):
    ls = lines_of(toks)
    intro = [l for l in ls if l[1] < 0x1000]
    if intro:
        width = max(len(l[2].rstrip()) for l in intro)
        if width > SCREEN_COLS - 2:
            raise SystemExit("%02d: linia intra za długa (%d)" % (n, width))
        col = (SCREEN_COLS - width + 1) // 2
        for i, (t, v) in enumerate(toks):
            if t in ("POS", "NL") and v < 0x1000:
                toks[i] = (t, (v & 0xFF00) | (col * 2))
    for t, v, s in ls:
        if v >= 0x1000:
            lim = FIELD_MAX.get(v & 0x7F)
            if lim is None:
                raise SystemExit("%02d: nieznana kolumna pola %04X" % (n, v))
            if len(s.rstrip()) > lim:
                raise SystemExit("%02d: linia za długa (%d > %d): %r" % (n, len(s.rstrip()), lim, s))
    return toks


def encode(toks, marks, n):
    w = []
    for t, v in toks:
        if t == "c":
            w.append(CHARS[v])
        elif t in ("POS", "NL", "WAIT"):
            w += [{"POS": 0xFFFA, "NL": 0xFFFE, "WAIT": 0xFFFD}[t], v]
        elif t == "CALL":
            w += [0xFFFC, v >> 16, v & 0xFFFF]
        elif t == "FB":
            w.append(0xFFFB)
        elif t == "END":
            w.append(0xFFFF)
        elif t == "MARK":
            marks[int("%X" % v)] = len(w) * 2      # numer pozycji dziesiętnie ({MARK 36})
        else:
            raise SystemExit("%02d: nieznany kod {%s}" % (n, t))
    if not w or w[-1] != 0xFFFF:
        raise SystemExit("%02d: brak {END}" % n)
    return w


def fnv1a(b):
    h = 0x811C9DC5
    for c in b:
        h = ((h ^ c) * 0x01000193) & 0xFFFFFFFF
    return h


def key(i):
    """klucz xora bloba – ten sam co GH_LANG_KEY w game/gh_lang.h"""
    return (0xA5 + i * 0x3B + (i >> 8)) & 0xFF


def main():
    entries = {}
    for ln in open(SRC, encoding="utf-8"):
        ln = ln.rstrip("\n")
        if not ln or ln.startswith("#"):
            continue
        n, text = ln.split("|", 1)
        entries[int(n)] = text
    blob, offs = [], {}
    for n in sorted(entries):
        toks = check_and_center(n, parse(entries[n]))
        marks = {}
        w = encode(toks, marks, n)
        offs[n] = len(blob) * 2
        for m, o in marks.items():
            offs[m] = offs[n] + o
        blob += w
    # pozycje o tym samym adresie angielskim dostają ten sam tekst
    for n in range(len(ADR_EN)):
        if n not in offs:
            same = [k for k in offs if ADR_EN[k] == ADR_EN[n]]
            if not same:
                raise SystemExit("pozycja %02d bez tłumaczenia" % n)
            offs[n] = offs[same[0]]
    data = b"".join(x.to_bytes(2, "big") for x in blob)
    with open(DST, "w", encoding="utf-8", newline="\n") as f:
        f.write("/* game/gh_lang_pl.h – WYGENEROWANE przez tools/gen_lang.py z tools/gh_lang_pl.txt, nie edytować. */\n")
        f.write("#ifndef GH_LANG_PL_H\n#define GH_LANG_PL_H\n")
        f.write("#define GH_LANG_TABLE 0x%06XUL   /* tabela adresów tekstów (32 bity) */\n" % TABLE)
        f.write("#define GH_LANG_BASE  0x%06XUL   /* teksty w lustrze ROM-u */\n" % BASE)
        f.write("#define GH_LANG_N     %d\n" % len(ADR_EN))
        # Wydanie 0.01 (11.12.2026): w programie nie ma kopii tabeli adresów z ROM-u (176 B jak w ROM-ie –
        # tools/find_rom_bytes.py), tylko jej suma FNV-1a; blob zakodowany xorem (kody sterujące tekstu są
        # takie jak w ROM-ie, więc całe ciągi pasowały do ROM-u bajt w bajt). Dekodowanie: gh_lang.h.
        tbl = b"".join(a.to_bytes(4, "big") for a in ADR_EN)
        f.write("#define GH_LANG_EN_FNV 0x%08XUL   /* FNV-1a tabeli adresów angielskich tekstów */\n" % fnv1a(tbl))
        f.write("static const unsigned short gh_lang_pl_off[GH_LANG_N] = {\n")
        for i in range(0, len(ADR_EN), 8):
            f.write("    " + ", ".join("%d" % offs[k] for k in range(i, min(i + 8, len(ADR_EN)))) + ",\n")
        data = bytes(c ^ key(i) for i, c in enumerate(data))
        f.write("};\nstatic const unsigned char gh_lang_pl_blob[%d] = {   /* zakodowany: bajt ^ GH_LANG_KEY(i) */\n" % len(data))
        for i in range(0, len(data), 16):
            f.write("    " + ", ".join("0x%02X" % c for c in data[i:i + 16]) + ",\n")
        f.write("};\n#endif\n")
    print("pozycji %d, blob %d B -> %s" % (len(ADR_EN), len(data), DST))


main()
