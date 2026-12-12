/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - couche materielle Atari
 * Code ACSI derive de listacsi (Thomas Bernard / Jookie), adapte :
 *  - delais d'attente comptes au timer 200 Hz (independant de la vitesse CPU : TT, Mega STE)
 *  - invalidation du cache de donnees 68030 apres lecture DMA (TT)
 */
#include <mint/osbind.h>
#include "hw.h"

machine_t mach;

/* --- registres DMA disque --- */
#define DMA_DATA   (*(volatile u16 *)0xffff8604L)
#define DMA_MODE   (*(volatile u16 *)0xffff8606L)
#define DMA_HI     (*(volatile u8  *)0xffff8609L)
#define DMA_MID    (*(volatile u8  *)0xffff860bL)
#define DMA_LO     (*(volatile u8  *)0xffff860dL)
#define MFP_GPIP   (*(volatile u8  *)0xfffffa01L)

#define M_A0      0x0002
#define M_HDC     0x0008
#define M_SCREG   0x0010
#define M_NODMA   0x0080
#define M_WR      0x0100

/* --- son DMA --- */
#define SND_CTRL   (*(volatile u8 *)0xffff8901L)
#define SND_SHI    (*(volatile u8 *)0xffff8903L)
#define SND_SMID   (*(volatile u8 *)0xffff8905L)
#define SND_SLO    (*(volatile u8 *)0xffff8907L)
#define SND_CHI    (*(volatile u8 *)0xffff8909L)
#define SND_CMID   (*(volatile u8 *)0xffff890bL)
#define SND_CLO    (*(volatile u8 *)0xffff890dL)
#define SND_EHI    (*(volatile u8 *)0xffff890fL)
#define SND_EMID   (*(volatile u8 *)0xffff8911L)
#define SND_ELO    (*(volatile u8 *)0xffff8913L)
#define SND_MODE   (*(volatile u8 *)0xffff8921L)

/* --- microwire --- */
#define MW_DATA    (*(volatile u16 *)0xffff8922L)
#define MW_MASK    (*(volatile u16 *)0xffff8924L)

/* ------------------------------------------------------------------ */
static u32 ck_name, ck_val;
static long ck_found;

static long get_cookie_sv(void)
{
    u32 *jar = *(u32 **)0x5a0L;
    ck_found = 0;
    if (!jar) return 0;
    while (jar[0]) {
        if (jar[0] == ck_name) { ck_val = jar[1]; ck_found = 1; break; }
        jar += 2;
    }
    return 0;
}

long hw_get_cookie(u32 name, u32 *value)
{
    ck_name = name;
    Supexec(get_cookie_sv);
    if (ck_found && value) *value = ck_val;
    return ck_found;
}

void hw_detect(void)
{
    u32 v;
    mach.has_dma = 0;
    mach.has_mwire = 0;
    mach.cpu = 0;
    mach.mch = 0;
    if (hw_get_cookie(0x5f435055UL /* _CPU */, &v)) mach.cpu = (int)v;
    if (hw_get_cookie(0x5f4d4348UL /* _MCH */, &v)) mach.mch = v;
    if (hw_get_cookie(0x5f534e44UL /* _SND */, &v)) mach.has_dma = (v & 2) ? 1 : 0;
    /* LMC1992 : STE (1:0), Mega STE (1:16), TT (2:0). Pas sur Falcon (3). */
    if (mach.has_dma) {
        u16 fam = (u16)(mach.mch >> 16);
        mach.has_mwire = (fam == 1 || fam == 2);
    }
}

/* ------------------------------------------------------------------ */
void *hw_st_alloc(long size)
{
    long p = (long)Mxalloc(size, 0);          /* 0 = ST-RAM uniquement */
    if (p == -32L || p == 0L) {               /* TOS 1.x : Mxalloc inconnu -> Malloc = ST-RAM */
        p = (long)Malloc(size);
    }
    if (p <= 0L) return 0;
    return (void *)p;
}

void hw_st_free(void *p)
{
    if (p) Mfree(p);
}

/* ------------------------------------------------------------------ */
void hw_cache_inval_sv(void)
{
    if (mach.cpu == 30) {
        __asm__ volatile(
            ".word 0x4e7a,0x0002\n\t"     /* movec cacr,d0 */
            "ori.w #0x0808,%%d0\n\t"      /* CI + CD : vider caches instructions et donnees */
            ".word 0x4e7b,0x0002\n\t"     /* movec d0,cacr */
            ::: "d0", "memory");
    }
}


/* ------------------------------------------------------------------ */
static int wait_irq(u32 timeout)
{
    u32 t0 = HZ200;
    while (MFP_GPIP & 0x20) {
        if ((HZ200 - t0) > timeout) return -1;
    }
    return 0;
}

static void set_dma_addr(u32 a)
{
    DMA_LO  = (u8)(a);
    DMA_MID = (u8)(a >> 8);
    DMA_HI  = (u8)(a >> 16);
}

/* Appelee avec FLOCK deja positionne par l'appelant ou ici. */
int hw_acsi_cmd_sv(int read, const u8 *cmd, u8 *buf, int sectors, u32 timeout)
{
    int i, status;
    u16 wr1, wr2;

    FLOCK = -1;
    set_dma_addr((u32)buf);

    DMA_MODE = M_NODMA | M_HDC;
    DMA_DATA = cmd[0];
    DMA_MODE = M_NODMA | M_HDC | M_A0;
    if (wait_irq(20)) goto fail;

    for (i = 1; i < 5; i++) {
        DMA_DATA = cmd[i];
        DMA_MODE = M_NODMA | M_HDC | M_A0;
        if (wait_irq(20)) goto fail;
    }

    if (read) { wr1 = M_WR; wr2 = 0; }
    else      { wr1 = 0;    wr2 = M_WR; }

    DMA_MODE = wr1 | M_NODMA | M_SCREG;       /* bascule R/W = vide la FIFO */
    DMA_MODE = wr2 | M_NODMA | M_SCREG;
    DMA_DATA = (u16)sectors;
    DMA_MODE = wr2 | M_NODMA | M_HDC | M_A0;
    DMA_DATA = cmd[5];
    DMA_MODE = wr2;                           /* lance le transfert */

    if (wait_irq(timeout)) goto fail;
    DMA_MODE = wr2 | M_NODMA | M_HDC | M_A0;
    status = DMA_DATA & 0xff;

    DMA_MODE = M_NODMA;
    FLOCK = 0;
    if (read) hw_cache_inval_sv();
    return status;

fail:
    DMA_MODE = M_NODMA;
    FLOCK = 0;
    return ACSI_TIMEOUT;
}

static int          a_read, a_sectors, a_result;
static const u8    *a_cmd;
static u8          *a_buf;
static u32          a_timeout;

static long acsi_stub(void)
{
    u32 t0 = HZ200;
    /* attendre que le bus soit libre (disquette, disque dur, VBL...) */
    while (FLOCK) {
        if ((HZ200 - t0) > 400) { a_result = ACSI_TIMEOUT; return 0; }
    }
    a_result = hw_acsi_cmd_sv(a_read, a_cmd, a_buf, a_sectors, a_timeout);
    return 0;
}

int hw_acsi_cmd(int read, const u8 *cmd, u8 *buf, int sectors, u32 timeout)
{
    a_read = read; a_cmd = cmd; a_buf = buf; a_sectors = sectors; a_timeout = timeout;
    Supexec(acsi_stub);
    return a_result;
}

/* ------------------------------------------------------------------ */
u32 hw_dma_pos_sv(void)
{
    u32 a, b;
    do {
        a = ((u32)SND_CHI << 16) | ((u32)SND_CMID << 8) | SND_CLO;
        b = ((u32)SND_CHI << 16) | ((u32)SND_CMID << 8) | SND_CLO;
    } while ((a ^ b) & 0xffff00UL);           /* relire si le compteur a change en cours de lecture */
    return b;
}

static void set_start(u32 a)
{
    SND_SHI = (u8)(a >> 16); SND_SMID = (u8)(a >> 8); SND_SLO = (u8)a;
}

void hw_dma_stop_sv(void)
{
    SND_CTRL = 0;
}

/* Demarre la lecture en boucle sur [start,end[ en commencant a 'from'.
 * Les registres debut/fin sont pris en compte au debut de chaque trame :
 * on lance a 'from' puis on remet 'start' pour les tours suivants. */
void hw_dma_start_sv(u8 *start, u8 *end, int ratecode, int stereo, u8 *from)
{
    u32 e = (u32)end;
    long n;
    SND_CTRL = 0;
    set_start((u32)from);
    SND_EHI = (u8)(e >> 16); SND_EMID = (u8)(e >> 8); SND_ELO = (u8)e;
    SND_MODE = (u8)((ratecode & 3) | (stereo ? 0 : 0x80));
    SND_CTRL = 3;                             /* lecture + boucle */
    for (n = 0; n < 2000; n++) {              /* attendre que la trame soit lancee */
        u32 p = hw_dma_pos_sv();
        if (p >= (u32)from && p < e) break;
    }
    set_start((u32)start);
}

/* ------------------------------------------------------------------ */
static u16 mw_val;

static long mw_stub(void)
{
    long n = 30000;
    while (MW_MASK != 0x07ff && --n) ;
    MW_MASK = 0x07ff;
    MW_DATA = mw_val;
    n = 30000;
    while (MW_MASK == 0x07ff && --n) ;        /* debut du decalage */
    n = 30000;
    while (MW_MASK != 0x07ff && --n) ;        /* fin du decalage */
    return 0;
}

void hw_set_volume(int v)
{
    if (!mach.has_mwire) return;
    if (v < 0) v = 0;
    if (v > 40) v = 40;
    mw_val = (u16)(0x4c0 | v);                /* LMC1992 : volume general, -80..0 dB */
    Supexec(mw_stub);
}
