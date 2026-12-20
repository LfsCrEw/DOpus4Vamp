/*

splitcore.h - shared core of the Split and Combine tools (Directory Opus 4.20 extras).

Format (compatible with 7-Zip volumes / HJSplit / "cat"):  NAME.001, NAME.002, ... plain byte pieces of the original file,
every piece exactly PARTSIZE bytes except the last one, plus an optional small text manifest NAME.split:

    SPLIT 1
    NAME <original file name>
    SIZE <total bytes>
    PARTSIZE <bytes>
    PARTS <count>
    CRC32 <8 hex digits>

Combine verifies the manifest (if there is one) before writing anything and writes to NAME.combine first, renaming it
at the very end, so a failed combine never leaves a half file under the real name.

The I/O layer is tiny: AmigaDOS on the Amiga, stdio when compiled with -DHOST (used by the host test).

*/

#ifndef SPLITCORE_H
#define SPLITCORE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef HOST
#include <unistd.h>
#include <sys/stat.h>
#else
#include <exec/memory.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <proto/exec.h>
#include <proto/dos.h>
#endif

typedef unsigned long long u64;
typedef unsigned int u32;

#define SC_OK    0
#define SC_WARN  5
#define SC_ERROR 10

#define SC_MAXPART 0x7fffffffULL /* largest piece we create (2 GB - 1) */
#define SC_PATHLEN 512

/* ------------------------------------------------------------------ small helpers */

/* Write a 64-bit number as decimal text (lsprintf/RawDoFmt has no 64-bit format). */
static char *sc_u64str(char *buf, u64 v) /* decimal text (avoids printf %llu support questions) */
{
    char t[24];
    int n = 0, i = 0;
    if (!v) t[n++] = '0';
    while (v) {
        t[n++] = (char)('0' + (int)(v % 10));
        v /= 10;
    }
    while (n) buf[i++] = t[--n];
    buf[i] = 0;
    return buf;
}

/* Pointer to the file name part of path P (after the last ':' or '/'). */
static char *sc_filepart(char *p) /* name part of a path (after the last / or :) */
{
    char *r = p;
    for (; *p; p++)
        if (*p == '/' || *p == ':') r = p + 1;
    return r;
}

/* OUT = DIR + NAME with a '/' between them unless DIR ends with ':' or '/'. */
static void sc_pathjoin(char *out, const char *dir, const char *name)
{
    int l = (int)strlen(dir);
    if (!l) {
        strcpy(out, name);
        return;
    }
    strcpy(out, dir);
    if (dir[l - 1] != '/' && dir[l - 1] != ':') strcat(out, "/");
    strcat(out, name);
}

/* The directory part of path P (everything before the file name). */
static void sc_dirpart(char *out,
                       const char *path) /* directory part of a path, "" if none (keeps the trailing : of a volume) */
{
    const char *f = sc_filepart((char *)path);
    int l = (int)(f - path);
    memcpy(out, path, l);
    out[l] = 0;
    if (l > 1 && out[l - 1] == '/') out[l - 1] = 0;
}

/* Are the N characters at S all digits? */
static int sc_digits(const char *s, int n) /* all of the first n chars are digits */
{
    int i;
    for (i = 0; i < n; i++)
        if (s[i] < '0' || s[i] > '9') return 0;
    return n > 0;
}

/* Case-insensitive string comparison (1 = equal). */
static int sc_ieq(const char *a, const char *b) /* case-insensitive equal (ASCII) */
{
    for (; *a && *b; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return *a == *b;
}

/* "880K", "1440k", "1.44M", "700000", "2G" -> bytes (K,M,G = 1024 based).  Returns 0 on a bad value. */
/* "1440K", "1.44M", "700000", "2G" -> number of bytes (K/M/G = 1024 based). 0 if the text is not a size. */
static u64 sc_parsesize(const char *s)
{
    u64 ip = 0, fp = 0, fd = 1, mult = 1;
    int dig = 0;
    while (*s == ' ') s++;
    while (*s >= '0' && *s <= '9') {
        ip = ip * 10 + (u64)(*s - '0');
        s++;
        dig++;
        if (ip > (1ULL << 40)) return 0;
    }
    if (*s == '.') {
        int fn = 0;
        s++;
        while (*s >= '0' && *s <= '9') {
            if (fn < 4) {
                fp = fp * 10 + (u64)(*s - '0');
                fd *= 10;
                fn++;
            }
            s++;
            dig++;
        }
    }
    if (!dig) return 0;
    if (*s == 'k' || *s == 'K') {
        mult = 1024ULL;
        s++;
    }
    else if (*s == 'm' || *s == 'M') {
        mult = 1024ULL * 1024;
        s++;
    }
    else if (*s == 'g' || *s == 'G') {
        mult = 1024ULL * 1024 * 1024;
        s++;
    }
    if (*s == 'b' || *s == 'B') s++;
    if (*s) return 0;
    return ip * mult + fp * mult / fd;
}

/* Decimal text -> 64-bit number. */
static u64 sc_parseu64(const char *s)
{
    u64 v = 0;
    while (*s == ' ') s++;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (u64)(*s - '0');
        s++;
    }
    return v;
}

/* ------------------------------------------------------------------ CRC32 */

static u32 sc_crctab[256];
static int sc_crcinit = 0;

/* Build the 256-entry table for the CRC32 checksum (the standard polynomial 0xEDB88320, as zip and PNG use). */
static void sc_crcmake(void)
{
    u32 i, j, c;
    if (sc_crcinit) return;
    for (i = 0; i < 256; i++) {
        c = i;
        for (j = 0; j < 8; j++) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        sc_crctab[i] = c;
    }
    sc_crcinit = 1;
}

/* Add LEN bytes to a running CRC32 value, one table lookup per byte. */
static u32 sc_crcupdate(u32 crc, const unsigned char *p, long n)
{
    crc = ~crc;
    while (n-- > 0) crc = sc_crctab[(crc ^ *p++) & 0xff] ^ (crc >> 8);
    return ~crc;
}

/* ------------------------------------------------------------------ I/O layer */

/*
 * I/O layer: two implementations of the same small set of functions. With -DHOST (tests/split_host.c) they use
 * the C library, so the logic can be tested on Linux; otherwise they use dos.library
 * (Open/Read/Write/Lock/Examine/Info).
 */
#ifdef HOST

typedef FILE *sc_file;
static sc_file sc_open_r(const char *p)
{
    return fopen(p, "rb");
}
static sc_file sc_open_w(const char *p)
{
    return fopen(p, "wb");
}
static long sc_read(sc_file f, void *b, long n)
{
    size_t r = fread(b, 1, (size_t)n, f);
    if (r == 0 && ferror(f)) return -1;
    return (long)r;
}
static long sc_write(sc_file f, const void *b, long n)
{
    return fwrite(b, 1, (size_t)n, f) == (size_t)n ? n : -1;
}
static void sc_close(sc_file f)
{
    fclose(f);
}
static int sc_exists(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0;
}
static int sc_isdir(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}
static int sc_size(const char *p, u64 *sz)
{
    struct stat st;
    if (stat(p, &st)) return -1;
    *sz = (u64)st.st_size;
    return 0;
}
static int sc_delete(const char *p)
{
    return remove(p) == 0;
}
static int sc_rename(const char *a, const char *b)
{
    return rename(a, b) == 0;
}
static int sc_freespace(const char *dir, u64 *fr)
{
    (void)dir;
    (void)fr;
    return -1;
}
static int sc_interactive(void)
{
    return isatty(1);
}

#else /* AmigaDOS */

typedef BPTR sc_file;
static sc_file sc_open_r(const char *p)
{
    return Open((STRPTR)p, MODE_OLDFILE);
}
static sc_file sc_open_w(const char *p)
{
    return Open((STRPTR)p, MODE_NEWFILE);
}
static long sc_read(sc_file f, void *b, long n)
{
    return Read(f, b, n);
}
static long sc_write(sc_file f, const void *b, long n)
{
    return Write(f, (APTR)b, n) == n ? n : -1;
}
static void sc_close(sc_file f)
{
    Close(f);
}

static int sc_exists(const char *p)
{
    BPTR l = Lock((STRPTR)p, ACCESS_READ);
    if (l) {
        UnLock(l);
        return 1;
    }
    return 0;
}

static int
sc_stat(const char *p, u64 *sz, int *isdir) /* 0 ok, -1 not found, 1 ok but size unknown (>= 2 GB, 32 bit FIB) */
{
    BPTR l = Lock((STRPTR)p, ACCESS_READ);
    struct FileInfoBlock *fib;
    int r = -1;
    if (!l) return -1;
    if ((fib = (struct FileInfoBlock *)AllocDosObject(DOS_FIB, NULL))) {
        if (Examine(l, fib)) {
            if (isdir) *isdir = fib->fib_DirEntryType > 0;
            if (sz) {
                if (fib->fib_Size < 0) {
                    *sz = 0;
                    r = 1;
                }
                else {
                    *sz = (u64)fib->fib_Size;
                    r = 0;
                }
            }
            else
                r = 0;
        }
        FreeDosObject(DOS_FIB, fib);
    }
    UnLock(l);
    return r;
}
static int sc_isdir(const char *p)
{
    int d = 0;
    if (sc_stat(p, NULL, &d) < 0) return 0;
    return d;
}
static int sc_size(const char *p, u64 *sz)
{
    return sc_stat(p, sz, NULL);
}
static int sc_delete(const char *p)
{
    return DeleteFile((STRPTR)p) != 0;
}
static int sc_rename(const char *a, const char *b)
{
    return Rename((STRPTR)a, (STRPTR)b) != 0;
}

/* Free space on the volume of DIR: Info() gives the number of free blocks and the block size. */
static int sc_freespace(const char *dir, u64 *fr)
{
    BPTR l = Lock((STRPTR)dir, ACCESS_READ);
    struct InfoData *id;
    int r = -1;
    if (!l) return -1;
    if ((id = (struct InfoData *)AllocVec(sizeof(struct InfoData), MEMF_PUBLIC | MEMF_CLEAR))) {
        if (Info(l, id)) {
            *fr = (u64)(id->id_NumBlocks - id->id_NumBlocksUsed) * (u64)id->id_BytesPerBlock;
            r = 0;
        }
        FreeVec(id);
    }
    UnLock(l);
    return r;
}
/* Is our output a console window (and not redirected to a file)? */
static int sc_interactive(void)
{
    return IsInteractive(Output()) != 0;
}

#endif

/* ------------------------------------------------------------------ progress */

static u64 sc_lastshown;

/*
 * Show "what  done / total bytes (n%)" on one Shell line ("\r" = back to the line start, no new line), at most every
 * 256 KB and only when the output is a console (IsInteractive()), so redirected output stays clean.
 */
static void sc_progress(int quiet, const char *what, u64 done, u64 total)
{
    char a[24], b[24];
    if (quiet || !sc_interactive()) return;
    if (done != total && done - sc_lastshown < (256ULL * 1024)) return;
    sc_lastshown = done;
    sc_u64str(a, done);
    if (total) {
        sc_u64str(b, total);
        printf("\r%s %s / %s bytes (%d%%)   ", what, a, b, (int)(done * 100 / total));
    }
    else
        printf("\r%s %s bytes   ", what, a);
    fflush(stdout);
}

static void sc_endprogress(int quiet)
{
    if (!quiet && sc_interactive()) {
        printf("\r%60s\r", "");
        fflush(stdout);
    }
}

/* Allocate the copy buffer: as big as possible up to a limit, smaller if memory is short. */
static unsigned char *sc_getbuf(long *len)
{
    static const long sizes[] = { 512 * 1024, 128 * 1024, 32 * 1024, 8 * 1024 };
    int i;
    unsigned char *b;
    for (i = 0; i < 4; i++) {
        b = (unsigned char *)malloc((size_t)sizes[i]);
        if (b) {
            *len = sizes[i];
            return b;
        }
    }
    return NULL;
}

/* The name of piece N: "NAME.001" (three digits, more if there are over 999 pieces). */
static void sc_partname(char *out, const char *base, unsigned n)
{
    sprintf(out, "%s.%03u", base, n);
}

/* ------------------------------------------------------------------ SPLIT */

typedef struct {
    const char *from; /* file to split */
    const char *to;   /* destination directory, NULL = beside the source */
    u64 partsize;     /* bytes per piece (0 = use parts) */
    unsigned parts;   /* number of pieces wanted (0 = use partsize) */
    int force, quiet, nocheck;
} SplitOpts;

/*
 * Split the file (see the file header): check free space, write each piece with exactly the requested size
 * while computing the CRC32 of the whole file, then write the NAME.split manifest. On any error the pieces
 * already written are deleted again, so no half result is left behind.
 */
static int sc_split(const SplitOpts *o)
{
    /* static, not on the stack: these tools run with the 4 KB default Shell stack */
    static char dir[SC_PATHLEN], base[SC_PATHLEN], path[SC_PATHLEN + 8], mpath[SC_PATHLEN + 8];
    char t1[24], t2[24], t3[24];
    char *name;
    sc_file in, out = 0;
    u64 size = 0, partsize, total = 0, lastlen = 0, freeb;
    int sizeknown, rc = SC_OK;
    unsigned idx = 0;
    u32 crc = 0;
    long buflen, n;
    unsigned char *buf;

    sc_crcmake();
    name = sc_filepart((char *)o->from);
    if (!*name) {
        puts("Split: no file name");
        return SC_ERROR;
    }
    if (strlen(o->from) + strlen(o->to ? o->to : "") + 16 > SC_PATHLEN) {
        puts("Split: path too long");
        return SC_ERROR;
    }
    if (o->to && *o->to)
        strcpy(dir, o->to);
    else
        sc_dirpart(dir, o->from);
    if (o->to && *o->to && !sc_isdir(dir)) {
        printf("Split: destination %s is not a directory\n", dir);
        return SC_ERROR;
    }
    sc_pathjoin(base, dir, name);

    switch (sc_size(o->from, &size)) {
        case -1: printf("Split: cannot find %s\n", o->from); return SC_ERROR;
        case 1: sizeknown = 0; break;
        default: sizeknown = 1;
    }

    if (o->parts) {
        if (!sizeknown) {
            puts("Split: file is larger than 2 GB, use SIZE instead of PARTS");
            return SC_ERROR;
        }
        if (!size) {
            puts("Split: file is empty");
            return SC_ERROR;
        }
        partsize = (size + o->parts - 1) / o->parts;
    }
    else
        partsize = o->partsize;
    if (partsize < 1 || partsize > SC_MAXPART) {
        puts("Split: part size must be 1 byte ... 2047 MB");
        return SC_ERROR;
    }
    if (sizeknown && size <= partsize) {
        printf("Split: %s is %s bytes, fits into one part of %s bytes - nothing to do\n", name, sc_u64str(t1, size),
               sc_u64str(t2, partsize));
        return SC_WARN;
    }

    sc_partname(path, base, 1);
    sprintf(mpath, "%s.split", base);
    if ((sc_exists(path) || sc_exists(mpath)) && !o->force) {
        printf("Split: %s already exists (use FORCE to replace the parts)\n", path);
        return SC_ERROR;
    }
    if (!o->nocheck && sizeknown && sc_freespace(dir, &freeb) == 0 && freeb < size + 65536ULL) {
        printf("Split: not enough space on the destination: need %s bytes, free %s\n", sc_u64str(t1, size + 65536ULL),
               sc_u64str(t2, freeb));
        return SC_ERROR;
    }

    if (!(in = sc_open_r(o->from))) {
        printf("Split: cannot open %s\n", o->from);
        return SC_ERROR;
    }
    if (o->force) { /* clear an older set first, so no stale pieces are left behind */
        unsigned i, gap = 0;
        for (i = 1; gap < 4; i++) {
            sc_partname(path, base, i);
            if (sc_exists(path)) {
                sc_delete(path);
                gap = 0;
            }
            else
                gap++;
        }
        sc_delete(mpath);
    }
    if (!(buf = sc_getbuf(&buflen))) {
        sc_close(in);
        puts("Split: out of memory");
        return SC_ERROR;
    }
    sc_lastshown = 0;

    for (;;) {
        u64 remaining = partsize;
        u64 inpart = 0;
        idx++;
        sc_partname(path, base, idx);
        if (!(out = sc_open_w(path))) {
            printf("\nSplit: cannot create %s\n", path);
            rc = SC_ERROR;
            idx--;
            break;
        }
        while (remaining > 0) {
            long want = (remaining > (u64)buflen) ? buflen : (long)remaining;
            n = sc_read(in, buf, want);
            if (n < 0) {
                printf("\nSplit: read error in %s\n", o->from);
                rc = SC_ERROR;
                break;
            }
            if (n == 0) break;
            if (sc_write(out, buf, n) < 0) {
                printf("\nSplit: write error on %s (disk full?)\n", path);
                rc = SC_ERROR;
                break;
            }
            crc = sc_crcupdate(crc, buf, n);
            remaining -= (u64)n;
            inpart += (u64)n;
            total += (u64)n;
            sc_progress(o->quiet, "Splitting", total, sizeknown ? size : 0);
        }
        sc_close(out);
        out = 0;
        if (rc != SC_OK) break;
        if (inpart == 0) {
            sc_delete(path);
            idx--;
            break;
        } /* file ended exactly on a boundary */
        lastlen = inpart;
        if (inpart < partsize) break;
    }
    sc_close(in);
    free(buf);
    sc_endprogress(o->quiet);

    if (rc != SC_OK) { /* take back everything we made */
        unsigned i;
        for (i = 1; i <= idx + 1; i++) {
            sc_partname(path, base, i);
            sc_delete(path);
        }
        return rc;
    }
    if (sizeknown && total != size) {
        puts("Split: the file changed while it was read");
        rc = SC_WARN;
    }

    {
        sc_file m = sc_open_w(mpath);
        if (m) {
            char line[SC_PATHLEN + 40];
            sprintf(line, "SPLIT 1\nNAME %s\n", name);
            sc_write(m, line, (long)strlen(line));
            sprintf(line, "SIZE %s\n", sc_u64str(t1, total));
            sc_write(m, line, (long)strlen(line));
            sprintf(line, "PARTSIZE %s\n", sc_u64str(t1, partsize));
            sc_write(m, line, (long)strlen(line));
            sprintf(line, "PARTS %u\n", idx);
            sc_write(m, line, (long)strlen(line));
            sprintf(line, "CRC32 %08x\n", (unsigned)crc);
            sc_write(m, line, (long)strlen(line));
            sc_close(m);
        }
        else {
            puts("Split: cannot write the .split manifest (parts are fine, but Combine can not verify them)");
            rc = SC_WARN;
        }
    }

    printf("Split: %s -> %u part(s) of %s bytes (last %s), %s bytes, CRC32 %08x\n", name, idx, sc_u64str(t1, partsize),
           sc_u64str(t2, lastlen), sc_u64str(t3, total), (unsigned)crc);
    return rc;
}

/* ------------------------------------------------------------------ JOIN */

typedef struct {
    const char *from; /* first part (any part), the .split file, or the base name */
    const char *to;   /* output file or directory, NULL = beside the parts */
    int del, force, quiet;
} CombineOpts;

typedef struct {
    int have;
    char name[SC_PATHLEN];
    u64 size, partsize;
    unsigned parts;
    u32 crc;
    int havecrc;
} Manifest;

/* Read NAME.split (total size, number of pieces, CRC32) if it exists. */
static void sc_readmanifest(const char *mpath, Manifest *m)
{
    sc_file f;
    char *buf;
    long n;
    char *p;
    m->have = 0;
    m->name[0] = 0;
    m->size = m->partsize = 0;
    m->parts = 0;
    m->crc = 0;
    m->havecrc = 0;
    if (!(f = sc_open_r(mpath))) return;
    if (!(buf = (char *)malloc(4096))) {
        sc_close(f);
        return;
    }
    n = sc_read(f, buf, 4095);
    sc_close(f);
    if (n <= 0) {
        free(buf);
        return;
    }
    buf[n] = 0;
    for (p = buf; *p;) {
        char *e = p;
        while (*e && *e != '\n' && *e != '\r') e++;
        {
            char sv = *e;
            *e = 0;
            if (!strncmp(p, "SPLIT ", 6))
                m->have = 1;
            else if (!strncmp(p, "NAME ", 5)) {
                strncpy(m->name, p + 5, SC_PATHLEN - 1);
                m->name[SC_PATHLEN - 1] = 0;
            }
            else if (!strncmp(p, "SIZE ", 5))
                m->size = sc_parseu64(p + 5);
            else if (!strncmp(p, "PARTSIZE ", 9))
                m->partsize = sc_parseu64(p + 9);
            else if (!strncmp(p, "PARTS ", 6))
                m->parts = (unsigned)sc_parseu64(p + 6);
            else if (!strncmp(p, "CRC32 ", 6)) {
                const char *h = p + 6;
                u32 v = 0;
                int k = 0;
                for (; k < 8 && *h; k++, h++) {
                    int d = (*h >= '0' && *h <= '9')   ? *h - '0'
                            : (*h >= 'a' && *h <= 'f') ? *h - 'a' + 10
                            : (*h >= 'A' && *h <= 'F') ? *h - 'A' + 10
                                                       : -1;
                    if (d < 0) break;
                    v = (v << 4) | (u32)d;
                }
                m->crc = v;
                m->havecrc = (k == 8);
            }
            *e = sv;
        }
        p = e;
        while (*p == '\n' || *p == '\r') p++;
    }
    free(buf);
}

/*
 * Combine pieces back into one file: find all pieces, check that none is missing and the sizes add up, write into
 * a temporary file while computing the CRC32, and only if everything matches rename it to the final name.
 */
static int sc_combine(const CombineOpts *o)
{
    /* static, not on the stack: these tools run with the 4 KB default Shell stack */
    static char base[SC_PATHLEN], path[SC_PATHLEN + 8], mpath[SC_PATHLEN + 8], outpath[2 * SC_PATHLEN + 16],
        tmp[2 * SC_PATHLEN + 16], dir[2 * SC_PATHLEN];
    char t1[24], t2[24], t3[24];
    Manifest man;
    unsigned nparts = 0, i;
    u64 sum = 0, sz, firstsize = 0, lastsize = 0, done = 0;
    int rc = SC_OK;
    sc_file in, out;
    unsigned char *buf;
    long buflen, n;
    u32 crc = 0;
    int l;

    sc_crcmake();
    if (strlen(o->from) + strlen(o->to ? o->to : "") + 16 > SC_PATHLEN) {
        puts("Combine: path too long");
        return SC_ERROR;
    }
    strcpy(base, o->from);
    l = (int)strlen(base);
    if (l > 6 && sc_ieq(base + l - 6, ".split"))
        base[l - 6] = 0;
    else if (l > 4 && base[l - 4] == '.' && sc_digits(base + l - 3, 3))
        base[l - 4] = 0;
    else if (l > 5 && base[l - 5] == '.' && sc_digits(base + l - 4, 4))
        base[l - 5] = 0;
    sc_partname(path, base, 1);
    if (!sc_exists(path)) {
        printf("Combine: cannot find %s (the first part)\n", path);
        return SC_ERROR;
    }
    sprintf(mpath, "%s.split", base);
    sc_readmanifest(mpath, &man);

    /* walk the parts */
    for (i = 1;; i++) {
        int r;
        sc_partname(path, base, i);
        r = sc_size(path, &sz);
        if (r < 0) break;
        if (r > 0) {
            printf("Combine: %s is 2 GB or larger, not a valid part\n", path);
            return SC_ERROR;
        }
        if (i == 1) firstsize = sz;
        if (i > 1 && nparts && lastsize != firstsize) {
            sc_partname(tmp, base, i - 1);
            printf("Combine: %s is %s bytes but the first part is %s bytes - parts of different sets?\n", tmp,
                   sc_u64str(t1, lastsize), sc_u64str(t2, firstsize));
            return SC_ERROR;
        }
        lastsize = sz;
        sum += sz;
        nparts = i;
    }
    if (lastsize > firstsize) {
        printf("Combine: the last part is larger than the first - parts of different sets?\n");
        return SC_ERROR;
    }
    for (i = nparts + 2; i <= nparts + 4; i++) { /* a gap: part nparts+1 missing but later ones exist */
        sc_partname(path, base, i);
        if (sc_exists(path)) {
            sc_partname(tmp, base, nparts + 1);
            printf("Combine: part %s is missing\n", tmp);
            return SC_ERROR;
        }
    }

    if (man.have) {
        if (man.parts && man.parts != nparts) {
            if (nparts < man.parts) {
                sc_partname(tmp, base, nparts + 1);
                printf("Combine: part %s is missing (found %u of %u parts)\n", tmp, nparts, man.parts);
            }
            else
                printf("Combine: found %u parts but the manifest says %u\n", nparts, man.parts);
            return SC_ERROR;
        }
        if (man.size && man.size != sum) {
            printf("Combine: total size is %s bytes, manifest says %s\n", sc_u64str(t1, sum), sc_u64str(t2, man.size));
            return SC_ERROR;
        }
        if (man.partsize && nparts > 1 && man.partsize != firstsize) {
            puts("Combine: part size differs from the manifest");
            return SC_ERROR;
        }
    }
    else {
        puts("Combine: no .split manifest found - combining without verification");
        rc = SC_WARN;
    }

    /* output name */
    {
        char *fname = man.name[0] ? sc_filepart(man.name) : sc_filepart(base);
        if (o->to && *o->to) {
            if (sc_isdir(o->to))
                sc_pathjoin(outpath, o->to, fname);
            else
                strcpy(outpath, o->to);
        }
        else {
            sc_dirpart(dir, base);
            sc_pathjoin(outpath, dir, fname);
        }
    }
    if (strlen(outpath) > SC_PATHLEN) {
        puts("Combine: output path too long");
        return SC_ERROR;
    }
    sc_dirpart(dir, outpath);
    if (sc_exists(outpath) && !o->force) {
        printf("Combine: %s already exists (use FORCE to replace it)\n", outpath);
        return SC_ERROR;
    }
    if (sc_freespace(dir, &sz) == 0 && sz < sum + 65536ULL) {
        printf("Combine: not enough space for %s: need %s bytes, free %s\n", outpath, sc_u64str(t1, sum + 65536ULL),
               sc_u64str(t2, sz));
        return SC_ERROR;
    }

    sprintf(tmp, "%s.combine", outpath);
    if (!(buf = sc_getbuf(&buflen))) {
        puts("Combine: out of memory");
        return SC_ERROR;
    }
    if (!(out = sc_open_w(tmp))) {
        free(buf);
        printf("Combine: cannot create %s\n", tmp);
        return SC_ERROR;
    }
    sc_lastshown = 0;
    for (i = 1; i <= nparts && rc != SC_ERROR; i++) {
        sc_partname(path, base, i);
        if (!(in = sc_open_r(path))) {
            printf("\nJoin: cannot open %s\n", path);
            rc = SC_ERROR;
            break;
        }
        for (;;) {
            n = sc_read(in, buf, buflen);
            if (n < 0) {
                printf("\nJoin: read error in %s\n", path);
                rc = SC_ERROR;
                break;
            }
            if (n == 0) break;
            if (sc_write(out, buf, n) < 0) {
                printf("\nJoin: write error on %s (disk full?)\n", tmp);
                rc = SC_ERROR;
                break;
            }
            crc = sc_crcupdate(crc, buf, n);
            done += (u64)n;
            sc_progress(o->quiet, "Combining", done, sum);
        }
        sc_close(in);
    }
    sc_close(out);
    free(buf);
    sc_endprogress(o->quiet);
    if (rc == SC_ERROR) {
        sc_delete(tmp);
        return rc;
    }

    if (man.have && man.havecrc && man.crc != crc) {
        sc_delete(tmp);
        printf("Combine: CRC32 mismatch (got %08x, expected %08x) - a part is damaged or from another set. Nothing "
               "written.\n",
               (unsigned)crc, (unsigned)man.crc);
        return SC_ERROR;
    }
    if (sc_exists(outpath)) sc_delete(outpath);
    if (!sc_rename(tmp, outpath)) {
        printf("Combine: cannot rename %s to %s\n", tmp, outpath);
        sc_delete(tmp);
        return SC_ERROR;
    }

    printf("Combine: %u part(s) -> %s, %s bytes, CRC32 %08x%s\n", nparts, outpath, sc_u64str(t3, sum), (unsigned)crc,
           (man.have && man.havecrc) ? " verified" : "");
    if (o->del && rc == SC_OK) {
        for (i = 1; i <= nparts; i++) {
            sc_partname(path, base, i);
            sc_delete(path);
        }
        sc_delete(mpath);
        puts("Combine: parts deleted");
    }
    else if (o->del)
        puts("Combine: parts kept (the result could not be verified)");
    return rc;
}

#endif
