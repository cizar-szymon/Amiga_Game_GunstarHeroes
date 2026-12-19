# Gunstar Heroes – port na Amigę 68060 (sposób C)

Dziennik portu: stan, decyzje, ustalenia z ROM-u, pomiary. Ogólny plan: `AmigaGAMES\PORTING_PLAN.md`,
wiedza o Mega Drive: `AmigaGAMES\MegaDrive_PORTING.md`, zasady projektu: `CLAUDE.md`.
Kod skopiowany z BattleTech (`md/`, `port/pc/`, `port/amiga/`, `tools/`, `game/btech_game.h`; BattleTech `33d7598`,
10.12.2026). `port/amiga/`, `game/` i nazwy programów są jeszcze w stanie BattleTech (do dopasowania w fazie 3).

## Stan prac

| Krok | Stan |
|---|---|
| 0.1 ROM w `private/rom/gunstar.md` (kopia `private/ROM/Gunstar Heroes (USA).md`), repo (`git init`, ROM poza gitem, `find_rom_bytes.py --git`: 0 z 297) | ✅ 10.12.2026 |
| 0.2 Wersja PC: ROM USA w Musashi jako konsola NTSC, model linii | ✅ 10.12.2026: SEGA → kostka 3D Treasure → intro → tytuł → menu → wybór broni → wybór etapu → etap 1 (po poprawce `$A11100`, niżej) |
| 0.3 Czekanie na klatkę | ✅ wstępnie: cała gra w VBlanku `$BB2`, pętla główna `$434` wykonuje tylko kolejkę zadań `$F720` (`$2506`, 47 % próbek PC w etapie 1) |
| 0.4 HBlank (handler w RAM-ie `$FFEE00`), licznik HV | ⏳ intro i tytuł rozpoznane (niżej), etap 1 bez HBlanku; pozostałe etapy – pełne przejście; 0 odczytów HV w 12 000 klatek |
| 0.5 Tryby VDP w pełnym przejściu | ⏳ |
| 0.6 DMA w VBlanku | ⏳ |
| 0.7 Skan wykonanego kodu | ⏳ **kod wykonywany z RAM-u i samomodyfikujący** w intro (`$FF2000–$FF23FF`, kostka Treasure) |
| 0.8 Dwóch graczy, pady, menu opcji | ✅ 11.12.2026: okno startowe z dwoma graczami i wyborem napisów; Amiga 2 (użytkownik): gracz 1 klawiatura, gracz 2 joystick w porcie myszy – dołącza przyciskiem 1 w trakcie etapu, sterowanie działa; ⏳ pad CD32 i dwa joysticki nie sprawdzone |
| 0.9 Dźwięk | ✅ rozpoznany: **SMPS 68k** (sekwencer na 68k, Z80 gra tylko DAC), kolejka `$FFF80A`, komendy przez `$3196`; ⏳ nagrania wszystkich numerów (`tools/gh_rec_all.sh`), konwersja, odsłuch |
| 0.10 „Trwa rozgrywka” | ⏳ |
| 0.11 Ustawienia domyślne vs MAME | ⏳ |
| 0.12 Decyzje użytkownika | ✅ 10.12.2026: D1–D5 |
| 3.1 Amiga: start, logo Segi, kostka Treasure, intro | ✅ 10.12.2026 Amiga 2 (Warp 7060): bez zawieszeń do historii (scena `$18`), 3 przebiegi po 75 s; ⏳ tempo (render, niżej), tytuł i etap, zawieszenia i resety (Amigi 1 i 2): przyczyna – dziennik pisany z zadania gry, poprawione 11.12.2026, Amiga 2 10/10 startów bez dźwięku i 10/10 z dźwiękiem; WinUAE |

## ROM

| Pole | Wartość |
|---|---|
| Plik | `private/rom/gunstar.md` (BIN, 1 048 576 B) |
| Nagłówek | `SEGA GENESIS`, `(C)SEGA 1993.JUN`, `GUNSTAR HEROES`, `GM MK-01077-00`, region `U`, I/O `J`, bez SRAM |
| Suma w nagłówku | `$FD8C` = obliczona; gra ją sprawdza (`$350–$36E`) |
| CRC32 / SHA-1 | `B813CF0D` / `7721e302555f16e3242ad4a47ed87a1de1882122` |
| No-Intro | ⏳ porównanie z DAT-em (użytkownik) |

Wektory: SSP `$FFFFFF00`, PC `$200`, wyjątki 2–9 `$44C–$468`, Line A/F i nieużywane `$440`, poziomy 1/2/3/5/7 `$444`,
**HBlank `$FFFFEE00` (RAM)**, **VBlank `$BB2`**, TRAP `$448`.

## Ustalenia z ROM-u (PC, 10.12.2026)

Narzędzia: `tools/gh_script.py` (skrypt wejść: Start co 150 klatek 1000–1950, potem prawo + B, skoki C),
w wersji PC `US_GHFX=1` (okresy HBlanku i zmiany kodu `$FFEE00`), `US_WWATCH=lo-hi` (kto pisze w obszar).

### Wspólny kod: odczyt `$A11100` (Z80 BUSREQ)
- Pierwszy przebieg stał od klatki ~200 w `$3088`: gra po zwolnieniu magistrali (`move.w #0,$A11100`) czeka
  `btst #0,$A11100 / beq`, aż Z80 ją odzyska. `md.c` zwracał zawsze 0 („przyznana”).
- Poprawka `md/md.c`: bit 0 = 0 tylko przy `md.z80_busreq`, inaczej 1. Gry czekające tylko na przyznanie działają
  jak dotąd. **Na Amidze to samo musi zwracać `bus_err.c` / `bus_fast.c`** (faza 3) – i to dotyczy wspólnego kodu
  innych portów tylko wtedy, gdy któraś gra czeka po zwolnieniu (zgłosić koordynatorowi przy fazie 3).

### Start, pętla główna, VBlank
- `$200` standardowy kod Segi; `$344` napis „TREASURE” w `$FF10` (gorący reset) pomija sumę; suma `$350–$36E`
  (`bne.w $46C`); `$3B6` bajt wersji do `$FF26`; czyszczenie RAM, Z80, `jsr $65604` / `$65600` (dźwięk).
- **Pętla główna `$434`: `move #$2300,sr / jsr $2506 / bra $434`.** `$2506` wykonuje kolejkę zadań `$F720`
  (`$F724` wskaźnik, tablica skoków `$252C`); pusta = `rts`. Na Amidze: łatka czekania w tym miejscu
  (gdy kolejka pusta – sen do VBlanku), jak Contra `$3E6`.
- **VBlank `$BB2`:** `move #$2700,sr`, `movem.l d0-d7/a0-a5` (**bez a6** – a6 jest rejestrem globalnym HBlanku),
  czekanie na bit 3 statusu VDP, opóźnienie dla PAL (`$FF26` bit 6), `$1416`, `$F9C`; gdy `$F704 ≠ 0` (poprzednia
  klatka skończona): `$F4C`, `$D36`, `$3066` (pady), **`move #$2300,sr`** i cała logika (`$C36`, `$C88`, `$3630`,
  `$CCA`, `$FB4`, `$12F4`, `$134A`), na końcu `$F704 = 1`. Gdy `$F704 = 0` (spóźniona klatka) – tylko `$1416`,
  `$F9C`, `$C88`. Logika gry działa przy IPL 3 w VBlanku – HBlanki przychodzą w jej trakcie.

### HBlank (`US_GHFX`, 12 000 klatek: intro, tytuł, menu, etap 1)
| Klatki | Ekran | Handler w `$FFEE00` |
|---|---|---|
| 176–369 | intro (SEGA / kostka) | `move #$2700,sr; move.l #$40000010,$C00004; move.w (a6)+,$C00000; rte` – VSRAM A co linię z tabeli **przez a6**; drugi wariant od `$EE18` dla VSRAM B |
| 844–1002 | intro fabularne | dłuższy handler: przypadki z `$F750`, zapisy rejestru 7 (kolor tła), rejestru 2, CRAM (R10 `$1F`, potem 0) |
| 1062–1467 | tytuł (obracane logo) | jak 176–369 (VSRAM co linię przez a6) |
| etap 1 | – | HBlank wyłączony (`$4E73` = `rte`, R0 bit 4 = 0) |

- Handlery wpisuje `$231E` (i `$145A` = samo `rte`). Do `hint_sim.c`: odczyt `(a6)+` wymaga wartości a6 gry w chwili
  migawki (a6 ustawia VBlank i nikt inny go nie rusza – do potwierdzenia).
- Tryby w 12 000 klatkach: przewijanie poziome co 8 linii (382 klatki) i co linię (406), **VS co 2 kolumny w 54
  klatkach**, okno (pasek VITALITY u góry, R18 = `$03`), bez cienia, H32 tylko w klatce startu, 0 odczytów HV.

### Kod w RAM-ie
- `$FF2000–$FF23FF`: kod kostki 3D w intro (1,26 mln instrukcji). Kopiuje go `$62F72`, a potem **sam się zmienia**
  (zapisy z `$FF2232`, `$FF221E`, `$FF23AC`, `$FF2398` w ten sam obszar). Na Amidze: strona `$FF2000–$FF3FFF` bez
  cache, a rasteryzer przeniesiony do kodu portu (niżej, „Amiga – pierwsze uruchomienia”). Poza intro 0 instrukcji
  z RAM-u (poza handlerem HBlanku).

### Dźwięk – SMPS 68k (PC, 10.12.2026)
- To sterownik **SMPS 68k** Segi (ten sam typ co w Sonicu 1): sekwencer i zapisy YM2612 / PSG robi 68k, Z80 ma tylko
  odtwarzacz próbek DAC (wgrywany przez `$250` i `$6629C`, klatki 0 i 104). Na Amidze droga A jak w SoR2 (sterownik
  na 68k), bez czytania RAM-u Z80.
- **Aktualizacja co klatkę:** `$65600` (`jmp $65608`), init `$65604` (`jmp $6627C`). Pamięć sterownika
  `$FFF800–$FFFBFF`: `$FFF809` bieżąca komenda, **kolejka `$FFF80A–$FFF80D`** (4 bajty, priorytety z `$68FAE`),
  ścieżki od `$FFF840` po `$30` B (DAC, 6 FM, 3 PSG, potem ścieżki efektów).
- **Komendy** (`$65BC8`): `$81–$9B` muzyka (27, wskaźniki `$68F42`), `$A0–$DF` efekty (`$65DE6`), `$E0–$F5` próbki
  DAC wprost (głosy; `$A01FFF = id + $A8`, `$A01FF6 = $80`), `$F6–$F9` komendy sterujące (`$F9` = cisza – przy
  starcie i przed etapem; `$F6` przy wyjściu z ekranów; `$F7`, `$F8` – do sprawdzenia: wyciszanie / pauza?),
  `$9C–$9F` i `$80` nic.
- **Jedno miejsce wysyłania:** `$3196` (d0 = numer, szuka wolnego miejsca w kolejce); poza tym `$6876A` – flaga
  `$Ex` w danych utworu wpisuje głos do kolejki (np. `$E3` w muzyce `$81`) – w nagraniu utworu już jest.
- Komendy w 12 000 klatkach (`US_GHSND=1`): muzyka `$93` intro, `$8B` tytuł, `$95` menu / wybór, `$81` etap 1, `$99`;
  efekty `$A2` (strzał, 304×), `$CE`, `$B3`, `$E7`, `$C5`, `$AD`, `$D4`…; głosy `$E2`, `$E3`, `$E7`.
- **Nagrania:** `US_GHREC=katalog US_GHREC_LIST=…` w `port/pc` (klatka 130: gra staje, co klatkę takt Z80/YM
  1/60 s + `$65600` z wyłączonym taktowaniem dźwięku – czas sterownika nie wydłuża nagrania, 60 s = 3600 klatek
  = 3 196 020 próbek, 53 267 Hz). `tools/gh_rec_all.sh` – wszystkie numery, każdy w osobnym procesie →
  `private/sounds/raw/sNN.wav`.
- Na Amidze (faza 3): `$65600`/`$65604` → `rts`, `$3196` → thunk HAL (jak SoR2 `$40192`). Do sprawdzenia: czy gra
  czyta pamięć sterownika poza nim (`US_GHSNDR=1` – odczyty `$FFF800–$FFFBFF` spoza `$65600–$69FFF`).

- **Nagrania (10.12.2026):** 113 numerów, 111 z dźwiękiem (`$9B`, `$F5` – cisza). 22 utwory doszły do limitu 240 s
  (grają w kółko). Po konwersji (`tools/snd_convert_gh.py`, 22 030 Hz, 8 bit) 220 MB; muzyka wczytywana leniwie
  utwór po utworze (`snd_lazy_music`, jak SoR2 117 MB).
- **Pętle muzyki:** tylko `$99` ma pętlę (76,8 s od 109 s). W pozostałych **ścieżki mają pętle różnej długości**
  (utwór `$81`: FM 63,85 s, inna FM 76,37 s, DAC bez pętli) i całość się nie powtarza; dodatkowo stan SMPS nie
  powtarza się co do klatki (akumulator tempa `$FFF801`). Takie utwory grają całe nagranie 240 s w kółko.
  Pętle krótsze niż 15 s (powtarzany takt) odrzucane.
- **Błąd danych muzyki w grze (nie emulacji):** ścieżka DAC utworu `$81` dochodzi do `$F9` (powrót z podprocedury)
  przy pustym stosie (stos ścieżki ma jeden poziom, `+$2C`, wskaźnik `+$0D`) i po ok. 127 s (klatka 7625 nagrania)
  bierze adres ze śmieci (`$82000203`). Kod 68k wykonuje się dokładnie, więc oryginał robi to samo; nagranie zostaje
  wierne. Komendy sekwencera: tablica `$685E6` (`$E0–$FF`), `$F6` skok, `$F7` pętla (liczniki `+$28`), `$F8` wywołanie,
  `$F9` powrót.
- **Odczyty pamięci sterownika poza nim** (`US_GHSNDR=1`, 12 000 klatek): tylko `$3196` (`$FFF80A`, `$FFF80B` – szuka
  wolnego miejsca w kolejce). Na Amidze thunk `$3196` zastępuje kolejkę w całości.

### HBlank na Amidze – `hint_sim.c` (10.12.2026)
- **Dwa handlery** pod `$FFEE00` (kopiowane przez `$22DE` z szablonów, tryb `$F74A` w `$1416`):
  - A: `move.l #$40000010,$C00004 ; move.w (a6)+,$C00000` – VSRAM A z tablicy linia po linii (intro, tytuł);
  - B: R7 / R2 / R4 / R11 / R15, VRAM `$F000` (przewijanie poziome), VSRAM w połowie ekranu, licznik `$F750`, pętle
    opóźniające (`dbra d0,*`) – ekran z napisem (klatki ok. 670–1000).
- **a6** to rejestr globalny handlerów: `$1416` w każdym VBlanku robi `lea $9600.w,a6` (`$9800`, `$984E`), movem VBlanku
  go pomija. `md_hint_a6` = a6 z chwili migawki, zmieniany przez `(a6)+`.
- Interpreter zna teraz także: `move #,sr`, `move.w d0,-(a7)` / `(a7)+,d0`, `move.w #,d0`, `cmpi.w`, `subi.w`,
  `bclr` / `bset #n,d0`, `move.w d0,abs.l`, `move.w #,abs.w`, `tst.b abs.w`, `dbra`, `move.w (a6)+,abs.l`; flagi po
  `move.w abs.w,d0`. Nieznanych rozkazów: 0 w 3000 klatkach (intro, tytuł, menu, etap 1).
- **Przerwanie z linii 224** czeka na `move.w #$2300,sr` VBlanku i wykonuje się z nowym a6 **przed linią 0**
  (`md_hint_last_line`) – bez tego cała tablica przesunięta o wiersz.
- **Migawka na Amidze:** koniec logiki VBlanku `$C2A` (`move.b #1,$F704.w`, 6 B – miejsce na `jsr`) i lekka ścieżka
  `$BEA`. Na PC (`US_HINTCHECK=1`, porównanie z klatką o jedną później, `US_HINTLAG`) zgadzają się linie 0–1; dalej
  różnice w klatkach z efektem: prawdziwa gra zmienia tablicę i paletę w trakcie wyświetlania (logika kończy się ok.
  linii 14 następnej klatki, `US_HINTCHECK=9`). Migawka raz na klatkę tego wyścigu nie odtworzy – efekt w intro
  i tytule przybliżony; na etapie 1 HBlank wyłączony.

### Stan gry
- **Scena** `$FFA284` (słowo, indeks ×4 do tablicy `$CE2` – obsługa sceny wołana z VBlanku `$CCA`): `$01` logo Segi,
  `$06` / `$14` / `$13` historia (intro z napisami, bez wejść od klatki ok. 3000), `$02` tytuł / menu, `$08` / `$0A` wybór broni / etapu, **`$0E` etap** (także demo).
- **`$FFF705`** – flagi rozgrywki: bit 0 gracz 1, bit 1 gracz 2 (`$41` = etap jednego gracza), **bit 6 = pauza
  możliwa (trwa rozgrywka)**, bit 7 = pauza (`$C36`: Start gracza przełącza bit 7 i wysyła `$F807 = $01 / $80` do
  sterownika – wyciszenie). Kandydat na „trwa rozgrywka” (Esc, F10): bit 6 `$F705` (w historii `$F705 = 0`) – do sprawdzenia w demie,
  na mapie wyboru etapu i przy dwóch graczach.

### Demo
- Bez wejść tytuł (ok. klatki 2000–2500) przechodzi w **demo rozgrywki etapu 1** (klatka 2600+, strzały, wybuchy,
  wrogowie) – stała scena do pomiarów na Amidze (jak demo BattleTech).

## Amiga – pierwsze uruchomienia (10.12.2026, Amiga 2)

### Zawieszenie / restart Amigi na kostce Treasure (scena `$48`) – stos gry w Fast RAM
- Objaw: na pierwszej klatce kostki zła zawartość kafelków, przepełnienie bufora kafelków `$FFFF0000–$1FFF`
  (`$912A` = `$FFFF2140`), nadpisany kod w RAM-ie `$FF2000`, potem pętla w śmieciach albo **restart Amigi**
  (niepowtarzalnie). WinUAE też stawał.
- Przyczyna: `$62ED2` robi bufor wierzchołków na stosie (`lea -$80(a7),a7`, `lea 4(a7),a1/a0`), a kod w RAM-ie
  (`$FF2058`) zapisuje wskaźniki do niego **jako słowa** (`move.w a0,$9114.w`, `move.w a1,$9104.w`) i czyta
  `movea.w` – wychodzi `$FFFFxxxx`. Na Mega Drive stos jest w `$FFFFFExx`, więc działa; u nas stos gry jest w Fast RAM
  (`$090Fxxxx`), więc gra czytała przypadkowy RAM gry `$FFFFA7xx`. Wynik zależał od tego, co tam akurat leżało –
  stąd mylące skutki opcji testowych (`RAMNOCACHE`, `RAMNC=0,4000` i zapis stanu „pomagały”, `WRITETHROUGH` nie).
- Jak znalezione: zapis RAM-u i rejestrów przy wejściu do rasteryzera na Amidze (`GHRASTDUMP=`) i na PC
  (`US_RASTDUMP=`), porównanie – RAM przed klatką identyczny, różne `a4`, `d4` i `$9104/$9114` już na wejściu.
- Poprawka (`GH_CUBE_BUF_A1/A0`, `game/gh_game.h`): `lea 4(a7),a1` → `lea $FE04.w,a1` i `lea 4(a7),a0` →
  `lea $FE04.w,a0` (te same 4 B) – bufor w starym obszarze stosu MD, u nas wolnym.
- **Do sprawdzenia w całej grze:** inne miejsca, gdzie gra trzyma adres na stosie w słowie (szukać na PC: zapis
  `move.w An,…` z `An` w obszarze stosu).

### Rasteryzer kostki bez samomodyfikacji
- Kod `$FF2212–$23EB` zmienia rozkaz pod `$FF2320` (`move.l` / `and.l d2,(a6)+`) i czyta go jako dane. Przeniesiony
  do `bus_err_asm.s` (`gh_rast_pair`, tryb w bajcie `_gh_rast_mode`), wołany z `$FF2128` (łatka źródła kopii w ROM-ie
  `GH_RAST_SITE`). Strona `$FF2000–$FF3FFF` zostaje bez cache (reszta kodu kostki i tablica sinusów `$FF3000`).

### Czekanie zadań na `$F754` i VBlanki w trakcie zadań
- Zadania pętli głównej (dekompresja grafiki do `$B600`, `$290C`) czekają `tst.b $F754.w ; bne *-4` (5 miejsc,
  `GH_WAIT_F754_SITES`), aż VBlank obsłuży zlecenie DMA. Przy VBlankach odkładanych do pętli czekania gra stała
  po intrze (VBlank 1342). Łatka: `jsr gh_wait_f754_asm` – sen w HAL-u, dopóki flaga ≠ 0.
- VBlank, gdy `$F704` ≠ 0 i zadanie nie śpi (pętla główna wykonuje zadania), idzie **od razu** (jak na MD; `VBNEST=0`
  wyłącza). Przy `$F704` = 0 (trwa logika) VBlank nie jest liczony (lekka ścieżka MD). Zapas „po 30 tyknięciach”
  wyłączony domyślnie (`VBFALLBACK` włącza).

### Opcje diagnostyczne dodane przy szukaniu (Amiga)
`RAMNOCACHE`, `RAMNC=off,len` (strony RAM-u gry bez cache), `GHA6DUMP=plik` (RAM przy przepełnieniu bufora kafelków),
`GHRASTDUMP=plik` (stan przy rasteryzerze), `NOEXCLOGIC`, `HBROM` (porównanie ROM-u w pulsie, 1 MB – drogie),
`VBNEST=`, `VBDUE=`; na PC `US_RASTDUMP=`, `US_GHSTALE=1`, `US_RAMDUMPAT=`, `US_HIADDR=1`, `US_CPU020=1`.
Pliki diagnostyczne pisane `MODE_OLDFILE` do pliku utworzonego przed startem (przetrwa restart, MegaDrive_PORTING 11).

### Render linia po linii bez drogi wzorcowej (10.12.2026)
- W intro 3/4 renderów szło drogą wzorcową: gra w trakcie klatki zmienia R1 (obraz wył. w pasach, bity 5/4/2 bez
  wpływu na obraz), R7 (tło co linię) i w historii (sceny `$18`, `$4C`) od linii 180 R2 / R4 = 0 (pole tekstu z mapy
  `$0000`).
- `md_render_frame_lines` (`md/vdp_lines.inc`): linie o innej strukturze rysowane jak linia bazowa, potem od nowa
  wzorcem (`md_render_line_ref`); R1 wyrównany na czas renderu, linie bez obrazu tłem; cała klatka bez obrazu = tło;
  tło co linię przez pióro `$FF` zamienione na końcu. Opcje `NOSPLIT`, `NOR1FAST`, `NOBGVAR` (PC `US_NO*`).
- PC `US_CHECK_LINES` 12 000 klatek: 0 różnych pikseli, drogą wzorcową 18 604 → 0 renderów. Amiga 2: VBlanki logiki
  1771 → 2643 na 3000 tyknięć. Procesor dalej 100 % (kopia na ekran `us_copy_rows16`, VDP przez błędy magistrali).

### Błędne klatki w intro (zgłoszenie użytkownika z nagraniem, 10.12.2026)
Wykrywanie: `SHOTSEQ=5` (co 5. pokazana klatka do `RAM:ghseq.bin`), skrypt szuka klatki różnej od obu sąsiadów,
gdy sąsiedzi są równi. Trzy osobne przyczyny:
1. **Ekran pokazywał bufor w trakcie renderu.** Dwa bufory klatki: gdy gra narysowała dwie klatki między tyknięciami,
   druga szła do bufora, który tykacz właśnie wysyłał (plany na całej wysokości bez pasów i pola tekstu, ucięte
   sprite'y – stan przed poprawkami linii). Poprawka: **trzy bufory**, gra rysuje do bufora ani gotowego, ani
   pokazywanego (`g_snap_shown`). 3 przebiegi po 50 s: 0 złych klatek (wcześniej 2–5 na przebieg).
2. **Symulacja HBlanku zmieniała rejestry VDP na stałe.** Lekka ścieżka VBlanku (`$BEA`, VBlank w środku logiki)
   i zaraz pełna (`$C2A`) – druga symulacja zaczynała od stanu końca pierwszej (R2 = R4 = 0, R10 = `$8F`): cały obraz
   z mapy `$0000` (kafelki fontu). Poprawka: `md_hint_frame` przywraca rejestry po symulacji (`md_hint_keep_regs`,
   `HINTREGS` = dawne zachowanie); handler VBlanku gry i tak ustawia je na początku klatki.
3. **Migawka lekkiej ścieżki** pokazywała klatkę z tablicami HBlanku w połowie przebudowy. Teraz symulacja idzie,
   render nie (zostaje poprzednia klatka; `LIGHTRENDER` = dawne zachowanie).
- Wykluczone po drodze: zmiany VDP między migawką a renderem (`[snapgen]` 0), VBlank zagnieżdżony przestawiający port
  VDP (`[vbnest]` 0), przepełnienie stosu gry (najgłębiej 1952 B z 64 KB), sam renderer (`RCHECK=N`: render szybki
  porównany z wzorcem na Amidze – 0 złych w 602 sprawdzeniach), VRAM (plany narysowane wprost z VRAM-u zrzutu dobre).
- Brak belki w scenie historii z niebem (układ z bitem 7, Amiga): pióro tła różnego w liniach (`BGVAR_PEN`) było
  `$FF`, z bitem 7 = „plan wysoki”, więc niskie sprite'y go nie zasłaniały. Teraz `$7F` (pióra 64..127 są tylko
  w klatkach z cieniem, a wtedy tło co linię jest wyłączone). PC `US_CHECK_LINES` 12 000 klatek z `US_HIBIT=1` i bez:
  0 różnych pikseli; Amiga `RCHECK=4`: 0 złych.
- Chmury nad postaciami na pierwszej klatce rozjaśniania sceny „WHERE IS HE?” są też w MAME – zachowanie oryginału.
- Narzędzie: na PC `[lines] paleta różna w liniach` (Gunstar w intro: 0 klatek – jedna paleta na klatkę wystarcza).

### Tempo intra na Amidze 2 (10.12.2026)
Pomiar: `STATS=FULL`, 3000 tyknięć (50 s intra od włączenia), próbkowanie PC (`[pcsample]`, teraz 1024 koszyki po 16 B,
wszystkie wypisane; nazwy funkcji statycznych z plików `.o`).

| Zmiana | render / klatkę | wolne CPU | VBlanki logiki z 3000 |
|---|---|---|---|
| przed (e85d9b4 + poprawki klatek) | 12,3 ms | 5 % | 2642 |
| linie pola tekstu bez wzorca (`line_plane`, `NOSPLITFAST`) | 12,2 ms | 5 % | 2663 |
| pomijanie linii przykrytych potem (obraz wył., pole tekstu; `NOSKIP`) | 11,9 ms | 6 % | 2683 |
| pamięć pola tekstu raz na klatkę (wersje kafelków `md_tile_ver`; `NOSPLITCACHE`) | 10,0 ms | 12 % | 2764 |
| tło co linię w `line_all_fused` zamiast przebiegu po buforze write-through | **9,6 ms** | **14 %** | **2767** |

- Pamięć pola tekstu: przy przebudowie zbiera kafelki widocznych komórek i bloki wierszy mapy; co klatkę porównuje
  rejestry / przewinięcia linii, LUT, wersje tych kafelków i sprawdza, czy żaden sprite nie wchodzi na te linie.
  PC: 96 % linii z pamięci. Próba z kluczem na każdą linię (82 odczyty VRAM i wersji) była droższa niż zysk.
- Każdy krok: PC `US_CHECK_LINES` 12 000 klatek z `US_HIBIT=1` i bez – 0 różnych pikseli; Amiga `RCHECK` – 0 złych.
- Okna po 250 tyknięć: logika 92–100 % poza logo Treasure (50 % przy 34 % wolnego CPU – do sprawdzenia, czy gra tam
  sama liczy co drugą klatkę). Najwięcej czasu: `line_all_fused` 33 %, kopia na kartę `us_copy_rows16` 11,5 %.

### Polskie napisy – opcja `LANG=PL` (prośba użytkownika 10.12.2026)
- Teksty gry (intro, wybór gracza / broni / etapu, opisy broni, rozmowy, zakończenie) to 44 adresy 32-bitowe w tabeli
  `$D73E`; interpreter `$C580` czyta słowa: znak (spacja 0, cyfry 1–10, A–Z `$0B–$24`, `- ? ! , ' .` =
  `$25 $43 $44 $45 $46 $47`, kropka z pauzą `$807B`) albo kod: `$FFFA` pozycja, `$FFFE` nowa linia, `$FFFD` pauza,
  `$FFFC` + adres 32-bitowy = wywołanie funkcji gry, `$FFFB` przewinięcie pola, `$FFFF` koniec.
- Tłumaczenie bez polskich liter (font gry ich nie ma, użytkownik: „nie musi być polskich czcionek”):
  `tools/gh_lang_pl.txt` → `tools/gen_lang.py` (sprawdza długości: pola w grze najwyżej jak najdłuższa linia angielska,
  29 / 23 / 23 znaki; intro i zakończenie wyśrodkowane) → `game/gh_lang_pl.h`. Nazwy broni i postaci po angielsku.
- `game/gh_lang.h`: teksty na koniec lustra ROM-u (`$1F0000`, ROM 1 MB w oknie 2 MB), adresy w tabeli; przed łatką
  sprawdzenie wszystkich 44 adresów angielskich (inny ROM = bez zmian). Suma ROM-u: Amiga ma ją wyłączoną zawsze,
  PC przy `US_LANG=PL`. Opcje: Amiga `LANG=PL`, PC `US_LANG=PL`.
- Sprawdzone: intro na PC i na Amidze 2. Ekrany wyboru i rozmowy w grze – do obejrzenia w grze.
- Do zrobienia: wybór języka w oknie startowym i Tool Types.

### Tempo (do fazy 4)
- Intro (75 s): wolne CPU 0 % od ok. 15 s, logika średnio 3,7 ms na klatkę (w tym `md_hint_frame` 1,3 ms),
  VBlanki odrzucane przy pełnym liczniku (~1150 na 3000 tyknięć). 89 % próbek PC w kodzie portu (render, VDP przez
  błędy magistrali ~205 na klatkę); render linia po linii często drogą wzorcową (356 z 758). Do zmierzenia
  dokładniej (histogram PC portu ma tylko 64 koszyki).
- Pamięć: `Avail FLUSH` przed i po przebiegu – różnica 0 (poza plikiem logu w `RAM:`).

### Zawieszenia i resety na Amidze 1 (11.12.2026)
- Objawy (Amiga 1, A1200 + Warp 1260, demo bez wejścia): gra staje po kilku sekundach (12 VBlanków) albo po ~70 s
  dźwięk się zacina i Amiga sama się restartuje (`Guru LASTALERT`: brak alertu). Ten sam program chodził też
  ponad 19 min bez błędu – zdarza się mniej więcej przy co drugim starcie.
- Stan na żywo (`tools/amiga/taskpeek.c`: zadania, stos zadania, adresy funkcji bibliotek i modułów ROM, `MEM`):
  zadanie gry w trakcie wyjątku VBlank (bit 30 zdjęty z `SigExcept`) czeka w `SysReqHandler` → `WaitPort` → `Wait`;
  na stosie teksty z ROM-u „Software Failure”, „Program failed (error #”, „Wait for disk activity to finish”,
  „Suspend|Reboot”, nazwa programu i liczba `$87000004`. Requester leży pod ekranem gry, więc go nie widać.
- **Przyczyna w porcie:** w `bus_err_asm.s` skoki „oddaj pułapkę staremu `tc_TrapCode`” to `1f`; od 30.11.2026
  pierwsza etykieta `1:` w dół to `rte` we wstawionym `_us_rte_maybe_yield`. Każda pułapka inna niż #8 (albo
  każda poza kodem gry) wykonywała `RTE` z numerem pułapki na wierzchu stosu: SR = 0, PC = numer<<16 | SR – skok
  w przypadkowe miejsce w trybie użytkownika, dalej „Program failed” albo reset. Potwierdzone w deasemblacji binarki.
- Poprawka: osobna etykieta `.Lus_trap_old` (gałęzie `.w`); pułapki oddane systemowi są liczone i zapisywane
  (`g_us_foreign_*`: wektor, PC, SR, czy w kodzie gry) – w pulsie (`obce pulapki …`) i w logu (`[trap]`).
- **Ten sam błąd jest we wszystkich portach z Mega Drive** (Urban Strike, RoboCop, Contra, Ranger X, SoR2,
  BattleTech) – poprawka tylko tu, reszta do decyzji użytkownika / koordynatora.
- ~~Do ustalenia: jaki wyjątek trafia do `tc_TrapCode` i dlaczego tylko na Amidze 1~~ – ustalone niżej (dziennik z zadania gry; błąd był też na Amidze 2).
- **Właściwa przyczyna (Amiga 2, 11.12.2026): dziennik pisany z zadania gry.** Rejestry przy pierwszej pułapce
  oddanej systemowi (wektor 4, PC `$FFA284`) to już kod requestera „Software Failure” (teksty z dos.library w ROM-ie,
  `a6` = IntuitionBase): requester ruszył wcześniej, z alertem **`$87000004` = `AN_AsyncPkt`** („unexpected packet
  received”, dead-end), a pułapka powstała w jego trakcie – `BuildEasyRequestArgs` i część Intuition / gadtools leżą
  w ROM-ie pod `$FF0000–$FFFFFF`, a w kontekście MMU gry ten obszar to RAM gry. Źródło alertu: zadanie gry pisało
  dziennik (`nlog` = `fprintf` + `fflush`, DOS `Write` przez `pr_MsgPort`) z dwóch miejsc – `[fallback]` w
  `sor2_render_now` (pętla czekania HAL-u) i `[hintzero]` w `gh_snap_c` (VBlank gry w wyjątku zadania). Wyjątek VBlank
  w środku `Write` robił drugi `Write` na tym samym porcie (w logu tyknięcie 92: oba wpisy). Stąd przypadkowość i
  zmiany scen w pierwszych sekundach.
- Poprawka: gdy działa tykacz, `nlog` odkłada tekst do bufora w pamięci (64 KB, `Forbid`), a do pliku zapisuje go
  tykacz (`nlog_flush` co 8 tyknięć; po zatrzymaniu tykacza reszta i zapis wprost). Pełny bufor: `[log] utracone wpisy`.
- Wynik (Amiga 2, A4000 + Warp 7060, bez dźwięku, cykle start → 90 s → Ctrl-C): przed poprawką błąd w 1 z 1–5 startów
  (4 serie: requester w cyklu 2 i 1, reset w cyklu 4, requester w cyklu 5); **po poprawce 10 z 10 startów bez pułapek,
  zawieszeń i resetów**, wpisy `[hintzero]` dalej w logu.
- **Z dźwiękiem (Amiga 2, Paula, `SOUND=` z 111 nagraniami, 11.12.2026): 10 z 10 startów po 90 s bez pułapek,
  zawieszeń i resetów.** Ostatni przebieg: 204 dźwięki, 0 przerw Pauli, muzyka na żądanie 2 wczytania (najdłuższe
  460 ms), mikser średnio 281 µs na tyknięcie; tykacz: najdłuższy odstęp 183 ms, 2 odstępy > 50 ms (do sprawdzenia,
  czy przy wczytaniu muzyki). `Avail FLUSH` przed i po 10 przebiegach: bez różnicy. Odsłuch użytkownika: dźwięk gra dobrze, bez zacięć. Do sprawdzenia: dłuższa gra. Testy na Amidze 1 niepotrzebne (decyzja użytkownika 11.12.2026).
- Uwagi do testów: zapisy na `WorkSD:` sprzed twardego resetu przepadają (program wgrany do wiszącej gry zniknął po
  resecie) – wgrywać po resecie i sprawdzać `get` + `cmp`; puls `hb.txt` kasować przed startem (stary puls wygląda
  jak nowy).
- **Do przeniesienia do innych portów z Mega Drive:** zapis dziennika z zadania gry (szczególnie z wyjątku VBlank)
  i błąd `1f` w `bus_err_asm.s`.
- Uruchamianie bez okna startowego wymaga argumentów jak w launcherze: `GunstarHeroesNative <rom> bootstart
  20000000 2000000000 NODEAD TRACE=none CLUT SOUND=<katalog> [HEARTBEAT=plik HBEVERY=10 LOG=plik]`.

### Muzyka nagrana od nowa w działającej grze (zgłoszenie użytkownika 11.12.2026)
- Zgłoszenie: „muzyka w intro gra źle, nie pokrywają się sample, jakby dźwięków było mało” (Amiga 2). Wzorzec: longplay na
  YouTube (dźwięk pobrany `yt-dlp`, tylko do porównania, nie w repo).
- **Nagrania z zatrzymanej gry (`US_GHREC`) były złe:** intro `$93` zgadzało się z grą tylko przez 2–3 s, potem się
  rozjeżdżało (podobieństwo widm 0,2–0,4; gra z efektami i bez nich – 0,8–0,9). Gra woła sterownik `$65600` dokładnie
  raz na klatkę (`$CBE`, `US_GHDRVCNT` – 2000 z 2000 klatek), nie zapisuje pamięci sterownika (`US_GHSND=2`), a
  sterownik czyta poza `$FFF800–$FFFBFF` tylko swoje ścieżki `$FFFC00+` i stos (`US_GHSNDR=2`). Nagranie w klatce 846
  i z taktowanym Z80 / YM w sterowniku (`US_GHREC_CLK=1`) też się rozjeżdżało – dokładny mechanizm nieznany
  (przeplot Z80 i 68k).
- **Nowa droga `US_GHRECG`** (`tools/gh_recg_all.sh` → `private/sounds/rawg`): gra działa normalnie (intro), jej
  komendy dźwięku odrzucane (`US_GHSNDONLY` / `md_sndonly`), w klatce 846 `$F9`, po 30 klatkach numer utworu. Intro
  z filmem: zgodność chromy 0,87 (stare nagranie 0,50, w złym miejscu utworu).
- **Drugi błąd – tempo 2 % za wolne na PC:** w modelu linii rozkaz kończący się za granicą linii dokładał cykle, które
  przepadały, a dźwięk jest taktowany cyklami: 908 próbek na klatkę zamiast 889. Nadwyżka przechodzi teraz na
  następną linię (`US_NOLINECARRY` – stare zachowanie): 887 próbek, rytm jak w filmie (intro 920 / 1604 ms – film
  920 / 1600; tytuł 300 / 900 – 300 / 900; `$95` 420 – 416).
- Konwersja: `private/sounds/raw2` (stare efekty i głosy + nowa muzyka, `rec.log` z `[ghrec]`) →
  `tools/snd_convert_gh.py --raw private/sounds/raw2 --out private/sounds/amiga2`. Krótsze niż poprzednio: `$82` 6,2 s
  (było 14,9), `$8E` 9,6 s (15,5), `$8B` 107 s (było 240 s w kółko). Odsłuch użytkownika na Amidze 2 (`sounds2`): „intro gra dobrze”.
  Efekty i głosy nagrane tą samą drogą (`gh_recg_all.sh 12 private/sounds/rawg A0 … F5`): długości jak wcześniej minus
  ok. 2 % (np. `$A2` 1,85 → 1,78 s), wyjątek `$DF` 1,85 → 3,03 s. Całość: `private/sounds/rawg` → `raw2` →
  `snd_convert_gh.py --out private/sounds/amiga3` (Amiga 2: `sounds3`). Odsłuch użytkownika: dobrze („nie znam jej
  dźwięku dokładnie”).
- **Podmiana (11.12.2026):** `private/sounds/amiga` i `raw` to teraz nowe nagrania (stare w `private/sounds/old/`);
  na Amidze 2 `GunstarHeroes-test/sounds` = nowe, stare w `old/`.

### Profil etapów na Amidze 2 (11.12.2026)
Pomiar: Amiga 2 (A4000 + Warp 7060), dźwięk Paula, `STAGE=N GODMODE AUTOPAD=stageN.txt` (`tools/gh_script.py stageN`:
marsz w prawo z ogniem i skokami), `PCFROM=3000 AUTOQUIT=6600` (próbki PC tylko z etapu, ok. 60 s gry). Nazwy funkcji:
**`tools/pcmap.py LOG`** (mapa linkera `GunstarHeroesNative.map` i symbole plików `.o` `objsyms.txt` – `build.ps1`
robi je przy każdym buildzie; program musi być z tego samego buildu co log).

| Etap | wolne CPU | render / klatkę | kopia na kartę | VBlanki logiki | najwięcej czasu (próbki z etapu) |
|---|---|---|---|---|---|
| 1 | 32 % | 7,4 ms | 1,6 ms | 6345 z 6600 | `line_all_fused` 15 %, `us_copy_rows16` 9 %, sprite'y 7 %, `frame_lines_impl` 6 % |
| 2 | 14 % | 10,2 ms | 1,6 ms | 6340 | `line_all_fused` 29 %, sprite'y 11 %, `us_copy_rows16` 9 %, `cells_update` 6 % |
| 3 | 17 % | 9,6 ms | 1,7 ms | 6340 | `frame_lines_impl` 25 %, `line_a_cached_cols` 10 %, `us_copy_rows16` 9 %, `md_line_capture` 5 % |
| 4 | 19 % | 9,7 ms | 1,6 ms | 6340 | `line_all_fused` 31 %, `us_copy_rows16` 9 %, sprite'y 5 %, `frame_lines_impl` 5 % |

- Kod gry 68000 to tylko 2–3 % próbek, nadzorca (błędy magistrali VDP, pułapki) 7–9 %; reszta to port (render).
- VBlanki logiki: brak ok. 260 z 6600 we wszystkich etapach – pewnie przy starcie (do sprawdzenia od `PCFROM`).
- Etap 3: `frame_lines_impl` 25 % – inny układ planów (przewijanie co linię / kolumny?), do sprawdzenia w pierwszej kolejności.
- **Etap 3 – próba odrzucona (11.12.2026):** plan A przewijany pionowo kolumnami (`vcola`, 10 108 z 16 630 klatek na PC),
  więc bez `line_all_fused`: B + A niski w `line_ba_fused_cols`, A wysoki osobno (`line_a_cached_cols`). Próba:
  `line_all_fused_cols` (jeden przebieg B, A, B wysoki, A wysoki z wierszem A z kolumny). PC `US_CHECK_LINES` + `US_HIBIT`
  9000 klatek: 0 różnych pikseli; **Amiga 2: wolniej** – linie B+A 8,2 ms zamiast 6,5 ms, render 9,9 zamiast 9,6 ms,
  wolne CPU 15 % zamiast 16 %. Przebieg wysokich komórek jest rzadki (tylko linie z nimi), a wspólny przebieg płaci za
  B wysoki i A wysoki w każdej komórce. Kod wycofany. Etap 3 i tak trzyma tempo logiki (6342 z 6600 VBlanków, jak
  inne etapy).
- **Etap 2 (11.12.2026):** jazda w tunelu, przewijanie różne w liniach (PC 9000 klatek: nierówne linie 5042, równe
  przesunięcie obu planów tylko 92). Pomiar „linie z tym samym przewinięciem co w poprzedniej klatce” (klatki bez
  przerysowań komórek): etap 2 średnio 1 z 224, etap 1 – 2, etap 4 – 20, więc zachowywanie linii (zamiast całej klatki)
  nic nie da. Amiga 2 w jeździe (okna 250 tyknięć od 9.): wolne CPU 5–10 %, każda klatka rysowana, logika 99–100 %;
  na klatkę plan B ok. 7,8 ms, sprite'y 3,3 ms, kopia na kartę 1,6 ms.
- **`line_all_fused` – wariant 3 (11.12.2026, prośba użytkownika):** rodzaj komórki planu A jednym bajtem `s_ac_cls`
  (0 pusta, 1 niska pełna, 2 niska z przezroczystymi, 3 wysoka pełna, 4 wysoka z przezroczystymi; ustawiany
  w `ac_render_cell`) zamiast trzech tablic (gcc robił z `ent >> 15` rozkaz `bfextu`); pierwsza niepełna komórka A,
  zawinięcie B i koniec linii osobno, reszta w pętli po całych komórkach na wskaźnikach. Opcja `NOLAF3` / `US_NOLAF3`
  = wariant 2. PC (`US_NTSC=1 US_CHECK_LINES=1`, etapy 1–4 po 9000 klatek i intro 12 000, z `US_HIBIT` i bez):
  0 różnych pikseli. Komórki na etapach (PC): puste 55–60 %, A niska pełna 25–30 %, A niska z maską 1–10 %, wysokie
  do 20 % (etap 2). **Amiga 2, ten sam program, `STAGE=N GODMODE`, `PCFROM=3000 AUTOQUIT=6600`, z dźwiękiem:**

  | Etap | render / klatkę (nowy / `NOLAF3`) | plan B | wolne CPU (okna od 3000. tyknięcia) | `line_all_fused` w próbkach |
  |---|---|---|---|---|
  | 1 | **7,19** / 7,84 ms | 4,01 / 4,79 ms | 26,4 / 23,1 % | 15,0 / 19,1 % |
  | 2 | **9,35** / 10,33 ms | 5,85 / 6,76 ms | 7,3 / 6,9 % | 26,9 / 30,3 % |
  | 4 | **8,25** / 9,53 ms | 5,05 / 6,28 ms | 13,6 / 9,4 % | 22,7 / 30,8 % |

  Logika 99–100 % tyknięć w obu. `Avail FLUSH` po przebiegach bez zmian (różnica przed pierwszym to pliki gry
  w `RAM:` – `ghsnap.bin`, mapa bibliotek). Uwaga: testy PC tej gry wymagają `US_NTSC=1` (bez tego ROM USA
  stoi na ekranie regionu).
- **`line_all_fused` w asemblerze 68060 – próba odrzucona (11.12.2026, decyzja użytkownika: zostaje C):** pętla po
  komórkach w `laf_asm.s` (commit `9bb1203`, cofnięty). Amiga 2, `LAFCHECK`: 63 mln komórek etapów 1, 2, 4 – 0 różnic.
  Render asm / C: etap 1 6,87 / 7,04 ms, etap 2 9,11 / 9,85 ms, etap 4 8,25 / 8,55 ms – zysk na granicy rozrzutu
  przebiegów (ta sama droga C w dwóch pomiarach: 8,25 i 8,55 ms). Koszt pętli jest w pamięci (niewyrównane odczyty
  planów, zapisy do bufora write-through), nie w liczeniu.
- **Wydanie 0.02 (11.12.2026, prośba użytkownika):** szybsze rysowanie etapów (`line_all_fused` wariant 3, w C).
  `make_release.sh`: `GunstarHeroes-0.02.zip` (214 695 B, 0 plików z bajtami ROM-u z 20), pełna paczka
  `private/GunstarHeroes-0.02-full.zip` (183,5 MB); paczki 0.01 w `private/old/`. Testy podstawowe pominięte na słowo
  użytkownika („nie teraz”); sprawdzenie paczki na Amidze 2 niemożliwe (PC bez dostępu do sieci Amigi, WinError 10013). GitHub: `push_public.sh` → `main` `aef163f`
  (286 plików, 0 z bajtami ROM-u), ZIP 0.02 pod `raw.githubusercontent.com` – HTTP 200. RP4: `make_private.sh` +
  `push_private.sh` – gunstarheroes 0.02 (full), 132 pliki, 231 522 905 B, `GunstarHeroesNative 0.02`, serwer działa.
- **Okno startowe `GunstarHeroes` (11.12.2026)** – przerobione z kopii BattleTech: akcje Gunstar (strzał, skok, zmiana
  broni, Start, pauza), ROM `rom/gunstar.md` 1 MB, `GunstarHeroes.prefs`, `ENV:GunstarHeroesAutoPlay`, wersja **0.01**.
  Nowe pole **„Napisy w grze” (English / Polski)** – domyślnie według języka systemu, zapis `LANG=` w prefs, do gry
  `LANG=PL|EN`. Amiga 2: okno otwiera się (zrzut), „Graj” z `LANG=PL`, `CONTROL2=JOY` uruchamia grę z polskim intro.
- **Przyciski pada (sprawdzone na PC, etap 1):** B = strzał, C = skok, A = zmiana broni. Działania okna 4/5/6
  (Z / X / klawisz A; joystick 1 / 2 / oba naraz; pad CD32 czerwony / niebieski / zielony) → B / C / A
  (`sor2_pad_buttons`). Układ zmieniony w menu opcji gry przesuwa funkcje – okno tego nie wie.
- **Dwóch graczy (PC, `US_GHFLAGS=1` – zmiany `$FFF705`):** gra jednego gracza `$41`; Start pada 2 w etapie →
  „SELECT PLAYER” w pasku gracza 2 (bit 1 dalej 0), po wyborze `$43` i gracz 2 gra (zrzuty: strzela, punkty; życie
  dzielone 50/50 jak w oryginale). Na Amidze przycisk 1 joysticka = Start także w etapie, dopóki bit tego gracza
  jest 0 – gracz 2 dołącza samym joystickiem (klawisz `2` = Start gracza 2 dalej działa).
- **Test użytkownika (Amiga 2, 11.12.2026):** okno startowe z ikony, „Graj”, gracz 2 z joystickiem w porcie myszy dołączył
  przyciskiem 1 w etapie i gra („gracz 2 dołączył, działa”).
- **Wydanie 0.01 – przygotowanie (11.12.2026):** teksty `docs/release/amiga` (PL/EN, historia PL/EN/DE, Install, ReadMe
  szuflad), `README.md`, `tools/make_release.sh` dla Gunstar, Esc wszędzie = pytanie i koniec gry (powrót do logo
  z BattleTech niesprawdzony w tej grze). **Kontrola `find_rom_bytes.py` zatrzymała pierwszą paczkę:**
  (1) rasteryzer kostki Treasure przepisany w `bus_err_asm.s` = kod gry (ciąg 193 B jak ROM `$631B4`) – teraz port
  kopiuje go przy starcie z ROM-u gracza (`$6318C`, `$1DA` B, sprawdzenie FNV-1a) do Fast RAM-u i zmienia tylko
  samomodyfikację: 4 zapisy rozkazu → `st` / `sf gh_rast_mode`, odczyt `$2354` → `tst.b`, rozkaz `$2320` + `add.w`
  → `bsr.w` do trampoliny (`gh_rast_build`); wzorzec miejsca wywołania też jako suma; (2) napisy PL: kopia tabeli
  adresów z ROM-u (176 B) → suma FNV-1a, blob zakodowany xorem (kody sterujące jak w ROM-ie). Po zmianach:
  0 plików z bajtami ROM-u (programy, paczka, git). **Test na Amidze 2:** `GHRASTDUMP` (6 wywołań rasteryzera:
  rejestry d0–d7, a0–a6 i 64 KB RAM-u gry na wejściu i wyjściu) stara wersja (kod w asemblerze) = nowa (kopia z ROM-u),
  różnią się tylko `$FF212C–D` (adres `jsr gh_rast_pair` w kopii kodu kostki) i a7 portu. Intro z dźwiękiem i `LANG=PL`
  bez błędów; `Avail FLUSH` przed / po (po usunięciu dziennika z `RAM:`): różnica 0. `Version`: oba programy 0.01.
- **Wydanie 0.01 opublikowane (11.12.2026, prośba użytkownika):** `origin` = `cizar-szymon/Amiga_Game_GunstarHeroes`
  (publiczne), `tools/push_public.sh` – jeden commit `be70e81` na `main` (286 plików, 0 z bajtami ROM-u, bez
  narzędzi z `public_exclude.txt`). WARP HUB: `catalog/games/gunstarheroes.txt` + kafelek z `private/Kafelek.jpeg`
  (repo WarpHub `9b759e1`); automat katalogu: `VERSION 0.01`, 19 plików. **Pełna paczka na RP4 (prośba użytkownika):**
  `private/GunstarHeroes-0.01-full.zip` (183,5 MB, 136 wpisów: program + `rom/gunstar.md` + 112 nagrań `sounds/`),
  `make_private.sh` (opis i kafelek skopiowane z katalogu do `WarpHub-private/games`), `push_private.sh`: na RP4
  132 pliki, 231 519 129 B, SHA-256 ROM-u zgodny, serwer działa. Opis prywatny poprawiony (prośba użytkownika):
  „Pełna paczka: ROM Mega Drive (wersja USA) i nagrania dźwięków gry są dołączone” (PL/EN/DE), `private_games.py
  pull` → zmiana → `push`, potem `make_private.sh` i `push_private.sh`; publiczny opis bez zmian.
- PC: skrypt wejść z pliku to `US_SCRIPT_FILE=plik` (trzeci argument to skrypt w tekście); Start ze skryptu pomijany
  w trakcie rozgrywki (`$FFF705` bit 6, jak `AUTOPAD` na Amidze; `US_SCRIPTSTART=1` – zawsze).
- Błąd statystyki: „paleta+memset” w `[stats] render:` pokazuje sumę zamiast średniej na klatkę (200–850 ms).

## Wydanie 0.03 (18.12.2026): przegląd według listy WARP HUB, pad CD32, klawiatura USB

Przegląd wydania 0.02 (sesja WARP HUB) znalazł cztery rzeczy; poprawione w 0.03, **bez commita i pusha**:

- **Pad CD32 po starcie z okna ustawień** (błąd znany z AvPJaguar 0.14 i Crusadera, `CD32_PAD.md`): okno uruchamia
  grę w tle (`SYS_Asynch`) i przy zamknięciu robiło `SJA_Reinitialize` – gdy zdążyło po grze, cofało port do
  autosense (pad jak joystick: kierunki, czerwony, niebieski). Teraz okno nie oddaje portów, gdy uruchomiło grę
  (`game_started`), a gra w `joy_player()` przy odczycie o innym typie niż wybrany (`CD32` / `JOY`) ustawia port
  ponownie, najwyżej raz na 50 tyknięć; w logu `[exit] joystick / pad CD32: port ustawiony ponownie…` (tylko gdy > 0).
- **Klawiatura USB** (zasada z 13.12.2026): okno ustawień – urządzenie „Klawiatura USB” / „USB keyboard” i trzecia
  linia podpowiedzi (`T_NOTE3`); opisy dla graczy (wymagania, rozdział klawiatury), README.
- **Warp 1240** usunięty z listy kart w README i opisach (gra wymaga 68060). W katalogu WARP HUB `TAGS warp` daje
  dalej grupę Warp 1240 – **do zmiany w pliku gry w katalogu (publicznym i na RP4)**.
- **Bit E w ZIP-ie:** `tools/make_zip.py` miał listę programów z BattleTech, więc `GunstarHeroes`
  i `GunstarHeroesNative` były w ZIP-ie 644. Teraz 755 (sprawdzone w obu ZIP-ach 0.03).

Sprawdzenie: `$VER` obu programów 0.03 (18.12.2026); ZIP publiczny 23 wpisy, 0 plików z bajtami ROM-u; pełny ZIP 136
wpisów. **Amiga 1 (A1200 + Warp 1260), `RAM:GH-test`:** start przez okno ustawień (`GunstarHeroesAutoPlay`) – gra
ruszyła, okno się zamknęło; drugi start wprost z `CONTROL=CD32 LOG=` – typ portu `$10000000` (pad), 0 ponownych
ustawień, bez błędów w logu; `Avail FLUSH` przed / po: różnica tylko o plik logu w `RAM:`. **Nie sprawdzone:**
prawdziwy pad (przyciski po starcie z okna, kilka razy z rzędu), wygląd okna z trzecią linią, `check_release.py`
(dopiero po commicie), Amiga 2.

### Zgłoszenie użytkownika 18.12.2026: „boss na helikopterze, gra bardzo zwalnia” – nie odtworzone

Użytkownik: po etapie 3 (albo na jego końcu) walka z bossem na helikopterze, gra bardzo zwalnia, nie da się grać.
Sceny (PC, `US_STAGE=N US_GODMODE`, `gh_script.py stageN`, kadry co 1500 klatek): etap 3 – od ok. 9000. klatki
końcowa walka z Orange na latającej maszynie; etap 4 – od początku latająca maszyna z działem (do ok. 39 000. klatki).
**Amiga 1 (A1200 + Warp 1260), 0.03, `RAM:GH-test`, Paula, jeden gracz (automat, GODMODE), `AUTOQUIT=13000`:**

| Przebieg | wolne CPU w oknach 250 tyknięć | logika (% tyknięć) | render / klatkę |
|---|---|---|---|
| `STAGE=3` (walka od okna ~36) | 8–26 %, w walce 20–25 % | 99–100 % | 8,9 ms |
| `STAGE=4` (walka cały czas) | 8–21 % | 99–100 % | 8,9 ms |

Czyli z automatem gra trzyma pełne tempo, ale zapas to tylko 8–10 % w najcięższych oknach. Nie sprawdzone, a mogą
zjeść ten zapas: dźwięk AHI, dwóch graczy, inna broń (więcej sprite'ów), długa gra (kilka etapów pod rząd),
etapy po czwartym (`STAGE=` wybiera tylko 1–4). Potrzebne zgłoszenie F10 z chwili zwolnienia (`user/bugNNN`).

**Uzupełnienie 19.12.2026 (zdjęcie użytkownika):** zwolnienie jest w **drugiej części walki z Orange** na końcu etapu 3 –
mała maszyna ze skrzydłami, napis „BOSS'S VITALITY”, maszyna wlatuje w chmury. Pomiar wyżej (`STAGE=3`) objął tylko
mini-bossa z plecakiem odrzutowym na szarym pokładzie (klatki 9000–20 500), a nie tę scenę – **scena z Orange nie jest
zmierzona**. Droga do niej na PC (`US_STAGE=3`): mini-boss z plecakiem (automat „lewo / prawo z ogniem” zabija go ok.
20 500. klatki), potem pokład statku i mini-boss – dźwig z licznikiem życia (2041 → 973, automat staje na 973 od ok.
46 500. klatki i dalej nie przechodzi). Licznika życia nie znalazłem w RAM-ie jako słowa (zrzuty z klatek 42 000
i 55 500: 1093 i 973, także BCD) – pewnie suma części. Do zrobienia: zgłoszenie F10 użytkownika z tej sceny
(`US_BUGBIN` na PC pokaże stan VDP i drogę renderera – podejrzenie: scena wymusza wolną drogę rysowania) albo
skrypt / poke, który przechodzi dźwig.

**Przyczyna i poprawka (19.12.2026, 0.04):** gra użytkownika na Amidze 1 (0.03, `GODMODE`, pad CD32; `bug002`,
`bug003` w `RAM:GH-test/user`, log `play-003.log`): między dwoma F10 w walce z Orange 1576 tyknięć i tylko 248
VBlanków gry (16 % tempa). Log: `[ct] wzorcowo z powodu: … kolumny B 95`, `render na końcu 163905 us`, okna 91–92:
wolne CPU 0 %, logika 38 %. Scena przechyla maszynę **przewijaniem pionowym kolumn planu B** (R11 = `$06`), a
`frame_lines_impl` dla różnych kolumn B oddawał całą klatkę drodze wzorcowej (164 ms). Poprawka `md/vdp_lines.inc`:
`vcolb` – plan B bez pamięci podręcznej, odcinkami kolumn (`line_plane_cols` z `vsram[c*4+2]`, niski i wysoki),
plan A, okno i sprite'y jak zwykle; `md_render_vcolb`, opcja `NOVCOLB` = stara droga, licznik `md_stat_vcolb_frames`.
PC: `US_BUGBIN` na `bug002.bin` i `bug003.bin` – nowa droga użyta, 0 różnych pikseli ze wzorcem; etap 3,
`US_CHECK_LINES` 12 000 klatek – 0 różnych pikseli (bez kolumn B w tym przebiegu). **Nie zmierzone na Amidze**
(automat nie dochodzi do sceny) – czeka na grę użytkownika z 0.04 (`RAM:GH-test`, log `play.log`); sprawdzone
tylko dwie klatki sceny, więc warto jeszcze przebieg z `RCHECK`.
Drugie zgłoszenie (`bug001`, „bańka z sercem nie znika po dotknięciu”) – **to nie błąd** (użytkownik 19.12.2026: bańkę bierze się, kucając i naciskając strzał); wcześniej: nie analizowane, gra szła z `GODMODE`
(życie 100 wpisywane co tyknięcie), sprawdzić bez tej opcji.

**Pomiar 0.04 (19.12.2026, gra użytkownika na Amidze 1, `GODMODE`, pad CD32, log `play004.log`):** `[ct] wzorcowo
z powodu kolumn B 0` (wcześniej 95), render na klatkę 7,7 ms, `render na końcu` 11,6 ms (wcześniej 164 ms).
Walka z Orange (okna 89–108 po 250 tyknięć, do „STAGE CLEAR”): wolne CPU 19–23 %, plan B 5,1 ms, plan A 1,4–1,5 ms,
sprite'y 0,8–0,9 ms, **logika 84–94 % tyknięć** (wcześniej 16 %). Reszta gry 98–100 %. Do zbadania: skąd brak
6–16 % VBlanków logiki przy wolnym CPU (podejrzenie: VBlanki odkładane w czasie renderu – `[ct] VBlanki odłożone`
– albo gra sama nie kończy klatki w tej scenie, jak na konsoli; do sprawdzenia na PC). `bug004` = „STAGE CLEAR” po
walce (bez opisu), `bug005` = ten sam stan, zrzut z nakładką okna zgłoszenia (drugie F10 przy otwartym zgłoszeniu).

**Próby 19.12.2026 (gra użytkownika, Amiga 1, 0.04, `GODMODE`):**
- **`VBDUE=1`** (VBlank w czasie logiki liczony do 1 i dostarczony w pętli czekania, jak Earthworm Jim): logika
  98–100 % tyknięć w całej grze, także w walce z Orange; użytkownik: „tempo jest OK” (pociski znowu jeden za drugim).
  Przyczyna strat przy `VBDUE=0`: logika zaczyna się po renderze portu, więc w ciężkich klatkach następny VBlank
  wpada w trakcie logiki (`$F704` = 0) i przepada jak lekka ścieżka `$BEA`, choć na MD gra by zdążyła.
- **Znikające postacie** („raz ja, raz on”, w walce i na innych etapach; było już w 0.03 przed poprawką kolumn B):
  limity sprite'ów na linię to nie one (`US_NOSPRLIM` na `bug001`–`bug004`: 0–92 pikseli różnicy, żadna postać).
  Podejrzenie: miganie postaci trafionej (gra pokazuje / chowa sprite co klatkę), a `FRAMESKIP=AUTO` pomija ok. 19 %
  klatek obrazu (6207 z 32 422, z tego 4652 „przewidujących”), więc pokazane bywają same „puste” fazy. Próba:
  `VBDUE=1 FRAMESKIP=0` – wynik czeka na użytkownika.

**Znikające postacie – przyczyna i poprawka (19.12.2026, Amiga 1, gra użytkownika z `GODMODE`):**
- `FRAMESKIP=0`: tempo za wolne – w walce z Orange render ~15 ms (B 10, A 2, sprite'y 2, blit 1,6) + logika 3,7 ms > 16,7 ms,
  logika ~40 % tyknięć. Odrzucone.
- Przyczyna: **miganie z oryginału** – postać po trafieniu jest w SAT co drugą klatkę przez kilkadziesiąt klatek
  (pomiar po wczytaniu stanu przed Orange, `FRAMESKIP=0`: komórki sprite'ów na zmianę 144 / 126). Z `GODMODE` gracz jest
  trafiany bez przerwy, więc miga stale. `FRAMESKIP=AUTO` pokazuje zwykle co drugą klatkę → często sama faza „schowana”.
  Zgłoszenia `bug008`, `bug009`: na ekranie Amigi brak gracza, a stan VDP z chwili F10 narysowany na PC (wzorzec i szybka
  droga, 0 różnic) go ma – renderer nie gubi postaci.
- Próby: (1) wymuszony render klatki drugiej parzystości – logika w walce 98 → 83–87 % („wolno, ale grywalne”, bez znikania);
  (2) **`FSKIPPAR=N`: po N renderach tej samej parzystości kolejna klatka tej parzystości pominięta** (nic nie kosztuje):
  N = 2 – tempo dobre, ale boss nadal często znikał; **N = 1 (domyślnie)** – kolejne pokazane klatki zawsze na zmianę
  parzystości, logika 98–100 % w całej walce, użytkownik: „jest ok”. (3) `FSKIPSPR` (pominięcie klatki z ubytkiem
  sprite'ów ≥ 25 % względem ostatnio narysowanej) – próg za wysoki na miganie (126/144), 32 pominięcia; wyłączone (0).
- Log: `[frameskip] parzystość …`, pierścień komórek sprite'ów ostatnich 256 migawek (`*` = narysowana) przy wyjściu i F10.

**Zapis / wczytanie stanu do testów (19.12.2026):** `STATESAVE=plik` (F9 zapisuje przy najbliższym obrocie pętli głównej
`$434` w etapie), `STATELOAD=plik` (wczytanie zaraz po starcie, bez intra i wyboru etapu, w obrocie pętli głównej o tej
samej głębokości stosu). Zawartość: RAM gry, `md.vdp`, RAM Z80, wirtualny SR/USP i stos gry nad ramką `gh_hal_idle_c`
(68 B: rejestry z `movem` trampoliny + adres powrotu do pętli głównej). Stos gry ma przy każdym starcie inny adres –
długie słowa wskazujące w stary stos są przesuwane (dotąd 0). Muzyka zostaje ta, która grała. Sprawdzone na Amidze 1:
zapis przed Orange (`orange.bin`), wczytanie i gra dalej. Bez F9 klawisz zostaje przełącznikiem pamięci planu B.

**Pauza sama się włączała (19.12.2026, pad CD32):** podejrzenie złych odczytów `ReadJoyPort`. Odczyt pada bez typu pada
(inny niż `GAMECTLR` / `NOTAVAIL`) albo ze wszystkimi 7 przyciskami naraz – przyciski z poprzedniego odczytu; Start
i pauza (żółty) liczą się po dwóch odczytach z rzędu. Log: `[pad] pauza z pada …`, `[pad] Start z pada …` (z surowym
odczytem), `[key] pauza z klawiatury`, przy wyjściu `[exit] pad CD32: złych odczytów …`. Do sprawdzenia w grze.

**Droga wzorcowa w grach użytkownika (19.12.2026):** po poprawce kolumn B we wszystkich logach (0.04: `play004`–`play012`,
etap 3 z walką z Orange, automaty etapów 3 i 4) `[ct] wzorcowo z powodu` = 0 we wszystkich powodach. Pozostałe etapy
(od 5) niesprawdzone. Skan ROM-u na `$8Bxx` (rejestr 11) nic nie daje – gra pisze rejestry z kopii w RAM-ie (`$F4C`).

**Obrazek pada CD32 (decyzja użytkownika 19.12.2026, wzór AvPJaguar):** `docs/pad/pad.html` → `python
tools/make_pad_picture.py` → `build/pad/GunstarHeroes_pad_<pl|en>.iff` (Chrome bez okna, 800×600 rysowane w skali 0,75 =
600×450, 256 kolorów, ILBM ByteRun1). W oknie ustawień przycisk „Pad CD32...” / „CD32 pad...” obok „Domyślne” (ten sam
wiersz – wysokość okna bez zmian) otwiera `SYS:Utilities/MultiView PROGDIR:doc/GunstarHeroes_pad_<pl|en>.iff`;
brak pliku albo MultiView – okienko z komunikatem. Wydanie kopiuje oba IFF do `doc/` z ikonami (nazwa z `.info` 29 znaków).
Amiga 1: okno ustawień z przyciskiem i obrazek w MultiView sprawdzone (MultiView otwiera własny ekran przy 256 kolorach
na Workbenchu 16-bit). Kliknięcia przycisku nie da się sprawdzić AmiAgentem.
**Okno ustawień a 640×480 (19.12.2026):** wysokość 21·fh + ~165 px, szerokość ~476 px + najdłuższa nazwa akcji. Amiga 1
(czcionka ~11 px): 548×395. Mieści się do czcionki 15 px; zakładek dla większych czcionek nie robimy (decyzja użytkownika).

## Decyzje

- D1 (10.12.2026, użytkownik): nazwa wydania **`GunstarHeroes`** (zamiast proponowanego `Gunstar`): szuflada i ZIP
  `GunstarHeroes`, programy `GunstarHeroes` (okno startowe) i `GunstarHeroesNative` (gra), teksty
  `GunstarHeroes_release*.txt`, klucz WARP HUB `gunstarheroes`, przedrostek zgłoszeń `GunstarHeroes-<v>`.
  Limit 30 znaków (FFS, z `.info`): `GunstarHeroes_release.txt.info` = 30 (ikona jest), `GunstarHeroes_release_en.txt.info`
  i `_de` = 33 – **te dwa pliki bez ikon** (skrypt wydania pomija ikonę za długiej nazwy; WARP HUB szuka
  `doc/<szuflada>_release_en.txt`, więc nazwy plików muszą tak zostać). Pozostałe nazwy mieszczą się
  (`GunstarHeroesNative.info` 24, `GunstarHeroes_dev_en.txt.info` 29).
- D2 (10.12.2026, użytkownik): ROM USA, NTSC 60 Hz, VBlank gry z vsync ekranu Warpa (jak SoR2 / BattleTech) – przyjęte
  w CLAUDE.md, użytkownik nie zgłosił zmian.
- D3 (10.12.2026, użytkownik): **dźwięk drogą A** – nagrania + Paula.
- D4 (10.12.2026, użytkownik): **dwóch graczy jak SoR2** – `CONTROL=` / `CONTROL2=`, dwa joysticki albo joystick +
  klawiatura, okno startowe w dwóch kolumnach z nazwami akcji Gunstar Heroes.
- D5 (10.12.2026, użytkownik): licencja **GPL 2**; **nagrania dźwięków tylko w pełnej paczce** (`private/` → RP4),
  w publicznym ZIP-ie pusta szuflada `sounds/` z `ReadMe.txt`.
