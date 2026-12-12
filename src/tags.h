/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - lecture des tags titre / artiste (MP3, FLAC, OGG) */
#ifndef TAGS_H
#define TAGS_H

/* 0 si un titre a ete trouve ; out = "Artiste - Titre" en jeu de caracteres Atari */
int tags_read(const char *path, char *out, int omax);

#endif
