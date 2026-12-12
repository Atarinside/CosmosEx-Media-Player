/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - moteur audio : anneau en ST-RAM rempli sous VBL, joue par DMA (STE/TT) ou YM (ST) */
#ifndef ENGINE_H
#define ENGINE_H
#include "hw.h"

#define ENG_DMA   1
#define ENG_YM    2

typedef struct {
    int           out;          /* ENG_DMA / ENG_YM */
    u8           *ring;
    u32           size;         /* octets */
    u32           nchunk;
    int           rate;         /* Hz reel */
    int           ratecode;     /* DMA : 0..3 */
    int           stereo;
    u32           bps;          /* octets par seconde */
    volatile int  running;
    volatile int  paused;
    volatile int  inside;
    volatile u32  wr_abs;       /* prochain bloc a remplir (compteur absolu) */
    volatile u32  rd_abs;       /* bloc en cours de lecture */
    volatile u32  play_abs;     /* position de lecture en octets (absolue) */
    volatile u32  loops;
    volatile u32  last_off;
    volatile int  stream;       /* flux CosmosEx en cours de remplissage, 0 = aucun */
    volatile int  eof;          /* flux termine */
    volatile u32  eof_abs;      /* wr_abs apres le dernier bloc utile */
    volatile int  err;          /* dernier statut d'erreur, 0 = aucun */
    volatile u32  underruns;
    volatile int  test;         /* mode test : son de synthese au lieu du CosmosEx */
    volatile u32  test_phase;
    volatile u32  test_step;
    volatile u32  test_left;    /* blocs restants avant "fin de fichier" en mode test */
} engine_t;

extern engine_t E;

int  eng_alloc(int out, int test);                    /* reserve l'anneau (ST-RAM) */
void eng_free(void);
void eng_install(void);                     /* VBL + protection fin de programme */
void eng_install_acc(void);                 /* VBL pour l'accessoire */
void eng_remove(void);
int  eng_acc_busy(void);                    /* programme : accessoire en service (fenetre ou lecture) */
int  eng_prg_running(void);                 /* accessoire : le programme tourne */
void eng_acc_set_busy(int b);               /* accessoire : publier son etat */

/* demarrage d'une lecture depuis zero ; le flux doit etre ouvert et ses infos lues */
int  eng_start(int stream, int rate, int ratecode, int stereo);
void eng_stop(void);
void eng_pause(int on);
void eng_attach(int stream, u32 *start_bytes);   /* enchaine un nouveau flux (meme format) */
u32  eng_play_bytes(void);
void eng_test_track(int idx);               /* mode test : prepare un son pour la piste idx */

#endif
