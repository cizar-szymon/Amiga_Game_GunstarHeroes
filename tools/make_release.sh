#!/bin/sh
# Wydanie Gunstar Heroes dla Amigi (po port/amiga/native/build.ps1 i port/amiga/launcher/build.ps1),
# numer z port/amiga/version.h (US_VERSION). Układ (standard portów, PORTING_PLAN faza 5; wzór Ranger X):
#   releases/amiga/GunstarHeroes.info                   ikona szuflady gry (logo WARP)
#   releases/amiga/GunstarHeroes-<v>.zip                publiczny ZIP (w gicie) – bez ROM-u i bez nagrań dźwięków
#   releases/amiga/GunstarHeroes/                       to samo rozpakowane (w gicie, bajt w bajt jak ZIP):
#       GunstarHeroes, GunstarHeroes.info                          okno startowe (główny program, $VER) i jego ikona
#       GunstarHeroesNative                               gra
#       WarpReport                                 wspólny program zgłoszeń błędów (F10)
#       rom/ReadMe.txt, sounds/ReadMe.txt          puste szuflady na ROM i nagrania gracza
#       doc/, doc.info                             opisy PL/EN, historia wydań PL/EN/DE, Install.txt, COPYING
#   private/GunstarHeroes-<v>-full.zip                  to samo + rom/gunstar.md + sounds/ (tylko na tym PC i RP4)
# Nagrania dźwięków gry (Sega) nie są publiczne (decyzja użytkownika).
#   sh tools/make_release.sh [--no-full]
set -e
cd "$(dirname "$0")/.."
V=$(sed -n 's/^#define US_VERSION "\(.*\)"/\1/p' port/amiga/version.h)
[ -n "$V" ] || { echo "US_VERSION not found in port/amiga/version.h" >&2; exit 1; }
FULL=1
for a in "$@"; do case "$a" in --no-full) FULL=0 ;; esac; done
G=GunstarHeroes
P=GunstarHeroes
R=releases/amiga
D=docs/release/amiga
L=port/amiga/launcher/build/GunstarHeroes
N=port/amiga/native/build/GunstarHeroesNative
SND=private/sounds/amiga
ROM=private/rom/gunstar.md

has() { python -c "import sys; sys.exit(0 if sys.argv[2].encode('latin-1') in open(sys.argv[1], 'rb').read() else 1)" "$@"; }
has "$L" "\$VER: $P $V (" || { echo "$L is not $V: port/amiga/launcher/build.ps1 first" >&2; exit 1; }
has "$N" "\$VER: GunstarHeroesNative $V (" || { echo "$N is not $V: port/amiga/native/build.ps1 first" >&2; exit 1; }

# drzewo publiczne od nowa
rm -rf "$R/$G"
mkdir -p "$R/$G/doc" "$R/$G/rom" "$R/$G/sounds"
cp "$L" "$R/$G/$P"
cp port/amiga/launcher/icon/GunstarHeroes.info "$R/$G/$P.info"
cp "$N" "$R/$G/GunstarHeroesNative"
# wspólny program zgłoszeń błędów (F10), MegaDrive_REPORT.md; bez ikony
WR=../MegaDrive_common/WarpReport/build/WarpReport
[ -f "$WR" ] || { echo "$WR missing: build WarpReport first" >&2; exit 1; }
cp "$WR" "$R/$G/WarpReport"
cp "$D/rom_ReadMe.txt" "$R/$G/rom/ReadMe.txt"
cp "$D/sounds_ReadMe.txt" "$R/$G/sounds/ReadMe.txt"
cp "$D/Install.txt" "$D/$P.txt" "$D/${P}_en.txt" "$D/${P}_release.txt" "$D/${P}_release_en.txt" "$D/${P}_release_de.txt" "$R/$G/doc/"
cp COPYING "$R/$G/doc/COPYING"
# obrazki sterowania padem CD32 (przycisk w oknie ustawień, MultiView): python tools/make_pad_picture.py
for l in pl en; do [ -f build/pad/${P}_pad_$l.iff ] || { echo "build/pad/${P}_pad_$l.iff missing: python tools/make_pad_picture.py" >&2; exit 1; }; cp build/pad/${P}_pad_$l.iff "$R/$G/doc/"; done
cp tools/release/icon/warp-drawer.info "$R/$G.info"
python -W ignore::DeprecationWarning tools/make_doc_icon.py "$R/$G/doc.info" --frame tools/release/icon/drawer.png --crop 0 0 46 40 --transparent --drawer --window 430 300 --pos 230 12 >/dev/null
# teksty z ikonami (MultiView); nazwa z .info najwyżej 30 znaków (FFS)
for t in Install.txt:doc_i:72:10 $P.txt:doc_pl:72:80 ${P}_en.txt:doc_en:282:80 ${P}_release.txt:doc_pl:72:150 ${P}_release_en.txt:doc_en:282:150 ${P}_release_de.txt:doc_i:177:150 ${P}_pad_pl.iff:doc_pl:72:220 ${P}_pad_en.iff:doc_en:282:220; do
	IFS=: read -r f pic x y <<EOT
$t
EOT
	if [ $(printf '%s.info' "$f" | wc -c) -gt 30 ]; then echo "  $f: bez ikony (nazwa z .info > 30 znaków)"; continue; fi
	python -W ignore::DeprecationWarning tools/make_doc_icon.py "$R/$G/doc/$f.info" --frame "tools/release/icon/$pic.png" --crop 0 0 36 44 --transparent --project SYS:Utilities/MultiView --pos "$x" "$y" >/dev/null
done

# ZIP: tylko bieżący w releases/, starsze do private/old/
mkdir -p private/old
for f in "$R"/$G-*.zip; do
	[ -e "$f" ] && [ "$f" != "$R/$G-$V.zip" ] && { git rm -q --cached "$f" 2>/dev/null || true; mv "$f" private/old/; }
done
python tools/make_zip.py "$R/$G-$V.zip" "$R" $G $G.info

# test: żadnych bajtów ROM-u w wydaniu publicznym
python tools/find_rom_bytes.py "$ROM" "$R/$G" "$R/$G.info" "$R/$G-$V.zip" || \
	{ echo "bajty ROM-u w wydaniu publicznym - stop" >&2; exit 1; }

if [ "$FULL" = 1 ]; then
	[ -f "$ROM" ] || { echo "$ROM missing: no full package" >&2; exit 1; }
	[ -f "$SND/index.txt" ] || { echo "$SND/index.txt missing: tools/snd_convert_gh.py first" >&2; exit 1; }
	for f in private/$G-*-full.zip; do
		[ -e "$f" ] && [ "$f" != "private/$G-$V-full.zip" ] && mv "$f" private/old/
	done
	ADD="--add $ROM $G/rom/gunstar.md --add $SND/index.txt $G/sounds/index.txt"
	for s in "$SND"/*.snd; do ADD="$ADD --add $s $G/sounds/$(basename "$s")"; done
	python tools/make_zip.py "private/$G-$V-full.zip" "$R" $G $G.info $ADD
fi
ls -l "$R/$G-$V.zip" private/$G-$V-full.zip 2>/dev/null
