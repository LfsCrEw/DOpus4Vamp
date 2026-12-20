/* utf8.c - PORT 1.1.1 (30/11/26): da DOpus 4.20 (GPL). Nomi UTF-8 (da Linux,
   Samba, FAT, LumiSMB) mostrati come ISO-8859-1, SOLO a video: la voce tiene
   i byte veri e ogni operazione usa il nome vero. Si accende con
   "utf8.names = yes" nella sezione [options] di DirectoryOpus.opts. */
/*

Directory Opus 4 - UTF-8 display helper (added in 4.17pre19.b*, not part of the original sources)

AmigaOS 3 file names are plain 8-bit bytes (normally ISO-8859-1).  Files that come from Linux, Samba, FAT etc. can carry
UTF-8 names, which the 8-bit font shows as junk ("Ã©").  utf8_to_latin1() converts such a name for DISPLAY ONLY (the
Directory entry and every file operation keep the original bytes).  Enabled per lister through the lister popup menu
("UTF-8 file names", config->listerdisplayflags[win] & LISTER_UTF8).

Rules: the name is converted only if it is valid UTF-8 and contains at least one multi-byte sequence; anything else is
left alone (returns 0), so real Latin-1 names are never touched.  Code points U+00A0..U+00FF map 1:1; a few common
others get ASCII look-alikes; the rest become '?'.  The output is never longer than the input.

*/

#include "dopus.h"

static const struct {
    UWORD cp;
    const char *txt;
} utf8_subst[] = { { 0x0152, "OE" },
                   { 0x0153, "oe" },
                   { 0x0160, "S" },
                   { 0x0161, "s" },
                   { 0x017D, "Z" },
                   { 0x017E, "z" },
                   { 0x0141, "L" },
                   { 0x0142, "l" },
                   { 0x0110, "D" },
                   { 0x0111, "d" },
                   { 0x0106, "C" },
                   { 0x0107, "c" },
                   { 0x010C, "C" },
                   { 0x010D, "c" },
                   { 0x011A, "E" },
                   { 0x011B, "e" },
                   { 0x0118, "E" },
                   { 0x0119, "e" },
                   { 0x0143, "N" },
                   { 0x0144, "n" },
                   { 0x0158, "R" },
                   { 0x0159, "r" },
                   { 0x015A, "S" },
                   { 0x015B, "s" },
                   { 0x0179, "Z" },
                   { 0x017A, "z" },
                   { 0x017B, "Z" },
                   { 0x017C, "z" },
                   { 0x0150, "O" },
                   { 0x0151, "o" },
                   { 0x0170, "U" },
                   { 0x0171, "u" },
                   { 0x2013, "-" },
                   { 0x2014, "-" },
                   { 0x2018, "'" },
                   { 0x2019, "'" },
                   { 0x201C, "\"" },
                   { 0x201D, "\"" },
                   { 0x2022, "*" },
                   { 0x2026, "..." },
                   { 0x20AC, "E" },
                   { 0x2122, "TM" },
                   { 0 } };

/* Decode one UTF-8 sequence at s; returns its length (1..4) and the code point in *cp, or 0 if it is not valid. */
/*
 * Decode one UTF-8 sequence at S into the code point CP; returns its length in bytes, 0 if it is not valid
 * UTF-8.
 */
static int utf8_decode(const unsigned char *s, ULONG *cp)
{
    int len, i;
    ULONG c = s[0];

    if (c < 0x80) {
        *cp = c;
        return 1;
    }
    if (c >= 0xC2 && c <= 0xDF) {
        len = 2;
        c &= 0x1F;
    }
    else if (c >= 0xE0 && c <= 0xEF) {
        len = 3;
        c &= 0x0F;
    }
    else if (c >= 0xF0 && c <= 0xF4) {
        len = 4;
        c &= 0x07;
    }
    else
        return 0;
    for (i = 1; i < len; i++) {
        if ((s[i] & 0xC0) != 0x80) return 0; /* also catches the terminating NUL */
        c = (c << 6) | (s[i] & 0x3F);
    }
    if ((len == 3 && c < 0x800) || (len == 4 && (c < 0x10000 || c > 0x10FFFF))) return 0; /* overlong / out of range */
    *cp = c;
    return len;
}

/* Convert SRC (UTF-8) into DST (ISO-8859-1, at most MAX bytes incl. NUL).  Returns 1 if DST holds a converted name,
   0 if SRC is plain ASCII/Latin-1/invalid UTF-8 (DST is then unspecified and SRC should be used as is). */
/*
 * Convert a UTF-8 file name SRC to Latin-1 in DST (MAX bytes) for display (rules: see the comment at the top).
 * Returns 0 if SRC is not valid UTF-8 or plain ASCII - then it is shown unchanged.
 */
int utf8_to_latin1(src, dst, max)
const char *src;
char *dst;
int max;
{
    const unsigned char *s = (const unsigned char *)src;
    int n = 0, multi = 0, l, i;
    ULONG cp;
    const char *t;

    while (*s) {
        if (!(l = utf8_decode(s, &cp))) return 0; /* not UTF-8: leave the name alone */
        if (l > 1) multi = 1;
        s += l;
    }
    if (!multi) return 0;

    s = (const unsigned char *)src;
    while (*s && n < max - 1) {
        l = utf8_decode(s, &cp);
        s += l;
        if (cp < 0x80 || (cp >= 0xA0 && cp <= 0xFF))
            dst[n++] = (char)cp;
        else {
            t = "?";
            for (i = 0; utf8_subst[i].cp; i++)
                if (utf8_subst[i].cp == cp) {
                    t = utf8_subst[i].txt;
                    break;
                }
            while (*t && n < max - 1) dst[n++] = *t++;
        }
    }
    dst[n] = 0;
    return 1;
}
