/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - dialogue avec le CosmosEx
 * Protocole : ce-atari/ce_main_app/mediastreaming (Thomas Bernard)
 *   commande ACSI 6 octets : id<<5, 'C', 'E', 6, commande, argument
 *   1 ouvrir (512 octets ecrits : "CEMP" + parametres + chemin)
 *   2 infos  (512 octets lus : en-tete .AU)
 *   3 lire   (argument = code taille<<5 | flux)
 *   4 fermer
 */
#include <string.h>
#include <mint/osbind.h>
#include "ce.h"
#include "lang.h"
#include "charset.h"

#define HOSTMOD_TRANSLATED  3
#define HOSTMOD_MEDIA       6
#define TRAN_CMD_IDENTIFY   0
#define GD_CUSTOM_getConfig 0x61

int ce_id = -1;
u16 ce_drivemap = 0;

static u8 *sbuf;            /* 512 octets en ST-RAM */
static u8  cmd[6];

int ce_init(void)
{
    if (!sbuf) sbuf = (u8 *)hw_st_alloc(512);
    return sbuf ? 0 : -1;
}

static void mkcmd(int module, int c, int arg)
{
    cmd[0] = (u8)(ce_id << 5);
    cmd[1] = 'C';
    cmd[2] = 'E';
    cmd[3] = (u8)module;
    cmd[4] = (u8)c;
    cmd[5] = (u8)arg;
}

static int identify(int id)
{
    int st;
    int save = ce_id;
    ce_id = id;
    mkcmd(HOSTMOD_TRANSLATED, TRAN_CMD_IDENTIFY, 0);
    memset(sbuf, 0, 512);
    st = hw_acsi_cmd(ACSI_READ, cmd, sbuf, 1, 100);
    ce_id = save;
    if (st != 0) return 0;
    return memcmp(sbuf, "CosmosEx translated disk", 24) == 0;
}

int ce_find(int preferred)
{
    int id;
    if (preferred >= 0 && preferred < 8 && identify(preferred)) {
        ce_id = preferred;
        return ce_id;
    }
    for (id = 0; id < 8; id++) {
        if (id == preferred) continue;
        if (identify(id)) { ce_id = id; return ce_id; }
    }
    ce_id = -1;
    return -1;
}

int ce_read_drivemap(void)
{
    int st;
    if (ce_id < 0) return -1;
    mkcmd(HOSTMOD_TRANSLATED, GD_CUSTOM_getConfig, 0);
    memset(sbuf, 0, 512);
    st = hw_acsi_cmd(ACSI_READ, cmd, sbuf, 1, 200);
    if (st != 0) return -1;
    ce_drivemap = (u16)((sbuf[0] << 8) | sbuf[1]);
    return 0;
}

int ce_open(const char *path, int rate, int mono)
{
    u8 *p = sbuf;
    int st, n;
    if (ce_id < 0) return -CE_ERR_CMD;
    memset(sbuf, 0, 512);
    memcpy(p, "CEMP", 4); p += 4;
    *p++ = 0x00; *p++ = 0x01;                       /* MEDIAPARAM_AUDIORATE */
    *p++ = (u8)(rate >> 8); *p++ = (u8)rate;
    *p++ = 0x00; *p++ = 0x02;                       /* MEDIAPARAM_FORCEMONO */
    *p++ = 0x00; *p++ = (u8)(mono ? 1 : 0);
    *p++ = 0x00; *p++ = 0xff;                       /* MEDIAPARAM_PATH (toujours en dernier) */
    n = (int)strlen(path);
    if (n > 512 - 16) n = 512 - 16;
    memcpy(p, path, n);
    mkcmd(HOSTMOD_MEDIA, 1, 0);
    st = hw_acsi_cmd(ACSI_WRITE, cmd, sbuf, 1, 600);
    if (st >= 1 && st <= 8) return st;              /* numero de flux */
    return -(st ? st : CE_ERR_INTERNAL);
}

static int key_eq(const char *a, const char *k, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        char c = a[i];
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c != k[i]) return 0;
    }
    return 1;
}

/* les cles ecrites par ffmpeg sont "Title=", "Artist=", "Album=" (casse variable selon la version) */
static void get_tag(const char *ann, int len, const char *key, char *out, int outlen)
{
    int klen = (int)strlen(key);
    int i = 0;
    out[0] = 0;
    while (i < len) {
        int s = i, e;
        while (i < len && ann[i] && ann[i] != '\n') i++;
        e = i;
        if (e - s > klen && key_eq(ann + s, key, klen) && ann[s + klen] == '=') {
            int n = e - s - klen - 1;
            if (n > outlen - 1) n = outlen - 1;
            memcpy(out, ann + s + klen + 1, n);
            out[n] = 0;
            return;
        }
        if (i < len && ann[i] == 0) break;
        i++;
    }
}

int ce_info(int h, ce_info_t *inf)
{
    int st, alen;
    u32 *hd;
    if (ce_id < 0) return CE_ERR_CMD;
    mkcmd(HOSTMOD_MEDIA, 2, h);
    memset(sbuf, 0, 512);
    st = hw_acsi_cmd(ACSI_READ, cmd, sbuf, 1, 1200);       /* ffmpeg peut mettre du temps a demarrer */
    if (st != 0) return st;
    hd = (u32 *)sbuf;
    if (hd[0] != 0x2e736e64UL) return CE_ERR_STREAM;        /* ".snd" */
    inf->hdrsize  = hd[1];
    inf->datasize = hd[2];
    inf->encoding = hd[3];
    inf->rate     = hd[4];
    inf->channels = hd[5];
    alen = (int)(inf->hdrsize > 512 ? 512 : inf->hdrsize) - 24;
    if (alen < 0) alen = 0;
    get_tag((char *)sbuf + 24, alen, "title",  inf->title,  sizeof(inf->title));
    get_tag((char *)sbuf + 24, alen, "artist", inf->artist, sizeof(inf->artist));
    get_tag((char *)sbuf + 24, alen, "album",  inf->album,  sizeof(inf->album));
    utf8_to_atari(inf->title);
    utf8_to_atari(inf->artist);
    utf8_to_atari(inf->album);
    if (inf->rate == 0 || inf->channels == 0 || inf->channels > 2) return CE_ERR_STREAM;
    return 0;
}

int ce_close(int h)
{
    if (ce_id < 0 || h <= 0) return 0;
    mkcmd(HOSTMOD_MEDIA, 4, h);
    return hw_acsi_cmd(ACSI_READ, cmd, sbuf, 1, 400);
}

/* Appelee depuis la VBL (superviseur). Commande construite localement :
 * la VBL peut interrompre le programme principal pendant qu'il prepare 'cmd'. */
int ce_read_sv(int h, u8 *dst)
{
    u8 c[6];
    c[0] = (u8)(ce_id << 5);
    c[1] = 'C';
    c[2] = 'E';
    c[3] = HOSTMOD_MEDIA;
    c[4] = 3;
    c[5] = (u8)((CE_CHUNK_CODE << 5) | (h & 0x1f));
    return hw_acsi_cmd_sv(ACSI_READ, c, dst, (int)(CE_CHUNK / 512), 200);
}

const char *ce_errtext(int st)
{
    switch (st) {
    case CE_EOF:          return tr(E_EOF);
    case CE_ERR_FILE:     return tr(E_FILE);
    case CE_ERR_PARAM:    return tr(E_PARAM);
    case CE_ERR_INTERNAL: return tr(E_INTERNAL);
    case CE_ERR_RX:       return tr(E_RX);
    case CE_ERR_STREAM:   return tr(E_STREAM);
    case CE_ERR_HANDLE:   return tr(E_HANDLE);
    case CE_ERR_CMD:      return tr(E_CMD);
    case ACSI_TIMEOUT:    return tr(E_TIMEOUT);
    }
    return tr(E_UNKNOWN);
}
