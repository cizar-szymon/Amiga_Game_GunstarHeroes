# Gunstar Heroes na Amigę 68060 (kod 68000 z Mega Drive, sposób C)

@C:/Workprojects/AmigaGAMES/PORTING_PLAN.md
@C:/Workprojects/AmigaGAMES/AmiAgent/AMIAGENT.md

**Zanim zaczniesz, przeczytaj w całości `C:\Workprojects\AmigaGAMES\MegaDrive_PORTING.md`:**
- sprzęt Mega Drive, sposób C pod mmu.library, renderer VDP, dźwięk, F10 i wydanie;
- rozdział 0 „Szybki start”;
- rozdziały 9–13: RoboCop, **Contra (efekty HBlank, `md/hint_sim.c`)**, Ranger X, Streets of Rage 2,
  **wspólne poprawki z BattleTech i SoR2 (13.1 i lista kontrolna 13.3)**.

**Zgłoszenia błędów: `C:\Workprojects\AmigaGAMES\MegaDrive_REPORT.md`** – jeden wspólny sposób dla wszystkich
portów z Mega Drive (F10 → pauza → pliki `bugNNN` → program `WarpReport` na Workbenchu → powrót do gry).
Kod `WarpReport` jest w `C:\Workprojects\AmigaGAMES\MegaDrive_common\WarpReport\`; gra ma jego kopię w swojej szufladzie.

Potem przeczytaj dzienniki poprzednich portów:
- `C:\Workprojects\AmigaGAMES\Battletech\docs\PORTING.md` – **najnowszy port (szósty)**, ma wszystkie poprawki
  wspólnego kodu z rozdziału 13; **stąd kopiuj `md/`, `port/` i narzędzia**;
- `C:\Workprojects\AmigaGAMES\Streets of Rage 2\docs\PORTING.md` – dwóch graczy naraz, okno startowe w dwóch
  kolumnach, ROM USA 60 Hz;
- `C:\Workprojects\AmigaGAMES\Contra\docs\PORTING.md` – **przerwania HBlank z handlerem w RAM-ie** (tak jak tu),
  model linii na PC, `hint_sim.c` na Amidze.

To siódmy port z Mega Drive (po Urban Strike, RoboCopie, Contrze, Ranger X, SoR2 i BattleTech).
**Kopiuj działający kod i zmieniaj tylko to, co zależy od gry.**

Ogólne zasady, sprzęt, maszyny testowe, procedury i wydanie opisuje `PORTING_PLAN.md`. Gdy ten plik mówi coś
innego niż plan, obowiązuje ten plik. Różnicę zapisz w `docs/PORTING.md`, w sekcji „Decyzje”.

### Nazwa wydania (decyzja użytkownika 10.12.2026, `docs/PORTING.md` D1)

- **`GunstarHeroes`**: szuflada i ZIP `GunstarHeroes`, programy `GunstarHeroes` (okno startowe) i `GunstarHeroesNative`
  (gra), teksty `GunstarHeroes_release*.txt`.
- Limit 30 znaków z `.info`: `GunstarHeroes_release_en.txt.info` i `_de` mają 33 – te dwa pliki są w paczce **bez ikon**
  (nazw plików nie skracać: WARP HUB szuka `doc/<szuflada>_release_en.txt`).
- **Klucz WARP HUB:** `gunstarheroes`; w katalogu `NAME` „Gunstar Heroes”.
- **Zgłoszenia:** przedrostek wersji `GunstarHeroes-<v>`. Dopisuje go do `Amiga_GameSerwer/protocol.py` koordynator,
  tylko na słowo użytkownika.
- **Repo (propozycja):** `cizar-szymon/Amiga_Game_GunstarHeroes`.
- **Agent:** nazwa w blokadach `lock.py` to `gunstar`.

---

## Cel

- **Gunstar Heroes (Treasure / Sega, 1993)** z Mega Drive na Amigę z kartą Warp: **68060**, RTG Warpa,
  kod gry 68000 wykonywany **natywnie** (sposób C).
- **ROM USA (NTSC, 60 Hz):** obraz Warpa (HDMI) ma 60 Hz, więc VBlank gry bierze się z odświeżania ekranu przez
  vsync – jak w Contrze, Ranger X, SoR2 i BattleTech.
- **Dwóch graczy naraz** (kooperacja) – jak SoR2.
- **Cel wydajności:** pełne tempo, każda klatka. Gra słynie z dużej liczby sprite'ów, wielkich bossów złożonych
  z wielu sprite'ów, efektów rastrowych (HBlank) i obrotów – **mierz, nie zakładaj**.

---

## ROM (odczytany 10.12.2026)

| Pole | Wartość |
|---|---|
| Plik | `private/ROM/Gunstar Heroes (USA).md` (zwykły BIN mimo rozszerzenia `.md`); skopiuj go pod krótką nazwą bez spacji, np. `private/rom/gunstar.md` (katalog jak w innych portach, `private/rom/`), a oryginał zostaw |
| Rozmiar | 1 048 576 B (**1 MB**), ROM `$000000–$0FFFFF`, RAM `$FF0000–$FFFFFF`, **bez SRAM** |
| Nagłówek | `SEGA GENESIS`, `(C)SEGA 1993.JUN`, nazwa japońska i zagraniczna „GUNSTAR HEROES”, numer `GM MK-01077-00` |
| Region | `U` (USA, NTSC) |
| I/O | `J` (pad 3-przyciskowy); oba porty czytane (`$A10003`, `$A10005`) |
| Suma w nagłówku | `$FD8C`, zgodna z obliczoną; **gra ją liczy** (niżej) |
| CRC32 | `B813CF0D` |
| MD5 | `9a369cfc6355db48677771e345421e0e` |
| SHA-1 | `7721e302555f16e3242ad4a47ed87a1de1882122` |

Do zrobienia: porównać z DAT-em No-Intro (wymaga logowania – zrobi to użytkownik) i zapisać w `docs/PORTING.md`.

**ROM jest prywatny:** tylko w `private/` (w `.gitignore`); nigdy w gicie, w `releases/` ani na publicznym GitHubie.
Pełna paczka z ROM-em (i nagraniami dźwięków) idzie tylko na prywatny serwer RP4 (WARP HUB z kłódką).

### Pierwsze obserwacje (przegląd bajtów 10.12.2026, potwierdź je)

**Start**
- Wektory: SSP `$FFFFFF00`, PC `$200`.
- Kod startowy pod `$200` to standardowy kod Segi (`tst.l $A10008`, `tst.w $A1000C`, zapis TMSS „SEGA”, `move a6,usp`).
  Rejestry `$A10008–$A1000D` muszą zachowywać się jak w poprawce 13.1 #3 (włączenie ≠ reset).
- Pod `$344` gra sprawdza w RAM-ie napis „TREASURE” (`$FF10`/`$FF14`): gdy jest (gorący reset), pomija sumę.

**Wyjątki i przerwania**
- **Wszystkie wyjątki i nieużywane przerwania → `STOP #$2700`** (`$440–$468`): gra staje bez komunikatu.
  Na PC i na Amidze łapać wejście na `$440–$46B` i wypisywać, skąd przyszło (jak `$200` w SoR2).
- TRAP #0–#15 → `$448` (też `STOP`), poziomy 1, 2, 3, 5, 7 → `$444`.
- **HBlank (poziom 4) → `$FFFFEE00` – handler w RAM-ie.** Gra wpisuje tam kod (np. `move.w #$4E73,$EE00.w` =
  samo `RTE` pod `$145A`, gdy efekt wyłączony; włączenie efektów – ustalić). **Gra używa efektów rastrowych:**
  droga Contry – model linii na PC i `md/hint_sim.c` na Amidze; sprawdzić, czy interpreter zna wszystkie
  instrukcje handlerów tej gry (`US_HINTCHECK`). Kod w RAM-ie: `CacheClearU()` po zapisie (Ranger X).
- **VBlank (poziom 6) → `$BB2`:**
  - na początku **pętla czekania na bit VBlank w statusie VDP** (`$BBA`: `move.w $C00004,d0; andi #8; beq`) –
    status musi mieć bit 3 ustawiony w chwili wywołania;
  - opóźnienie `dbra` `$300` razy, gdy bit 6 bajtu `$FF26` (PAL?) – sprawdzić, że przy NTSC pomijane;
  - **bajt `$FFF704`**: ≠ 0 = pełna praca klatki (`$F4C`, `$D36`, `$3066`, `$C36`, `$C88`, `$3630`, `$CCA`, `$FB4`,
    `$12F4`, `$134A`) i na końcu znów `1`; = 0 (poprzednia klatka nie skończona) – tylko `$1416`, `$F9C`, `$C88`.
    Kandydat na uścisk dłoni z pętlą główną (czekanie na klatkę) – ustalić na PC.

**Suma ROM-u pod `$350–$36E`**
- Gra sumuje słowa od `$200` do końca z nagłówka (`$1A4`) i porównuje z `$18E`; różna → `bne.w $46C`.
- **Każda zmiana bajtów ROM-u wymaga wyłączenia sumy** (np. `bne.w $46C` pod `$36E` → `nop`; dotyczy też
  strony-cienia `$0–$FFF`, jak w Ranger X).

**Surowe trafienia** (`rom_scan.py`, liczby na całej binarce – w danych też trafi):

| Rejestr / instrukcja | Trafienia |
|---|---|
| VDP dane / sterowanie | 141 / 128 |
| **licznik HV `$C00008`** | **3** – ustalić po co (efekty w trakcie klatki?) |
| PSG `$C00011` | 14 |
| **RAM Z80** | **31 (zakres 150)** |
| YM2612 `$A04000` | 2 – dźwięk robi raczej **sterownik na Z80** (jak w RoboCopie / Contrze / BattleTech, inaczej niż SoR2) |
| rejestr wersji `$A10001` | 2 |
| żądanie magistrali Z80 / reset Z80 | 43 / 5 |
| `STOP` | 11 (handlery wyjątków) |
| `MOVE #imm,SR` | 60 (surowe) |
| `RTE` | 12 |
| `TAS` | 90 (surowe) |

---

## Jak pracować – w skrócie

1. **Faza 0** według `MegaDrive_PORTING.md`, rozdziały 7 i 9–13.
   - Narzędzia **skopiować z `Battletech\tools\`**: `rom_header.py` (z `PYTHONIOENCODING=utf-8`), `rom_scan.py`,
     `scan_full.py`, `scan_absw.py`, `find_rom_bytes.py`, `compare_ram.py`, `mame_lua/`, `make_uae.py`, `autopad/`
     i `tools/analysis/` (`disasm_start.py`, `find_refs.py`, `find_callers.py`, `scan_cov.py`, `find_state_byte.py`,
     `scan_sp_writes.py`, `scan_060_unimpl.py`, `scan_page0_refs.py`).
   - **Mapę kodu robić z pokrycia wersji PC (`US_PCCOV`)**, nie z Ghidry (headless Ghidra zawiesiła się przy RoboCopie).
2. **Faza 2 (PC):** skopiować `Battletech\md\` i `Battletech\port\pc\` (Musashi + SDL2).
   - Konsola NTSC: rejestr wersji `$A0`, 60 Hz; **model linii włączony** (HBlank).
   - Wzorzec obrazu i RAM-u: **MAME** (`tools/mame_lua/`, `compare_ram.py`) i renderer wzorcowy `md/vdp_ref.c`
     (`US_CHECK_RENDER`, 0 różnic). Na PC nowe bufory wypełniane wzorem `$5A` (13.1 #6).
3. **Faza 3 (Amiga):** skopiować `Battletech\port\amiga\` (`native/`, `launcher/`, `version.h`) i dopasować punkty
   zależne od gry (tabela niżej). Skrypty `patch_*.py` z poprzednich portów pokazują, co zmieniano – nie kopiować
   w ciemno. **Najpierw WinUAE**, potem prawdziwe Amigi – **obie** (13.3: błędy zależne od układu pamięci).
4. **Faza 4–5:** optymalizacja według pomiarów na prawdziwej Amidze, wydanie jak SoR2 / BattleTech
   (`make_release.sh`, `make_zip.py` z bitem E, `push_public.sh` z `public_exclude.txt`, teksty PL/EN/DE,
   ikona z kadru, szuflada WARP, WARP HUB i RP4, kopia `WarpReport` w szufladzie gry).

Każdy krok kończyć sprawdzeniem i wpisem w `docs/PORTING.md`.

Na Amigach: blokady `lock.py` z nazwą `gunstar`; przed startem `titles` / `Status` (nie zatrzymywać programu
użytkownika); po testach `Avail FLUSH` przed i po, różnica 0.

Commity lokalne. Push, WARP HUB i RP4 tylko na prośbę użytkownika.

---

## Faza 0 – rzeczy do ustalenia w tej grze

1. **ROM i repo.** Katalog ma na razie tylko `private/ROM/`.
   - `.gitignore`: `private/`, `build/`, `__pycache__/`, `/*.md` poza `CLAUDE.md` i `README.md`, `*.gen`, `*.bin`,
     a **ROM ma rozszerzenie `.md`** – pilnować, żeby reguły nie wpuściły go do gita (`find_rom_bytes.py --git`).
   - `.gitattributes`: `releases/** -text`.
   - `git init` i pierwszy commit **bez ROM-u**; przed commitem `git status` i `find_rom_bytes.py --git`.
2. **PC:** ROM w Musashi jako konsola NTSC. Zrzuty co 100 klatek: logo Treasure / Segi → tytuł → wybór postaci
   (Red / Blue) i broni → wybór etapu → etap 1. Suma ROM-u przechodzi bez łatek; z łatkami wyłączyć (`$36E`).
3. **Czekanie na klatkę:** kto czeka na `$F704` i gdzie (pętla główna); czy logika idzie co klatkę. Łatka: `jsr`
   do HAL (sen do VBlanku), bez niej gra zjada 100 % CPU. Próbkowanie PC (`[pcsample]`) na Amidze potwierdzi miejsca.
4. **HBlank i licznik HV:** jakie handlery gra wpisuje pod `$FFEE00` (lista, kiedy), co robią (przewijanie,
   paleta, rejestry VDP w trakcie klatki), 3 odczyty licznika HV – po co. Czy `hint_sim.c` z Contry obsłuży
   wszystkie (`US_HINTCHECK`, 0 różnic).
5. **Tryby VDP** (`US_VDPSTATS=1` w długim przebiegu, wszystkie etapy, w tym plansza z kośćmi i walki z bossami):
   H40/H32, V28/V30, przewijanie co linię / 8 linii / 2 kolumny, okno (pasek u góry?), **cień / podświetlenie**,
   rozmiar planów, **liczba sprite'ów na linię** (limit 20, przepełnienie, migotanie). Brakujące rzeczy dopisać
   w `md/vdp_render.c` z kontrolą `US_CHECK_RENDER` i MAME.
6. **DMA:** ile danych gra przesyła w VBlanku (animacje postaci i bossów) – koszt na Amidze.
7. **Skan wykonanego kodu:** zapisy stałej do A7 (`scan_sp_writes.py`), instrukcje uprzywilejowane
   (`MOVE #imm,SR`, `MOVE USP`, `STOP`, `RTE`), `TAS`, `MOVEP`, **kod wykonywany z RAM-u** (HBlank i może więcej),
   pętle opóźniające (PAL `$BD4`), instrukcje, których 060 nie ma (`scan_060_unimpl.py`).
8. **Dwóch graczy i pady:** jak gracz 2 dołącza, tryb gry, menu opcji gry (ustawienie przycisków A/B/C:
   strzał, skok, zmiana broni; tryb strzelania „free / fixed shot”). Okno startowe z akcjami tej gry i klawiszem /
   przyciskiem obok, **dla gracza 1 i gracza 2** – wzór SoR2 (dwie kolumny).
9. **Dźwięk:** sterownik na Z80 (Treasure). Ustalić, jak 68k zleca utwór / efekt (skrzynka w RAM-ie Z80? adres),
   tablicę utworów (muzyka a efekty), próbki PCM (głosy, wybuchy). Wzór drogi A: RoboCop / Contra / BattleTech
   (tykacz czyta i zeruje skrzynkę, nagrania + Paula). Częstotliwość nagrań = NTSC 53 267 Hz (13.1 #5). Sprawdzić,
   czy gra kopiuje sterownik do Z80 od nowa w trakcie gry (13.1 #7).
10. **Rozpoznanie „trwa rozgrywka”** (Esc, F10, nakładki): zmienne RAM (`find_state_byte.py`) albo miejsce
    czekania na klatkę; sprawdzić na wszystkich etapach i dla dwóch graczy.
11. **Ustawienia domyślne po włączeniu** (poziom trudności, życia, opcje) porównać z MAME przed pierwszym wydaniem (13.3).
12. **Decyzje użytkownika** (zapisać w `docs/PORTING.md`):
    - nazwa wydania (rozstrzygnięte: `GunstarHeroes`, D1), ROM USA na ekranie 60 Hz;
    - dźwięk: droga A (nagrania + Paula, jak wszystkie poprzednie porty) czy B (emulacja);
    - sterowanie dla dwóch graczy (SoR2: dwa joysticki, oraz joystick + klawiatura);
    - licencja (poprzednie porty: GPL 2);
    - czy nagrania dźwięków są w paczce publicznej (poprzednie porty: nie).

**Wyjście z fazy 0:** decyzje zaakceptowane, lista kroków w `docs/PORTING.md`.

---

## Punkty zależne od gry w `port/amiga/native` (do znalezienia na nowo)

| Co | BattleTech / SoR2 (wzór) | Gunstar Heroes |
|---|---|---|
| wektor resetu, stos startowy | SoR2 `$208`, SSP 0 | `$200`, SSP `$FFFFFF00` |
| obsługa wyjątków gry | SoR2 `$200` pętla | `$440–$468` `STOP #$2700` – łapać wejście |
| suma kontrolna ROM-u | SoR2 `$348` `beq.w` → `bra.w` | `$36E` `bne.w $46C` → `nop` |
| czekanie na klatkę | według gry | punkt 3 (`$F704`) |
| HBlank | pusty (SoR2, BattleTech) | **handler w RAM-ie `$FFEE00`** – droga Contry (`hint_sim.c`) |
| kod w RAM-ie | Ranger X `$FF7800` | `$FFEE00` i może więcej |
| rozpoznanie „trwa rozgrywka” | według gry | punkt 10 |
| zapisy RAM gry w `main_native.c` | – | **usunąć wszystkie z wzoru** (`grep 0x00FF`, `gram_base[`) |
| dźwięk | GEMS / skrzynka Z80 | sterownik Z80 Treasure (punkt 9) |
| pady | gracz 1 i 2 (SoR2) | gracz 1 i 2 |
| rozmiar ROM-u | 2 MB | **1 MB** |
| teksty (okno, F10, Esc, `$VER`, nazwy plików, WarpReport `GAME=` / `VERSION=`) | `BattleTech`, `BattleTechNative` | `GunstarHeroes`, `GunstarHeroesNative` |
| przełączniki testowe | `ENV:BattleTechAutoPlay` | `ENV:GunstarHeroesAutoPlay` |
| WinUAE | `C:\amiga-dev\winuae\<gra>_*_net.uae` | skopiować (`tools/make_uae.py`), wolumin bez spacji |

---

## Pułapki z poprzednich portów (nie powtarzaj ich)

- **Zrzuty ekranu:** `shot` AmiAgenta na ekranie gry (8 bit) pokazuje błędną zawartość – obraz przez `clutshot`
  (`Diablo\tools\amiga\bin\clutshot`), przy vsync zrzut klatki w chwili wysłania (`DUMPEVERY`).
- **Start i pauza:** Start w grze to pauza; do pomiarów `AUTOSTART` + `AUTOPAD` bez Startów.
- **Amiga i system:** nie wychodzić `longjmp` z wyjątku zadania Exec; pauza nie może wstrzymywać sygnału VBlank;
  kolory 17–19 na pióra 64–66, nakładki w stałych piórach 67/68.
- **Kod w RAM-ie:** po zapisie kodu przez grę `CacheClearU()`, inaczej 68060 wykona stare bajty.
- **Łatki ROM-u:** każda zmiana bajtów wymaga wyłączenia sumy (`$36E`).
- **Wspólny kod:** brać z najnowszego portu (BattleTech) – poprawki 13.1 (`is_md_io`, wysokość ekranu z trybu,
  rejestry `$A10008–$A1000D`, `md_render_pk_forget`, częstotliwość WAV, czyszczenie `s_bh`, restart sterownika).
- **Edycja kodu:** przez Edit albo skrypty `.py` zapisane do pliku (heredoc psuje `\n`).
- **Testy skryptem:** gra testowa w jednej kopii naraz; po teście zamknąć grę i usunąć przełączniki `ENV:` (`UnSetEnv`).
- **Muzyka a efekty:** listę numerów muzyki brać z tablicy w ROM-ie, nie z nagrań; ciągłe dźwięki i ich
  wyłączanie sprawdzić jak w Ranger X 0.03.
- **RP4:** `make_private.sh` bierze najnowszy pełny ZIP **każdej** gry – pełny ZIP w `private/` budować tylko na
  prośbę i mówić o nim koordynatorowi; prywatny opis wysyła koordynator (`private_games.py push`).

---

## Układ katalogów (jak BattleTech / SoR2)

```
Gunstar Heroes\
  CLAUDE.md, README.md, COPYING, .gitignore, .gitattributes (releases/** -text)
  docs/PORTING.md, docs/release/amiga/    stan, decyzje, pomiary; teksty dla graczy PL/EN/DE
  md/                                     kopia z BattleTech (warstwa Mega Drive)
  game/                                   wiedza o kodzie gry (bez bajtów ROM): adresy, łatki (gunstar_game.h)
  port/pc/, port/amiga/native/, port/amiga/launcher/, port/amiga/version.h
  tools/                                  narzędzia z BattleTech
  private/                                ROM/ (rom/), analysis/, sounds/, pełne ZIP-y – nigdy w gicie
  releases/amiga/                         wydanie (faza 5)
```

Nazwa katalogu ma spację. W skryptach `sh` brać ścieżki w cudzysłowy; ścieżki pod Amigę (wolumin WinUAE) bez spacji.

---

## Ryzyka (mierz, nie zgaduj)

- **Efekty HBlank z handlerem w RAM-ie** – na Amidze bez przerwań, przez `hint_sim.c`; handlery Treasure mogą być
  dłuższe niż w Contrze.
- **Dużo sprite'ów i wielkie bossy** (limit na linię, migotanie, koszt renderu), możliwy cień / podświetlenie.
- **Dwóch graczy naraz:** drugi pad, okno startowe dla dwóch (wzór SoR2).
- **Wyjątki gry** kończą się `STOP` bez komunikatu – błędy portu trzeba łapać (`$440–$468`).
- **Prawo:** żadnych bajtów ROM-u w repo publicznym ani w wydaniu (`find_rom_bytes.py --git`, `make_release.sh`,
  `push_public.sh` z `public_exclude.txt`).
