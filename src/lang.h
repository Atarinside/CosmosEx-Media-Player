/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - textes de l'interface, francais (defaut) / anglais */
#ifndef LANG_H
#define LANG_H

enum {
    S_OPENING, S_PAUSED, S_PLAYING, S_STOPPED, S_EMPTYLIST, S_HINT1, S_HINT2,
    S_OUT_DMA, S_OUT_YM, S_TESTMODE, S_CEID_FMT, S_TESTTITLE_FMT,
    S_REP0, S_REP1, S_REP2, S_SHUF, S_LANGBTN,
    B_L_ADDF, B_L_ADDD, B_L_DEL, B_L_CLR, B_L_LOAD, B_L_SAVE,
    A_CANTPLAY_FMT, S_NOTCE, S_SKIPPED, S_ERRNEXT,
    FS_ADDFILE, A_FILE_NOTCE, FS_ADDDIR, A_DIR_NOTCE, S_FILES_FMT,
    A_CLEAR, FS_OPEN, A_CANTREAD, S_TRACKS_FMT, FS_SAVE, S_DEFLIST, A_CANTWRITE, S_SAVED,
    A_INFO_FMT, S_QUALNEXT, A_NOCE, A_NOMEM, A_NOSTRAM, A_NOWIN,
    E_EOF, E_FILE, E_PARAM, E_INTERNAL, E_RX, E_STREAM, E_HANDLE, E_CMD, E_TIMEOUT, E_UNKNOWN,
    A_ACC_BUSY, A_PRG_BUSY, A_EMPTYSAVE, A_OVERWRITE, A_DUPFILE, A_ARGMODE, S_STEREO, A_SAVEQUIT,
    S_COUNT
};

extern int lang;                /* 0 = francais, 1 = anglais */
const char *tr(int id);

#endif
