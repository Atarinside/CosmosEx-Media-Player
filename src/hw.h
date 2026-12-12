/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - couche materielle Atari (ACSI, son DMA, YM, microwire, cache)
 * Toutes les fonctions hw_* suffixees _sv doivent etre appelees en superviseur
 * (Supexec ou interruption VBL). Les autres font elles-memes le Supexec.
 */
#ifndef HW_H
#define HW_H

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned long  u32;

/* --- registres --- */
#define FLOCK       (*(volatile short *)0x43eL)
#define HZ200       (*(volatile u32   *)0x4baL)
#define CONTERM     (*(volatile u8    *)0x484L)
#define NVBLS       (*(volatile short *)0x454L)
#define VBLQUEUE    (*(void (* volatile **)(void))0x456L)

#define ACSI_READ   1
#define ACSI_WRITE  0
#define ACSI_TIMEOUT 0x100      /* code retour si pas de reponse */

/* --- machine --- */
typedef struct {
    int  has_dma;       /* son DMA 8 bits (STE, Mega STE, TT) */
    int  has_mwire;     /* LMC1992 / microwire */
    int  cpu;           /* 0, 10, 20, 30 ... (_CPU) */
    u32  mch;           /* cookie _MCH */
} machine_t;

extern machine_t mach;

void hw_detect(void);                       /* remplit mach */
long hw_get_cookie(u32 name, u32 *value);   /* 1 si trouve */

/* allocation en ST-RAM (DMA) */
void *hw_st_alloc(long size);
void  hw_st_free(void *p);

/* cache 68030 : invalider les donnees apres un DMA lu par le CPU */
void hw_cache_inval_sv(void);

/* ACSI : cmd = 6 octets, buffer en ST-RAM, timeout en ticks 200 Hz.
 * Retour : octet de statut (0..255) ou ACSI_TIMEOUT. */
int  hw_acsi_cmd_sv(int read, const u8 *cmd, u8 *buf, int sectors, u32 timeout);
int  hw_acsi_cmd(int read, const u8 *cmd, u8 *buf, int sectors, u32 timeout);

/* son DMA */
void hw_dma_start_sv(u8 *start, u8 *end, int ratecode, int stereo, u8 *from);
void hw_dma_stop_sv(void);
u32  hw_dma_pos_sv(void);                   /* adresse courante */

/* volume LMC1992 0..40 */
void hw_set_volume(int v);

/* utilitaire superviseur */

#endif
