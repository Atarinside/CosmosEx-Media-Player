/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - visualiseur : vumetre, oscilloscope, analyseur de spectre, cascade (spectrogramme) */
#ifndef VIS_H
#define VIS_H

#define VIS_VU      0
#define VIS_SCOPE   1
#define VIS_SPEC    2
#define VIS_WATER   3
#define VIS_NMODES  4

#define VIS_MAXW    320     /* taille maximale de la fenetre (redimensionnable) */
#define VIS_MAXH    200
#define VIS_MINW    64
#define VIS_MINH    24

/* zone de couleur : rectangle du tampon a copier avec une couleur donnee */
typedef struct {
    short x, y, w, h;
    short color;        /* 0 vert, 1 jaune, 2 rouge, 3 trait normal */
} vis_zone_t;

typedef struct {
    int             w, h, wdwidth;                       /* taille du tampon 1 bit */
    unsigned short  bits[(VIS_MAXW / 16) * VIS_MAXH];    /* 1 = pixel allume */
    int             nzones;
    vis_zone_t      zones[3];
} vis_buf_t;

extern vis_buf_t vis;

/* machine : 0 = STE 8 MHz, 1 = Mega STE, 2 = TT (68030) */
void vis_init(int machine, int w, int h);
int  vis_mode_ok(int mode);                 /* mode disponible sur cette machine ? */
int  vis_next_mode(int mode);
long vis_frame_ms(void);                    /* intervalle entre deux images */

/* calcule une image a partir de l'anneau audio (8 bits signes) ; playing = 0 : retombee vers zero */
void vis_compute(int mode, const signed char *ring, unsigned long ring_size,
                 unsigned long pos, int stereo, int playing);

#endif
