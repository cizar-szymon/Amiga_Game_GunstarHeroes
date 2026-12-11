/* game/btech_game.h – adresy i wzorce zależne od BattleTech (Mega Drive, USA), CRC32 409E5D14
 *
 * Wiedza o kodzie gry (bez bajtów ROM-u poza krótkimi wzorcami do sprawdzenia przed łatką,
 * każdy krótszy niż 14 B – find_rom_bytes.py szuka okien 16 B).
 * Ustalenia: docs/PORTING.md („Ustalenia z ROM-u”). Wspólne dla PC i Amigi.
 */
#ifndef BTECH_GAME_H
#define BTECH_GAME_H

/* Wektor resetu = $200 (kod startowy Segi), SSP = $FFFFFFFC. Wyjątki 2–9 → $20800C (poza ROM-em,
   zestaw deweloperski), Line A/F → $1FE4A (pętla bez końca). */
#define BT_RESET_PC      0x00000200UL

/* Jedyny zapis stałej do A7: $300 `movea.l #$FFFFFFFC,a7` (6 B, w stronie-cieniu $0–$FFF).
   Na Amidze stos gry w Fast RAM (wyjątki Exec pchają ramki na USP, aliasu RAM-u gry nie widzą). */
#define BT_SP_SITE       0x000300UL
#define BT_SP_PAT        { 0x2E, 0x7C, 0xFF, 0xFF, 0xFF, 0xFC }

/* Czekanie N klatek (64 miejsca, lista tools/analysis/bt_find_waits.py):
   `move.l $FFFF0004,d0 ; addq.l #N,d0 ; cmp.l $FFFF0004,d0 ; bgt.b *-6`.
   Łatane 8 B `cmp.l + bgt.b` → `jsr HAL ; nop`: HAL śpi, dopóki d0 > licznik (ze znakiem). */
#define BT_WAIT_PAT      { 0xB0, 0xB9, 0xFF, 0xFF, 0x00, 0x04, 0x6E, 0xF8 }
#define BT_WAIT_LEN      8
#define BT_FRAMECNT      0x0004UL        /* licznik klatek $FFFF0004 (long), przesunięcie w RAM-ie gry */

/* $1637E `tst.b $FFF3E2 ; bne.b *-6` (8 B): czekanie, aż VBlank wyśle zlecone dane do VDP. */
#define BT_FLAG_SITE     0x01637EUL
#define BT_FLAG_PAT      { 0x4A, 0x39, 0xFF, 0xFF, 0xF3, 0xE2, 0x66, 0xF8 }
#define BT_FLAG_F3E2     0xF3E2UL

/* VBlank (wektor $78) = $1FE54: addq.l #1,$FFFF0004 ; jsr $16388 ; rte. HBlank $1FE62 = RTE. */
#define BT_VBLANK        0x0001FE54UL

/* Rozgrywka trwa – miejsce czekania (adres powrotu − 6) w pętli misji $F950: połówki $F960 / $F9C6. */
#define BT_GAME_SITE1    0x0000F960UL
#define BT_GAME_SITE2    0x0000F9C6UL

#endif
