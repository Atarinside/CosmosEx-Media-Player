/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - moteur audio
 *
 * Principe : un anneau en ST-RAM, decoupe en blocs de 8 Ko, est joue en boucle
 * par le son DMA (STE / Mega STE / TT) ou par l'interruption Timer A + YM (ST).
 * Une routine placee dans la file VBL de TOS recharge les blocs deja joues en
 * lisant le CosmosEx par ACSI. Le son continue donc pendant que GEM est occupe
 * (deplacement de fenetre, selecteur de fichiers, menus...).
 * La VBL ne touche au bus que si FLOCK est libre (TOS, pilote CE_DD, disquette).
 */
#include <string.h>
#include <mint/osbind.h>
#include "engine.h"
#include "ce.h"

engine_t E;

static u8   *ring_raw;
static u8   *test_buf;                     /* bloc de test precalcule (mode test) */
static int   vbl_slot = -1;
static long  old_term;
static u8    saved_conterm;
static int   conterm_saved;
static long  saved_timera;                 /* vecteur Timer A d'origine ($134) */

extern volatile u8 *ym_play_ptr;            /* ymirq.S */
extern void ym_timera(void);

#define CHUNK       CE_CHUNK
#define CHUNK_SHIFT 13

/* ------------------------------------------------------------------ */
int eng_alloc(int out, int test)
{
    long freest;
    E.out = out;
    if (out == ENG_YM) {
        /* le lecteur YM boucle sur 64 Ko alignes (adresse basse sur 16 bits) */
        ring_raw = (u8 *)hw_st_alloc(0x20000L);
        if (!ring_raw) return -1;
        E.ring = (u8 *)(((u32)ring_raw + 0xffffUL) & ~0xffffUL);
        E.size = 0x10000UL;
    } else {
        freest = (long)Mxalloc(-1L, 0);
        if (freest <= 0) freest = (long)Malloc(-1L);
        E.size = (freest > 700000L) ? 0x40000UL : 0x20000UL;   /* 256 Ko ou 128 Ko */
        ring_raw = (u8 *)hw_st_alloc((long)E.size);
        if (!ring_raw && E.size > 0x20000UL) {
            E.size = 0x20000UL;
            ring_raw = (u8 *)hw_st_alloc((long)E.size);
        }
        if (!ring_raw) return -1;
        E.ring = ring_raw;
    }
    E.nchunk = E.size >> CHUNK_SHIFT;
    memset(E.ring, 0, E.size);
    /* tampon de test alloue maintenant (rien apres l'init en accessoire), seulement si CEMPTEST.FLG */
    if (test && !test_buf) test_buf = (u8 *)Malloc(CHUNK);
    return 0;
}

void eng_free(void)
{
    hw_st_free(ring_raw);
    ring_raw = 0;
}

/* ------------------------------------------------------------------ */
static u32 cur_offset_sv(void)
{
    if (E.out == ENG_YM) return (u32)ym_play_ptr & 0xffffUL;
    return hw_dma_pos_sv() - (u32)E.ring;
}

static void update_pos_sv(void)
{
    u32 off = cur_offset_sv();
    if (off >= E.size) off = E.last_off;       /* lecture incoherente : ignorer */
    if (off < E.last_off) E.loops++;
    E.last_off = off;
    E.play_abs = E.loops * E.size + off;
    E.rd_abs = E.play_abs >> CHUNK_SHIFT;
}


static void synth_chunk(u8 *dst)
{
    if (test_buf) memcpy(dst, test_buf, CHUNK);
    else memset(dst, 0, CHUNK);
}

/* remplit le bloc wr_abs ; renvoie 1 si un bloc a ete ecrit */
static int fill_one_sv(void)
{
    u8 *dst;
    int st;
    if ((E.wr_abs - E.rd_abs) >= E.nchunk - 1) return 0;          /* anneau plein */
    dst = E.ring + ((E.wr_abs % E.nchunk) << CHUNK_SHIFT);

    if (E.stream > 0 && !E.eof) {
        if (E.test) {
            synth_chunk(dst);
            if (E.test_left && --E.test_left == 0) { E.eof = 1; E.eof_abs = E.wr_abs + 1; }
        } else {
            if (FLOCK) return 0;                                    /* bus occupe : plus tard */
            st = ce_read_sv(E.stream, dst);
            if (st == CE_EOF) {
                E.eof = 1;
                E.eof_abs = E.wr_abs + 1;                           /* bloc complete par des zeros */
            } else if (st != 0) {
                memset(dst, 0, CHUNK);
                E.err = st;
                E.eof = 1;
                E.eof_abs = E.wr_abs;
            }
        }
    } else {
        /* pas de flux : silence, mais seulement 2 blocs d'avance pour que
         * la piste suivante demarre vite quand elle sera prete */
        if ((E.wr_abs - E.rd_abs) >= 2) return 0;
        memset(dst, 0, CHUNK);
    }
    E.wr_abs++;
    return 1;
}

static void eng_vbl(void)
{
    int n;
    if (!E.running || E.inside) return;
    E.inside = 1;
    if (!E.paused) update_pos_sv();
    for (n = 0; n < 2; n++)
        if (!fill_one_sv()) break;
    if (!E.paused && E.wr_abs <= E.rd_abs) {                        /* sous-alimentation */
        E.underruns++;
        E.wr_abs = E.rd_abs + 1;
    }
    E.inside = 0;
}

/* ------------------------------------------------------------------ */
static void ym_silence_sv(void)
{
    volatile u8 *sel = (volatile u8 *)0xffff8800L;
    volatile u8 *dat = (volatile u8 *)0xffff8802L;
    int r;
    u8 m;
    for (r = 8; r <= 10; r++) { *sel = (u8)r; *dat = 0; }
    *sel = 7; m = *sel;
    *dat = (u8)((m & 0xc0) | 0x3f);           /* sons et bruit coupes, ports d'E/S conserves */
}

static void out_stop_sv(void)
{
    if (E.out == ENG_DMA) hw_dma_stop_sv();
    else {
        volatile u8 *tacr = (volatile u8 *)0xfffffa19L;
        volatile u8 *iera = (volatile u8 *)0xfffffa07L;
        volatile u8 *imra = (volatile u8 *)0xfffffa13L;
        *tacr = 0;                            /* Timer A arrete */
        *iera &= ~0x20;
        *imra &= ~0x20;
        ym_silence_sv();
        if (saved_timera) { *(volatile long *)0x134L = saved_timera; saved_timera = 0; }
    }
}

/* ------------------------------------------------------------------ */
/* Programme et accessoire ne doivent pas jouer en meme temps (meme materiel : DMA son, VBL, flux
 * du CosmosEx). L'accessoire publie un petit bloc partage par le cookie "CEMS" :
 * acc_busy = fenetre ouverte ou lecture en cours ; prg_run = le programme tourne. */
#define COOKIE_CEMS 0x43454d53UL
typedef struct { volatile short acc_busy, prg_run; } cemp_shared_t;
static cemp_shared_t  acc_shared;           /* accessoire : le bloc lui-meme */
static cemp_shared_t *shared;               /* programme : bloc de l'accessoire, s'il est charge */

static long find_shared_sv(void)
{
    u32 *p = *(u32 **)0x5a0L;
    shared = 0;
    if (p) for (; p[0]; p += 2) if (p[0] == COOKIE_CEMS) { shared = (cemp_shared_t *)p[1]; break; }
    return 0;
}

static long acc_busy_sv(void) { return shared ? shared->acc_busy : 0; }

int eng_acc_busy(void)                      /* programme : l'accessoire est-il en service ? */
{
    Supexec(find_shared_sv);
    return (int)Supexec(acc_busy_sv);
}

int  eng_prg_running(void) { return acc_shared.prg_run; }       /* accessoire */
void eng_acc_set_busy(int b) { acc_shared.acc_busy = (short)b; }

static long term_handler(void)
{
    /* appele par TOS a la fin du programme, meme en cas de plantage */
    E.running = 0;
    out_stop_sv();
    if (vbl_slot >= 0 && VBLQUEUE[vbl_slot] == eng_vbl) VBLQUEUE[vbl_slot] = 0;
    vbl_slot = -1;
    if (conterm_saved) CONTERM = saved_conterm;
    if (shared) { shared->prg_run = 0; shared = 0; }   /* l'accessoire peut de nouveau servir */
    return 0;
}

static void term_entry(void)
{
    term_handler();
}

static long remove_sv(void)
{
    return term_handler();
}

static long install_sv(void)
{
    int i, n = NVBLS;
    void (* volatile *q)(void) = VBLQUEUE;
    vbl_slot = -1;
    for (i = 0; i < n; i++) {
        if (q[i] == 0) { q[i] = eng_vbl; vbl_slot = i; break; }
    }
    return 0;
}

/* ajoute ou met a jour un cookie (pas d'ajout si la boite a cookies est pleine) */
static void set_cookie_sv(u32 name, u32 val)
{
    u32 *p = *(u32 **)0x5a0L;
    int n = 0;
    if (!p) return;
    for (; p[0]; p += 2, n++) if (p[0] == name) { p[1] = val; return; }
    if ((u32)(n + 1) < p[1]) { p[2] = 0; p[3] = p[1]; p[0] = name; p[1] = val; }
}

/* Accessoire : pas de protection de fin de programme (elle se declencherait a la fin de
 * n'importe quel programme lance depuis le bureau). Un cookie "CEMP" memorise la routine VBL :
 * si GEM redemarre (changement de resolution) et recharge l'accessoire, l'ancienne routine,
 * dont la memoire a ete liberee, est retiree de la file VBL et le son est coupe. */
static long install_acc_sv(void)
{
    u32 *jar = *(u32 **)0x5a0L;
    int i, n = 0;
    if (jar) {
        u32 *p = jar;
        while (p[0]) {
            if (p[0] == 0x43454d50UL) {                     /* "CEMP" */
                void (*old)(void) = (void (*)(void))p[1];
                void (* volatile *q)(void) = VBLQUEUE;
                for (i = 0; i < NVBLS; i++) if (q[i] == old) q[i] = 0;
                if (mach.has_dma) hw_dma_stop_sv();
                *(volatile u8 *)0xfffffa19L = 0;              /* Timer A arrete */
                *(volatile u8 *)0xfffffa07L &= ~0x20;
                p[1] = (u32)eng_vbl;
                goto done;
            }
            p += 2;
            n++;
        }
        if ((u32)(n + 1) < p[1]) {                          /* place libre : ajout du cookie */
            p[2] = 0;
            p[3] = p[1];
            p[0] = 0x43454d50UL;
            p[1] = (u32)eng_vbl;
        }
    }
done:
    set_cookie_sv(COOKIE_CEMS, (u32)&acc_shared);
    install_sv();
    return 0;
}

void eng_install_acc(void)
{
    Supexec(install_acc_sv);
}

static long prg_claim_sv(void)
{
    find_shared_sv();
    if (shared) shared->prg_run = 1;
    return 0;
}

void eng_install(void)
{
    Supexec(prg_claim_sv);
    Supexec(install_sv);
    old_term = (long)Setexc(0x102, (void (*)(void))term_entry);
}

void eng_remove(void)
{
    Supexec(remove_sv);
    if (old_term) (void)Setexc(0x102, (void (*)(void))old_term);
}

/* ------------------------------------------------------------------ */
static long prefill_sv(void)
{
    u32 target = E.nchunk / 2;
    while (E.wr_abs < target) {
        if (!fill_one_sv()) break;
        if (E.eof) break;
    }
    return 0;
}

static u8 *start_from;

static long out_start_sv(void)
{
    if (E.out == ENG_DMA) {
        hw_dma_start_sv(E.ring, E.ring + E.size, E.ratecode, E.stereo, start_from);
    }
    return 0;
}

static long keyclick_off_sv(void)
{
    if (!conterm_saved) { saved_conterm = CONTERM; conterm_saved = 1; }
    CONTERM = (u8)(CONTERM & ~1);             /* le clic clavier passe par le YM */
    return 0;
}

static long ym_init_sv(void)
{
    if (!saved_timera) saved_timera = *(volatile long *)0x134L;
    volatile u8 *sel = (volatile u8 *)0xffff8800L;
    volatile u8 *dat = (volatile u8 *)0xffff8802L;
    int r;
    for (r = 0; r <= 10; r++) {
        if (r == 7) continue;
        *sel = (u8)r; *dat = 0;
    }
    ym_silence_sv();
    return 0;
}

int eng_start(int stream, int rate, int ratecode, int stereo)
{
    E.running = 0;
    E.paused = 0;
    E.inside = 0;
    E.rate = rate;
    E.ratecode = ratecode;
    E.stereo = stereo;
    E.bps = (u32)rate * (stereo ? 2 : 1);
    E.wr_abs = E.rd_abs = 0;
    E.play_abs = 0;
    E.loops = 0;
    E.last_off = 0;
    E.stream = stream;
    E.eof = 0;
    E.eof_abs = 0;
    E.err = 0;
    E.underruns = 0;

    Supexec(prefill_sv);
    if (E.err) return E.err;

    if (E.out == ENG_DMA) {
        start_from = E.ring;
        E.running = 1;
        Supexec(out_start_sv);
    } else {
        int data = 614400 / rate;
        Supexec(keyclick_off_sv);
        Supexec(ym_init_sv);
        ym_play_ptr = E.ring;
        E.running = 1;
        Xbtimer(0, 1, data, ym_timera);       /* Timer A, diviseur 4 */
        Jenabint(13);
    }
    return 0;
}

static long stop_sv(void)
{
    E.running = 0;
    out_stop_sv();
    if (conterm_saved) { CONTERM = saved_conterm; conterm_saved = 0; }
    return 0;
}

void eng_stop(void)
{
    Supexec(stop_sv);
    E.paused = 0;
    E.stream = 0;
}

static long pause_sv(void)
{
    if (E.out == ENG_DMA) hw_dma_stop_sv();
    return 0;
}

void eng_pause(int on)
{
    if (!E.running) return;
    if (on && !E.paused) {
        E.paused = 1;
        if (E.out == ENG_DMA) Supexec(pause_sv);
        else Jdisint(13);
    } else if (!on && E.paused) {
        if (E.out == ENG_DMA) {
            start_from = E.ring + (E.last_off & ~1UL);
            Supexec(out_start_sv);
        } else {
            Jenabint(13);
        }
        E.paused = 0;
    }
}

void eng_attach(int stream, u32 *start_bytes)
{
    *start_bytes = E.wr_abs << CHUNK_SHIFT;
    E.err = 0;
    E.stream = stream;                         /* d'abord le flux, ensuite la reprise */
    E.eof = 0;
}

u32 eng_play_bytes(void)
{
    return E.play_abs;
}

void eng_test_track(int idx)
{
    static const u16 notes[8] = { 440, 494, 523, 587, 659, 698, 784, 880 };
    u32 f = notes[idx & 7], ph = 0, st;
    long i;
    u8 *nb;
    if (!test_buf) return;
    st = (u32)((f << 16) / (u32)E.rate) << 16;
    nb = test_buf;
    for (i = 0; i < CHUNK; ) {
        u16 p = (u16)(ph >> 16);
        int v = (p & 0x8000) ? (0xffff - p) : p;
        signed char smp = (signed char)((v >> 8) - 64);
        ph += st;
        nb[i++] = (u8)smp;
        if (E.stereo) nb[i++] = (u8)smp;
    }
    E.test_left = (u32)(20UL * E.bps / CHUNK) + 1;  /* environ 20 secondes par piste */
}
