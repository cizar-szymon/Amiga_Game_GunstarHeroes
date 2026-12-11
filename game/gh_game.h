/* game/gh_game.h – adresy i wzorce zależne od Gunstar Heroes (Mega Drive, USA), CRC32 B813CF0D
 *
 * Wiedza o kodzie gry (bez bajtów ROM-u poza krótkimi wzorcami do sprawdzenia przed łatką,
 * każdy krótszy niż 14 B – find_rom_bytes.py szuka okien 16 B).
 * Ustalenia: docs/PORTING.md. Wspólne dla PC i Amigi.
 */
#ifndef GH_GAME_H
#define GH_GAME_H

/* Wektor resetu = $200 (kod startowy Segi), SSP = $FFFFFF00; gra nie zapisuje stałej do A7
   (US_PCCOV, scan_cov.py) – zostaje na stosie, z którym ją uruchomiono. Wyjątki → $440–$468 STOP. */
#define GH_RESET_PC      0x00000200UL

/* Suma ROM-u $350–$36E: `bne.w $46C` (4 B, strona-cień) → 2 × nop. */
#define GH_CHK_SITE      0x00036EUL
#define GH_CHK_PAT       { 0x66, 0x00, 0x00, 0xFC }

/* Pętla główna $434: `move.w #$2300,sr ; jsr $2506.l ; bra.b $434` – zadania z kolejki $F720, cała
   logika w VBlanku. `move.w #$2300,sr` (4 B) → `jsr GH_TRAMP.w`; pod GH_TRAMP (nieużywane wektory
   48–63 w stronie-cieniu) `jmp gh_hal_idle_asm.l`. HAL śpi do VBlanku i renderuje. */
#define GH_IDLE_SITE     0x000434UL
#define GH_IDLE_PAT      { 0x46, 0xFC, 0x23, 0x00, 0x4E, 0xB9, 0x00, 0x00, 0x25, 0x06, 0x60, 0xF4 }
#define GH_TRAMP         0x0000C0UL

/* VBlank (wektor $78) = $BB2. Pełna ścieżka kończy się w $C2A `move.b #1,$F704.w` (6 B) → jsr migawka
   (stan linii + HBlank, a6 gry); lekka ścieżka (poprzednia klatka niedokończona) $BEA
   `move.w #$2300,sr ; bsr.w $C88` (8 B) → jsr migawka2 ; nop (stub robi oba rozkazy). */
#define GH_VBLANK        0x00000BB2UL
#define GH_SNAP_SITE     0x000C2AUL
#define GH_SNAP_PAT      { 0x11, 0xFC, 0x00, 0x01, 0xF7, 0x04 }
#define GH_SNAP2_SITE    0x000BEAUL
#define GH_SNAP2_PAT     { 0x46, 0xFC, 0x23, 0x00, 0x61, 0x00, 0x00, 0x98 }
#define GH_SUB_C88       0x000C88UL
#define GH_F704          0xF704UL

/* Dźwięk SMPS 68k: aktualizacja $65600, init $65604 (bra-y 4 B) → rts; komenda $3196 (d0.b, szuka
   miejsca w kolejce $FFF80A–D, Z = 0 po przyjęciu) → jmp gh_snd_asm. Pauza: $FFF807 = $01 / $80. */
#define GH_SND_UPDATE    0x065600UL
#define GH_SND_INIT      0x065604UL
#define GH_SND_ENT_PAT   { 0x4E, 0xFA }
#define GH_SND_CMD       0x003196UL
#define GH_SND_CMD_PAT   { 0x4A, 0x38, 0xF8, 0x0A }
#define GH_SND_PAUSE     0xF807UL

/* DMA kafelków z listy ($1B86): a1 z flagą w górnym bajcie (wołający $1D0A, $1D7C; US_HIADDR + US_CPU020 na PC).
   Pierwsze 3 rozkazy (6 B) → jsr abs.l do wstawki obcinającej a1 do 24 bitów. */
#define GH_DMA_A1_SITE   0x1B86UL
#define GH_DMA_A1_PAT    { 0x32, 0x19, 0x3E, 0x00, 0xE5, 0x5F }

/* Kod kostki (logo Treasure) kopiowany z ROM-u $62F7A do RAM-u $FF2000 ($3F0 B). */
#define GH_RAMCODE_SRC   0x62F7AUL
/* Rasteryzer kostki w RAM-ie ($FFFF2212) zmienia sam siebie ($FFFF2320 move.l/and.l) – na 68060 błędne kafelki.
   Wywołania w źródle kopii (ROM $62F7A+$128) → jsr gh_rast_pair (bus_err_asm.s). Od wydania 0.01 (11.12.2026)
   port nie zawiera kodu rasteryzera: przy starcie kopiuje go z ROM-u gracza ($6318C, $1DA B) do Fast RAM-u
   i zmienia tylko rozkazy samomodyfikacji (gh_rast_build w main_native.c). Bajty ROM-u sprawdzane sumą FNV-1a. */
#define GH_RAST_SITE     0x630A2UL
#define GH_RAST_SITE_FNV 0x7AD03E25UL   /* 16 B: lea $9100.w,a5; bsr $2212; lea $9110.w,a5; bsr $2212 */
#define GH_RAST_SRC      0x6318CUL     /* kod $FFFF2212–$23EB w ROM-ie */
#define GH_RAST_LEN      0x1DAUL
#define GH_RAST_SRC_FNV  0x36C3BDD2UL
/* przesunięcia w kodzie (RAM $2212 + przesunięcie) */
#define GH_RAST_SET_AND1 0x00C     /* $221E move.w #$C59E,$FFFF2320 → st mode; nop */
#define GH_RAST_SET_MOV1 0x020     /* $2232 move.w #$2CC2,$FFFF2320 → sf mode; nop */
#define GH_RAST_SMC      0x10E     /* $2320 move.l d2,(a6)+ ; add.w d5,d3 → bsr.w trampolina */
#define GH_RAST_TEST     0x142     /* $2354 cmpi.w #$2CC2,$FFFF2320 → tst.b mode; nop (dalej bne) */
#define GH_RAST_SET_AND2 0x186     /* $2398 jak $221E */
#define GH_RAST_SET_MOV2 0x19A     /* $23AC jak $2232 */
/* Kostka: $62ED2 trzyma bufor wierzchołków na stosie (lea -$80(a7),a7; lea 4(a7),a1 / a0), a kod w RAM-ie
   ($2058) zapisuje wskaźniki do niego jako słowa ($9104, $9114) i czyta movea.w (→ $FFFFxxxx). Na MD stos jest
   w $FFFFFExx; u nas stos gry w Fast RAM → odczyt przypadkowego RAM-u ($FFFFA7xx), złe kafelki, przepełnienie
   bufora i nadpisany kod (10.12.2026). Bufor przeniesiony do $FFFFFE04 (stary obszar stosu MD, u nas wolny):
   lea 4(a7),a1 → lea $FE04.w,a1 ; lea 4(a7),a0 → lea $FE04.w,a0 (te same 4 B). */
#define GH_CUBE_BUF_A1   0x62EECUL
#define GH_CUBE_BUF_A0   0x62F16UL
/* Zadania pętli głównej czekają, aż VBlank obsłuży zlecenie DMA ($290C ustawia $F754): `tst.b $F754.w ; bne.b *-4`
   (6 B). VBlanki są odkładane do pętli czekania HAL-u, więc bez łatki gra stała po intrze (VBlank 1342, scena $18).
   → jsr gh_wait_f754_asm (sen w HAL-u, dopóki flaga ≠ 0). */
#define GH_WAIT_F754_N     5
#define GH_WAIT_F754_SITES { 0x257EUL, 0x25E4UL, 0x25F4UL, 0x263CUL, 0x2654UL }
#define GH_WAIT_F754_PAT   { 0x4A, 0x38, 0xF7, 0x54, 0x66, 0xFA }

/* Stan gry: scena $FFA284 (słowo, ×4: $0E etap), $FFF705 bit 6 = trwa rozgrywka (pauza możliwa),
   bit 7 = pauza, bit 0 / 1 = gracz 1 / 2. */
#define GH_SCENE         0xA284UL
#define GH_PLAYFLAGS     0xF705UL

#endif
