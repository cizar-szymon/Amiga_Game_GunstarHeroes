"""Profiler: próbki PC z logu gry (Amiga) zsumowane po funkcjach portu i po procedurach gry.

    python tools/pcmap.py LOG [--build port/amiga/native/build] [--top 40]

Wejście:
- LOG – dziennik gry (`LOG=`) z wpisami `[addr] &main=...`, `[pcsample] poza grą PC~$xxxxxxxx: n próbek`
  (kod portu, koszyki 16 B) i `[pcsample] PC~$xxxxxxxx: n próbek` (kod gry 68000, koszyki 32 B, top 10);
- build/GunstarHeroesNative.map – mapa linkera (początek .text każdego pliku .o),
- build/objsyms.txt – `nm -A` plików .o (także funkcje statyczne, których nie ma w programie),
- build.ps1 robi oba pliki przy każdym buildzie. Program musi być z tego samego buildu co log.

Adres w pamięci = adres z linkera + (&main w logu − _main z mapy). Kod portu to jeden hunk .text.
"""
import argparse, bisect, os, re, sys
from collections import defaultdict

ap = argparse.ArgumentParser()
ap.add_argument('log')
ap.add_argument('--build', default='port/amiga/native/build')
ap.add_argument('--top', type=int, default=40)
a = ap.parse_args()

# 1) .text każdego pliku .o z mapy linkera
base = {}
for l in open(os.path.join(a.build, 'GunstarHeroesNative.map'), encoding='latin-1'):
    m = re.match(r'^ \.text\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)', l)
    if m:
        base[os.path.basename(m.group(3))] = int(m.group(1), 16)
    m = re.match(r'^ \.text\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+\S*\((\S+\.o)\)', l)
    if m:
        base[m.group(3)] = int(m.group(1), 16)

# 2) funkcje z plików .o (T/t), adresy w programie
syms = []
for l in open(os.path.join(a.build, 'objsyms.txt'), encoding='latin-1'):
    m = re.match(r'^(\S+?\.o):([0-9a-f]{8}) ([Tt]) (\S+)', l)
    if not m:
        continue
    obj = os.path.basename(m.group(1))
    if obj not in base:
        continue
    syms.append((base[obj] + int(m.group(2), 16), m.group(4).lstrip('_'), obj))
syms.sort()
keys = [s[0] for s in syms]
link_main = next((s[0] for s in syms if s[1] == 'main' and s[2] == 'main_native.o'), None)
if link_main is None:
    sys.exit('brak _main w objsyms.txt')
text_end = max(base.values()) + 0x10000

# 3) log
run_main = None
port, game, tot = defaultdict(int), [], {}
for l in open(a.log, encoding='utf-8', errors='replace'):
    m = re.search(r'\[addr\] &main=(?:0x)?([0-9a-fA-F]+)', l)
    if m:
        run_main = int(m.group(1), 16)
    m = re.search(r'\[pcsample\] poza grą PC~\$([0-9A-F]+): (\d+)', l)
    if m:
        port[int(m.group(1), 16)] += int(m.group(2)); continue
    m = re.search(r'\[pcsample\] PC~\$([0-9A-F]+): (\d+)', l)
    if m:
        game.append((int(m.group(1), 16), int(m.group(2)))); continue
    m = re.search(r'\[pcsample\] VERTB: próbek (\d+): kod gry (\d+), supervisor (\d+), user poza ROM (\d+)', l)
    if m:
        tot = dict(zip(('all', 'game', 'super', 'other'), map(int, m.groups())))
if run_main is None:
    sys.exit('brak [addr] &main= w logu')
delta = run_main - link_main

per_fn, outside = defaultdict(int), defaultdict(int)
for pc, n in port.items():
    la = pc - delta
    i = bisect.bisect_right(keys, la) - 1
    if 0 <= la < text_end and i >= 0:
        per_fn['%s (%s)' % (syms[i][1], syms[i][2])] += n
    else:
        outside['$%08X' % (pc & ~0xFFF)] += n     # system / biblioteki (strony 4 KB)

if tot:
    b = max(tot['game'] + tot['super'] + tot['other'], 1)
    print('próbek od PCFROM %d (z %d): kod gry (68000) %.1f %%, nadzorca %.1f %%, kod portu i system %.1f %%' % (
        b, tot['all'], 100.0 * tot['game'] / b, 100.0 * tot['super'] / b, 100.0 * tot['other'] / b))
sp = sum(port.values())
print('\nkod portu (koszyki 16 B, %d próbek, %% wszystkich próbek):' % sp)
allp = max((tot['game'] + tot['super'] + tot['other']) if tot else sp, 1)   # próbki od PCFROM (bez startu)
for k, n in sorted(per_fn.items(), key=lambda x: -x[1])[:a.top]:
    print('%6d  %5.1f %%  %s' % (n, 100.0 * n / allp, k))
so = sum(outside.values())
if so:
    print('%6d  %5.1f %%  poza programem (system, biblioteki): %s' % (so, 100.0 * so / allp,
          ', '.join('%s %d' % kv for kv in sorted(outside.items(), key=lambda x: -x[1])[:6])))
if game:
    print('\nkod gry 68000 (top 10, koszyki 32 B):')
    for pc, n in game:
        print('%6d  %5.1f %%  $%06X' % (n, 100.0 * n / allp, pc))
