/* md/vdp_ref.c – renderer wzorcowy VDP linia po linii (Contra Hard Corps, 1.12.2026).
 *
 * Prosty i wolny (piksel po pikselu), ma być wierny sprzętowi – według niego
 * sprawdzamy szybkie renderery. Każda linia rysowana ze swoim stanem
 * (md_line_state_t: rejestry, VSRAM, CRAM, przewinięcie poziome), VRAM wspólna.
 *
 * Obsługuje: H40 / H32, plany A, B o rozmiarach z R16, przewijanie poziome całością /
 * co 8 linii / co linię (R11 bity 1–0, w md_line_capture), pionowe całością / co
 * 2 kolumny (R11 bit 2), okno (R3, R17, R18), sprite'y z listy (limit sprite'ów
 * i pikseli na linię, maskowanie X = 0, wcześniejszy na wierzchu, jedna warstwa
 * sprite'ów z priorytetem piksela), priorytety, cień / podświetlenie (R12 bit 3),
 * wyłączony obraz (R1 bit 6 = 0 → kolor tła).
 * Nie obsługuje: przeplotu (R12 bity 2–1), V30 poza liczbą linii, 128 KB VRAM.
 */
#include "md.h"
#include <string.h>

#define RW 320

int md_ref_nolimits = 0;          /* 1 = bez limitów sprite'ów na linię (diagnostyka) */
uint32_t md_ref_masked_lines = 0;  /* linie z maskowaniem sprite'em X = 0 */

static inline uint16_t rd16(const uint8_t *p, uint32_t a)
{
    return (uint16_t)((p[a & 0xFFFF] << 8) | p[(a + 1) & 0xFFFF]);
}

/* CRAM linii > 0 potrzebny tylko w RGB wzorca (PC: porównania). Amiga: tylko linia 0
   (paleta klatki) – 224 × 128 B mniej kopiowania na klatkę (faza 4, 1.12.2026). */
#if defined(__amigaos__) || defined(AMIGA) || defined(__AMIGA__)
int md_line_cram_all = 0;
#else
int md_line_cram_all = 1;
#endif
/* Gunstar (10.12.2026, etap 3, przewijanie kolumnami): bez zapisu do VDP od poprzedniej linii (md.vdp.gen ten sam)
   rejestry, VSRAM i znaczniki kolumn jak w poprzedniej linii – bez pętli po 20 kolumnach (1,7 ms na klatkę na Amidze 1). */
static uint32_t s_cap_gen = 0xFFFFFFFFu;
static md_line_state_t *s_cap_prev = 0;
int md_line_capture_fast = 1;                  /* 0 = zawsze pełny zapis (Amiga NOCAPFAST, PC US_NOCAPFAST) */
void md_line_capture(md_line_state_t *ls, int line)
{
    if (line > 0 && ls == s_cap_prev + 1 && md.vdp.gen == s_cap_gen && md_line_capture_fast) {
        const md_line_state_t *p = s_cap_prev;
        memcpy(ls->regs, p->regs, 24);
        memcpy(ls->vsram, p->vsram, ((md.vdp.regs[11] & 4) || md_line_cram_all) ? 0x50 : 4);
        if (md_line_cram_all) memcpy(ls->cram, p->cram, 0x80);
        ls->pad[0] = p->pad[0];
        s_cap_prev = ls;
        goto hs;
    }
    s_cap_prev = ls; s_cap_gen = md.vdp.gen;
    memcpy(ls->regs, md.vdp.regs, 24);
    if ((md.vdp.regs[11] & 4) || md_line_cram_all) memcpy(ls->vsram, md.vdp.vsram, 0x50);
    else memcpy(ls->vsram, md.vdp.vsram, 4);         /* bez przewijania kolumn: tylko A i B */
    /* pad[0]: bit 0 = kolumny A różne, bit 1 = kolumny B różne (R11 bit 2; z Contry 0.05 –
       szybki renderer nie przegląda VSRAM 224 linii) */
    ls->pad[0] = 0;
    if (md.vdp.regs[11] & 4) {
        const uint8_t *v = md.vdp.vsram;
        uint16_t a0 = (uint16_t)(((v[0] << 8) | v[1]) & 0x3FF), b0 = (uint16_t)(((v[2] << 8) | v[3]) & 0x3FF);
        for (int c = 1; c < 20; c++) {
            if ((((v[c * 4] << 8) | v[c * 4 + 1]) & 0x3FF) != a0) ls->pad[0] |= 1;
            if ((((v[c * 4 + 2] << 8) | v[c * 4 + 3]) & 0x3FF) != b0) ls->pad[0] |= 2;
        }
    }
    if (line == 0 || md_line_cram_all) memcpy(ls->cram, md.vdp.cram, 0x80);
hs:;
    uint32_t base = ((uint32_t)(md.vdp.regs[13] & 0x3F)) << 10;
    uint32_t a;
    switch (md.vdp.regs[11] & 3) {
    case 2:  a = base + (uint32_t)(line & ~7) * 4; break;   /* co 8 linii */
    case 3:  a = base + (uint32_t)line * 4; break;          /* co linię */
    default: a = base; break;                               /* całość (01 = jak co linię pierwszych 8? – całość) */
    }
    for (int i = 0; i < 4; i++) ls->hs[i] = md.vdp.vram[(a + i) & 0xFFFF];
}

/* Kolor CRAM → RGB z trybem cienia / podświetlenia (poziomy jak w VDP: normalny
   2c, cień c, podświetlenie c + 7, skala 0..14). */
/* Statystyka cienia (PC US_SHSTATS, BattleTech 3.12.2026): 0 piksele z cieniem włączonym, 1 plany niskie (cień),
   2 operator $3F, 3 operator $3E, 4 sprite niski w cieniu, 5 sprite niski kolor 14, 6 operator nad sprite'em,
   7 sprite wysoki nad cieniem planów. */
unsigned long md_sh_stats[8];

uint32_t md_cram_rgb_sh(const uint8_t *cram, int idx)
{
    int mode = idx >> 6, c = idx & 63;
    uint16_t w = (uint16_t)((cram[c * 2] << 8) | cram[c * 2 + 1]);
    int comp[3] = { (w >> 1) & 7, (w >> 5) & 7, (w >> 9) & 7 };
    uint32_t out = 0;
    for (int k = 0; k < 3; k++) {
        int lv = mode == 0 ? comp[k] * 2 : mode == 1 ? comp[k] : comp[k] + 7;
        out = (out << 8) | (uint32_t)(lv * 255 / 14);
    }
    return out;
}

static inline int tpix(const uint8_t *vram, uint16_t ent, int x, int y)
{
    if (ent & 0x1000) y = 7 - y;
    if (ent & 0x0800) x = 7 - x;
    uint8_t b = vram[(((uint32_t)(ent & 0x7FF) << 5) + y * 4 + (x >> 1)) & 0xFFFF];
    return (x & 1) ? (b & 0xF) : (b >> 4);
}

/* Tryb „tylko operatory” (BattleTech 3.12.2026, szybki cień): liczone są tylko piksele, w których
   wierzchni sprite to operator cienia / podświetlenia ($3E / $3F), pozostałe = 0xFF. */
static int s_ops_only = 0;

/* Jedna linia. Wyjście: vals[x] = indeks 0..191 (z trybem). */
static void ref_line(uint8_t *vals, const md_line_state_t *s, int y, int *width_out)
{
    const uint8_t *r = s->regs;
    const uint8_t *vram = md.vdp.vram;
    int h40 = (r[12] & 0x81) != 0;
    int width = h40 ? 320 : 256;
    *width_out = width;
    uint8_t bg = r[7] & 0x3F;
    if (!(r[1] & 0x40)) { memset(vals, bg, RW); return; }

    int wcs = r[16] & 3, hcs = (r[16] >> 4) & 3;
    int wc = wcs == 0 ? 32 : wcs == 1 ? 64 : 128;
    int hc = hcs == 0 ? 32 : hcs == 1 ? 64 : 128;
    int mx = wc * 8 - 1, my = hc * 8 - 1;
    uint32_t nta = ((uint32_t)(r[2] & 0x38)) << 10;
    uint32_t ntb = ((uint32_t)(r[4] & 0x07)) << 13;
    uint32_t ntw = h40 ? ((uint32_t)(r[3] & 0x3C)) << 10 : ((uint32_t)(r[3] & 0x3E)) << 10;
    int wwc = h40 ? 64 : 32;
    int hsa = (int)(((s->hs[0] << 8) | s->hs[1]) & 0x3FF);
    int hsb = (int)(((s->hs[2] << 8) | s->hs[3]) & 0x3FF);
    int vcol = (r[11] & 4) != 0;
    int sh = (r[12] & 0x08) != 0;

    /* okno: linia w zakresie pionowym → całe; inaczej kolumny z R17 */
    int wpos_y = (r[18] & 0x1F) * 8;
    int win_line = (r[18] & 0x80) ? (y >= wpos_y) : (y < wpos_y);
    int wpos_x = (r[17] & 0x1F) * 16;

    /* sprite'y tej linii */
    uint8_t spv[RW], spp[RW];
    memset(spv, 0, sizeof spv); memset(spp, 0, sizeof spp);
    if (!md_render_nosprites) {
        uint32_t sat = h40 ? ((uint32_t)(r[5] & 0x7E)) << 9 : ((uint32_t)(r[5] & 0x7F)) << 9;
        int maxlist = h40 ? 80 : 64, maxline = h40 ? 20 : 16, maxpix = width;
        if (md_ref_nolimits) { maxline = 80; maxpix = 80 * 32; }
        int idx = 0, nlist = 0, nline = 0, pix = 0, seen_nonzero_x = 0, masked = 0;
        while (nlist < maxlist) {
            uint32_t e = sat + (uint32_t)idx * 8;
            int sy = (rd16(vram, e) & 0x1FF) - 128;
            uint8_t sz = vram[(e + 2) & 0xFFFF];
            int link = vram[(e + 3) & 0xFFFF] & 0x7F;
            int vcells = (sz & 3) + 1, hcells = ((sz >> 2) & 3) + 1;
            nlist++;
            if (y >= sy && y < sy + vcells * 8) {
                if (nline >= maxline) break;
                nline++;
                uint16_t attr = rd16(vram, e + 4);
                int xraw = rd16(vram, e + 6) & 0x1FF;
                if (xraw == 0) { if (seen_nonzero_x) { masked = 1; md_ref_masked_lines++; } }
                else seen_nonzero_x = 1;
                int sx = xraw - 128;
                int row = y - sy;
                int vf = (attr & 0x1000) != 0, hf = (attr & 0x0800) != 0;
                int trow = vf ? (vcells * 8 - 1 - row) : row;
                int pal = (attr >> 13) & 3, prio = attr >> 15;
                for (int cx = 0; cx < hcells; cx++) {
                    if (pix >= maxpix) break;
                    pix += 8;
                    if (masked) continue;
                    int tcx = hf ? (hcells - 1 - cx) : cx;
                    uint32_t tile = ((uint32_t)(attr & 0x7FF) + (uint32_t)tcx * vcells + (uint32_t)(trow >> 3)) & 0x7FF;
                    for (int tx = 0; tx < 8; tx++) {
                        int px = sx + cx * 8 + tx;
                        if (px < 0 || px >= width) continue;
                        int xx = hf ? 7 - tx : tx;
                        uint8_t b = vram[(tile * 32 + (trow & 7) * 4 + (xx >> 1)) & 0xFFFF];
                        int v = (xx & 1) ? (b & 0xF) : (b >> 4);
                        if (v && spv[px] && (spv[px] == 0x3E || spv[px] == 0x3F)) md_sh_stats[6]++;   /* operator nad innym sprite'em */
                        if (!v || spv[px]) continue;            /* wcześniejszy sprite wygrywa */
                        spv[px] = (uint8_t)(pal * 16 + v);
                        spp[px] = (uint8_t)prio;
                    }
                }
                if (pix >= maxpix) break;
            }
            if (link == 0) break;
            idx = link;
        }
    }
    if (s_ops_only) {
        int any = 0;
        for (int px = 0; px < width && !any; px++) any = spv[px] == 0x3E || spv[px] == 0x3F;
        if (!any || !sh) { memset(vals, 0xFF, RW); return; }
    }

    for (int px = 0; px < width; px++) {
        if (s_ops_only && spv[px] != 0x3E && spv[px] != 0x3F) { vals[px] = 0xFF; continue; }
        /* plan B */
        int vsb, vsa;
        if (vcol) {
            int cb = ((px - (hsb & 15) + 16) >> 4) - 1; if (cb < 0) cb = 0; if (cb > 19) cb = 19;
            int ca = ((px - (hsa & 15) + 16) >> 4) - 1; if (ca < 0) ca = 0; if (ca > 19) ca = 19;
            vsa = (s->vsram[ca * 4] << 8) | s->vsram[ca * 4 + 1];
            vsb = (s->vsram[cb * 4 + 2] << 8) | s->vsram[cb * 4 + 3];
        } else {
            vsa = (s->vsram[0] << 8) | s->vsram[1];
            vsb = (s->vsram[2] << 8) | s->vsram[3];
        }
        int bx = (px - hsb) & mx, by = (y + vsb) & my;
        uint16_t eb = rd16(vram, ntb + (uint32_t)((by >> 3) * wc + (bx >> 3)) * 2);
        int vb = tpix(vram, eb, bx & 7, by & 7), pb = eb >> 15;
        /* plan A albo okno */
        int va, pa; uint16_t ea;
        int inwin = win_line || ((r[17] & 0x80) ? (px >= wpos_x) : (px < wpos_x));
        if (inwin) {
            ea = rd16(vram, ntw + (uint32_t)((y >> 3) * wwc + (px >> 3)) * 2);
            va = tpix(vram, ea, px & 7, y & 7);
        } else {
            int ax = (px - hsa) & mx, ay = (y + vsa) & my;
            ea = rd16(vram, nta + (uint32_t)((ay >> 3) * wc + (ax >> 3)) * 2);
            va = tpix(vram, ea, ax & 7, ay & 7);
        }
        pa = ea >> 15;
        int cb_ = vb ? ((eb >> 13) & 3) * 16 + vb : 0;
        int ca_ = va ? ((ea >> 13) & 3) * 16 + va : 0;
        int cs = spv[px], ps = spp[px];

        /* pierwszy nieprzezroczysty od góry: S hi, A hi, B hi, S lo, A lo, B lo, tło */
        int out = bg, from_s = 0;
        if      (cs && ps)       { out = cs; from_s = 1; }
        else if (ca_ && pa)      out = ca_;
        else if (cb_ && pb)      out = cb_;
        else if (cs)             { out = cs; from_s = 1; }
        else if (ca_)            out = ca_;
        else if (cb_)            out = cb_;

        if (sh) {
            int mode = (pa || pb) ? 0 : 1;       /* plany niskie → cień */
            md_sh_stats[0]++;
            if (mode) md_sh_stats[1]++;
            if (from_s) {
                if (cs == 0x3F) md_sh_stats[2]++;
                else if (cs == 0x3E) md_sh_stats[3]++;
                else if (mode && !ps && (cs & 15) != 14) md_sh_stats[4]++;
                else if (mode && !ps) md_sh_stats[5]++;
                else if (mode && ps) md_sh_stats[7]++;
            }
            if (from_s && (cs == 0x3E || cs == 0x3F)) {
                /* operator: nie rysowany, zmienia tryb tego, co pod spodem */
                int under = bg;
                if      (ca_ && pa) under = ca_;
                else if (cb_ && pb) under = cb_;
                else if (ca_)       under = ca_;
                else if (cb_)       under = cb_;
                out = under;
                if (cs == 0x3E) mode = mode == 1 ? 0 : 2;
                else            mode = 1;
            } else if (from_s) {
                if (ps || (cs & 15) == 14) mode = 0;
            }
            out += mode * 64;
        }
        vals[px] = (uint8_t)out;
    }
    for (int px = width; px < RW; px++) vals[px] = s_ops_only ? 0xFF : bg;
}


/* Szybki przebieg operatorów (BattleTech 3.12.2026, Amiga 2: wzorzec na linię 8,5 ms na klatkę).
   Ten sam wynik co md_ref_ops_line, ale bez dekodowania wszystkich sprite'ów linii: lista sprite'ów
   linii z limitami jak w ref_line (bez pikseli), potem tylko sprite'y palety 3 (operatory $3E/$3F
   to paleta 3, kolory 14/15): piksel operatora jest wierzchni, gdy żaden wcześniejszy widoczny
   sprite nie ma tam nieprzezroczystego piksela. Wynik piksela jak w ref_line (gałąź operatora).
   dst = linia wyjścia, lut = indeks 0..191 → pióro. Zwraca liczbę zmienionych pikseli. */
static inline int spr_px(const uint8_t *vram, uint16_t attr, int vcells, int hcells, int row, int lx)
{
    int vf = (attr & 0x1000) != 0, hf = (attr & 0x0800) != 0;
    int trow = vf ? (vcells * 8 - 1 - row) : row;
    int cx = lx >> 3, tx = lx & 7;
    int tcx = hf ? (hcells - 1 - cx) : cx;
    uint32_t tile = ((uint32_t)(attr & 0x7FF) + (uint32_t)tcx * vcells + (uint32_t)(trow >> 3)) & 0x7FF;
    int xx = hf ? 7 - tx : tx;
    uint8_t b = vram[(tile * 32 + (trow & 7) * 4 + (xx >> 1)) & 0xFFFF];
    return (xx & 1) ? (b & 0xF) : (b >> 4);
}

/* Lista sprite'ów klatki w kolejności łącz (raz na klatkę; rejestry struktury w szybkiej drodze są te same
   we wszystkich liniach). */
static int16_t s_os_y[80], s_os_x[80];
static uint8_t s_os_vc[80], s_os_hc[80];
static uint16_t s_os_attr[80];
static int s_os_n = 0;
static uint8_t s_ll[240][80], s_ll_n[240];      /* sprite'y każdej linii w kolejności listy */
int md_ref_ops_prepare(const md_line_state_t *s, int vis, uint8_t *cand)
{
    memset(s_ll_n, 0, sizeof s_ll_n);
    const uint8_t *r = s->regs, *vram = md.vdp.vram;
    int h40 = (r[12] & 0x81) != 0, maxlist = h40 ? 80 : 64, any = 0;
    uint32_t sat = h40 ? ((uint32_t)(r[5] & 0x7E)) << 9 : ((uint32_t)(r[5] & 0x7F)) << 9;
    int idx = 0;
    s_os_n = 0;
    while (s_os_n < maxlist) {
        uint32_t e = sat + (uint32_t)idx * 8;
        uint8_t sz = vram[(e + 2) & 0xFFFF];
        int link = vram[(e + 3) & 0xFFFF] & 0x7F, k = s_os_n++;
        s_os_y[k] = (int16_t)((rd16(vram, e) & 0x1FF) - 128);
        s_os_vc[k] = (uint8_t)((sz & 3) + 1); s_os_hc[k] = (uint8_t)(((sz >> 2) & 3) + 1);
        s_os_attr[k] = rd16(vram, e + 4);
        s_os_x[k] = (int16_t)(rd16(vram, e + 6) & 0x1FF);
        {
            int y0 = s_os_y[k] < 0 ? 0 : s_os_y[k], y1 = s_os_y[k] + s_os_vc[k] * 8;
            if (y1 > 240) y1 = 240;
            for (int y = y0; y < y1; y++) s_ll[y][s_ll_n[y]++] = (uint8_t)k;
        }
        if (((s_os_attr[k] >> 13) & 3) == 3) {        /* paleta 3: linie-kandydaci */
            int y0 = s_os_y[k] < 0 ? 0 : s_os_y[k], y1 = s_os_y[k] + s_os_vc[k] * 8;
            if (y1 > vis) y1 = vis;
            for (int y = y0; y < y1; y++) cand[y] = 1;
            any |= y0 < y1;
        }
        if (link == 0) break;
        idx = link;
    }
    return any;
}

int md_ref_ops_dbg = 0;        /* pomiar: 1 bez listy linii, 2 bez pikseli, 4 bez planów */
unsigned long md_ops_cnt[6];   /* linie, linie z op., komórki dekodowane, piksele op. wierzchnie, -, zapisane */
int md_ref_ops_line_fast(uint8_t *dst, const md_line_state_t *s, int y, const uint8_t *lut)
{
    if (md_ref_ops_dbg & 1) return 0;
    const uint8_t *r = s->regs;
    const uint8_t *vram = md.vdp.vram;
    int h40 = (r[12] & 0x81) != 0, width = h40 ? 320 : 256;
    if (!(r[1] & 0x40) || !(r[12] & 0x08) || md_render_nosprites || y < 0 || y >= 240) return 0;
    int maxline = h40 ? 20 : 16, maxpix = width;
    if (md_ref_nolimits) { maxline = 80; maxpix = 80 * 32; }
    /* widoczne sprite'y linii w kolejności listy (limity jak w ref_line): x, komórki, wiersz, atrybut */
    int16_t vx[80]; uint8_t vhc[80], vvc[80], vcells_ok[80], vrow[80]; uint16_t vat[80];
    int nv = 0, kmax = -1, ux0 = 1 << 14, ux1 = -(1 << 14);
    int nline = 0, pix = 0, seen_nonzero_x = 0, masked = 0;
    const uint8_t *lst = s_ll[y];
    for (int li = 0, ln = s_ll_n[y]; li < ln; li++) {
        int i = lst[li];
        if (nline >= maxline) break;
        nline++;
        int hcells = s_os_hc[i];
        uint16_t attr = s_os_attr[i];
        int xraw = s_os_x[i];
        if (xraw == 0) { if (seen_nonzero_x) masked = 1; }
        else seen_nonzero_x = 1;
        int ok = 0;
        for (int cx = 0; cx < hcells; cx++) {
            if (pix >= maxpix) break;
            pix += 8;
            if (!masked) ok = cx + 1;
        }
        if (ok) {
            vx[nv] = (int16_t)(xraw - 128); vhc[nv] = (uint8_t)hcells; vvc[nv] = s_os_vc[i];
            vcells_ok[nv] = (uint8_t)ok; vrow[nv] = (uint8_t)(y - s_os_y[i]); vat[nv] = attr;
            if (((attr >> 13) & 3) == 3) {
                kmax = nv;
                if (vx[nv] < ux0) ux0 = vx[nv];
                if (vx[nv] + ok * 8 > ux1) ux1 = vx[nv] + ok * 8;
            }
            nv++;
        }
        if (pix >= maxpix) break;
    }
    md_ops_cnt[0]++;
    if (kmax < 0 || (md_ref_ops_dbg & 2)) return 0;
    if (ux0 < 0) ux0 = 0;
    if (ux1 > width) ux1 = width;
    if (ux0 >= ux1) return 0;
    md_ops_cnt[1]++;

    /* wierzchni sprite w zakresie operatorów: pierwszy na liście z nieprzezroczystym pikselem;
       wiersz komórki dekodowany raz (4 bajty = 8 pikseli) */
    uint8_t tsi[RW + 16], tv[RW + 16];
    memset(tsi + ux0, 0xFF, (size_t)(ux1 - ux0));
    for (int j = 0; j <= kmax; j++) {
        uint16_t at = vat[j];
        int vf = (at & 0x1000) != 0, hf = (at & 0x0800) != 0;
        int trow = vf ? (vvc[j] * 8 - 1 - vrow[j]) : vrow[j];
        for (int cx = 0; cx < vcells_ok[j]; cx++) {
            int cxs = vx[j] + cx * 8;
            if (cxs >= ux1 || cxs + 8 <= ux0) continue;
            int tcx = hf ? (vhc[j] - 1 - cx) : cx;
            uint32_t tile = ((uint32_t)(at & 0x7FF) + (uint32_t)tcx * vvc[j] + (uint32_t)(trow >> 3)) & 0x7FF;
            const uint8_t *row = vram + ((tile * 32 + (trow & 7) * 4) & 0xFFFF);
            uint32_t wd = ((uint32_t)row[0] << 24) | ((uint32_t)row[1] << 16) | ((uint32_t)row[2] << 8) | row[3];
            if (!wd) continue;
            md_ops_cnt[2]++;
            for (int tx = 0; tx < 8; tx++) {
                int px = cxs + tx;
                if (px < ux0 || px >= ux1) continue;
                int xx = hf ? 7 - tx : tx;
                int v = (int)(wd >> (28 - xx * 4)) & 15;
                if (v && tsi[px] == 0xFF) { tsi[px] = (uint8_t)j; tv[px] = (uint8_t)v; }
            }
        }
    }

    int wcs = r[16] & 3, hcs = (r[16] >> 4) & 3;
    int wc = wcs == 0 ? 32 : wcs == 1 ? 64 : 128;
    int hc = hcs == 0 ? 32 : hcs == 1 ? 64 : 128;
    int mx = wc * 8 - 1, my = hc * 8 - 1;
    uint32_t nta = ((uint32_t)(r[2] & 0x38)) << 10;
    uint32_t ntb = ((uint32_t)(r[4] & 0x07)) << 13;
    uint32_t ntw = h40 ? ((uint32_t)(r[3] & 0x3C)) << 10 : ((uint32_t)(r[3] & 0x3E)) << 10;
    int wwc = h40 ? 64 : 32;
    int hsa = (int)(((s->hs[0] << 8) | s->hs[1]) & 0x3FF);
    int hsb = (int)(((s->hs[2] << 8) | s->hs[3]) & 0x3FF);
    int vcol = (r[11] & 4) != 0;
    uint8_t bg = r[7] & 0x3F;
    int wpos_y = (r[18] & 0x1F) * 8;
    int win_line = (r[18] & 0x80) ? (y >= wpos_y) : (y < wpos_y);
    int wpos_x = (r[17] & 0x1F) * 16;
    int changed = 0;

    for (int px = ux0; px < ux1; px++) {
        int j = tsi[px];
        if (j == 0xFF || ((vat[j] >> 13) & 3) != 3 || tv[px] < 14) continue;
        md_ops_cnt[3]++;
        int cs = 0x30 + tv[px], ps = vat[j] >> 15;
        if (md_ref_ops_dbg & 4) { dst[px] = lut[64]; changed++; continue; }
        /* plany (jak ref_line) */
        int vsb, vsa;
        if (vcol) {
            int cb = ((px - (hsb & 15) + 16) >> 4) - 1; if (cb < 0) cb = 0; if (cb > 19) cb = 19;
            int ca = ((px - (hsa & 15) + 16) >> 4) - 1; if (ca < 0) ca = 0; if (ca > 19) ca = 19;
            vsa = (s->vsram[ca * 4] << 8) | s->vsram[ca * 4 + 1];
            vsb = (s->vsram[cb * 4 + 2] << 8) | s->vsram[cb * 4 + 3];
        } else {
            vsa = (s->vsram[0] << 8) | s->vsram[1];
            vsb = (s->vsram[2] << 8) | s->vsram[3];
        }
        int bx = (px - hsb) & mx, by = (y + vsb) & my;
        uint16_t eb = rd16(vram, ntb + (uint32_t)((by >> 3) * wc + (bx >> 3)) * 2);
        int vb = tpix(vram, eb, bx & 7, by & 7), pb = eb >> 15;
        int va, pa; uint16_t ea;
        int inwin = win_line || ((r[17] & 0x80) ? (px >= wpos_x) : (px < wpos_x));
        if (inwin) {
            ea = rd16(vram, ntw + (uint32_t)((y >> 3) * wwc + (px >> 3)) * 2);
            va = tpix(vram, ea, px & 7, y & 7);
        } else {
            int ax = (px - hsa) & mx, ay = (y + vsa) & my;
            ea = rd16(vram, nta + (uint32_t)((ay >> 3) * wc + (ax >> 3)) * 2);
            va = tpix(vram, ea, ax & 7, ay & 7);
        }
        pa = ea >> 15;
        int cb_ = vb ? ((eb >> 13) & 3) * 16 + vb : 0;
        int ca_ = va ? ((ea >> 13) & 3) * 16 + va : 0;
        /* sprite wybrany? (wysoki – zawsze; niski – gdy brak nieprzezroczystego planu wysokiego) */
        if (!ps && ((ca_ && pa) || (cb_ && pb))) continue;   /* wygrywa plan: zwykły piksel, bez zmiany */
        int mode = (pa || pb) ? 0 : 1;
        int under = bg;
        if      (ca_ && pa) under = ca_;
        else if (cb_ && pb) under = cb_;
        else if (ca_)       under = ca_;
        else if (cb_)       under = cb_;
        if (cs == 0x3E) mode = mode == 1 ? 0 : 2;
        else            mode = 1;
        if (mode == 2) md_stat_sh_hl++;
        dst[px] = lut[under + mode * 64];
        changed++; md_ops_cnt[5]++;
    }
    return changed;
}

/* Szybki cień: wynik wzorca tylko w pikselach z operatorem jako wierzchnim sprite'em (indeks 0..191),
   reszta 0xFF. Zwraca 1, gdy w linii jest choć jeden taki piksel. */
int md_ref_ops_line(uint8_t *vals, const md_line_state_t *s, int y)
{
    int w;
    s_ops_only = 1;
    ref_line(vals, s, y, &w);
    s_ops_only = 0;
    for (int px = 0; px < RW; px++) if (vals[px] != 0xFF) return 1;
    return 0;
}

/* Jedna linia wzorcem (indeksy 0..191 jak md_render_frame_ref) – linie o innej strukturze w szybkiej drodze. */
void md_render_line_ref(uint8_t *idx, const md_line_state_t *s, int y)
{
    int width;
    ref_line(idx, s, y, &width);
}

void md_render_frame_ref(uint32_t *rgb, uint8_t *idx, const md_line_state_t *ls, int vis)
{
    static md_line_state_t cur;
    uint8_t vals[RW];
    for (int y = 0; y < vis; y++) {
        const md_line_state_t *s;
        if (ls) s = &ls[y];
        else { md_line_capture(&cur, y); s = &cur; }
        int width;
        ref_line(vals, s, y, &width);
        if (idx) memcpy(idx + y * RW, vals, RW);
        if (rgb) for (int x = 0; x < RW; x++) rgb[y * RW + x] = md_cram_rgb_sh(s->cram, vals[x]);
    }
}
