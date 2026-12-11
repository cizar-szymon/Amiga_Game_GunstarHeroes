#!/bin/sh
# BattleTech faza 5: test publicznej paczki na Amidze (blokada wzięta wcześniej!).
# sh tools/bt_release_test.sh [cfg]   -> private/bench/rel/
# Publiczny ZIP rozpakowany w ${REL:-Work:Games/BTreltest}, ROM i nagrania dokopiowane z ${SRC:-Work:Games/BattleTech-test} (na Amidze),
# (3.12.2026) Rozpakowanie na dysk (REL), nie do RAM: - nagrania muzyki zajmują 153 MB i przy 7 MB wolnej
# pamięci gra kończyła się zaraz po starcie („NIEZNANA instrukcja uprzywilejowana”).
# Version, bity E, okno startowe z ikony (wbrun; zamknięte breaktask – AmiAgent stop sięga tylko
# procesów z Shella), gra z ikony (ENV:BattleTechAutoPlay) + Esc Esc, gra z Shella + F10 (WarpReport, Esc
# bez wysyłania) + Esc Esc. Pamięć przed / po. Na końcu sprząta RAM:.
cd "$(dirname "$0")/.."
CFG=${1:-C:/amiga-dev/amiagent.cfg}
R="python tools/amiga_remote.py --config $CFG"
V=$(sed -n 's/^#define US_VERSION "\(.*\)"/\1/p' port/amiga/version.h)
S=private/bench/rel; mkdir -p $S
G=${REL:-Work:Games/BTreltest}/BattleTech
GAME="$G/BattleTechNative $G/rom/btech.md bootstart 20000000 2000000000 NODEAD TRACE=none CLUT SOUND=$G/sounds SNDOUT=PAULA"
avail() { $R run "Delete RAM:BattleTech.log QUIET" > /dev/null; $R run "Avail FLUSH" | awk '/^chip/{c=$2} /^fast/{f=$2} END{print c, f}'; }
gone() { for i in $(seq 1 20); do $R titles | grep -q "^BattleTech " || return 0; sleep 1; done; return 1; }
esc2() { $R key esc --window "" > /dev/null; sleep 1; $R key esc --window "" > /dev/null; }

$R run "Delete ${REL:-Work:Games/BTreltest} RAM:BattleTech-#?.zip ALL QUIET" > /dev/null
$R put /c/Workprojects/AmigaGAMES/Diablo/tools/amiga/bin/wbrun RAM:wbrun > /dev/null
$R put /c/Workprojects/AmigaGAMES/Settlers/build/breaktask/breaktask RAM:breaktask > /dev/null
$R run "UnSetEnv BattleTechAutoPlay" > /dev/null
$R put releases/amiga/BattleTech-$V.zip RAM:BattleTech-$V.zip > /dev/null
$R run "UnZip -o RAM:BattleTech-$V.zip -d ${REL:-Work:Games/BTreltest}" | grep -c "inflating" | sed 's/^/rozpakowanych plików: /'
$R run "Copy ${SRC:-Work:Games/BattleTech-test}/rom/btech.md $G/rom/ QUIET" > /dev/null
$R run "Copy ${SRC:-Work:Games/BattleTech-test}/sounds/#? $G/sounds/ QUIET" > /dev/null
echo "przed: $(avail)"
echo "--- Version"; $R run "Version $G/BattleTech FULL" | head -1; $R run "Version $G/BattleTechNative FULL" | head -1
echo "--- bity E"; $R run "List $G/#? LFORMAT %-12N%A" | grep -v "^\[rc"

echo "--- okno startowe z ikony"
$R run "RAM:wbrun $G/BattleTech" > /dev/null; sleep 4
$R titles | grep "settings\|ustawienia"
$R shot "$S/launcher.png" > /dev/null
$R run "RAM:breaktask BattleTech" > /dev/null; sleep 2
$R titles | grep -c "settings\|ustawienia" | sed 's/^/okien startowych po breaktask: /'

echo "--- gra z ikony (AutoPlay) + Esc Esc"
$R run "SetEnv BattleTechAutoPlay 1" > /dev/null
$R run "RAM:wbrun $G/BattleTech" > /dev/null; sleep 20
$R run "UnSetEnv BattleTechAutoPlay" > /dev/null
$R titles | grep "^BattleTech "
esc2; gone && echo "gra zamknięta" || echo "BŁĄD: gra nie zamknięta"
$R get RAM:BattleTech.log "$S/icon.log" > /dev/null; grep "\[ekran\] odśw\|\[ekran\] pomiar\|\[snd\] .*nagrań" "$S/icon.log"
echo "po grze z ikony: $(avail)"

echo "--- gra z Shella + F10"
$R start "$GAME" > /dev/null; sleep 20
$R key f10 --window "" > /dev/null; sleep 8
$R titles | grep "report"
$R run "List $G/user/bug001 LFORMAT %N" | grep -v "^\[rc"
$R key esc --window "BattleTech:" > /dev/null; sleep 3
esc2; gone && echo "gra zamknięta" || echo "BŁĄD: gra nie zamknięta"
$R get RAM:BattleTech.log "$S/shell.log" > /dev/null; grep "\[ekran\] odśw\|\[ekran\] pomiar\|\[bug\]" "$S/shell.log"
$R run "Status" | grep -ci "battletech\|warpreport" | sed 's/^/procesów gry po teście: /'
echo "po grze z Shella: $(avail)"

$R run "Delete ${REL:-Work:Games/BTreltest} RAM:BattleTech-$V.zip RAM:wbrun RAM:breaktask ALL QUIET" > /dev/null
$R run "UnSetEnv BattleTechAutoPlay" > /dev/null
echo "po sprzątaniu: $(avail)"
