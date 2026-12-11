/* game/gh_lang.h – napisy w innym języku (opcja LANG=PL, Gunstar Heroes 10.12.2026), wspólne dla PC i Amigi.
 *
 * Gra bierze teksty (intro, wybór gracza / broni / etapu, rozmowy, zakończenie) z tabeli 44 adresów 32-bitowych
 * pod GH_LANG_TABLE; interpreter $C580 czyta słowa: znak (font od kafelka $87B4) albo kod $FFFA–$FFFF.
 * Teksty polskie (tools/gh_lang_pl.txt → tools/gen_lang.py → gh_lang_pl.h) idą na koniec lustra ROM-u
 * (ROM 1 MB w oknie 2 MB, gra tam nie sięga), a tabela dostaje ich adresy. Zmiana ROM-u wymaga wyłączonej sumy
 * ($36E, GH_CHK_SITE) – Amiga ma ją wyłączoną zawsze, PC przy LANG.
 */
#ifndef GH_LANG_H
#define GH_LANG_H
#include <string.h>
#include "gh_lang_pl.h"

#define GH_LANG_KEY(i) ((unsigned char)(0xA5 + (i) * 0x3B + ((i) >> 8)))   /* jak key() w tools/gen_lang.py */

static unsigned long gh_lang_fnv(const unsigned char *p, unsigned long n)
{
    unsigned long h = 0x811C9DC5UL;
    while (n--) h = ((h ^ *p++) * 0x01000193UL) & 0xFFFFFFFFUL;
    return h;
}

/* 1 = podmienione; 0 = ROM inny niż oczekiwany albo za mały bufor (nic nie zmienione).
   ROM sprawdzany sumą FNV-1a tabeli adresów (w programie nie ma kopii bajtów ROM-u). */
static int gh_lang_apply_pl(unsigned char *rom, unsigned long rom_alloc)
{
    if (rom_alloc < GH_LANG_BASE + sizeof gh_lang_pl_blob) return 0;
    if (gh_lang_fnv(rom + GH_LANG_TABLE, GH_LANG_N * 4) != GH_LANG_EN_FNV) return 0;
    for (unsigned long i = 0; i < sizeof gh_lang_pl_blob; i++)
        rom[GH_LANG_BASE + i] = (unsigned char)(gh_lang_pl_blob[i] ^ GH_LANG_KEY(i));
    for (int i = 0; i < GH_LANG_N; i++) {
        unsigned char *e = rom + GH_LANG_TABLE + i * 4;
        unsigned long a = GH_LANG_BASE + gh_lang_pl_off[i];
        e[0] = (unsigned char)(a >> 24); e[1] = (unsigned char)(a >> 16); e[2] = (unsigned char)(a >> 8); e[3] = (unsigned char)a;
    }
    return 1;
}
#endif
