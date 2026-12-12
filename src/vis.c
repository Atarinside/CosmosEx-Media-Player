/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - visualiseur
 *
 * Tout est dessine par le processeur dans un petit tampon 1 bit, puis copie a l'ecran par
 * le VDI (vrt_cpyfm), qui utilise le blitter quand il est present et actif (STE, Mega STE).
 * Les couleurs (vert / jaune / rouge) sont obtenues en copiant des zones du tampon avec des
 * couleurs differentes : la palette du bureau n'est jamais modifiee.
 *
 * Les echantillons sont lus dans l'anneau audio, a la position de lecture : l'image suit le son.
 * Analyse de frequences : FFT en virgule fixe (16 bits, multiplications 68000).
 */
#include <string.h>
#include "vis.h"

#include "vistab.inc"

vis_buf_t vis;

static int  machine;
static int  fft_n = 64, fft_log = 6;    /* taille de la FFT */
static int  nbands = 8;
static int  decim = 2;                  /* un echantillon sur 'decim' (50 kHz -> 25 kHz) */

static short re[256], im[256];
static unsigned char band_lo[33], band_hi[33];
static short bar[32], peak[32], peak_hold[32];
static short vu_lvl[2], vu_peak[2], vu_hold[2];
static unsigned char spec_lv[VIS_MAXH];
static unsigned short *rowp[VIS_MAXH];          /* adresse de chaque ligne (evite les multiplications) */
static unsigned long  rmask;                    /* taille de l'anneau - 1 (puissance de 2) */

/* ------------------------------------------------------------------ */
static void clear(void)
{
    memset(vis.bits, 0, sizeof(unsigned short) * vis.wdwidth * vis.h);
}

static void hspan(int y, int x1, int x2)       /* allume les pixels x1..x2 de la ligne y */
{
    unsigned short *row, lm, rm;
    int w1, w2, w;
    if (y < 0 || y >= vis.h) return;
    if (x1 < 0) x1 = 0;
    if (x2 >= vis.w) x2 = vis.w - 1;
    if (x1 > x2) return;
    row = rowp[y];
    w1 = x1 >> 4;
    w2 = x2 >> 4;
    lm = (unsigned short)(0xffffU >> (x1 & 15));
    rm = (unsigned short)(0xffffU << (15 - (x2 & 15)));
    if (w1 == w2) { row[w1] |= (unsigned short)(lm & rm); return; }
    row[w1] |= lm;
    for (w = w1 + 1; w < w2; w++) row[w] = 0xffff;
    row[w2] |= rm;
}

static void plot(int x, int y)
{
    if (x < 0 || y < 0 || x >= vis.w || y >= vis.h) return;
    rowp[y][x >> 4] |= (unsigned short)(0x8000 >> (x & 15));
}

static void vline(int x, int y1, int y2)
{
    int y;
    unsigned short m;
    if (x < 0 || x >= vis.w) return;
    if (y1 > y2) { int t = y1; y1 = y2; y2 = t; }
    if (y1 < 0) y1 = 0;
    if (y2 >= vis.h) y2 = vis.h - 1;
    m = (unsigned short)(0x8000 >> (x & 15));
    for (y = y1; y <= y2; y++) rowp[y][x >> 4] |= m;
}

/* ------------------------------------------------------------------ */
void vis_init(int m, int w, int h)
{
    int i;
    machine = m;
    if (w > VIS_MAXW) w = VIS_MAXW;
    if (h > VIS_MAXH) h = VIS_MAXH;
    vis.w = w & ~15;
    vis.h = h;
    vis.wdwidth = vis.w / 16;
    for (i = 0; i < vis.h; i++) rowp[i] = vis.bits + (short)i * (short)vis.wdwidth;
    clear();
    switch (m) {
    case 2:  fft_n = 256; fft_log = 8; nbands = 24; decim = 2; break;   /* TT */
    case 1:  fft_n = 128; fft_log = 7; nbands = 12; decim = 2; break;   /* Mega STE */
    default: fft_n = 64;  fft_log = 6; nbands = 8;  decim = 2; break;   /* STE */
    }
    /* bandes en echelle logarithmique sur les cases 1..n/2-1 de la FFT */
    for (i = 0; i <= nbands; i++) {
        /* bord = 1 * (n/2)^(i/nbands), approche par interpolation de log2 */
        long lgmax = (long)(fft_log - 1) * 256;            /* log2(n/2) * 256 */
        long lg = lgmax * i / nbands;
        long v = 1L << (lg >> 8);
        v += (v * (lg & 255)) >> 8;
        if (v < 1) v = 1;
        if (v > fft_n / 2) v = fft_n / 2;
        band_lo[i] = (unsigned char)v;
    }
    for (i = 0; i < nbands; i++) {
        band_hi[i] = band_lo[i + 1] > band_lo[i] ? band_lo[i + 1] - 1 : band_lo[i];
        if (i > 0 && band_lo[i] <= band_hi[i - 1]) band_lo[i] = band_hi[i - 1] + 1;
        if (band_hi[i] < band_lo[i]) band_hi[i] = band_lo[i];
    }
    memset(bar, 0, sizeof(bar));
    memset(peak, 0, sizeof(peak));
    memset(vu_lvl, 0, sizeof(vu_lvl));
    memset(vu_peak, 0, sizeof(vu_peak));
}

int vis_mode_ok(int mode)
{
    if (mode == VIS_WATER) return machine == 2;         /* cascade : TT seulement */
    return mode >= 0 && mode < VIS_NMODES;
}

int vis_next_mode(int mode)
{
    int i;
    for (i = 1; i <= VIS_NMODES; i++) {
        int m = (mode + i) % VIS_NMODES;
        if (vis_mode_ok(m)) return m;
    }
    return VIS_VU;
}

static int cur_mode;

long vis_frame_ms(void)
{
    /* cadences choisies pour rester vers un tiers du processeur (mesure sous emulation) */
    if (machine == 2) return (cur_mode == VIS_WATER) ? 50L : 40L;   /* TT : 20 a 25 images/s */
    if (machine == 1) return (cur_mode == VIS_SPEC) ? 80L : 66L;    /* Mega STE : 12 a 15 images/s */
    return (cur_mode == VIS_SPEC) ? 125L : 100L;                    /* STE : 8 a 10 images/s */
}

/* ------------------------------------------------------------------ */
static int level16(long v)              /* 16*log2(v), v >= 0 */
{
    int sh = 0;
    if (v <= 0) return 0;
    while (v >= 1024) { v >>= 1; sh += 16; }
    return log2x16[v] + sh;
}

static void fft(void)
{
    int i, j, k, len, half, step;
    /* permutation par inversion de bits */
    for (i = 0, j = 0; i < fft_n - 1; i++) {
        if (i < j) {
            short t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
        k = fft_n >> 1;
        while (k <= j) { j -= k; k >>= 1; }
        j += k;
    }
    for (len = 2; len <= fft_n; len <<= 1) {
        half = len >> 1;
        step = 256 / len;
        for (k = 0; k < half; k++) {
            short wr = sintab[(k * step + 64) & 255];       /* cos */
            short wi = (short)-sintab[k * step];            /* -sin */
            for (i = k; i < fft_n; i += len) {
                int b = i + half;
                /* produit Q15 divise par 2 : un decalage de 16 (echange de mots, rapide sur 68000)
                 * au lieu de 15 puis 1 ; la division par 2 de chaque etage evite les debordements */
                short tr = (short)(((long)wr * re[b] - (long)wi * im[b]) >> 16);
                short ti = (short)(((long)wr * im[b] + (long)wi * re[b]) >> 16);
                short ar = (short)(re[i] >> 1), ai = (short)(im[i] >> 1);
                re[b] = (short)(ar - tr);
                im[b] = (short)(ai - ti);
                re[i] = (short)(ar + tr);
                im[i] = (short)(ai + ti);
            }
        }
    }
}

/* remplit re[] (fenetre de Hann) avec fft_n echantillons mono a partir de pos */
static void load_samples(const signed char *ring, unsigned long size, unsigned long pos, int stereo)
{
    int i, hstep = 256 / fft_n;
    unsigned long p = pos;
    unsigned long st = stereo ? 2 * decim : decim;
    (void)size;
    for (i = 0; i < fft_n; i++) {
        short sm;
        p &= rmask;
        sm = stereo ? (short)((short)ring[p] + (short)ring[(p + 1) & rmask]) : (short)(2 * ring[p]);
        p += st;
        re[i] = (short)(((long)(short)(sm << 6) * (long)hann256[i * hstep]) >> 15);
        im[i] = 0;
    }
}

static void spectrum_levels(const signed char *ring, unsigned long size, unsigned long pos, int stereo, int playing)
{
    int b, k;
    if (playing) {
        load_samples(ring, size, pos, stereo);
        fft();
    }
    for (b = 0; b < nbands; b++) {
        long m = 0;
        int lv;
        if (playing) {
            for (k = band_lo[b]; k <= band_hi[b]; k++) {
                long a = (re[k] < 0 ? -re[k] : re[k]) + (im[k] < 0 ? -im[k] : im[k]);
                if (a > m) m = a;
            }
        }
        /* echelle : 42 dB utiles (112 unites) sous la pleine echelle (sinus maximal ~ 191) */
        lv = level16(m) - 79;
        if (lv < 0) lv = 0;
        lv = (short)lv * (short)vis.h / 112;
        if (lv > vis.h) lv = vis.h;
        /* montee immediate, descente progressive */
        if (lv >= bar[b]) bar[b] = (short)lv;
        else bar[b] = (short)(bar[b] - (vis.h / 12 + 1) > lv ? bar[b] - (vis.h / 12 + 1) : lv);
        if (bar[b] >= peak[b]) { peak[b] = bar[b]; peak_hold[b] = 8; }
        else if (peak_hold[b] > 0) peak_hold[b]--;
        else if (peak[b] > 0) peak[b]--;
    }
}

/* ------------------------------------------------------------------ */
static void zones_vertical(void)        /* spectre : rouge en haut, jaune, vert en bas */
{
    int hr = vis.h / 5, hy = vis.h / 4;
    vis.nzones = 3;
    vis.zones[0].x = 0; vis.zones[0].y = 0;       vis.zones[0].w = vis.w; vis.zones[0].h = hr;                    vis.zones[0].color = 2;
    vis.zones[1].x = 0; vis.zones[1].y = hr;      vis.zones[1].w = vis.w; vis.zones[1].h = hy;                    vis.zones[1].color = 1;
    vis.zones[2].x = 0; vis.zones[2].y = hr + hy; vis.zones[2].w = vis.w; vis.zones[2].h = vis.h - hr - hy;       vis.zones[2].color = 0;
}

static void zones_horizontal(void)      /* vumetre : vert a gauche, jaune, rouge a droite */
{
    int wr = vis.w * 15 / 100, wy = vis.w * 20 / 100;
    int wg = vis.w - wr - wy;
    vis.nzones = 3;
    vis.zones[0].x = 0;       vis.zones[0].y = 0; vis.zones[0].w = wg; vis.zones[0].h = vis.h; vis.zones[0].color = 0;
    vis.zones[1].x = wg;      vis.zones[1].y = 0; vis.zones[1].w = wy; vis.zones[1].h = vis.h; vis.zones[1].color = 1;
    vis.zones[2].x = wg + wy; vis.zones[2].y = 0; vis.zones[2].w = wr; vis.zones[2].h = vis.h; vis.zones[2].color = 2;
}

static void zones_single(void)
{
    vis.nzones = 1;
    vis.zones[0].x = 0; vis.zones[0].y = 0; vis.zones[0].w = vis.w; vis.zones[0].h = vis.h; vis.zones[0].color = 3;
}

/* ------------------------------------------------------------------ */
static void draw_vu(const signed char *ring, unsigned long size, unsigned long pos, int stereo, int playing)
{
    int ch, i, gap = vis.h / 8 + 1;
    int bh = (vis.h - 3 * gap) / 2;
    (void)size;
    for (ch = 0; ch < 2; ch++) {
        int pk = 0, lv, y, w, full;
        unsigned short *row0;
        if (playing) {
            unsigned long p = pos + (stereo ? ch : 0);
            unsigned long st = stereo ? 8 : 4;              /* un echantillon sur 4 suffit pour la crete */
            for (i = 0; i < 256; i++) {
                int sm = ring[p & rmask];
                if (sm < 0) sm = -sm;
                if (sm > pk) pk = sm;
                p += st;
            }
        }
        lv = pk ? level16((long)pk) : 0;                    /* 0..112 pour 1..128 : 42 dB */
        lv = (short)lv * (short)vis.w / 112;
        if (lv > vis.w) lv = vis.w;
        if (lv >= vu_lvl[ch]) vu_lvl[ch] = (short)lv;
        else vu_lvl[ch] = (short)(vu_lvl[ch] - vis.w / 16 > lv ? vu_lvl[ch] - vis.w / 16 : lv);
        if (vu_lvl[ch] >= vu_peak[ch]) { vu_peak[ch] = vu_lvl[ch]; vu_hold[ch] = 12; }
        else if (vu_hold[ch] > 0) vu_hold[ch]--;
        else if (vu_peak[ch] > 2) vu_peak[ch] -= 2;
        y = gap + ch * (bh + gap);
        /* premiere ligne : segments de 3 pixels tous les 4 (motif 1110), puis recopie */
        row0 = rowp[y];
        full = vu_lvl[ch] >> 4;
        for (w = 0; w < full; w++) row0[w] = 0xeeee;
        if (vu_lvl[ch] & 15) row0[full] = (unsigned short)(0xeeee & ~(0xffffU >> (vu_lvl[ch] & 15)));
        for (i = 1; i < bh; i++) memcpy(rowp[y + i], row0, (size_t)vis.wdwidth * 2);
        if (vu_peak[ch] > 2) {
            vline(vu_peak[ch] - 2, y, y + bh - 1);
            vline(vu_peak[ch] - 1, y, y + bh - 1);
        }
    }
    zones_horizontal();
}

static void draw_scope(const signed char *ring, unsigned long size, unsigned long pos, int stereo, int playing)
{
    int x, prev, mid = vis.h / 2;
    unsigned long fr = stereo ? 2 : 1;
    unsigned long p = pos;
    short amp = (short)(vis.h - 2);
    (void)size;
    for (x = 0; x < vis.w; x += 4) plot(x, mid);            /* repere horizontal discret */
    if (!playing) { hspan(mid, 0, vis.w - 1); zones_single(); return; }
    /* calage sur un passage par zero montant pour une image stable */
    for (x = 0; x < 256; x++) {
        if (ring[p & rmask] < 0 && ring[(p + fr) & rmask] >= 0) break;
        p += fr;
    }
    prev = mid;
    for (x = 0; x < vis.w; x++) {
        short sm = stereo ? (short)(((short)ring[p & rmask] + (short)ring[(p + 1) & rmask]) >> 1) : (short)ring[p & rmask];
        int y = mid - (short)((short)sm * amp >> 8);
        if (x > 0) vline(x, prev, y); else plot(x, y);
        prev = y;
        p += fr;
    }
    zones_single();
}

static void draw_spectrum(const signed char *ring, unsigned long size, unsigned long pos, int stereo, int playing)
{
    int b, bw = vis.w / nbands, gap = bw > 4 ? 1 : 0;
    spectrum_levels(ring, size, pos, stereo, playing);
    for (b = 0; b < nbands; b++) {
        int x1 = b * bw, x2 = x1 + bw - 1 - gap, y, w;
        int w1 = x1 >> 4, w2 = x2 >> 4;
        unsigned short lm = (unsigned short)(0xffffU >> (x1 & 15));
        unsigned short rm = (unsigned short)(0xffffU << (15 - (x2 & 15)));
        if (w1 == w2) { lm &= rm; rm = 0; }
        /* barre segmentee (une ligne sur deux) : masques calcules une fois par barre */
        for (y = 0; y < bar[b]; y += 2) {
            unsigned short *row = rowp[vis.h - 1 - y];
            row[w1] |= lm;
            for (w = w1 + 1; w < w2; w++) row[w] = 0xffff;
            if (rm) row[w2] |= rm;
        }
        if (peak[b] > 0) hspan(vis.h - 1 - peak[b], x1, x2);
    }
    zones_vertical();
}

/* cascade : nouvelle colonne a droite, l'image defile vers la gauche */
static void draw_waterfall(const signed char *ring, unsigned long size, unsigned long pos, int stereo, int playing)
{
    static const unsigned char bayer[4][4] = { {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5} };
    static int col;
    int y, w;
    /* defilement d'un pixel vers la gauche */
    for (y = 0; y < vis.h; y++) {
        unsigned short *row = vis.bits + y * vis.wdwidth;
        for (w = 0; w < vis.wdwidth - 1; w++) row[w] = (unsigned short)((row[w] << 1) | (row[w + 1] >> 15));
        row[w] = (unsigned short)(row[w] << 1);
    }
    if (playing) {
        load_samples(ring, size, pos, stereo);
        fft();
        /* niveau par ligne : frequences basses en bas, echelle logarithmique */
        for (y = 0; y < vis.h; y++) {
            long lgmax = (long)(fft_log - 1) * 256;
            long lg = lgmax * (vis.h - 1 - y) / (vis.h - 1);
            long k = 1L << (lg >> 8);
            long a;
            int lv;
            k += (k * (lg & 255)) >> 8;
            if (k >= fft_n / 2) k = fft_n / 2 - 1;
            a = (re[k] < 0 ? -re[k] : re[k]) + (im[k] < 0 ? -im[k] : im[k]);
            lv = level16(a) - 79;               /* 0 .. 112 (42 dB) */
            if (lv < 0) lv = 0;
            lv = lv * 16 / 112;
            if (lv > 15) lv = 15;
            spec_lv[y] = (unsigned char)lv;
        }
        for (y = 0; y < vis.h; y++)
            if (spec_lv[y] > bayer[y & 3][col & 3]) plot(vis.w - 1, y);
    }
    col++;
    zones_single();
}

void vis_compute(int mode, const signed char *ring, unsigned long ring_size,
                 unsigned long pos, int stereo, int playing)
{
    cur_mode = mode;
    if (!ring || !ring_size) playing = 0;
    rmask = ring_size ? ring_size - 1 : 0;                  /* anneau de 64, 128 ou 256 Ko */
    if (mode != VIS_WATER) clear();
    switch (mode) {
    case VIS_VU:    draw_vu(ring, ring_size, pos, stereo, playing); break;
    case VIS_SCOPE: draw_scope(ring, ring_size, pos, stereo, playing); break;
    case VIS_SPEC:  draw_spectrum(ring, ring_size, pos, stereo, playing); break;
    case VIS_WATER: draw_waterfall(ring, ring_size, pos, stereo, playing); break;
    }
}
