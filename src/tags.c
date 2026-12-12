/* Copyright (c) 2026 Atarinside.com - GPL v2 ou ulterieure / GPL v2 or later (voir/see LICENSE) */
/* CEMPLAY - lecture des tags (titre, artiste) directement dans les fichiers
 *   MP3  : ID3v2.2 / 2.3 / 2.4 (TT2/TP1, TIT2/TPE1), sinon ID3v1 en fin de fichier
 *   FLAC : bloc VORBIS_COMMENT
 *   OGG  : commentaires Vorbis ("\x03vorbis") ou Opus ("OpusTags")
 * Resultat : "Artiste - Titre" (ou "Titre") dans le jeu de caracteres Atari.
 */
#include <string.h>
#include <mint/osbind.h>
#include "tags.h"
#include "charset.h"

static unsigned char buf[4096];

static unsigned long syncsafe(const unsigned char *b)
{
    return ((unsigned long)(b[0] & 0x7f) << 21) | ((unsigned long)(b[1] & 0x7f) << 14) |
           ((unsigned long)(b[2] & 0x7f) << 7) | (b[3] & 0x7f);
}
static unsigned long be32(const unsigned char *b)
{
    return ((unsigned long)b[0] << 24) | ((unsigned long)b[1] << 16) | ((unsigned long)b[2] << 8) | b[3];
}
static unsigned long le32(const unsigned char *b)
{
    return ((unsigned long)b[3] << 24) | ((unsigned long)b[2] << 16) | ((unsigned long)b[1] << 8) | b[0];
}

static void trim(char *s)
{
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0;
}

/* texte d'un cadre ID3v2 : octet d'encodage puis chaine */
static void id3_text(const unsigned char *d, long n, char *out, int omax)
{
    out[0] = 0;
    if (n < 2) return;
    switch (d[0]) {
    case 0: latin1_to_atari_n(d + 1, n - 1, out, omax); break;
    case 3: utf8_to_atari_n(d + 1, n - 1, out, omax); break;
    case 1:                                             /* UTF-16 avec BOM */
        if (n >= 3 && d[1] == 0xfe && d[2] == 0xff) utf16_to_atari_n(d + 3, n - 3, 1, out, omax);
        else if (n >= 3 && d[1] == 0xff && d[2] == 0xfe) utf16_to_atari_n(d + 3, n - 3, 0, out, omax);
        else utf16_to_atari_n(d + 1, n - 1, 0, out, omax);
        break;
    case 2: utf16_to_atari_n(d + 1, n - 1, 1, out, omax); break;
    }
    trim(out);
}

static int read_id3v2(short fh, char *title, char *artist, int omax)
{
    unsigned char h[10], fr[10];
    long p, end;
    int ver, hdr;
    if (Fseek(0L, fh, 0) != 0 || Fread(fh, 10, h) != 10) return -1;
    if (h[0] != 'I' || h[1] != 'D' || h[2] != '3') return -1;
    ver = h[3];
    if (ver < 2 || ver > 4) return -1;
    if (h[5] & 0x80) return -1;                        /* desynchronisation globale */
    end = 10 + (long)syncsafe(h + 6);
    p = 10;
    if (ver >= 3 && (h[5] & 0x40)) {
        unsigned char x[4];
        if (Fread(fh, 4, x) != 4) return -1;
        p += (ver == 4) ? (long)syncsafe(x) : (long)be32(x) + 4;
    }
    hdr = (ver == 2) ? 6 : 10;
    while (p + hdr < end && (!title[0] || !artist[0])) {
        long fsize, n;
        int flags = 0;
        char *dst = 0;
        if (Fseek(p, fh, 0) != p || Fread(fh, hdr, fr) != hdr) break;
        if (fr[0] == 0) break;
        if (ver == 2) {
            fsize = ((long)fr[3] << 16) | ((long)fr[4] << 8) | fr[5];
            if (!memcmp(fr, "TT2", 3)) dst = title;
            else if (!memcmp(fr, "TP1", 3)) dst = artist;
        } else {
            fsize = (long)((ver == 4) ? syncsafe(fr + 4) : be32(fr + 4));
            flags = (fr[8] << 8) | fr[9];
            if (!memcmp(fr, "TIT2", 4)) dst = title;
            else if (!memcmp(fr, "TPE1", 4)) dst = artist;
        }
        if (fsize <= 0 || p + hdr + fsize > end) break;
        if (dst && !dst[0] && !(flags & 0x00ce)) {
            long off = (ver == 4 && (flags & 0x0001)) ? 4 : 0;
            n = fsize - off;
            if (n > (long)sizeof(buf)) n = sizeof(buf);
            if (off) Fseek(off, fh, 1);
            if (Fread(fh, n, buf) == n) id3_text(buf, n, dst, omax);
        }
        p += hdr + fsize;
    }
    return (title[0] || artist[0]) ? 0 : -1;
}

static int read_id3v1(short fh, char *title, char *artist, int omax)
{
    long size = Fseek(0L, fh, 2);
    if (size < 128) return -1;
    if (Fseek(size - 128, fh, 0) != size - 128 || Fread(fh, 128, buf) != 128) return -1;
    if (buf[0] != 'T' || buf[1] != 'A' || buf[2] != 'G') return -1;
    if (!title[0])  { latin1_to_atari_n(buf + 3, 30, title, omax); trim(title); }
    if (!artist[0]) { latin1_to_atari_n(buf + 33, 30, artist, omax); trim(artist); }
    return (title[0] || artist[0]) ? 0 : -1;
}

/* commentaires Vorbis (FLAC, OGG) : longueur fournisseur, nombre, puis "CLE=valeur" en UTF-8 */
static void vorbis_comments(const unsigned char *d, long n, char *title, char *artist, int omax)
{
    long p, cnt, i;
    if (n < 8) return;
    p = 4 + (long)le32(d);
    if (p + 4 > n) return;
    cnt = (long)le32(d + p);
    p += 4;
    for (i = 0; i < cnt && p + 4 <= n; i++) {
        long len = (long)le32(d + p);
        const unsigned char *c = d + p + 4;
        p += 4;
        if (len < 0 || p + len > n) len = n - p;
        if (len > 6 && !title[0] && !strncmp((const char *)c, "TITLE=", 6) ) utf8_to_atari_n(c + 6, len - 6, title, omax);
        else if (len > 6 && !title[0] && !strncmp((const char *)c, "title=", 6)) utf8_to_atari_n(c + 6, len - 6, title, omax);
        else if (len > 7 && !artist[0] && (!strncmp((const char *)c, "ARTIST=", 7) || !strncmp((const char *)c, "artist=", 7)))
            utf8_to_atari_n(c + 7, len - 7, artist, omax);
        p += len;
    }
}

static int read_flac(short fh, char *title, char *artist, int omax)
{
    unsigned char h[4];
    long p = 4;
    if (Fseek(0L, fh, 0) != 0 || Fread(fh, 4, h) != 4 || memcmp(h, "fLaC", 4)) return -1;
    for (;;) {
        long len;
        int type, last;
        if (Fseek(p, fh, 0) != p || Fread(fh, 4, h) != 4) break;
        last = h[0] & 0x80;
        type = h[0] & 0x7f;
        len = ((long)h[1] << 16) | ((long)h[2] << 8) | h[3];
        if (type == 4) {
            long n = len > (long)sizeof(buf) ? (long)sizeof(buf) : len;
            if (Fread(fh, n, buf) == n) vorbis_comments(buf, n, title, artist, omax);
            break;
        }
        if (last) break;
        p += 4 + len;
    }
    return (title[0] || artist[0]) ? 0 : -1;
}

static int read_ogg(short fh, char *title, char *artist, int omax)
{
    long n, i;
    if (Fseek(0L, fh, 0) != 0) return -1;
    n = Fread(fh, sizeof(buf), buf);
    if (n < 64 || memcmp(buf, "OggS", 4)) return -1;
    for (i = 0; i + 8 < n; i++) {
        if (buf[i] == 3 && !memcmp(buf + i + 1, "vorbis", 6)) { vorbis_comments(buf + i + 7, n - i - 7, title, artist, omax); break; }
        if (!memcmp(buf + i, "OpusTags", 8)) { vorbis_comments(buf + i + 8, n - i - 8, title, artist, omax); break; }
    }
    return (title[0] || artist[0]) ? 0 : -1;
}

int tags_read(const char *path, char *out, int omax)
{
    char title[64], artist[64];
    long fh;
    out[0] = 0;
    title[0] = artist[0] = 0;
    fh = Fopen(path, 0);
    if (fh < 0) return -1;
    if (read_id3v2((short)fh, title, artist, sizeof(title)) != 0 || !title[0] || !artist[0])
        read_id3v1((short)fh, title, artist, sizeof(title));
    if (!title[0] && !artist[0]) read_flac((short)fh, title, artist, sizeof(title));
    if (!title[0] && !artist[0]) read_ogg((short)fh, title, artist, sizeof(title));
    Fclose((short)fh);
    if (!title[0]) return -1;
    if (artist[0]) {
        strncpy(out, artist, omax - 1);
        out[omax - 1] = 0;
        strncat(out, " - ", omax - 1 - strlen(out));
        strncat(out, title, omax - 1 - strlen(out));
    } else {
        strncpy(out, title, omax - 1);
        out[omax - 1] = 0;
    }
    return 0;
}
