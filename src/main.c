/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - CosmosEx Media Player, interface GEM
 *
 * Lecteur audio pour Atari ST / STE / Mega STE / TT equipe d'un CosmosEx.
 * Le decodage (MP3, OGG, FLAC, WMA, WAV...) est fait par ffmpeg sur le Raspberry Pi
 * du CosmosEx ; l'Atari recoit du PCM 8 bits par le port ACSI.
 *
 * Base : prototype cemediap.ttp de Thomas Bernard (nanard), 2016.
 *
 * NB : chaines en jeu de caracteres Atari : \x82=e aigu, \x8a=e grave, \x85=a grave,
 *      \x88=e circonflexe, \x87=c cedille, \x93=o circonflexe, \x90=E aigu.
 */
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <gem.h>
#include <mint/osbind.h>
#include "hw.h"
#include "ce.h"
#include "engine.h"
#include "playlist.h"
#include "lang.h"
#include "tags.h"
#include "vis.h"

#define APPNAME   "CosmosEx Media Player"
#define VERSION   "1.7"
#define INFNAME   "CEMPLAY.INF"
#define AUTOLIST  "CEMPLAY.M3U"

#define WKIND (NAME | MOVER | CLOSER | UPARROW | DNARROW | VSLIDE)   /* pas de SIZER : EmuTOS ajoute une bande vide ; poignee maison */

#define WHITE_C 0
#define BLACK_C 1

/* ------------------------------------------------------------------ */
/* etat global                                                         */
/* ------------------------------------------------------------------ */
static short vh, wh = -1;
static short cw, ch, bw, bh_;
static short scr_w, scr_h;
/* l'ecran : les rectangles rendus par le systeme ne sont pas limites au bord de l'ecran ;
 * une fenetre qui deborde a droite ferait dessiner au-dela de la fin de ligne (reapparition a gauche) */
static GRECT scr_rect;
static short work_x, work_y, work_w, work_h;
static short app_id;

static int  test_mode;
static long auto_quit_ms;         /* test automatique : quitter apres N ms */
static int  shuffle;
static int  repeat_mode;        /* 0 non, 1 tout, 2 une piste */
static int  quality = 1;        /* 1 haute, 0 basse */
static int  volume = 20;        /* cran 0..20 (0 = muet, 1..20 = -38..0 dB), toujours applique au demarrage */
#define VOL_MAX 20
static int lmc_of(int step) { return step <= 0 ? 0 : 20 + step; }   /* LMC1992 : 0..40 = -80..0 dB */
static int  sel = -1;           /* ligne selectionnee */
static int  top_line;           /* premiere ligne affichee */
static char last_dir[PL_PATH];
static char app_dir[PL_PATH];
static char status_msg[48];
static long status_until;

/* lecture */
#define PS_STOP     0
#define PS_OPENING  1
#define PS_PLAY     2
static int ps = PS_STOP;
#ifdef CEMP_ACC
static int acc_autoplayed;         /* accessoire : lecture automatique deja faite */
#endif

static short       win_x = -1, win_y = -1;   /* derniere position de la fenetre principale */
static int         g_quit;              /* demande de fin du programme */

/* fenetre visualiseur */
#define VKIND (NAME | MOVER | CLOSER)    /* pas de SIZER : il ajoute des bordures vides ; poignee maison */
#define VGRIP 12                            /* cote de la poignee de redimensionnement (coin bas droit) */
static short vis_wh = -1;
static int   vis_want;                  /* ouverte (memorise dans l'INF) */
/* fichier passe au lancement (double-clic) : 0 = ajoute a la liste habituelle,
 * 1 = liste a part (CEMPLAY.M3U garde), 2 = nouvelle liste habituelle */
enum { ARG_ADD, ARG_NEW, ARG_REPLACE };
static int   arg_mode = ARG_NEW;
static int   keep_autolist;             /* ne pas reecrire CEMPLAY.M3U en quittant */
static int   auto_play = 1;             /* lancer la lecture au demarrage si une liste est chargee */
static int   mouse_off;                 /* souris coupee (touche K) : le son YM ne baisse plus */
static char  list_file[PL_PATH];        /* fichier M3U ouvert ou enregistre ("" = liste habituelle) */
static int   list_dirty;                /* liste modifiee depuis ce fichier */
static int   vis_mode;
static short vis_x = -1, vis_y = -1;
static short vwork_x, vwork_y, vwork_w, vwork_h;
static long  vis_last;
static int   vis_idle;                  /* images calculees depuis l'arret (retombee) */
static int   vis_m;                     /* 0 STE, 1 Mega STE, 2 TT */
static short vis_sw, vis_sh;            /* taille choisie a la souris (0 = taille par defaut) */
static long  vis_cost;                  /* duree moyenne d'une image (ms) */
/* aimant : visualiseur colle a un bord de la fenetre principale */
#define DOCK_NONE  0
#define DOCK_BELOW 1
#define DOCK_RIGHT 2
#define DOCK_ABOVE 3
#define DOCK_LEFT  4
#define SNAP       12                   /* distance d'attraction (points) */
static int   vis_dock;
static short dock_off;                  /* decalage le long du bord colle */
static void  vis_follow(void);
static void  main_resize_drag(void);
static void  act_add_file(void);
static void  start_chosen(int idx);
static int   dock_pos(short w, short h, short *x, short *y);
static char  vis_title[40];
static short ncolors = 2;
static int   has_blitter;

/* lignes defilantes (titre et artiste / album) */
#define MARQ_LEN (PL_PATH + 8)
typedef struct { int off; long next; char key[MARQ_LEN]; } marq_t;
static marq_t marq_t1, marq_t2;
static int event_step(long timer);
static void vis_set_title(void);
static void toggle_vis(void);
static void vis_next(void);


#ifdef CEMP_ACC
long _stksize = 32768L;                 /* pile de l'accessoire */
static short menu_id = -1;
static int   ce_checked;                /* recherche du CosmosEx deja faite */
#endif

static int        cur = -1;     /* piste entendue */
static u32        cur_start;
static ce_info_t  cur_info;
static int        fill_idx = -1;/* piste dont le flux remplit l'anneau */
static int        nxt = -1;     /* piste suivante deja enchainee */
static u32        nxt_start;
static ce_info_t  nxt_info;
static int        end_pending;
static int        fails;

/* ouverture en cours */
#define OP_NONE     0
#define OP_WAIT     1
#define OP_RESTART  2
static struct {
    int       state;
    int       h;
    int       idx;
    int       chained;
    long      t0;
    ce_info_t info;
} op;

/* geometrie */
static short pad = 4;
static short y_title, y_artist, y_status, y_btn, h_btn, y_tog, h_tog, y_list, h_line, y_bot, h_bot;
static short n_lines;
static short max_lines;           /* lignes de liste que permet l'ecran */
static short want_lines;          /* lignes choisies a la souris (0 = le maximum) */
static short W, H;
static short W0;                 /* largeur de base : les boutons restent places dessus */
static short cols = 38;          /* largeur utile en caracteres */
static short want_cols;          /* largeur choisie a la souris, en caracteres (0 = largeur de base) */
static short max_cols;           /* largeur maximale que permet l'ecran */
#define COLS_BASE 38
#define COLS_MAX  120

/* boutons */
enum { B_PREV, B_PLAY, B_STOP, B_NEXT, B_VIS, B_OPT, B_VOLM, B_VOLBAR, B_VOLP,
       B_SHUF, B_REP, B_QUAL, B_LANG, B_INFO,
       B_ADDF, B_ADDD, B_DEL, B_CLR, B_LOAD, B_SAVE, B_COUNT };
static GRECT btn[B_COUNT];

/* ------------------------------------------------------------------ */
static long ticks_sv;
static long get_ticks_sv(void) { ticks_sv = *(volatile long *)0x4baL; return 0; }
static long now_ms(void)
{
    Supexec(get_ticks_sv);
    return ticks_sv * 5;
}

/* journal de diagnostic : actif si CEMPLAY.DBG ou CEMPTEST.FLG est a cote du programme */
static int   dbg_on;
static int   test_flag;            /* CEMPTEST.FLG present */
static char *dbg_buf;
static long  dbg_len;
#define DBG_MAX 16000L

static void dbg(const char *fmt, ...)
{
    char line[256];
    va_list ap;
    int n;
    if (!dbg_on || !dbg_buf) return;
    n = sprintf(line, "%7ld ", now_ms());
    va_start(ap, fmt);
    n += vsprintf(line + n, fmt, ap);
    va_end(ap);
    strcpy(line + n, "\r\n"); n += 2;
    if (dbg_len + n < DBG_MAX) { memcpy(dbg_buf + dbg_len, line, n); dbg_len += n; }
}

static void dbg_state(const char *what)
{
    dbg("%s sel=%d ps=%d cur=%d nxt=%d fill=%d op=%d/%d play=%lu wr=%lu rd=%lu eof=%d/%lu str=%d err=%d und=%lu",
        what, sel, ps, cur, nxt, fill_idx, op.state, op.idx, (unsigned long)E.play_abs,
        (unsigned long)E.wr_abs, (unsigned long)E.rd_abs, E.eof, (unsigned long)E.eof_abs,
        E.stream, E.err, (unsigned long)E.underruns);
}

static void set_status(const char *s, int seconds)
{
    strncpy(status_msg, s, sizeof(status_msg) - 1);
    status_msg[sizeof(status_msg) - 1] = 0;
    status_until = now_ms() + seconds * 1000L;
}

static void mouse_set(int off);
static int alert(int def, const char *s) { mouse_set(0); return form_alert(def, s); }

/* ------------------------------------------------------------------ */
/* reglages                                                            */
/* ------------------------------------------------------------------ */
static void path_join(char *out, const char *dir, const char *name)
{
    strcpy(out, dir);
    if (out[0] && out[strlen(out) - 1] != '\\') strcat(out, "\\");
    strcat(out, name);
}

static void load_settings(void)
{
    char f[PL_PATH + 16], buf[512];
    long fh, n;
    char *p, *e;
    path_join(f, app_dir, INFNAME);
    fh = Fopen(f, 0);
    if (fh < 0) return;
    n = Fread((short)fh, sizeof(buf) - 1, buf);
    Fclose((short)fh);
    if (n <= 0) return;
    buf[n] = 0;
    for (p = buf; *p; p = e) {
        e = p;
        while (*e && *e != '\r' && *e != '\n') e++;
        if (*e) *e++ = 0;
        if (!strncmp(p, "VOLUME=", 7)) { volume = atoi(p + 7); if (volume < 0 || volume > VOL_MAX) volume = VOL_MAX; }
        else if (!strncmp(p, "QUAL=", 5)) quality = atoi(p + 5) ? 1 : 0;
        else if (!strncmp(p, "SHUF=", 5)) shuffle = atoi(p + 5) ? 1 : 0;
        else if (!strncmp(p, "REP=", 4)) repeat_mode = atoi(p + 4) % 3;
        else if (!strncmp(p, "DIR=", 4)) { strncpy(last_dir, p + 4, PL_PATH - 1); last_dir[PL_PATH - 1] = 0; }
        else if (!strncmp(p, "CEID=", 5)) ce_id = atoi(p + 5);
        else if (!strncmp(p, "LANG=", 5)) lang = (p[5] == 'E' || p[5] == 'e') ? 1 : 0;
        else if (!strncmp(p, "VIS=", 4)) vis_want = atoi(p + 4) ? 1 : 0;
        else if (!strncmp(p, "VISMODE=", 8)) vis_mode = atoi(p + 8) % VIS_NMODES;
        else if (!strncmp(p, "WINPOS=", 7)) { char *c = strchr(p, ','); win_x = (short)atoi(p + 7); win_y = c ? (short)atoi(c + 1) : -1; }
        else if (!strncmp(p, "WINLINES=", 9)) want_lines = (short)atoi(p + 9);
        else if (!strncmp(p, "WINCOLS=", 8)) want_cols = (short)atoi(p + 8);
        else if (!strncmp(p, "AUTOPLAY=", 9)) auto_play = atoi(p + 9) ? 1 : 0;
        else if (!strncmp(p, "ARGMODE=", 8)) { arg_mode = atoi(p + 8); if (arg_mode < 0 || arg_mode > 2) arg_mode = ARG_NEW; }
        else if (!strncmp(p, "VISDOCK=", 8)) { char *c = strchr(p, ','); vis_dock = atoi(p + 8); dock_off = c ? (short)atoi(c + 1) : 0; if (vis_dock < 0 || vis_dock > 4) vis_dock = 0; }
        else if (!strncmp(p, "VISSIZE=", 8)) { char *c = strchr(p, ','); vis_sw = (short)atoi(p + 8); vis_sh = c ? (short)atoi(c + 1) : 0; }
        else if (!strncmp(p, "VISPOS=", 7)) { char *c = strchr(p, ','); vis_x = (short)atoi(p + 7); vis_y = c ? (short)atoi(c + 1) : -1; }
    }
}

static void save_settings(void)
{
    char f[PL_PATH + 16], buf[512];
    long fh;
    short w, h;
    /* positions des fenetres ouvertes */
    if (wh >= 0) wind_get(wh, WF_CURRXYWH, &win_x, &win_y, &w, &h);
    if (vis_wh >= 0) wind_get(vis_wh, WF_CURRXYWH, &vis_x, &vis_y, &w, &h);
    path_join(f, app_dir, INFNAME);
    sprintf(buf, "VOLUME=%d\r\nQUAL=%d\r\nSHUF=%d\r\nREP=%d\r\nDIR=%s\r\nCEID=%d\r\nLANG=%s\r\nVIS=%d\r\nVISMODE=%d\r\nWINPOS=%d,%d\r\nVISPOS=%d,%d\r\nVISSIZE=%d,%d\r\nWINLINES=%d\r\nWINCOLS=%d\r\nVISDOCK=%d,%d\r\nARGMODE=%d\r\nAUTOPLAY=%d\r\n",
            volume, quality, shuffle, repeat_mode, last_dir, ce_id, lang ? "EN" : "FR", vis_want, vis_mode,
            win_x, win_y, vis_x, vis_y, vis_sw, vis_sh, want_lines, want_cols, vis_dock, dock_off, arg_mode, auto_play);
    fh = Fcreate(f, 0);
    if (fh < 0) return;                       /* lecteur en lecture seule : tant pis */
    Fwrite((short)fh, strlen(buf), buf);
    Fclose((short)fh);
    if (keep_autolist) return;                /* liste ouverte par double-clic : la liste habituelle reste */
    path_join(f, app_dir, AUTOLIST);
    if (pl_n > 0) pl_save_m3u(f);
    else Fdelete(f);                          /* liste vide : pas de M3U vide, et pas d'ancienne liste rechargee */
}

/* ------------------------------------------------------------------ */
/* parametres audio selon la machine                                   */
/* ------------------------------------------------------------------ */
static int req_rate(int *ratecode)
{
    if (E.out == ENG_DMA) {
        if (ratecode) *ratecode = quality ? 3 : 2;
        return quality ? 50066 : 25033;
    } else {
        int data = quality ? 41 : 61;        /* Timer A : 614400 / data */
        if (ratecode) *ratecode = 0;
        return 614400 / data;
    }
}

static const char *quality_label(void)
{
    if (E.out == ENG_DMA) return quality ? "50 kHz" : "25 kHz";
    return quality ? "15 kHz" : "10 kHz";
}

/* frequence de la piste en cours (le reglage ne s'applique qu'a la piste suivante) */
static const char *playing_rate_label(void)
{
    static char s[12];
    if (ps != PS_PLAY || E.rate <= 0) return quality_label();
    sprintf(s, "%d kHz", (int)((E.rate + 500) / 1000));
    return s;
}

/* ------------------------------------------------------------------ */
/* geometrie                                                           */
/* ------------------------------------------------------------------ */
static void rc_set(GRECT *r, short x, short y, short w, short h) { r->g_x = x; r->g_y = y; r->g_w = w; r->g_h = h; }

static void layout(void)
{
    short x, i, wq, gap = 3, avail, dx, dy, dw, dh, fixed, bx, by, bw2, bh2, ow, oh;
    wind_get(0, WF_WORKXYWH, &dx, &dy, &dw, &dh);
    wind_calc(WC_BORDER, WKIND, 100, 100, 200, 200, &bx, &by, &bw2, &bh2);
    ow = bw2 - 200; oh = bh2 - 200;           /* epaisseur des bordures + ascenseur + titre */
    W0 = COLS_BASE * cw + 2 * pad;
    if (W0 > dw - ow) W0 = dw - ow;
    max_cols = (dw - ow - 2 * pad) / cw;
    if (max_cols > COLS_MAX) max_cols = COLS_MAX;
    W = W0;
    if (want_cols > 0) {
        short c = want_cols > max_cols ? max_cols : want_cols;
        if (c * cw + 2 * pad > W0) W = c * cw + 2 * pad;
    }
    cols = (W - 2 * pad) / cw;
    y_title  = pad;
    y_artist = y_title + ch + 2;
    y_status = y_artist + ch + 2;
    y_btn    = y_status + ch + 5;
    h_btn    = ch + 8;
    y_tog    = y_btn + h_btn + 4;
    h_tog    = ch + 4;
    y_list   = y_tog + h_tog + 6;
    h_line   = ch + 2;
    h_bot    = ch + 4;

    avail = dh - oh;
    fixed = y_list + 6 + h_bot + pad;
    n_lines = (avail - fixed) / h_line;
    if (n_lines > 16) n_lines = 16;
    if (n_lines < 3) n_lines = 3;
    max_lines = n_lines;
    if (want_lines >= 3 && want_lines < n_lines) n_lines = want_lines;
    y_bot = y_list + n_lines * h_line + 6;
    H = y_bot + h_bot + pad;

    /* transport */
    x = pad;
    {
        short tw = ((W0 - 2 * pad) / cw >= COLS_BASE) ? 4 * cw : 3 * cw + 4;  /* plus etroits en basse resolution */
        for (i = B_PREV; i <= B_OPT; i++) { rc_set(&btn[i], x, y_btn, tw, h_btn); x += tw + gap; }
    }
    x += 4;
    rc_set(&btn[B_VOLM], x, y_btn, 2 * cw, h_btn);
    rc_set(&btn[B_VOLP], W0 - pad - 2 * cw, y_btn, 2 * cw, h_btn);
    rc_set(&btn[B_VOLBAR], x + 2 * cw + 4, y_btn + 2, (W0 - pad - 2 * cw - 4) - (x + 2 * cw + 4), h_btn - 4);

    /* options */
    x = pad;
    rc_set(&btn[B_SHUF], x, y_tog, 10 * cw, h_tog); x += 10 * cw + gap;
    rc_set(&btn[B_REP],  x, y_tog, 11 * cw, h_tog); x += 11 * cw + gap;
    rc_set(&btn[B_QUAL], x, y_tog, 7 * cw, h_tog);
    rc_set(&btn[B_INFO], W0 - pad - 3 * cw, y_tog, 3 * cw, h_tog);
    rc_set(&btn[B_LANG], W0 - pad - 6 * cw - gap, y_tog, 3 * cw, h_tog);

    /* liste */
    wq = (W0 - 2 * pad - 6 * gap - cw) / 6;       /* place pour la poignee (largeur d'un caractere) */
    x = pad;
    for (i = B_ADDF; i <= B_SAVE; i++) { rc_set(&btn[i], x, y_bot, wq, h_bot); x += wq + gap; }
}

/* ------------------------------------------------------------------ */
/* dessin                                                              */
/* ------------------------------------------------------------------ */
static short ox, oy;             /* origine ecran de la zone de travail pendant le dessin */

static void fill_rect(short x, short y, short w, short h, short color)
{
    short p[4];
    x += ox; y += oy;
    p[0] = x; p[1] = y; p[2] = x + w - 1; p[3] = y + h - 1;
    vsf_interior(vh, FIS_SOLID);
    vsf_color(vh, color);
    vsf_perimeter(vh, 0);
    v_bar(vh, p);
}

static void frame_rect(short x, short y, short w, short h)
{
    short p[10];
    x += ox; y += oy;
    vsl_color(vh, BLACK_C);
    p[0] = x;         p[1] = y;
    p[2] = x + w - 1; p[3] = y;
    p[4] = x + w - 1; p[5] = y + h - 1;
    p[6] = x;         p[7] = y + h - 1;
    p[8] = x;         p[9] = y;
    v_pline(vh, 5, p);
}

static void hline(short x1, short x2, short y)
{
    short p[4];
    x1 += ox; x2 += ox; y += oy;
    vsl_color(vh, BLACK_C);
    p[0] = x1; p[1] = y; p[2] = x2; p[3] = y;
    v_pline(vh, 2, p);
}

static void text_at(short x, short y, const char *s, short color, int maxchars)
{
    char tmp[COLS_MAX + 4];
    int n = (int)strlen(s);
    if (maxchars > COLS_MAX) maxchars = COLS_MAX;
    if (n > maxchars) n = maxchars;
    memcpy(tmp, s, n);
    tmp[n] = 0;
    vswr_mode(vh, MD_TRANS);
    vst_color(vh, color);
    v_gtext(vh, x + ox, y + oy, tmp);
}

static void vline(short x, short y1, short y2)
{
    short p[4];
    vsl_color(vh, BLACK_C);
    p[0] = x + ox; p[1] = y1 + oy; p[2] = x + ox; p[3] = y2 + oy;
    v_pline(vh, 2, p);
}

static void poly(short n, short *p, short color)
{
    short i;
    for (i = 0; i < n; i++) { p[2 * i] += ox; p[2 * i + 1] += oy; }
    vsf_interior(vh, FIS_SOLID);
    vsf_color(vh, color);
    vsf_perimeter(vh, 0);
    v_fillarea(vh, n, p);
}

static void draw_icon(int id, GRECT *r, short color)
{
    short cx = r->g_x + r->g_w / 2, cy = r->g_y + r->g_h / 2;
    short s = (r->g_h - 6) / 2;          /* demi-hauteur de l'icone */
    short p[8];
    if (s < 3) s = 3;
    switch (id) {
    case B_VIS:
        {
            static const short hh[5] = { 3, 6, 4, 7, 2 };
            short k, bwid = 2, x0 = cx - 7, base = cy + s;
            short unit = (2 * s) / 7 > 0 ? (2 * s) / 7 : 1;
            for (k = 0; k < 5; k++)
                fill_rect(x0 + k * 3, base - hh[k] * unit, bwid, hh[k] * unit + 1, color);
        }
        break;
    case B_PLAY:                           /* bouton unique : pause pendant la lecture, sinon lecture */
        if (ps == PS_PLAY && !E.paused) {
            fill_rect(cx - s / 2 - 2, cy - s, 3, 2 * s + 1, color);
            fill_rect(cx + s / 2 - 1, cy - s, 3, 2 * s + 1, color);
        } else {
            p[0] = cx - s / 2 - 1; p[1] = cy - s;
            p[2] = cx + s / 2 + 2; p[3] = cy;
            p[4] = cx - s / 2 - 1; p[5] = cy + s;
            poly(3, p, color);
        }
        break;
    case B_STOP:
        fill_rect(cx - s + 1, cy - s + 1, 2 * s - 1, 2 * s - 1, color);
        break;
    case B_OPT:                            /* reglages : trois curseurs */
        {
            static const short kx[3] = { 2, -3, 1 };
            short k, y0 = cy - s + 1, dy = s - 1 > 2 ? s - 1 : 2;
            for (k = 0; k < 3; k++) {
                short y = y0 + k * dy;
                fill_rect(cx - 6, y, 13, 1, color);
                fill_rect(cx + kx[k] - 1, y - 1, 3, 3, color);
            }
        }
        break;
    case B_PREV:
        fill_rect(cx - s, cy - s, 2, 2 * s + 1, color);
        p[0] = cx + s; p[1] = cy - s;
        p[2] = cx - s + 2; p[3] = cy;
        p[4] = cx + s; p[5] = cy + s;
        poly(3, p, color);
        break;
    case B_NEXT:
        p[0] = cx - s; p[1] = cy - s;
        p[2] = cx + s - 2; p[3] = cy;
        p[4] = cx - s; p[5] = cy + s;
        poly(3, p, color);
        fill_rect(cx + s - 1, cy - s, 2, 2 * s + 1, color);
        break;
    }
}

static void draw_button(int id, const char *label, int inverted)
{
    GRECT *r = &btn[id];
    short bg = inverted ? BLACK_C : WHITE_C, fg = inverted ? WHITE_C : BLACK_C;
    fill_rect(r->g_x, r->g_y, r->g_w, r->g_h, bg);
    frame_rect(r->g_x, r->g_y, r->g_w, r->g_h);
    /* ombre */
    hline(r->g_x + 1, r->g_x + r->g_w, r->g_y + r->g_h);
    vline(r->g_x + r->g_w, r->g_y + 1, r->g_y + r->g_h);
    if (label) {
        short tw = (short)strlen(label) * cw;
        text_at(r->g_x + (r->g_w - tw) / 2, r->g_y + (r->g_h - ch) / 2, label, fg, 20);
    } else {
        draw_icon(id, r, fg);
    }
}

/* bouton sans effet : trame blanche par-dessus */
static void grey_button(int id, const char *label)
{
    GRECT *r = &btn[id];
    short p[4];
    draw_button(id, label, 0);
    vsf_interior(vh, FIS_PATTERN); vsf_style(vh, 2); vsf_color(vh, WHITE_C); vsf_perimeter(vh, 0);
    vswr_mode(vh, MD_TRANS);
    p[0] = ox + r->g_x + 1; p[1] = oy + r->g_y + 1; p[2] = ox + r->g_x + r->g_w - 2; p[3] = oy + r->g_y + r->g_h - 2;
    v_bar(vh, p);
    vswr_mode(vh, MD_REPLACE);
}

static void fmt_time(char *out, u32 secs)
{
    if (secs >= 3600) sprintf(out, "%lu:%02lu:%02lu", secs / 3600, (secs / 60) % 60, secs % 60);
    else sprintf(out, "%02lu:%02lu", secs / 60, secs % 60);
}

static u32 elapsed_secs(void)
{
    u32 p;
    if (ps != PS_PLAY || !E.bps) return 0;
    p = eng_play_bytes();
    if (p < cur_start) return 0;
    return (p - cur_start) / E.bps;
}

static void track_label(int i, char *out, int max)
{
    const char *n;
    if (i < 0 || i >= pl_n) { out[0] = 0; return; }
    n = pl[i].disp[0] ? pl[i].disp : pl_basename(pl[i].path);
    strncpy(out, n, max - 1);
    out[max - 1] = 0;
}

static void draw_status_line(void)
{
    char s[80], t[16];
    const char *st;
    fill_rect(pad, y_status, W - 2 * pad, ch, WHITE_C);
    if (status_msg[0] && now_ms() < status_until) {
        text_at(pad, y_status, status_msg, BLACK_C, cols);
        return;
    }
    status_msg[0] = 0;
    if (ps == PS_OPENING) st = tr(S_OPENING);
    else if (ps == PS_PLAY && E.paused) st = tr(S_PAUSED);
    else if (ps == PS_PLAY) st = tr(S_PLAYING);
    else st = tr(S_STOPPED);
    fmt_time(t, elapsed_secs());
    if (pl_n)
        sprintf(s, "%-8s %s  %d/%d  %s%s", st, t, cur >= 0 ? cur + 1 : 0, pl_n, playing_rate_label(),
                (ps == PS_PLAY) ? ((E.out == ENG_DMA && E.stereo) ? tr(S_STEREO) : " mono") : "");
    else
        sprintf(s, "%-8s  %s", st, tr(S_EMPTYLIST));
    if (test_mode) strcat(s, " TEST");
    text_at(pad, y_status, s, BLACK_C, cols);
}

static void draw_volume(void)
{
    GRECT *r = &btn[B_VOLBAR];
    fill_rect(r->g_x, r->g_y, r->g_w, r->g_h, WHITE_C);
    frame_rect(r->g_x, r->g_y, r->g_w, r->g_h);
    if (!mach.has_mwire) {
        vsf_interior(vh, FIS_PATTERN);
        vsf_style(vh, 4);
        vsf_color(vh, BLACK_C);
        {
            short p[4];
            p[0] = ox + r->g_x + 2; p[1] = oy + r->g_y + 2; p[2] = ox + r->g_x + r->g_w - 3; p[3] = oy + r->g_y + r->g_h - 3;
            vsf_perimeter(vh, 0);
            v_bar(vh, p);
        }
    } else {
        char pc[6];
        short w = (short)((long)(r->g_w - 4) * volume / VOL_MAX), tw;
        if (w > 0) fill_rect(r->g_x + 2, r->g_y + 2, w, r->g_h - 4, BLACK_C);
        /* pourcentage au centre, en inversion : lisible sur la partie noire comme sur la blanche */
        sprintf(pc, "%d%%", volume * 100 / VOL_MAX);
        tw = (short)(strlen(pc) * cw);
        if (tw + 4 <= r->g_w - 4) {
            vswr_mode(vh, MD_XOR);
            vst_color(vh, BLACK_C);
            v_gtext(vh, ox + r->g_x + (r->g_w - tw) / 2, oy + r->g_y + (r->g_h - ch) / 2, pc);
            vswr_mode(vh, MD_REPLACE);
        }
    }
}

static void draw_list(void)
{
    short i, y;
    char s[PL_DISP + 8], lab[PL_DISP];
    short lx = pad, lw = W - 2 * pad;
    for (i = 0; i < n_lines; i++) {
        int idx = top_line + i;
        y = y_list + i * h_line;
        if (idx >= pl_n) {
            fill_rect(lx, y, lw, (n_lines - i) * h_line, WHITE_C);
            break;
        }
        track_label(idx, lab, sizeof(lab));
        sprintf(s, "%c%3d %s", (idx == cur && ps != PS_STOP) ? '\x03' : ' ', idx + 1, lab);
        fill_rect(lx, y, lw, h_line, idx == sel ? BLACK_C : WHITE_C);
        text_at(lx + 2, y + 1, s, idx == sel ? WHITE_C : BLACK_C, (lw - 2) / cw);  /* reste dans la ligne */
    }
    if (pl_n == 0) {
        text_at(lx + 2 * cw, y_list + h_line, tr(S_HINT1), BLACK_C, cols - 2);
        text_at(lx + 2 * cw, y_list + 2 * h_line, tr(S_HINT2), BLACK_C, cols - 2);
    }
}

static void header_title(char *t)
{
    if (cur >= 0 && ps != PS_STOP) {
        if (cur_info.title[0]) strcpy(t, cur_info.title);
        else track_label(cur, t, PL_DISP);
    } else strcpy(t, APPNAME);
}

/* deuxieme ligne : artiste / album, sinon chemin du fichier, ou etat du CosmosEx a l'arret */
static void header_artist(char *a)
{
    a[0] = 0;
    if (cur >= 0 && ps != PS_STOP) {
        if (cur_info.artist[0] || cur_info.album[0]) {
            strncat(a, cur_info.artist, MARQ_LEN - 1);
            if (cur_info.artist[0] && cur_info.album[0]) strcat(a, " / ");
            strncat(a, cur_info.album, MARQ_LEN - 1 - strlen(a));
        } else if (cur < pl_n) {
            strncat(a, pl[cur].path, MARQ_LEN - 1);
        }
    } else if (ce_id >= 0) {
        sprintf(a, tr(S_CEID_FMT), ce_id, tr(E.out == ENG_DMA ? S_OUT_DMA : S_OUT_YM));
    } else if (test_mode) {
        strcpy(a, tr(S_TESTMODE));
    }
}

/* ligne de texte, avec defilement si elle depasse la largeur */
static void draw_scroll_line(short y, const char *t, const marq_t *m)
{
    char d[2 * MARQ_LEN + 8];
    int n = (int)strlen(t);
    fill_rect(0, y, W, ch, WHITE_C);
    if (n > cols) {
        int o = m->off % (n + 3);
        strcpy(d, t);
        strcat(d, "   ");
        strcat(d, t);
        text_at(pad, y, d + o, BLACK_C, cols);
    } else {
        text_at(pad, y, t, BLACK_C, cols);
    }
}

static void draw_title(void)
{
    char t[MARQ_LEN];
    header_title(t);
    draw_scroll_line(y_title, t, &marq_t1);
}

static void draw_artist(void)
{
    char a[MARQ_LEN];
    header_artist(a);
    draw_scroll_line(y_artist, a, &marq_t2);
}

static void draw_header(void)
{
    fill_rect(0, 0, W, y_btn, WHITE_C);
    draw_title();
    draw_artist();
    draw_status_line();
}

static void draw_controls(void)
{
    const char *rep[3];
    rep[0] = tr(S_REP0); rep[1] = tr(S_REP1); rep[2] = tr(S_REP2);
    draw_button(B_PREV, 0, 0);
    draw_button(B_PLAY, 0, 0);
    draw_button(B_STOP, 0, 0);
    draw_button(B_NEXT, 0, 0);
    if (mach.has_dma) draw_button(B_VIS, 0, vis_wh >= 0);
    else grey_button(B_VIS, 0);                  /* pas de visualiseur sur ST sans son DMA */
    draw_button(B_OPT, 0, 0);
    if (mach.has_mwire) { draw_button(B_VOLM, "-", 0); draw_button(B_VOLP, "+", 0); }
    else { grey_button(B_VOLM, "-"); grey_button(B_VOLP, "+"); }   /* pas de reglage de volume sur ST */
    draw_volume();
    draw_button(B_SHUF, tr(S_SHUF), shuffle);
    draw_button(B_REP, rep[repeat_mode], repeat_mode != 0);
    draw_button(B_QUAL, quality_label(), 0);
    draw_button(B_LANG, tr(S_LANGBTN), 0);
    draw_button(B_INFO, "?", 0);
}

static void draw_all(void)
{
    draw_header();
    fill_rect(0, y_btn, W, y_list - 3 - y_btn, WHITE_C);
    draw_controls();
    hline(0, W - 1, y_list - 3);
    fill_rect(0, y_list - 2, W, 2, WHITE_C);
    fill_rect(0, y_list, pad, n_lines * h_line, WHITE_C);
    fill_rect(W - pad, y_list, pad, n_lines * h_line, WHITE_C);
    draw_list();
    fill_rect(0, y_list + n_lines * h_line, W, y_bot - 3 - (y_list + n_lines * h_line), WHITE_C);
    hline(0, W - 1, y_bot - 3);
    fill_rect(0, y_bot - 2, W, H - (y_bot - 2), WHITE_C);
    draw_button(B_ADDF, tr(B_L_ADDF), 0);
    draw_button(B_ADDD, tr(B_L_ADDD), 0);
    draw_button(B_DEL,  tr(B_L_DEL), 0);
    draw_button(B_CLR,  tr(B_L_CLR), 0);
    draw_button(B_LOAD, tr(B_L_LOAD), 0);
    draw_button(B_SAVE, tr(B_L_SAVE), 0);
    /* poignee de hauteur : trois diagonales au bout de la rangee */
    {
        short x2 = ox + W - pad - 1, y2 = oy + y_bot + h_bot - 1, k, p[4];
        vswr_mode(vh, MD_REPLACE);
        vsl_color(vh, BLACK_C);
        for (k = 3; k <= 9 && k < h_bot; k += 3) {
            p[0] = x2 - k; p[1] = y2; p[2] = x2; p[3] = y2 - k;
            v_pline(vh, 2, p);
        }
    }
}

/* dessine la zone 'area' (coordonnees ecran) en respectant la liste des rectangles */
static int rc_inter(const GRECT *a, GRECT *b)
{
    short x1 = a->g_x > b->g_x ? a->g_x : b->g_x;
    short y1 = a->g_y > b->g_y ? a->g_y : b->g_y;
    short x2 = (a->g_x + a->g_w) < (b->g_x + b->g_w) ? (a->g_x + a->g_w) : (b->g_x + b->g_w);
    short y2 = (a->g_y + a->g_h) < (b->g_y + b->g_h) ? (a->g_y + a->g_h) : (b->g_y + b->g_h);
    b->g_x = x1; b->g_y = y1; b->g_w = x2 - x1; b->g_h = y2 - y1;
    return (b->g_w > 0 && b->g_h > 0);
}

static void (*part_fn)(void);

static void redraw_area(GRECT *area, void (*fn)(void))
{
    GRECT r, wa;
    short clip[4];
    if (wh < 0) return;
    wind_update(BEG_UPDATE);
    graf_mouse(M_OFF, 0);
    wa.g_x = work_x; wa.g_y = work_y; wa.g_w = work_w; wa.g_h = work_h;
    wind_get(wh, WF_FIRSTXYWH, &r.g_x, &r.g_y, &r.g_w, &r.g_h);
    part_fn = fn;
    while (r.g_w > 0 && r.g_h > 0) {
        if (rc_inter(area, &r) && rc_inter(&wa, &r) && rc_inter(&scr_rect, &r)) {
            clip[0] = r.g_x; clip[1] = r.g_y;
            clip[2] = r.g_x + r.g_w - 1; clip[3] = r.g_y + r.g_h - 1;
            vs_clip(vh, 1, clip);
            ox = work_x; oy = work_y;
            if (part_fn) part_fn(); else draw_all();
        }
        wind_get(wh, WF_NEXTXYWH, &r.g_x, &r.g_y, &r.g_w, &r.g_h);
    }
    vs_clip(vh, 0, clip);
    graf_mouse(M_ON, 0);
    wind_update(END_UPDATE);
}

static void redraw_rel(short x, short y, short w, short h, void (*fn)(void))
{
    GRECT a;
    a.g_x = work_x + x; a.g_y = work_y + y; a.g_w = w; a.g_h = h;
    redraw_area(&a, fn);
}

static void redraw_status(void) { redraw_rel(0, y_status, W, ch, draw_status_line); }
static void redraw_header(void) { redraw_rel(0, 0, W, y_btn, draw_header); }
static void redraw_controls(void) { redraw_rel(0, y_btn, W, y_tog + h_tog + 2 - y_btn, draw_controls); }
static void redraw_playing(void) { redraw_header(); redraw_controls(); }
static void redraw_list(void)   { redraw_rel(0, y_list, W, n_lines * h_line, draw_list); }
static void redraw_track(void)  { redraw_playing(); redraw_list(); }

/* ------------------------------------------------------------------ */
/* ascenseur                                                           */
/* ------------------------------------------------------------------ */
static void update_slider(void)
{
    short size, pos;
    if (wh < 0) return;
    if (pl_n <= n_lines) { size = 1000; pos = 0; top_line = 0; }
    else {
        if (top_line > pl_n - n_lines) top_line = pl_n - n_lines;
        if (top_line < 0) top_line = 0;
        size = (short)(1000L * n_lines / pl_n);
        pos = (short)(1000L * top_line / (pl_n - n_lines));
    }
    wind_set(wh, WF_VSLSIZE, size, 0, 0, 0);
    wind_set(wh, WF_VSLIDE, pos, 0, 0, 0);
}

static void ensure_visible(int idx)
{
    if (idx < 0) return;
    if (idx < top_line) top_line = idx;
    else if (idx >= top_line + n_lines) top_line = idx - n_lines + 1;
    update_slider();
}

static void list_changed(void)
{
    list_dirty = 1;
    if (sel >= pl_n) sel = pl_n - 1;
    if (shuffle) {
        /* seules les pistes pas encore jouees sont retirees au sort, avec les nouvelles */
        int p = (cur >= 0 && cur < pl_n) ? pl_shuffle_pos(cur) : -1;
        pl_shuffle_tail(p + 1);
    }
    update_slider();
    redraw_header();
    redraw_list();
}

/* ------------------------------------------------------------------ */
/* lecture                                                             */
/* ------------------------------------------------------------------ */
static int next_index(int from, int manual)
{
    int pos;
    if (pl_n == 0) return -1;
    if (from < 0) return shuffle ? pl_shuffle_at(0) : 0;
    if (repeat_mode == 2 && !manual) return from;
    if (shuffle) {
        pos = pl_shuffle_pos(from);
        if (pos < 0) return pl_shuffle_at(0);
        if (pos + 1 < pl_n) return pl_shuffle_at(pos + 1);
        if (repeat_mode == 1) { pl_shuffle_build(-1); return pl_shuffle_at(0); }
        return -1;
    }
    if (from + 1 < pl_n) return from + 1;
    if (repeat_mode == 1) return 0;               /* retour au debut seulement avec Rep. : tout */
    return -1;
}

static int prev_index(int from)
{
    int pos;
    if (pl_n == 0) return -1;
    if (from < 0) return 0;
    if (shuffle) {
        pos = pl_shuffle_pos(from);
        return pos > 0 ? pl_shuffle_at(pos - 1) : from;
    }
    return from > 0 ? from - 1 : (repeat_mode == 1 ? pl_n - 1 : 0);
}

static void close_filling_stream(void)
{
    if (E.stream > 0) {
        int h = E.stream;
        E.stream = 0;
        if (!test_mode) ce_close(h);
    }
}

static void stop_all(void)
{
    /* fermer le flux du CosmosEx AVANT d'arreter le moteur : eng_stop() oublie le numero de flux,
     * et le CosmosEx n'accepte que 4 flux ouverts (au-dela : "erreur interne") */
    int h = E.stream;
    E.stream = 0;
    if (E.running) eng_stop();
    if (h > 0 && !test_mode) ce_close(h);
    if (op.state != OP_NONE && op.h > 0 && !test_mode) ce_close(op.h);
    op.state = OP_NONE;
    ps = PS_STOP;
    nxt = -1;
    fill_idx = -1;
    end_pending = 0;
}

static int drive_ok(const char *path)
{
    int d;
    if (test_mode || ce_drivemap == 0) return 1;
    if (!path[0] || path[1] != ':') return 1;
    d = (path[0] | 0x20) - 'a';
    if (d < 0 || d > 15) return 0;
    return (ce_drivemap >> d) & 1;
}

static void show_error(int idx, const char *why)
{
    char s[200];
    sprintf(s, tr(A_CANTPLAY_FMT),
            idx >= 0 && idx < pl_n ? pl_basename(pl[idx].path) : "?", why);
    alert(1, s);
}

/* lance l'ouverture de la piste idx ; chained = enchainement sans couper le son */
static void open_track(int idx, int chained)
{
    int h, rate, mono;
    if (idx < 0 || idx >= pl_n) return;
    if (!drive_ok(pl[idx].path)) {
        if (!chained) {
            show_error(idx, tr(S_NOTCE));
            ps = PS_STOP;
        } else {
            set_status(tr(S_SKIPPED), 3);
            if (++fails < pl_n) { int n = next_index(idx, 0); if (n >= 0 && n != idx) open_track(n, 1); else end_pending = 1; }
            else end_pending = 1;
        }
        return;
    }
    rate = req_rate(0);
    mono = (E.out == ENG_YM) ? 1 : 0;
    if (test_mode) h = 1;
    else h = ce_open(pl[idx].path, rate, mono);
    if (h <= 0) {
        int st = -h;
        if (!chained) { show_error(idx, ce_errtext(st)); ps = PS_STOP; }
        else {
            set_status(tr(S_ERRNEXT), 3);
            if (++fails < pl_n) { int n = next_index(idx, 0); if (n >= 0 && n != idx) open_track(n, 1); else end_pending = 1; }
            else end_pending = 1;
        }
        return;
    }
    op.state = OP_WAIT;
    op.h = h;
    op.idx = idx;
    op.chained = chained;
    op.t0 = now_ms();
    if (!chained) ps = PS_OPENING;
}

static void start_fresh(int idx)
{
    dbg_state("START_FRESH");
    stop_all();
    /* le reglage du LMC1992 peut avoir ete change depuis (systeme, autre programme) : le reappliquer */
    hw_set_volume(lmc_of(volume));
    if (idx < 0 || idx >= pl_n) { redraw_track(); return; }
    fails = 0;
    cur = idx;
    memset(&cur_info, 0, sizeof(cur_info));
    sel = idx;
    ensure_visible(idx);
    open_track(idx, 0);
    redraw_track();
}

static void remember_title(int idx, ce_info_t *inf)
{
    if (idx < 0 || idx >= pl_n || pl[idx].disp[0]) return;
    if (inf->title[0]) {
        if (inf->artist[0]) {
            strncpy(pl[idx].disp, inf->artist, PL_DISP - 1);
            pl[idx].disp[PL_DISP - 1] = 0;
            strncat(pl[idx].disp, " - ", PL_DISP - 1 - strlen(pl[idx].disp));
            strncat(pl[idx].disp, inf->title, PL_DISP - 1 - strlen(pl[idx].disp));
        } else {
            strncpy(pl[idx].disp, inf->title, PL_DISP - 1);
            pl[idx].disp[PL_DISP - 1] = 0;
        }
    }
}

static void test_info(ce_info_t *inf, int idx)
{
    memset(inf, 0, sizeof(*inf));
    inf->rate = req_rate(0);
    inf->channels = (E.out == ENG_DMA) ? 2 : 1;
    sprintf(inf->title, tr(S_TESTTITLE_FMT), idx + 1);
    strcpy(inf->artist, "CEMPLAY");
}

/* appele a chaque tour de boucle */
static void tick(void)
{
    int changed = 0;
    static u32 last_und;
    if (E.underruns != last_und) { last_und = E.underruns; dbg_state("SOUS-ALIM"); }

    /* 1. ouverture en attente */
    if (op.state == OP_WAIT && now_ms() - op.t0 >= (test_mode ? 0 : 1000)) {
        int st, rc, stereo, rate;
        if (test_mode) { test_info(&op.info, op.idx); st = 0; }
        else st = ce_info(op.h, &op.info);
        if (st != 0) {
            if (!test_mode) ce_close(op.h);
            op.state = OP_NONE;
            if (!op.chained) { show_error(op.idx, ce_errtext(st)); ps = PS_STOP; }
            else {
                set_status(tr(S_ERRNEXT), 3);
                if (++fails < pl_n) { int n = next_index(op.idx, 0); if (n >= 0 && n != op.idx) open_track(n, 1); else end_pending = 1; }
                else end_pending = 1;
            }
            redraw_track();
            return;
        }
        remember_title(op.idx, &op.info);
        dbg("INFO idx=%d rate=%lu ch=%lu chained=%d", op.idx, (unsigned long)op.info.rate, (unsigned long)op.info.channels, op.chained);
        rate = req_rate(&rc);
        stereo = (op.info.channels == 2 && E.out == ENG_DMA);
        if (!op.chained) {
            if (test_mode) { E.test = 1; E.rate = rate; E.stereo = stereo; E.bps = (u32)rate * (stereo ? 2 : 1); eng_test_track(op.idx); }
            st = eng_start(op.h, rate, rc, stereo);
            op.state = OP_NONE;
            if (st) {
                eng_stop();
                if (!test_mode) ce_close(op.h);
                show_error(op.idx, ce_errtext(st));
                ps = PS_STOP;
            } else {
                dbg_state("DEMARRE");
                ps = PS_PLAY;
                cur = op.idx; cur_start = 0; cur_info = op.info;
                fill_idx = op.idx;
                fails = 0;
            }
            changed = 1;
        } else if (E.running && stereo == E.stereo && rate == E.rate) {
            if (test_mode) eng_test_track(op.idx);
            eng_attach(op.h, &nxt_start);
            dbg_state("ATTACH");
            nxt = op.idx; nxt_info = op.info;
            fill_idx = op.idx;
            op.state = OP_NONE;
            fails = 0;
        } else {
            op.state = OP_RESTART;           /* format ou frequence differents : attendre la fin de la piste */
            dbg_state("RESTART-ATTENTE");
        }
    }

    /* 2. changement de format : redemarrer quand l'ancienne piste est finie */
    if (op.state == OP_RESTART && (!E.running || eng_play_bytes() >= (E.eof_abs << 13))) {
        int rc, rate = req_rate(&rc), st;
        int stereo = (op.info.channels == 2 && E.out == ENG_DMA);
        eng_stop();
        if (test_mode) eng_test_track(op.idx);
        st = eng_start(op.h, rate, rc, stereo);
        op.state = OP_NONE;
        if (st) { show_error(op.idx, ce_errtext(st)); stop_all(); }
        else { ps = PS_PLAY; cur = op.idx; cur_start = 0; cur_info = op.info; fill_idx = op.idx; nxt = -1; }
        changed = 1;
    }

    if (ps != PS_PLAY) { if (changed) redraw_track(); return; }

    /* 3. fin du flux en cours de remplissage : preparer la suite */
    if (E.eof && E.stream > 0 && op.state == OP_NONE) {
        int n;
        if (E.err && E.err != CE_EOF) set_status(ce_errtext(E.err), 4);
        dbg_state("EOF");
        close_filling_stream();
        n = next_index(fill_idx, 0);
        if (n >= 0) open_track(n, 1);
        else end_pending = 1;
    }

    /* 4. la piste suivante devient audible */
    if (nxt >= 0 && eng_play_bytes() >= nxt_start) {
        int old = cur;
        cur = nxt; cur_start = nxt_start; cur_info = nxt_info;
        nxt = -1;
        dbg_state("BASCULE");
        if (sel < 0 || sel == old) sel = cur;     /* la selection suit la piste en cours */
        ensure_visible(cur);
        changed = 1;
    }

    /* 5. fin de la liste */
    if (end_pending && op.state == OP_NONE && E.stream == 0 && nxt < 0 &&
        eng_play_bytes() >= (E.eof_abs << 13)) {
        stop_all();
        changed = 1;
    }

    if (changed) redraw_track();
}

/* ------------------------------------------------------------------ */
/* actions                                                             */
/* ------------------------------------------------------------------ */
static void act_play(void)
{
    if (ps == PS_PLAY && E.paused) { eng_pause(0); redraw_playing(); return; }
    if (ps == PS_PLAY || ps == PS_OPENING) return;
    if (pl_n == 0) { act_add_file(); if (pl_n == 0) return; }
    if (sel >= 0) start_chosen(sel);
    else start_fresh(shuffle ? pl_shuffle_at(0) : 0);
}

static void act_pause(void)
{
    if (ps != PS_PLAY) return;
    eng_pause(!E.paused);
    redraw_playing();
}

static void act_stop(void)
{
    stop_all();
    redraw_track();
}

/* piste lancee a la main : en aleatoire, elle devient la suivante du tirage,
 * et toutes les pistes pas encore jouees viennent apres elle */
static void start_chosen(int idx)
{
    if (shuffle && idx >= 0 && idx < pl_n && idx != cur)
        pl_shuffle_place(idx, (ps != PS_STOP && cur >= 0) ? cur : -1);
    else if (shuffle && idx >= 0 && idx < pl_n && ps == PS_STOP)
        pl_shuffle_place(idx, -1);
    start_fresh(idx);
}

/* a l'arret : la piste choisie devient la selection, sans lancer la lecture (comme Winamp) */
static void select_stopped(int idx)
{
    if (idx < 0 || idx >= pl_n) return;
    sel = idx;
    ensure_visible(idx);
    redraw_list();
}

static void act_next(void)
{
    if (ps == PS_STOP) { select_stopped(next_index(sel >= 0 ? sel : cur, 1)); return; }
    {
        int n = next_index(cur, 1);
        if (n >= 0) start_fresh(n);
    }
}

static void act_prev(void)
{
    if (ps == PS_STOP) { select_stopped(sel >= 0 ? prev_index(sel) : prev_index(cur)); return; }
    if (ps == PS_PLAY && elapsed_secs() > 3) { start_fresh(cur); return; }
    start_fresh(prev_index(cur));
}

static void act_volume(int d)
{
    if (!mach.has_mwire) return;
    volume += d;
    if (volume < 0) volume = 0;
    if (volume > VOL_MAX) volume = VOL_MAX;
    hw_set_volume(lmc_of(volume));
    redraw_rel(btn[B_VOLBAR].g_x, btn[B_VOLBAR].g_y, btn[B_VOLBAR].g_w, btn[B_VOLBAR].g_h, draw_volume);
}

static void split_fsel(const char *path, const char *file, char *dir, char *full)
{
    char *p;
    strcpy(dir, path);
    p = (char *)pl_basename(dir);
    *p = 0;                                   /* retire le masque "*.*" */
    if (full) path_join(full, dir, file);
    {
        int n = (int)strlen(dir);
        if (n > 3 && dir[n - 1] == '\\') dir[n - 1] = 0;
    }
}

static const char *fs_mask = "*.*";      /* masque du prochain selecteur (*.* ou *.M3U) */

#ifndef CEMP_ACC
static int is_m3u(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (!dot || strchr(dot, '\\')) return 0;
    return (dot[1] | 0x20) == 'm' && dot[2] == '3' && (dot[3] | 0x20) == 'u' && (!dot[4] || (dot[4] | 0x20) == '8');
}
#endif

static int fsel(char *path, char *file, const char *title)
{
    short ex = 0;
    mouse_set(0);
    if (!path[0]) {                           /* aucun dossier memorise : premier lecteur CosmosEx */
        int d, first = -1;
        for (d = 2; d < 16; d++) if ((ce_drivemap >> d) & 1) { first = d; break; }
        if (first < 0) first = Dgetdrv();
        sprintf(path, "%c:\\%s", 'A' + first, fs_mask);
    }
    wind_update(BEG_UPDATE);
    if (aes_global[0] >= 0x0140) fsel_exinput(path, file, &ex, title);   /* TOS 1.04 et plus */
    else fsel_input(path, file, &ex);
    wind_update(END_UPDATE);
    return ex == 1;
}

static char fs_path[PL_PATH + 16];

static void init_fs_path(const char *mask)
{
    fs_mask = mask;
    if (last_dir[0]) {
        strcpy(fs_path, last_dir);
        if (fs_path[strlen(fs_path) - 1] != '\\') strcat(fs_path, "\\");
        strcat(fs_path, mask);
    } else fs_path[0] = 0;
}

static void act_add_file(void)
{
    char file[16] = "", dir[PL_PATH + 16], full[PL_PATH + 32];
    init_fs_path("*.*");
    if (!fsel(fs_path, file, tr(FS_ADDFILE))) return;
    split_fsel(fs_path, file, dir, full);
    strncpy(last_dir, dir, PL_PATH - 1); last_dir[PL_PATH - 1] = 0;
    if (!file[0]) return;
    if (!drive_ok(full)) { alert(1, tr(A_FILE_NOTCE)); return; }
    if (strlen(full) >= PL_PATH) return;
    {
        int r = pl_add(full);
        if (r == 0) { sel = pl_n - 1; ensure_visible(sel); }
        else if (r == 1) { alert(1, tr(A_DUPFILE)); return; }
    }
    list_changed();
}

static void act_add_dir(void)
{
    char file[16] = "", dir[PL_PATH + 16], s[64];
    int n;
    init_fs_path("*.*");
    if (!fsel(fs_path, file, tr(FS_ADDDIR))) return;
    split_fsel(fs_path, file, dir, 0);
    strncpy(last_dir, dir, PL_PATH - 1); last_dir[PL_PATH - 1] = 0;
    if (!drive_ok(dir)) { alert(1, tr(A_DIR_NOTCE)); return; }
    graf_mouse(BUSYBEE, 0);
    n = pl_add_dir(dir);
    graf_mouse(ARROW, 0);
    sprintf(s, tr(S_FILES_FMT), n);
    set_status(s, 3);
    list_changed();
}

static void act_delete(void)
{
    int d = sel;
    if (d < 0 || d >= pl_n) return;
    if (ps != PS_STOP && (d == cur || d == nxt || d == fill_idx || (op.state != OP_NONE && op.idx == d))) {
        /* piste en cours ou deja en preparation : on enchaine sur la suivante */
        int n = next_index(d, 1);
        if (n == d) n = -1;
        stop_all();
        pl_remove(d);
        if (n > d) n--;
        cur = n;                              /* l'ordre aleatoire repart de la piste suivante */
        list_changed();
        if (n >= 0 && n < pl_n) start_fresh(n);
        else redraw_track();
        return;
    }
    if (d < cur) cur--;
    if (d < fill_idx) fill_idx--;
    if (nxt > d) nxt--;
    if (op.state != OP_NONE && op.idx > d) op.idx--;
    pl_remove(d);
    list_changed();
}

/* Maj + fleche : deplacer la piste selectionnee d'un cran */
static int swap_idx(int v, int a, int b) { return v == a ? b : (v == b ? a : v); }

static void act_move(int dir)
{
    int a = sel, b = sel + dir;
    if (a < 0 || a >= pl_n || b < 0 || b >= pl_n) return;
    pl_swap(a, b);
    cur = swap_idx(cur, a, b);
    nxt = swap_idx(nxt, a, b);
    fill_idx = swap_idx(fill_idx, a, b);
    if (op.state != OP_NONE) op.idx = swap_idx(op.idx, a, b);
    sel = b;
    list_dirty = 1;
    ensure_visible(sel);
    redraw_list();
}

static void act_clear(void)
{
    if (!pl_n) return;
    if (alert(2, tr(A_CLEAR)) != 1) return;
    stop_all();
    pl_clear();
    cur = sel = -1;
    top_line = 0;
    list_file[0] = 0;                         /* liste videe : ce n'est plus le fichier ouvert */
    list_changed();
}

static void act_load(void)
{
    char file[16] = "", dir[PL_PATH + 16], full[PL_PATH + 32], s[64];
    int n;
    init_fs_path("*.M3U");
    if (!fsel(fs_path, file, tr(FS_OPEN))) return;
    split_fsel(fs_path, file, dir, full);
    strncpy(last_dir, dir, PL_PATH - 1); last_dir[PL_PATH - 1] = 0;
    if (!file[0]) return;
    {
        int was_empty = (pl_n == 0);
        n = pl_load_m3u(full);
        if (n < 0) { alert(1, tr(A_CANTREAD)); return; }
        sprintf(s, tr(S_TRACKS_FMT), n);
        set_status(s, 3);
        list_changed();
        if (was_empty) { strncpy(list_file, full, PL_PATH - 1); list_file[PL_PATH - 1] = 0; list_dirty = 0; }
    }
}

static int act_save(void)
{
    char file[16], dir[PL_PATH + 16], full[PL_PATH + 32];
    char *dot;
    long fh;
    if (pl_n == 0) { alert(1, tr(A_EMPTYSAVE)); return 0; }
    strcpy(file, tr(S_DEFLIST));
    init_fs_path("*.M3U");
    if (!fsel(fs_path, file, tr(FS_SAVE))) return 0;
    split_fsel(fs_path, file, dir, full);
    strncpy(last_dir, dir, PL_PATH - 1); last_dir[PL_PATH - 1] = 0;
    if (!file[0]) return 0;
    dot = strrchr(full, '.');
    if (!dot || strchr(dot, '\\')) strcat(full, ".M3U");
    fh = Fopen(full, 0);
    if (fh >= 0) {
        Fclose((short)fh);
        if (alert(2, tr(A_OVERWRITE)) != 1) return 0;
    }
    if (pl_save_m3u(full) < 0) { alert(1, tr(A_CANTWRITE)); redraw_status(); return 0; }
    set_status(tr(S_SAVED), 3);
    redraw_status();
    if (strlen(full) < PL_PATH) { strcpy(list_file, full); list_dirty = 0; }
    return 1;
}

#ifndef CEMP_ACC
/* avant de quitter : une liste modifiee qui ne serait pas gardee entierement est proposee a l'enregistrement
 * (liste ouverte depuis un fichier M3U, ou liste a part ouverte par double-clic) ; renvoie 1 pour quitter */
static int confirm_quit(void)
{
    int r;
    if (!list_dirty || pl_n == 0 || (!list_file[0] && !keep_autolist))
        return ps == PS_STOP || alert(1, tr(A_QUITPLAY)) == 1;   /* musique en cours : confirmer */
    r = alert(1, tr(A_SAVEQUIT));
    if (r == 2) return 1;                     /* Quitter sans enregistrer */
    if (r != 1) return 0;                     /* Annuler */
    if (list_file[0]) {
        if (pl_save_m3u(list_file) < 0) { alert(1, tr(A_CANTWRITE)); return 0; }
        list_dirty = 0;
        return 1;
    }
    return act_save();                        /* pas encore de nom : selecteur */
}
#endif

/* reglages : lecture au demarrage, et (programme) liste habituelle quand on ouvre un fichier par double-clic */
static void opt_autoplay(void)
{
    int r = alert(auto_play ? 1 : 2, tr(A_AUTOPLAY));
    if (r == 1 || r == 2) auto_play = (r == 1);
}

static void act_options(void)
{
#ifdef CEMP_ACC
    opt_autoplay();                           /* l'accessoire n'est jamais lance par double-clic */
#else
    int r = alert(1, tr(A_SETTINGS));
    if (r == 1) {
        r = alert(arg_mode + 1, tr(A_ARGMODE));
        if (r >= 1 && r <= 3) arg_mode = r - 1;
    } else if (r == 2) opt_autoplay();
#endif
}

/* souris coupee / retablie (commandes IKBD) : sans paquets souris, la lecture YM n'est plus retardee */
static void mouse_set(int off)
{
    if (off == mouse_off) return;
    if (off) {
        static char c_off[1] = { 0x12 };                  /* desactiver la souris */
        Ikbdws(0, c_off);
    } else {
        static char c_on[3] = { 0x08, 0x0b, 0x01 };       /* mode relatif, seuils 1,1 (reglage du TOS) */
        static char c_thr[1] = { 0x01 };
        Ikbdws(2, c_on);
        Ikbdws(0, c_thr);
    }
    mouse_off = off;
}

static void act_mouse(void)
{
    mouse_set(!mouse_off);
    set_status(tr(mouse_off ? S_MOUSE_OFF : S_MOUSE_ON), 5);
    redraw_status();
}

static void act_info(void)
{
    char s[256];
    sprintf(s, tr(A_INFO_FMT), APPNAME " " VERSION, tr(E.out == ENG_DMA ? S_OUT_DMA : S_OUT_YM),
            (long)(E.size / 1024), (unsigned long)E.underruns);
    alert(1, s);
}

static void toggle_shuffle(void)
{
    shuffle = !shuffle;
    if (shuffle) pl_shuffle_build(cur);
    redraw_controls();
}

static void toggle_repeat(void)
{
    repeat_mode = (repeat_mode + 1) % 3;
    redraw_controls();
}

static void toggle_lang(void)
{
    lang = !lang;
    vis_set_title();
    redraw_track();
    redraw_rel(0, y_bot, W, h_bot + 2, 0);   /* boutons du bas */
}

static void toggle_quality(void)
{
    quality = !quality;
    if (ps == PS_PLAY && req_rate(0) != E.rate) set_status(tr(S_QUALNEXT), 3);
    else status_msg[0] = 0;              /* retour a la frequence en cours : plus de message */
    redraw_playing();
}

/* ------------------------------------------------------------------ */
/* souris / clavier                                                    */
/* ------------------------------------------------------------------ */
static int hit_button(short mx, short my)
{
    int i;
    mx -= work_x; my -= work_y;
    for (i = 0; i < B_COUNT; i++) {
        GRECT *r = &btn[i];
        if (mx >= r->g_x && mx < r->g_x + r->g_w && my >= r->g_y && my < r->g_y + r->g_h) return i;
    }
    return -1;
}

static void wait_release(void)
{
    short mx, my, mb, ks;
    do { graf_mkstate(&mx, &my, &mb, &ks); } while (mb & 1);
}

static void on_click(short mx, short my, short clicks)
{
    int b = hit_button(mx, my);
    short rx = mx - work_x, ry = my - work_y;

    if (b < 0 && ry >= y_bot && ry < y_bot + h_bot && rx >= W - pad - cw - 2) { main_resize_drag(); return; }

    if (b >= 0) {
        if (b == B_VOLBAR) {
            if (mach.has_mwire) {
                GRECT *r = &btn[B_VOLBAR];
                int v = (int)(((long)(rx - r->g_x) * VOL_MAX + (r->g_w - 1) / 2) / (r->g_w - 1));
                act_volume(v - volume);
            }
            return;
        }
        wait_release();
        switch (b) {
        case B_PREV:  act_prev(); break;
        case B_PLAY:  if (ps == PS_PLAY) act_pause(); else act_play(); break;
        case B_STOP:  act_stop(); break;
        case B_NEXT:  act_next(); break;
        case B_VIS:   toggle_vis(); break;
        case B_OPT:   act_options(); break;
        case B_VOLM:  act_volume(-1); break;
        case B_VOLP:  act_volume(1); break;
        case B_SHUF:  toggle_shuffle(); break;
        case B_REP:   toggle_repeat(); break;
        case B_QUAL:  toggle_quality(); break;
        case B_LANG:  toggle_lang(); break;
        case B_INFO:  act_info(); break;
        case B_ADDF:  act_add_file(); break;
        case B_ADDD:  act_add_dir(); break;
        case B_DEL:   act_delete(); break;
        case B_CLR:   act_clear(); break;
        case B_LOAD:  act_load(); break;
        case B_SAVE:  (void)act_save(); break;
        }
        return;
    }
    /* liste */
    if (ry >= y_list && ry < y_list + n_lines * h_line && rx >= pad && rx < W - pad) {
        int idx = top_line + (ry - y_list) / h_line;
        if (idx < pl_n) {
            sel = idx;
            if (clicks >= 2) start_chosen(idx);
            else redraw_list();
        }
    }
}

static int on_key(short key, short kstate)
{
    short sc = (key >> 8) & 0xff, as = key & 0xff;
    if (as >= 'a' && as <= 'z') as -= 32;
    if (kstate & 3) {                         /* Maj : deplacer la piste selectionnee */
        if (sc == 0x48) { act_move(-1); return 0; }
        if (sc == 0x50) { act_move(1); return 0; }
    }
    switch (sc) {
    case 0x48: if (sel > 0) { sel--; ensure_visible(sel); redraw_list(); } return 0;     /* haut */
    case 0x50: if (sel < pl_n - 1) { sel++; ensure_visible(sel); redraw_list(); } return 0; /* bas */
    case 0x4b: act_prev(); return 0;          /* gauche */
    case 0x4d: act_next(); return 0;          /* droite */
    case 0x1c: case 0x72: if (sel >= 0) start_chosen(sel); return 0;  /* Return / Enter */
    case 0x53: act_delete(); return 0;        /* Delete */
    case 0x62: act_info(); return 0;          /* Help */
    }
    switch (as) {
    case ' ': if (ps == PS_PLAY) act_pause(); else act_play(); return 0;
    case 'S': act_stop(); return 0;
    case 'N': act_next(); return 0;
    case 'V': toggle_vis(); return 0;
    case 'M': if (vis_wh >= 0) vis_next(); return 0;
    case 'P': act_prev(); return 0;
    case '+': act_volume(1); return 0;
    case '-': act_volume(-1); return 0;
    case 'A': toggle_shuffle(); return 0;
    case 'R': toggle_repeat(); return 0;
    case 'F': act_add_file(); return 0;
    case 'D': act_add_dir(); return 0;
    case 'O': act_load(); return 0;
    case 'E': act_save(); return 0;
    case 'L': toggle_lang(); return 0;
    case 'K': act_mouse(); return 0;          /* souris coupee / retablie */
    case 'Q': case 0x11: return 1;            /* Q ou Ctrl-Q */
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* fenetre                                                             */
/* ------------------------------------------------------------------ */
static int open_window(void)
{
    short x, y, w, h, dx, dy, dw, dh;
    wind_get(0, WF_WORKXYWH, &dx, &dy, &dw, &dh);
    wind_calc(WC_BORDER, WKIND, 0, 0, W, H, &x, &y, &w, &h);
    w = w - x; h = h - y;                     /* x,y negatifs : bordures */
    {
        short bx, by, bw2, bh2;
        wind_calc(WC_BORDER, WKIND, 100, 100, W, H, &bx, &by, &bw2, &bh2);
        w = bw2; h = bh2;
    }
    if (win_x >= 0) { x = win_x; y = win_y; }
    else { x = dx + (dw - w) / 2; y = dy + (dh - h) / 2; }
    if (x + w > dx + dw) x = dx + dw - w;
    if (y + h > dy + dh) y = dy + dh - h;
    if (x < dx) x = dx;
    if (y < dy) y = dy;
    wh = wind_create(WKIND, dx, dy, dw, dh);
    if (wh < 0) return -1;
    wind_set_str(wh, WF_NAME, " " APPNAME " " VERSION " ");
    wind_open(wh, x, y, w, h);
    wind_get(wh, WF_WORKXYWH, &work_x, &work_y, &work_w, &work_h);
    update_slider();
    return 0;
}

static void move_window(short x, short y, short w, short h)
{
    wind_set(wh, WF_CURRXYWH, x, y, w, h);
    wind_get(wh, WF_WORKXYWH, &work_x, &work_y, &work_w, &work_h);
}

/* ------------------------------------------------------------------ */
/* visualiseur                                                         */
/* ------------------------------------------------------------------ */
static const char *vis_mode_name(int m)
{
    static const char *fr[] = { "VU-m\x8atre", "Oscilloscope", "Spectre", "Cascade" };
    static const char *en[] = { "VU meter", "Oscilloscope", "Spectrum", "Waterfall" };
    return lang ? en[m] : fr[m];
}

static void vis_set_title(void)
{
    if (vis_wh < 0) return;
    sprintf(vis_title, " %s ", vis_mode_name(vis_mode));
    wind_set_str(vis_wh, WF_NAME, vis_title);
}

/* bornes de la zone de dessin : largeur multiple de 16 (mots du tampon 1 bit) */
static void vis_clamp(int *w, int *h)
{
    if (*w < VIS_MINW) *w = VIS_MINW;
    if (*w > VIS_MAXW) *w = VIS_MAXW;
    *w &= ~15;                                /* arrondi vers le bas : ne deborde jamais */
    if (*h < VIS_MINH) *h = VIS_MINH;
    if (*h > VIS_MAXH) *h = VIS_MAXH;
}

/* intervalle entre deux images : la cadence de base, ralentie si la fenetre est grande
 * pour que le visualiseur ne prenne jamais plus d'un tiers du processeur */
static long vis_interval(void)
{
    long base = vis_frame_ms();
    return (3 * vis_cost > base) ? 3 * vis_cost : base;
}

static void vis_setup(short *work_out)
{
    int m = (mach.cpu >= 30) ? 2 : (mach.mch == 0x00010010UL) ? 1 : 0;
    short aspect = (work_out[3] > 0) ? (short)((work_out[4] + work_out[3] / 2) / work_out[3]) : 1;
    int w, h;
    if (scr_h >= 480)       { w = 256; h = 112; }  /* TT, grands ecrans */
    else if (aspect >= 2)   { w = 192; h = 40; }   /* moyenne resolution ST (pixels hauts) */
    else if (scr_w <= 320)  { w = 128; h = 48; }   /* basse resolution */
    else                    { w = 192; h = 80; }   /* haute resolution ST */
    ncolors = work_out[13];
    vis_m = m;
    if (vis_sw > 0 && vis_sh > 0) {           /* taille choisie a la souris lors d'une session precedente */
        w = vis_sw; h = vis_sh;
        if (w > scr_w - 32) w = scr_w - 32;
        if (h > scr_h - 64) h = scr_h - 64;
    }
    vis_clamp(&w, &h);
    vis_init(m, w, h);
    if (!vis_mode_ok(vis_mode)) vis_mode = VIS_VU;
    {
        long b = Blitmode(-1);
        has_blitter = (b >= 0 && (b & 2)) ? 1 : 0;   /* bit 1 : blitter present */
        dbg("blitter : %s (mode %ld)", has_blitter ? "present" : "absent", b);
    }
}

static short zone_color(int c)
{
    if (ncolors >= 8) { static const short k[4] = { 3, 6, 2, 3 }; return k[c]; }  /* vert, jaune, rouge */
    if (ncolors >= 4) { static const short k[4] = { 3, 2, 2, 3 }; return k[c]; }  /* vert, rouge */
    return BLACK_C;
}

static void vis_draw(GRECT *clip)
{
    MFDB src, dst;
    short pxy[8], col[2];
    int z;
    src.fd_addr = vis.bits;
    src.fd_w = (short)vis.w;
    src.fd_h = (short)vis.h;
    src.fd_wdwidth = (short)vis.wdwidth;
    src.fd_stand = 0;
    src.fd_nplanes = 1;
    src.fd_r1 = src.fd_r2 = src.fd_r3 = 0;
    dst.fd_addr = 0;
    for (z = 0; z < vis.nzones; z++) {
        vis_zone_t *zn = &vis.zones[z];
        /* les copies raster ne sont pas decoupees par vs_clip : decoupe manuelle */
        short x1 = vwork_x + zn->x, y1 = vwork_y + zn->y;
        short x2 = x1 + zn->w, y2 = y1 + zn->h;
        if (x1 < clip->g_x) x1 = clip->g_x;
        if (y1 < clip->g_y) y1 = clip->g_y;
        if (x2 > clip->g_x + clip->g_w) x2 = clip->g_x + clip->g_w;
        if (y2 > clip->g_y + clip->g_h) y2 = clip->g_y + clip->g_h;
        if (x2 <= x1 || y2 <= y1) continue;
        pxy[0] = x1 - vwork_x; pxy[1] = y1 - vwork_y; pxy[2] = x2 - 1 - vwork_x; pxy[3] = y2 - 1 - vwork_y;
        pxy[4] = x1;           pxy[5] = y1;           pxy[6] = x2 - 1;           pxy[7] = y2 - 1;
        col[0] = zone_color(zn->color);
        col[1] = WHITE_C;
        vrt_cpyfm(vh, MD_REPLACE, pxy, &src, &dst, col);
    }
    /* poignee de redimensionnement : trois diagonales dans le coin bas droit */
    {
        short x2 = vwork_x + vwork_w - 1, y2 = vwork_y + vwork_h - 1, k, c[4];
        if (x2 - VGRIP < clip->g_x + clip->g_w && y2 - VGRIP < clip->g_y + clip->g_h &&
            x2 >= clip->g_x && y2 >= clip->g_y) {
            c[0] = clip->g_x; c[1] = clip->g_y; c[2] = clip->g_x + clip->g_w - 1; c[3] = clip->g_y + clip->g_h - 1;
            vs_clip(vh, 1, c);
            vswr_mode(vh, MD_REPLACE);
            vsl_color(vh, BLACK_C);
            vsl_width(vh, 1);
            for (k = 3; k <= 9; k += 3) {
                pxy[0] = x2 - k; pxy[1] = y2; pxy[2] = x2; pxy[3] = y2 - k;
                v_pline(vh, 2, pxy);
            }
            vs_clip(vh, 0, c);
        }
    }
}

static void vis_redraw(GRECT *area)
{
    GRECT r, wa;
    short mx, my, mb, ks;
    int hide;
    long blit = -1;
    if (vis_wh < 0) return;
    wind_update(BEG_UPDATE);
    wa.g_x = vwork_x; wa.g_y = vwork_y; wa.g_w = vwork_w; wa.g_h = vwork_h;
    /* cacher la souris seulement si elle est sur la fenetre (evite le clignotement) */
    graf_mkstate(&mx, &my, &mb, &ks);
    hide = (mx >= vwork_x - 16 && mx < vwork_x + vwork_w + 16 && my >= vwork_y - 16 && my < vwork_y + vwork_h + 16);
    if (hide) graf_mouse(M_OFF, 0);
    if (has_blitter) {                        /* blitter present : l'activer pendant nos copies */
        blit = Blitmode(-1);
        if (!(blit & 1)) (void)Blitmode((short)(blit | 1)); else blit = -1;
    }
    wind_get(vis_wh, WF_FIRSTXYWH, &r.g_x, &r.g_y, &r.g_w, &r.g_h);
    while (r.g_w > 0 && r.g_h > 0) {
        if (rc_inter(area, &r) && rc_inter(&wa, &r) && rc_inter(&scr_rect, &r)) vis_draw(&r);
        wind_get(vis_wh, WF_NEXTXYWH, &r.g_x, &r.g_y, &r.g_w, &r.g_h);
    }
    if (blit >= 0) (void)Blitmode((short)blit);
    if (hide) graf_mouse(M_ON, 0);
    wind_update(END_UPDATE);
}

static void vis_redraw_all(void)
{
    GRECT a;
    a.g_x = vwork_x; a.g_y = vwork_y; a.g_w = vwork_w; a.g_h = vwork_h;
    vis_redraw(&a);
}

/* calcule et affiche une image si c'est le moment */
static void vis_step(void)
{
    long now;
    int playing;
    unsigned long pos = 0;
    if (vis_wh < 0) return;
    now = now_ms();
    if (now - vis_last < vis_interval()) return;
    vis_last = now;
    playing = (ps == PS_PLAY && E.running && !E.paused);
    if (playing) vis_idle = 0;
    else if (++vis_idle > 40) return;         /* retombee terminee : plus rien a dessiner */
    if (E.size) {
        pos = eng_play_bytes() % E.size;
        if (E.stereo) pos &= ~1UL;
    }
    {
        static long acc_ms, acc_c, nfr, t_switch;
        long t0 = now_ms(), t1;
        vis_compute(vis_mode, (const signed char *)E.ring, E.size, pos, E.stereo, playing);
        t1 = now_ms();
        vis_redraw_all();
        vis_cost = (3 * vis_cost + (now_ms() - t0) + 2) / 4;   /* moyenne glissante */
        if (dbg_on) {
            acc_ms += now_ms() - t0;
            acc_c += t1 - t0;
            nfr++;
            if (!t_switch) t_switch = now;
            /* mode test automatique : changer de visualiseur toutes les 6 s et noter le cout moyen */
            if (test_mode && auto_quit_ms && now - t_switch > 6000) {
                dbg("VIS mode=%d images=%ld total=%ld calcul=%ld (1/10 ms par image) intervalle=%ld ms",
                    vis_mode, nfr, nfr ? acc_ms * 10 / nfr : 0, nfr ? acc_c * 10 / nfr : 0, vis_interval());
                acc_ms = acc_c = nfr = 0;
                t_switch = now;
                vis_next();
            }
        }
    }
}

static int vis_open(void)
{
    short x, y, w, h, dx, dy, dw, dh, mx, my, mw, mh;
    if (!mach.has_dma) return -1;
    if (vis_wh >= 0) { wind_set(vis_wh, WF_TOP, 0, 0, 0, 0); return 0; }
    wind_get(0, WF_WORKXYWH, &dx, &dy, &dw, &dh);
    wind_calc(WC_BORDER, VKIND, 100, 100, (short)vis.w, (short)vis.h, &x, &y, &w, &h);
    if (vis_x < 0) {
        /* sous la fenetre principale si possible, sinon a droite, sinon en bas de l'ecran */
        mx = my = mw = mh = 0;
        if (wh >= 0) wind_get(wh, WF_CURRXYWH, &mx, &my, &mw, &mh);
        if (wh >= 0 && my + mh + h <= dy + dh) { x = mx; y = my + mh; }
        else if (wh >= 0 && mx + mw + w <= dx + dw) { x = mx + mw; y = my; }
        else { x = dx + dw - w; y = dy + dh - h; }
    } else { x = vis_x; y = vis_y; }
    dock_pos(w, h, &x, &y);                   /* colle a la fenetre principale (aimant) */
    if (x + w > dx + dw) x = dx + dw - w;
    if (y + h > dy + dh) y = dy + dh - h;
    if (x < dx) x = dx;
    if (y < dy) y = dy;
    vis_wh = wind_create(VKIND, x, y, w, h);
    if (vis_wh < 0) return -1;
    sprintf(vis_title, " %s ", vis_mode_name(vis_mode));
    wind_set_str(vis_wh, WF_NAME, vis_title);
    wind_open(vis_wh, x, y, w, h);
    wind_get(vis_wh, WF_WORKXYWH, &vwork_x, &vwork_y, &vwork_w, &vwork_h);
    vis_idle = 0;
    vis_last = 0;
    vis_compute(vis_mode, (const signed char *)E.ring, E.size, 0, E.stereo, 0);
    return 0;
}

/* redimensionnement par la poignee : cadre elastique du systeme (graf_rubberbox),
 * aucun calcul pendant le geste ; nouvelle taille appliquee au lacher */
static void vis_resize_drag(void)
{
    short nw, nh, bx, by, bw2, bh2, dx, dy, dw, dh;
    int ww, wh2;
    wind_update(BEG_MCTRL);
    graf_rubberbox(vwork_x, vwork_y, VIS_MINW, VIS_MINH, &nw, &nh);
    wind_update(END_MCTRL);
    /* rester dans le bureau : bordures comprises */
    wind_get(0, WF_WORKXYWH, &dx, &dy, &dw, &dh);
    wind_calc(WC_BORDER, VKIND, vwork_x, vwork_y, nw, nh, &bx, &by, &bw2, &bh2);
    if (bx + bw2 > dx + dw) nw -= (bx + bw2) - (dx + dw);
    if (by + bh2 > dy + dh) nh -= (by + bh2) - (dy + dh);
    ww = nw; wh2 = nh;
    vis_clamp(&ww, &wh2);
    if (ww == vis.w && wh2 == vis.h) return;
    vis_init(vis_m, ww, wh2);
    vis_sw = (short)vis.w; vis_sh = (short)vis.h;
    vis_cost = 0;
    wind_calc(WC_BORDER, VKIND, vwork_x, vwork_y, (short)vis.w, (short)vis.h, &bx, &by, &bw2, &bh2);
    wind_set(vis_wh, WF_CURRXYWH, bx, by, bw2, bh2);
    wind_get(vis_wh, WF_WORKXYWH, &vwork_x, &vwork_y, &vwork_w, &vwork_h);
    vis_idle = 0;
    vis_compute(vis_mode, (const signed char *)E.ring, E.size, 0, E.stereo, 0);
    vis_redraw_all();                           /* une reduction ne provoque pas de message de redessin */
    vis_follow();                               /* colle au-dessus ou a gauche : se recaler */
}

static void vis_close(void)
{
    short w, h;
    if (vis_wh < 0) return;
    wind_get(vis_wh, WF_CURRXYWH, &vis_x, &vis_y, &w, &h);
    wind_close(vis_wh);
    wind_delete(vis_wh);
    vis_wh = -1;
}

static void toggle_vis(void)
{
    if (!mach.has_dma) return;
    if (vis_wh >= 0) { vis_close(); vis_want = 0; }
    else { vis_want = 1; vis_open(); }
    redraw_controls();
}

static void vis_next(void)
{
    vis_mode = vis_next_mode(vis_mode);
    vis_set_title();
    vis_idle = 0;
    vis_compute(vis_mode, (const signed char *)E.ring, E.size, 0, E.stereo, 0);   /* efface */
    vis_redraw_all();
}

/* defilement des deux lignes d'en-tete : un caractere toutes les 300 ms, pause de 2 s en debut */
static int marquee_line(marq_t *m, const char *t)
{
    long now;
    if (strcmp(t, m->key)) {                  /* nouveau texte : repartir du debut */
        strncpy(m->key, t, MARQ_LEN - 1);
        m->key[MARQ_LEN - 1] = 0;
        m->off = 0;
        m->next = now_ms() + 2000;
        return 0;
    }
    if ((int)strlen(t) <= cols) return 0;
    now = now_ms();
    if (now < m->next) return 0;
    m->off = (m->off + 1) % ((int)strlen(t) + 3);
    m->next = now + (m->off == 0 ? 2000 : 300);
    return 1;
}

static void marquee_step(void)
{
    char t[MARQ_LEN];
    if (wh < 0) return;
    header_title(t);
    if (marquee_line(&marq_t1, t)) redraw_rel(0, y_title, W, ch, draw_title);
    header_artist(t);
    if (marquee_line(&marq_t2, t)) redraw_rel(0, y_artist, W, ch, draw_artist);
}

/* lecture des tags en tache de fond : une piste par tour de boucle, lignes visibles d'abord */
static int tags_pending(void)
{
    int i;
    for (i = 0; i < pl_n; i++) if (!pl[i].tagged) return 1;
    return 0;
}

static void tags_step(void)
{
    int i, idx = -1;
    for (i = top_line; i < top_line + n_lines && i < pl_n; i++)
        if (!pl[i].tagged) { idx = i; break; }
    if (idx < 0)
        for (i = 0; i < pl_n; i++) if (!pl[i].tagged) { idx = i; break; }
    if (idx < 0) return;
    pl[idx].tagged = 1;
    if (!pl[idx].disp[0] && tags_read(pl[idx].path, pl[idx].disp, PL_DISP) == 0) {
        if (idx >= top_line && idx < top_line + n_lines)
            redraw_rel(0, y_list + (idx - top_line) * h_line, W, h_line, draw_list);
    }
}

static void __attribute__((unused)) close_main_window(void)
{
    short w, h;
    mouse_set(0);                             /* jamais de fenetre fermee avec la souris coupee */
    if (wh < 0) return;
    wind_get(wh, WF_CURRXYWH, &win_x, &win_y, &w, &h);
    wind_close(wh);
    wind_delete(wh);
    wh = -1;
}

/* ------------------------------------------------------------------ */
/* aimant entre le visualiseur et la fenetre principale                */
/* ------------------------------------------------------------------ */
static int overlap(short a, short al, short b, short bl) { return a < b + bl && b < a + al; }

/* position proposee pour le visualiseur : collee a un bord si elle en est a moins de SNAP points */
static int vis_snap(short *x, short *y, short w, short h)
{
    short mx, my, mw, mh;
    int side = DOCK_NONE;
    if (wh < 0) return DOCK_NONE;
    wind_get(wh, WF_CURRXYWH, &mx, &my, &mw, &mh);
    if (overlap(*x, w, mx, mw) && abs(*y - (my + mh)) < SNAP) { *y = my + mh; side = DOCK_BELOW; }
    else if (overlap(*x, w, mx, mw) && abs(*y + h - my) < SNAP) { *y = my - h; side = DOCK_ABOVE; }
    else if (overlap(*y, h, my, mh) && abs(*x - (mx + mw)) < SNAP) { *x = mx + mw; side = DOCK_RIGHT; }
    else if (overlap(*y, h, my, mh) && abs(*x + w - mx) < SNAP) { *x = mx - w; side = DOCK_LEFT; }
    if (side == DOCK_BELOW || side == DOCK_ABOVE) {           /* alignement des bords gauches ou droits */
        if (abs(*x - mx) < SNAP) *x = mx;
        else if (abs(*x + w - (mx + mw)) < SNAP) *x = mx + mw - w;
        dock_off = *x - mx;
    } else if (side != DOCK_NONE) {
        if (abs(*y - my) < SNAP) *y = my;
        else if (abs(*y + h - (my + mh)) < SNAP) *y = my + mh - h;
        dock_off = *y - my;
    }
    return side;
}

/* visualiseur colle : le replacer contre la fenetre principale (deplacee ou redimensionnee) */
/* position du visualiseur (taille w,h bordures comprises) colle a la fenetre principale */
static int dock_pos(short w, short h, short *x, short *y)
{
    short mx, my, mw, mh;
    if (wh < 0 || vis_dock == DOCK_NONE) return 0;
    wind_get(wh, WF_CURRXYWH, &mx, &my, &mw, &mh);
    switch (vis_dock) {
    case DOCK_BELOW: *x = mx + dock_off; *y = my + mh; break;
    case DOCK_ABOVE: *x = mx + dock_off; *y = my - h;  break;
    case DOCK_RIGHT: *x = mx + mw; *y = my + dock_off; break;
    default:         *x = mx - w;  *y = my + dock_off; break;
    }
    return 1;
}

static void vis_follow(void)
{
    short x, y, w, h, nx, ny;
    if (vis_wh < 0) return;
    wind_get(vis_wh, WF_CURRXYWH, &x, &y, &w, &h);
    if (!dock_pos(w, h, &nx, &ny) || (nx == x && ny == y)) return;
    wind_set(vis_wh, WF_CURRXYWH, nx, ny, w, h);
    wind_get(vis_wh, WF_WORKXYWH, &vwork_x, &vwork_y, &vwork_w, &vwork_h);
}

/* fenetre principale : hauteur (lignes de la liste) et largeur (texte plus long) ;
 * les boutons ne bougent pas, la rangee du bas suit le bas de la liste */
static void main_resize_drag(void)
{
    short x, y, w, h, nw, nh, d, c, fixed = H - n_lines * h_line, bcols = (W0 - 2 * pad) / cw;
    GRECT a;
    wind_update(BEG_MCTRL);
    graf_rubberbox(work_x, work_y, W0, fixed + 3 * h_line, &nw, &nh);
    wind_update(END_MCTRL);
    d = (short)((nh - fixed) / h_line);   /* lignes qui tiennent dans la hauteur demandee */
    if (d < 3) d = 3;
    if (d > max_lines) d = max_lines;
    c = (short)((nw - 2 * pad) / cw);     /* caracteres qui tiennent dans la largeur demandee */
    if (c > max_cols) c = max_cols;
    if (c < bcols) c = bcols;
    if (d == n_lines && c == cols) return;
    want_lines = (d == max_lines) ? 0 : d;
    want_cols = (c <= bcols) ? 0 : c;
    layout();
    wind_calc(WC_BORDER, WKIND, work_x, work_y, W, H, &x, &y, &w, &h);
    wind_set(wh, WF_CURRXYWH, x, y, w, h);
    wind_get(wh, WF_WORKXYWH, &work_x, &work_y, &work_w, &work_h);
    update_slider();
    a.g_x = work_x; a.g_y = work_y; a.g_w = work_w; a.g_h = work_h;
    redraw_area(&a, 0);                           /* une reduction ne provoque pas de message de redessin */
    vis_follow();
}

static void on_message(short *m, int *quit)
{
    switch (m[0]) {
    case WM_REDRAW:
        {
            GRECT a;
            a.g_x = m[4]; a.g_y = m[5]; a.g_w = m[6]; a.g_h = m[7];
            if (m[3] == wh) redraw_area(&a, 0);
            else if (m[3] == vis_wh) vis_redraw(&a);
        }
        break;
    case WM_TOPPED:
        if (m[3] == wh || m[3] == vis_wh) wind_set(m[3], WF_TOP, 0, 0, 0, 0);
        break;
    case WM_CLOSED:
#ifndef CEMP_ACC
        if (m[3] == wh && confirm_quit()) *quit = 1;
#else
        if (m[3] == wh) *quit = 1;
#endif
        else if (m[3] == vis_wh) { vis_close(); vis_want = 0; redraw_controls(); }
        break;
    case WM_MOVED:
        if (m[3] == wh) { move_window(m[4], m[5], m[6], m[7]); vis_follow(); }
        else if (m[3] == vis_wh) {
            vis_dock = vis_snap(&m[4], &m[5], m[6], m[7]);
            wind_set(vis_wh, WF_CURRXYWH, m[4], m[5], m[6], m[7]);
            wind_get(vis_wh, WF_WORKXYWH, &vwork_x, &vwork_y, &vwork_w, &vwork_h);
        }
        break;
    case WM_ARROWED:
        if (m[3] != wh) break;
        switch (m[4]) {
        case WA_UPPAGE: top_line -= n_lines; break;
        case WA_DNPAGE: top_line += n_lines; break;
        case WA_UPLINE: top_line--; break;
        case WA_DNLINE: top_line++; break;
        }
        update_slider();
        redraw_list();
        break;
    case WM_VSLID:
        if (m[3] != wh) break;
        if (pl_n > n_lines) top_line = (int)((long)m[4] * (pl_n - n_lines) / 1000);
        update_slider();
        redraw_list();
        break;
    case AP_TERM:
        *quit = 1;
        break;
    }
}

/* ------------------------------------------------------------------ */
/* demarrage                                                           */
/* ------------------------------------------------------------------ */
static void __attribute__((unused)) get_cwd(char *out)
{
    int d = Dgetdrv();
    out[0] = (char)('A' + d);
    out[1] = ':';
    Dgetpath(out + 2, 0);
    if (!out[2]) strcpy(out + 2, "\\");
}

/* ferme les flux laisses ouverts par une session precedente (plantage, ancienne version) */
static void close_stale_streams(void)
{
    int h;
    if (ce_id < 0) return;
    for (h = 1; h <= 4; h++) ce_close(h);
}

static int find_ce(void)
{
    int pref = ce_id;
    char flag[PL_PATH + 16];
    _DTA dta, *old = Fgetdta();
    long r;
    /* fichier CEMPTEST.FLG a cote du programme : mode test direct (emulateur) */
    path_join(flag, app_dir, "CEMPTEST.FLG");
    Fsetdta(&dta);
    r = Fsfirst(flag, 0);
    Fsetdta(old);
    if (r == 0) return 0;                       /* options AUTO= deja lues dans l'init */
    for (;;) {
        graf_mouse(BUSYBEE, 0);
        if (ce_find(pref) >= 0) {
            ce_read_drivemap();
            close_stale_streams();
            dbg("CosmosEx ID %d lecteurs %04x", ce_id, ce_drivemap);
            graf_mouse(ARROW, 0);
            return 1;
        }
        graf_mouse(ARROW, 0);
        switch (alert(1, tr(A_NOCE))) {
        case 1: break;
        case 2: return 0;
        default: return -1;
        }
    }
}

#ifdef CEMP_ACC
static long bootdev_sv;
static long get_bootdev_sv(void) { bootdev_sv = *(volatile short *)0x446L; return 0; }
#endif

static void write_log(void)
{
    if (dbg_on && dbg_buf) {
        char df[PL_PATH + 16];
        long fh;
        path_join(df, app_dir, "CEMPLAY.LOG");
        fh = Fcreate(df, 0);
        if (fh >= 0) { Fwrite((short)fh, dbg_len, dbg_buf); Fclose((short)fh); }
    }
}

/* une iteration de la boucle d'evenements ; renvoie 1 pour quitter (programme) */
static int event_step(long timer)
{
    short m[8], mx, my, mb, ks, key, clicks, ev;
    int quit = 0;
    int mask = MU_MESAG | MU_TIMER;
    int tagging = tags_pending();
#ifdef CEMP_ACC
    eng_acc_set_busy(wh >= 0 || ps != PS_STOP);   /* lu par CEMPLAY.PRG a son lancement */
#endif
    if (wh >= 0) mask |= MU_BUTTON | MU_KEYBD;
    if (tagging && timer > 20L) timer = 20L;    /* tags a lire : tourner plus vite */
    if (vis_wh >= 0 && timer > vis_interval() / 2) timer = vis_interval() / 2;
    if (wh >= 0 && timer > 100L) timer = 100L;  /* titre defilant */
    /* 258,3,0 : n'importe quel bouton enfonce (bit de negation), double-clic detecte */
    ev = evnt_multi(mask, 258, 3, 0,
                    0, 0, 0, 0, 0,
                    0, 0, 0, 0, 0,
                    m, timer,
                    &mx, &my, &mb, &ks, &key, &clicks);
    if (ev & MU_MESAG) {
#ifdef CEMP_ACC
        if (m[0] == AC_OPEN) {
            if (eng_prg_running()) { alert(1, tr(A_PRG_BUSY)); return 0; }
            if (!ce_checked) {
                int r = find_ce();
                if (r < 0) return 0;              /* Quitter : ne rien ouvrir */
                ce_checked = 1;
                if (r == 0) { test_mode = 1; ce_id = -1; }
            }
            hw_set_volume(lmc_of(volume));
            if (wh >= 0) wind_set(wh, WF_TOP, 0, 0, 0, 0);
            else {
                if (open_window() == 0 && vis_want) vis_open();
                /* premiere ouverture : lancer le premier morceau de la liste */
                if (!acc_autoplayed && wh >= 0) { acc_autoplayed = 1; if (auto_play && pl_n > 0 && ps == PS_STOP) act_play(); }
            }
            return 0;
        }
        if (m[0] == AC_CLOSE) {
            /* l'AES a deja ferme nos fenetres (lancement d'un programme) */
            mouse_set(0);
            wh = -1;
            vis_wh = -1;
            save_settings();
            return 0;
        }
        if (m[0] == WM_CLOSED && m[3] == wh) {
            mouse_set(0);
            vis_close();
            close_main_window();
            save_settings();
            write_log();
            return 0;
        }
        if (m[0] == AP_TERM) return 0;
#endif
        on_message(m, &quit);
    }
    if ((ev & MU_BUTTON) && wh >= 0 && (mb & 1)) {
        short top, d, w = wind_find(mx, my);
        wind_get(wh, WF_TOP, &top, &d, &d, &d);
        if (w == wh && top == wh) on_click(mx, my, clicks);
        else if (w == vis_wh && vis_wh >= 0 && top == vis_wh &&          /* zone de dessin seulement, pas la barre de titre */
                 mx >= vwork_x && mx < vwork_x + vwork_w && my >= vwork_y && my < vwork_y + vwork_h) {
            if (mx >= vwork_x + vwork_w - VGRIP && my >= vwork_y + vwork_h - VGRIP) vis_resize_drag();
            else { wait_release(); vis_next(); }
        }
    }
    if ((ev & MU_KEYBD) && wh >= 0) {
        if (on_key(key, ks)) {
#ifdef CEMP_ACC
            vis_close();
            close_main_window();
            save_settings();
#else
            if (confirm_quit()) quit = 1;
#endif
        }
    }
    tick();
    vis_step();
    marquee_step();
    if (tagging) tags_step();
    if (quit) g_quit = 1;
    if ((ev & MU_TIMER) && wh >= 0) {
        static u32 last_shown = 0xffffffffUL;
        static int last_paused = -1;
        u32 e = elapsed_secs();
        if (e != last_shown || E.paused != last_paused || status_msg[0]) {
            last_shown = e; last_paused = E.paused;
            redraw_status();
        }
    }
    return quit;
}

int main(int argc, char **argv)
{
    short work_in[11] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2 }, work_out[57];
    int quit = 0, r, i;
    char f[PL_PATH + 16];

    app_id = appl_init();
    if (app_id < 0) return 1;
    vh = graf_handle(&cw, &ch, &bw, &bh_);
    v_opnvwk(work_in, &vh, work_out);
    if (!vh) { appl_exit(); return 1; }
    scr_w = work_out[0] + 1; scr_h = work_out[1] + 1;
    scr_rect.g_x = 0; scr_rect.g_y = 0; scr_rect.g_w = scr_w; scr_rect.g_h = scr_h;
    /* vis_setup est appele apres hw_detect et load_settings */
    {
        short d1, d2;
        vst_alignment(vh, 0, 5, &d1, &d2);    /* texte cale en haut a gauche */
    }

    hw_detect();
#ifdef CEMP_ACC
    /* accessoire : reglages a la racine du disque de demarrage */
    Supexec(get_bootdev_sv);
    app_dir[0] = (char)('A' + bootdev_sv);
    app_dir[1] = ':';
    app_dir[2] = '\\';
    app_dir[3] = 0;
#else
    graf_mouse(ARROW, 0);
    get_cwd(app_dir);
    {
        /* dossier du programme (et non le dossier courant, qui peut etre celui d'un MP3) */
        char cmd[PL_PATH + 16], tail[130];
        cmd[0] = 0;
        shel_read(cmd, tail);
        if (cmd[0] && cmd[1] == ':' && strlen(cmd) < PL_PATH) {
            char *b = (char *)pl_basename(cmd);
            *b = 0;
            if (b > cmd + 3 && b[-1] == '\\') b[-1] = 0;
            strcpy(app_dir, cmd);
        }
    }
#endif
    load_settings();
    {
        char df[PL_PATH + 16];
        long fh;
        path_join(df, app_dir, "CEMPLAY.DBG");
        fh = Fopen(df, 0);
        if (fh >= 0) { Fclose((short)fh); dbg_on = 1; }
        path_join(df, app_dir, "CEMPTEST.FLG");
        fh = Fopen(df, 0);
        if (fh >= 0) {
            char b[16];
            long n = Fread((short)fh, 15, b);
            Fclose((short)fh);
            dbg_on = test_flag = 1;
            if (n > 5 && !strncmp(b, "AUTO=", 5)) { b[n] = 0; auto_quit_ms = atol(b + 5) * 1000L; }
        }
        if (dbg_on) dbg_buf = malloc(DBG_MAX);
        dbg("machine mch=%08lx cpu=%d dma=%d mwire=%d", (unsigned long)mach.mch, mach.cpu, mach.has_dma, mach.has_mwire);
    }

#ifndef CEMP_ACC
    /* l'accessoire joue deja ou a sa fenetre ouverte : abandon avant toute reservation de memoire
     * et sans toucher au bus ACSI (le flux de l'accessoire serait coupe) */
    if (eng_acc_busy()) { alert(1, tr(A_ACC_BUSY)); goto out_vdi; }
#endif
    /* toute la memoire est reservee ici : un accessoire ne doit plus rien allouer ensuite */
    if (pl_init() || ce_init()) { alert(1, tr(A_NOMEM)); goto out_vdi; }
    if (eng_alloc(mach.has_dma ? ENG_DMA : ENG_YM, test_flag)) { alert(1, tr(A_NOSTRAM)); goto out_vdi; }

    path_join(f, app_dir, AUTOLIST);
    pl_load_m3u(f);
    vis_setup(work_out);
    if (shuffle) pl_shuffle_build(-1);
    layout();

#ifdef CEMP_ACC
    (void)argc; (void)argv; (void)r; (void)quit; (void)i;
    eng_install_acc();
    hw_set_volume(lmc_of(volume));   /* l'affichage correspond toujours au reglage reel */
    menu_id = menu_register(app_id, "  CosmosEx Player");
    {
        long t_start = 0;
        int auto_state = auto_quit_ms ? 1 : 0;      /* test automatique (CEMPTEST.FLG avec AUTO=) */
        for (;;) {                                  /* un accessoire ne se termine jamais */
            event_step(200L);
            if (auto_state == 1) {
                if (!t_start) t_start = now_ms();
                if (now_ms() - t_start > 6000) {    /* laisser le bureau demarrer */
                    r = find_ce();
                    ce_checked = 1;
                    if (r == 0) { test_mode = 1; ce_id = -1; }
                    if (open_window() == 0 && vis_want) vis_open();
                    act_play();
                    auto_quit_ms += now_ms();
                    auto_state = 2;
                }
            } else if (auto_state == 2 && now_ms() > auto_quit_ms) {
                dbg_state("AUTO-FIN");
                vis_close();
                close_main_window();
                save_settings();
                write_log();
                auto_state = 3;
            }
        }
    }
#else
    r = find_ce();
    if (r < 0) goto out_mem;
    if (r == 0) { test_mode = 1; ce_id = -1; }

    eng_install();
    hw_set_volume(lmc_of(volume));   /* l'affichage correspond toujours au reglage reel */

    if (open_window()) { alert(1, tr(A_NOWIN)); goto out_eng; }
    if (vis_want) vis_open();

    /* fichier passe en parametre (double-clic sur un MP3 avec l'application installee) */
    if (argc > 1 && argv[1][0]) {
        char full[PL_PATH + 16];
        if (argv[1][1] == ':') strcpy(full, argv[1]);
        else { get_cwd(full); path_join(full, full, argv[1]); }
        if (strlen(full) < PL_PATH) {
            int first = pl_n, idx = -1;
            if (arg_mode != ARG_ADD) {            /* liste a part ou nouvelle liste habituelle */
                pl_clear();
                cur = sel = -1;
                top_line = 0;
                first = 0;
                keep_autolist = (arg_mode == ARG_NEW);
            }
            if (is_m3u(full)) {
                if (pl_load_m3u(full) < 0) alert(1, tr(A_CANTREAD));
                if (first < pl_n) idx = first;    /* premier morceau de la liste ouverte */
                if (arg_mode != ARG_ADD) strcpy(list_file, full);
            } else {
                pl_add(full);
                for (i = 0; i < pl_n; i++) if (!strcmp(pl[i].path, full)) { idx = i; break; }
            }
            list_changed();
            list_dirty = 0;                       /* la liste telle qu'ouverte n'est pas encore modifiee */
            if (idx >= 0) start_chosen(idx);
        }
    }

    if (auto_quit_ms) { auto_quit_ms += now_ms(); act_play(); }
    else if (auto_play && ps == PS_STOP && pl_n > 0) act_play();   /* liste chargee : lancer le premier morceau */

    while (!quit) {
        if (auto_quit_ms && now_ms() > auto_quit_ms) { dbg_state("AUTO-FIN"); quit = 1; }
        quit |= event_step(200L);
        quit |= g_quit;
    }

    stop_all();
    save_settings();
    write_log();
    vis_close();
    wind_close(wh);
    wind_delete(wh);
out_eng:
    eng_remove();
out_mem:
    eng_free();
#endif
out_vdi:
    mouse_set(0);
    v_clsvwk(vh);
    appl_exit();
    return 0;
}
