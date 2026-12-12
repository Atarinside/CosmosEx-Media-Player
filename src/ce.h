/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - dialogue avec le CosmosEx (module "media streaming", ce_main_app) */
#ifndef CE_H
#define CE_H
#include "hw.h"

/* codes de retour du CosmosEx (mediastreaming_commands.h) */
#define CE_OK            0x00
#define CE_EOF           0xf0
#define CE_ERR_FILE      0xf9
#define CE_ERR_PARAM     0xfa
#define CE_ERR_INTERNAL  0xfb
#define CE_ERR_RX        0xfc
#define CE_ERR_STREAM    0xfd
#define CE_ERR_HANDLE    0xfe
#define CE_ERR_CMD       0xff

#define CE_CHUNK_CODE    4                  /* 512 << 4 = 8192 octets */
#define CE_CHUNK         (512L << CE_CHUNK_CODE)

typedef struct {
    u32  hdrsize;
    u32  datasize;
    u32  encoding;      /* 2 = PCM 8 bits signe */
    u32  rate;
    u32  channels;
    char title[64];
    char artist[64];
    char album[64];
} ce_info_t;

extern int  ce_id;          /* identifiant ACSI du CosmosEx, -1 si absent */
extern u16  ce_drivemap;    /* bit n = lecteur n (A=0) traduit par le CosmosEx */

int  ce_init(void);                         /* alloue le tampon ST-RAM */
int  ce_find(int preferred);                /* cherche le CosmosEx, renvoie l'ID ou -1 */
int  ce_read_drivemap(void);
int  ce_open(const char *path, int rate, int mono);     /* >0 = numero de flux, sinon -statut */
int  ce_info(int h, ce_info_t *inf);        /* 0 si ok, sinon statut */
int  ce_close(int h);
int  ce_read_sv(int h, u8 *dst);            /* superviseur (VBL) : lit CE_CHUNK octets */
const char *ce_errtext(int st);

#endif
