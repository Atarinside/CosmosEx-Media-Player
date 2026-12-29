/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - liste de lecture */
#ifndef PLAYLIST_H
#define PLAYLIST_H

#define PL_MAX   500
#define PL_PATH  128
#define PL_DISP  64

typedef struct {
    char path[PL_PATH];
    char disp[PL_DISP];     /* "Artiste - Titre" une fois connu, sinon vide */
    char tagged;            /* 1 = tags deja cherches */
} pl_item_t;

extern pl_item_t *pl;
extern int        pl_n;

int         pl_init(void);
int         pl_add(const char *path);           /* 0 ok, -1 plein, 1 deja present */
void        pl_remove(int i);
void        pl_swap(int a, int b);
void        pl_shuffle_tail(int from);
void        pl_shuffle_place(int idx, int after);
void        pl_clear(void);
int         pl_add_dir(const char *dir);        /* renvoie le nombre de fichiers ajoutes */
int         pl_load_m3u(const char *file);
int         pl_save_m3u(const char *file);
const char *pl_basename(const char *path);
int         pl_is_audio(const char *name);

/* ordre aleatoire */
void        pl_shuffle_build(int first);
int         pl_shuffle_pos(int idx);
int         pl_shuffle_at(int pos);

#endif
