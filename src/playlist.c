/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - liste de lecture (fichiers, dossiers, M3U) */
#include <string.h>
#include <stdlib.h>
#include <mint/osbind.h>
#include "playlist.h"
#include "hw.h"

pl_item_t *pl;
int        pl_n;
static char *pl_scratch;                   /* 32 Ko alloues au demarrage (accessoire : pas de malloc ensuite) */
#define SCRATCH 32768L
static short order[PL_MAX];

int pl_init(void)
{
    pl = (pl_item_t *)malloc(sizeof(pl_item_t) * PL_MAX);
    pl_scratch = (char *)malloc(SCRATCH);
    pl_n = 0;
    return (pl && pl_scratch) ? 0 : -1;
}

const char *pl_basename(const char *path)
{
    const char *b = path, *p;
    for (p = path; *p; p++)
        if (*p == '\\' || *p == ':') b = p + 1;
    return b;
}

static int upc(int c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }

int pl_is_audio(const char *name)
{
    static const char *ext[] = { "MP3", "MP2", "OGG", "OGA", "WMA", "FLA", "WAV", "M4A",
                                 "AAC", "OPU", "AIF", "APE", "MPC", "WV",  "AU",  "SND",
                                 "AC3", "MKA", 0 };
    const char *dot = 0, *p;
    char e[4];
    int i;
    for (p = name; *p; p++) if (*p == '.') dot = p;
    if (!dot) return 0;
    for (i = 0; i < 3 && dot[1 + i]; i++) e[i] = (char)upc(dot[1 + i]);
    e[i] = 0;
    for (i = 0; ext[i]; i++) if (strcmp(e, ext[i]) == 0) return 1;
    return 0;
}

static int same_path(const char *a, const char *b)
{
    while (*a && *b) { if (upc(*a) != upc(*b)) return 0; a++; b++; }
    return *a == *b;
}

int pl_add(const char *path)
{
    int i;
    if (!path || !path[0]) return -1;
    for (i = 0; i < pl_n; i++) if (same_path(pl[i].path, path)) return 1;
    if (pl_n >= PL_MAX) return -1;
    strncpy(pl[pl_n].path, path, PL_PATH - 1);
    pl[pl_n].path[PL_PATH - 1] = 0;
    pl[pl_n].disp[0] = 0;
    pl[pl_n].tagged = 0;
    order[pl_n] = (short)pl_n;                 /* l'ordre aleatoire garde une entree par piste */
    pl_n++;
    return 0;
}

void pl_remove(int i)
{
    int k, w = 0;
    if (i < 0 || i >= pl_n) return;
    memmove(&pl[i], &pl[i + 1], sizeof(pl_item_t) * (pl_n - i - 1));
    for (k = 0; k < pl_n; k++) {               /* l'ordre aleatoire perd cette piste, sans etre retire */
        if (order[k] == i) continue;
        order[w++] = (short)(order[k] > i ? order[k] - 1 : order[k]);
    }
    pl_n--;
}

void pl_clear(void) { pl_n = 0; }

/* echange deux pistes ; l'ordre aleatoire suit les pistes, pas les positions */
void pl_swap(int a, int b)
{
    pl_item_t t;
    int i;
    if (a < 0 || b < 0 || a >= pl_n || b >= pl_n || a == b) return;
    t = pl[a]; pl[a] = pl[b]; pl[b] = t;
    for (i = 0; i < pl_n; i++) {
        if (order[i] == a) order[i] = (short)b;
        else if (order[i] == b) order[i] = (short)a;
    }
}

static int cmp_names(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

int pl_add_dir(const char *dir)
{
    _DTA dta, *old = Fgetdta();
    char mask[PL_PATH + 8];
    char (*names)[14];
    int n = 0, i, added = 0;
    long r;

    names = (char (*)[14])pl_scratch;
    if (!names) return 0;
    strcpy(mask, dir);
    i = (int)strlen(mask);
    if (i && mask[i - 1] != '\\') strcat(mask, "\\");
    strcat(mask, "*.*");
    Fsetdta(&dta);
    r = Fsfirst(mask, 0);
    while (r == 0 && n < PL_MAX) {
        if (pl_is_audio(dta.dta_name)) {
            strncpy(names[n], dta.dta_name, 13);
            names[n][13] = 0;
            n++;
        }
        r = Fsnext();
    }
    Fsetdta(old);
    qsort(names, n, 14, cmp_names);
    for (i = 0; i < n; i++) {
        char full[PL_PATH + 16];
        strcpy(full, dir);
        if (full[0] && full[strlen(full) - 1] != '\\') strcat(full, "\\");
        strcat(full, names[i]);
        if (strlen(full) < PL_PATH && pl_add(full) == 0) added++;
    }
    return added;
}

int pl_load_m3u(const char *file)
{
    long fh, len;
    char *buf, *p, *e;
    char base[PL_PATH];
    int added = 0;

    fh = Fopen(file, 0);
    if (fh < 0) return -1;
    buf = pl_scratch;
    if (!buf) { Fclose((short)fh); return -1; }
    len = Fread((short)fh, 32767L, buf);
    Fclose((short)fh);
    if (len < 0) len = 0;
    buf[len] = 0;

    /* dossier du fichier M3U pour les chemins relatifs */
    strncpy(base, file, PL_PATH - 1); base[PL_PATH - 1] = 0;
    p = (char *)pl_basename(base); *p = 0;

    p = buf;
    {
    char extinf[PL_DISP];
    extinf[0] = 0;
    while (*p) {
        e = p;
        while (*e && *e != '\r' && *e != '\n') e++;
        if (*e) *e++ = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (!strncmp(p, "#EXTINF:", 8)) {            /* #EXTINF:duree,Artiste - Titre */
            char *c = strchr(p, ',');
            if (c) { strncpy(extinf, c + 1, PL_DISP - 1); extinf[PL_DISP - 1] = 0; }
        }
        if (*p && *p != '#') {
            char full[PL_PATH * 2];
            char *q;
            for (q = p; *q; q++) if (*q == '/') *q = '\\';
            if (p[1] == ':' || p[0] == '\\') {
                if (p[0] == '\\') { full[0] = base[0]; full[1] = ':'; strcpy(full + 2, p); }
                else strcpy(full, p);
            } else {
                strcpy(full, base);
                strcat(full, p);
            }
            if (strlen(full) < PL_PATH && pl_add(full) == 0) {
                added++;
                if (extinf[0]) {
                    strcpy(pl[pl_n - 1].disp, extinf);
                    pl[pl_n - 1].tagged = 1;
                }
            }
            extinf[0] = 0;
        }
        p = e;
    }
    }
    return added;
}

int pl_save_m3u(const char *file)
{
    long fh;
    int i;
    fh = Fcreate(file, 0);
    if (fh < 0) return -1;
    Fwrite((short)fh, 9, "#EXTM3U\r\n");
    for (i = 0; i < pl_n; i++) {
        if (pl[i].disp[0]) {                        /* titre memorise : affichage immediat au chargement */
            Fwrite((short)fh, 11, "#EXTINF:-1,");
            Fwrite((short)fh, strlen(pl[i].disp), pl[i].disp);
            Fwrite((short)fh, 2, "\r\n");
        }
        Fwrite((short)fh, strlen(pl[i].path), pl[i].path);
        Fwrite((short)fh, 2, "\r\n");
    }
    Fclose((short)fh);
    return 0;
}

/* ------------------------------------------------------------------ */
static unsigned long rnd_state = 12345;

static int rnd(int n)
{
    rnd_state = rnd_state * 1103515245UL + 12345UL;
    return (int)((rnd_state >> 16) % (unsigned long)n);
}

void pl_shuffle_build(int first)
{
    int i, j;
    short t;
    rnd_state ^= (unsigned long)Random() ^ (unsigned long)pl_n;   /* XBIOS Random */
    for (i = 0; i < pl_n; i++) order[i] = (short)i;
    for (i = pl_n - 1; i > 0; i--) {
        j = rnd(i + 1);
        t = order[i]; order[i] = order[j]; order[j] = t;
    }
    if (first >= 0 && first < pl_n) {                 /* la piste en cours devient la premiere */
        for (i = 0; i < pl_n; i++) if (order[i] == first) break;
        if (i < pl_n) { t = order[0]; order[0] = order[i]; order[i] = t; }
    }
}

/* nouveau tirage des positions from..fin seulement : ce qui a deja ete joue reste avant */
void pl_shuffle_tail(int from)
{
    int i, j;
    short t;
    if (from < 0) from = 0;
    rnd_state ^= (unsigned long)Random() ^ (unsigned long)pl_n;
    for (i = pl_n - 1; i > from; i--) {
        j = from + rnd(i - from + 1);
        t = order[i]; order[i] = order[j]; order[j] = t;
    }
}

/* piste choisie a la main : elle passe juste apres la piste "after" (-1 = en tete),
 * puis les pistes qui suivent sont retirees au sort ; ce qui est avant ne bouge pas */
void pl_shuffle_place(int idx, int after)
{
    int i, q = -1, a = -1;
    for (i = 0; i < pl_n; i++) if (order[i] == idx) { q = i; break; }
    if (q < 0) return;
    for (i = q; i < pl_n - 1; i++) order[i] = order[i + 1];
    if (after >= 0) for (i = 0; i < pl_n - 1; i++) if (order[i] == after) { a = i; break; }
    for (i = pl_n - 1; i > a + 1; i--) order[i] = order[i - 1];
    order[a + 1] = (short)idx;
    pl_shuffle_tail(a + 2);
}

int pl_shuffle_pos(int idx)
{
    int i;
    for (i = 0; i < pl_n; i++) if (order[i] == idx) return i;
    return -1;
}

int pl_shuffle_at(int pos)
{
    if (pos < 0 || pos >= pl_n) return -1;
    return order[pos];
}
