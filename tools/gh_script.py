"""Skrypt wejść PC (format `klatka:przycisk+/-`) dla Gunstar Heroes – rozpoznanie gry.
    python tools/gh_script.py WYJSCIE.txt [tryb]
tryb 'stageN' (N = 1-4): wybór etapu na mapie, marsz w prawo z ogniem, skoki, strzał w górę (z US_GODMODE / GODMODE).
tryb 'menu' (domyślnie): Start co 150 klatek od 1000 do 3000, potem chodzenie w prawo z ogniem (B)
i skokami (C) co kilka sekund, A krótko co 600 klatek.
"""
import sys

out = sys.argv[1]
mode = sys.argv[2] if len(sys.argv) > 2 else 'menu'
ev = []

def press(f, b, n=6):
    ev.append((f, b, '+'))
    ev.append((f + n, b, '-'))

if mode == 'menu':
    for f in range(1000, 1951, 150):
        press(f, 'start')
    ev.append((2200, 'right', '+'))
    for f in range(2200, 20000, 20):
        press(f, 'b', 8)
    for f in range(3300, 20000, 240):
        press(f, 'c', 12)
    for f in range(3500, 20000, 600):
        press(f, 'a', 6)
if mode.startswith('stage'):          # stageN: wybór etapu N (1-4) na mapie, potem marsz w prawo z ogniem i skokami
    n = int(mode[5:])
    for f in range(1000, 1951, 150):
        press(f, 'start')
    # etap wybiera opcja STAGE=N (Amiga) / US_STAGE=N (PC): kursor mapy $FFA205, niezależnie od czasu
    ev.append((2200, 'right', '+'))
    for f in range(2200, 60000, 20):
        press(f, 'b', 8)
    for f in range(2300, 60000, 90):
        press(f, 'c', 12)
    for f in range(2500, 60000, 700):
        ev.append((f, 'right', '-')); ev.append((f, 'up', '+'))
        ev.append((f + 60, 'up', '-')); ev.append((f + 60, 'right', '+'))
ev.sort(key=lambda e: e[0])
with open(out, 'w') as fh:
    fh.write(' '.join('%d:%s%s' % e for e in ev))
print(len(ev), 'zdarzeń ->', out)
