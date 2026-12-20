/*

Checksum - CRC32, MD5, SHA-1 and SHA-256 of files, and verifying checksum lists.

    Checksum FILE/M [ALGO/K] [TO/K] [CHECK/K] [QUIET/S]

    FILE    one or more files (a Directory Opus button passes the selected ones with {F})
    ALGO    CRC (CRC32), MD5, SHA1, SHA or SHA256 (default), ALL (all four)
    TO      write the list to this file instead of the screen (same "HEX  name" format as md5sum / sha256sum, so a PC can check it)
    CHECK   verify a list written by md5sum, sha1sum, sha256sum or by this tool; the algorithm is taken from the length of each value;
            names are looked for as written, then beside the list file.  Prints OK / FAILED per file.

Return code 0 = fine, 5 = a file was skipped (directory), 10 = a mismatch, an unreadable or missing file, or a bad option.

*/

#include <dos/rdargs.h>
#include "checkcore.h"
#include "../Split/cmdhelp.h"
#ifndef HOST
#include <dos/dosasl.h>
#include <exec/memory.h>
#include <proto/exec.h>

/* PORT 1.1.1 (30/11/26): da DOpus 4.20 (GPL), compilato per DOpus4 Vampire */
static const char ver_checksum[] __attribute__((used)) = "$VER: Checksum 1.1.1 (30.11.2026) DOpus4 Vampire";
#endif

static const char help[] =
    "Checksum - CRC32, MD5, SHA-1, SHA-256 of files; verify checksum lists\n"
    "\n"
    "  FILE     one or more files or patterns (#?.lha)\n"
    "  ALGO     CRC, MD5, SHA1, SHA256 (default) or ALL\n"
    "  TO       write the list to this file (md5sum/sha256sum format, a PC can check it)\n"
    "  CHECK    verify a list from md5sum, sha1sum, sha256sum or this tool: OK / FAILED per file\n"
    "  QUIET    no progress output\n"
    "\n"
    "Return code: 0 fine, 5 a directory was skipped, 10 mismatch / unreadable / missing file.\n"
    "Examples:  Checksum RAM:big.lha ALGO=MD5\n"
    "           Checksum DH1:archives/#?.lha\n"
    "           Checksum DH1:a DH1:b TO RAM:sums.md5 ALGO=MD5\n"
    "           Checksum CHECK RAM:sums.md5\n";

static const char *algoname[4] = { "CRC32", "MD5", "SHA1", "SHA256" };

/*
 * CHECK mode: read a list in md5sum format ("digest  filename" per line), hash each file and print OK / FAILED.
 * Returns the number of failures.
 */
static int do_check(const char *listpath, int quiet)
{
    sc_file f;
    char *buf, *p;
    long n;
    /* static, not on the stack: these tools run with the 4 KB default Shell stack */
    static char dir[SC_PATHLEN], name[2 * SC_PATHLEN + 8];
    char hex[72];
    int bad = 0, good = 0, missing = 0;
    if (!(f = sc_open_r(listpath))) {
        printf("Checksum: cannot open %s\n", listpath);
        return SC_ERROR;
    }
    if (!(buf = (char *)malloc(65536))) {
        sc_close(f);
        puts("Checksum: out of memory");
        return SC_ERROR;
    }
    n = sc_read(f, buf, 65535);
    sc_close(f);
    if (n < 0) n = 0;
    buf[n] = 0;
    sc_dirpart(dir, listpath);
    for (p = buf; *p;) {
        char *e = p, *h, *nm;
        int hl = 0, algo;
        char sv;
        while (*e && *e != '\n' && *e != '\r') e++;
        sv = *e;
        *e = 0;
        h = p;
        while (*h == ' ') h++;
        nm = h;
        while ((*nm >= '0' && *nm <= '9') || (*nm >= 'a' && *nm <= 'f') || (*nm >= 'A' && *nm <= 'F')) {
            nm++;
            hl++;
        }
        algo = hash_algofromlen(hl);
        if (algo >= 0 && (*nm == ' ' || *nm == '\t')) {
            char want[72];
            int i;
            while (*nm == ' ' || *nm == '\t' || *nm == '*') nm++;
            for (i = 0; i < hl; i++) want[i] = (h[i] >= 'A' && h[i] <= 'F') ? (char)(h[i] + 32) : h[i];
            want[hl] = 0;
            strncpy(name, nm, SC_PATHLEN);
            name[SC_PATHLEN] = 0;
            if (!sc_exists(name) && *dir) {
                char t[2 * SC_PATHLEN + 8];
                sc_pathjoin(t, dir, nm);
                if (sc_exists(t)) strcpy(name, t);
            }
            switch (hash_file(name, algo, hex, quiet)) {
                case 0:
                    if (!strcmp(hex, want)) {
                        good++;
                        if (!quiet) printf("%s: OK\n", nm);
                    }
                    else {
                        bad++;
                        printf("%s: FAILED (%s %s, expected %s)\n", nm, algoname[algo], hex, want);
                    }
                    break;
                default: missing++; printf("%s: cannot be read\n", nm);
            }
        }
        *e = sv;
        p = e;
        while (*p == '\n' || *p == '\r') p++;
    }
    free(buf);
    if (good + bad + missing == 0) {
        puts("Checksum: no checksum lines found in the list");
        return SC_ERROR;
    }
    printf("Checksum: %d OK, %d FAILED, %d unreadable\n", good, bad, missing);
    return (bad || missing) ? SC_ERROR : SC_OK;
}

/*
 * Hash one file NAME with the chosen algorithm(s) and print or write its line(s). RC = the return code so far;
 * returns the new one.
 */
static int sum_one(const char *name, int all, int algo, int quiet, sc_file out, int rc)
{
    int a, a0 = all ? 0 : algo, a1 = all ? 3 : algo;

    if (sc_isdir(name)) {
        printf("%s: is a directory, skipped\n", name);
        return rc < SC_WARN ? SC_WARN : rc;
    }
    for (a = a0; a <= a1; a++) {
        char hex[72], line[SC_PATHLEN + 100];
        int r = hash_file(name, a, hex, quiet);
        if (r < 0) {
            printf("%s: %s\n", name, r == -1 ? "cannot be opened" : "read error");
            return SC_ERROR;
        }
        if (all)
            sprintf(line, "%-6s %s  %s\n", algoname[a], hex, name);
        else
            sprintf(line, "%s  %s\n", hex, name);
        if (out)
            sc_write(out, line, (long)strlen(line));
        else
            fputs(line, stdout);
    }
    return rc;
}

/*
 * One FILE argument: a plain name, or an AmigaDOS pattern such as "#?.lha" or "DH1:Work/#?.(lha|lzx)".
 * ParsePatternNoCase() returns 1 if the text contains wildcards; MatchFirst()/MatchNext() then walk all matching
 * names (ap_Buf receives each full name because ap_Strlen gives it room). Directories matched by a pattern are
 * skipped quietly, as is the list file being written (OUT): it is recognised by its full path - NameFromFH() of the
 * open list against NameFromLock() of the match's directory + its name - because "am.md5" from the pattern and
 * "Work:sums/am.md5" from TO are the same file written differently. Ctrl-C stops the walk.
 */
static int sum_arg(const char *arg, int all, int algo, int quiet, sc_file out, const char *tofile, int rc)
{
#ifndef HOST
    /* static, not on the stack: these tools run with the 4 KB default Shell stack */
    static char tok[2 * SC_PATHLEN + 2];
    struct AnchorPath *ap;
    LONG err;
    int found = 0;
    static char outfull[SC_PATHLEN], full[SC_PATHLEN];

    (void)tofile;
    outfull[0] = 0;
    if (out && !NameFromFH(out, (STRPTR)outfull, SC_PATHLEN)) outfull[0] = 0;
    if (ParsePatternNoCase((STRPTR)arg, (STRPTR)tok, sizeof(tok)) != 1) return sum_one(arg, all, algo, quiet, out, rc);
    if (!(ap = (struct AnchorPath *)AllocVec(sizeof(struct AnchorPath) + SC_PATHLEN, MEMF_CLEAR))) {
        puts("Checksum: out of memory");
        return SC_ERROR;
    }
    ap->ap_Strlen = SC_PATHLEN;
    ap->ap_BreakBits = SIGBREAKF_CTRL_C;
    for (err = MatchFirst((STRPTR)arg, ap); !err; err = MatchNext(ap)) {
        if (ap->ap_Info.fib_DirEntryType > 0) continue;
        if (outfull[0] && NameFromLock(ap->ap_Current->an_Lock, (STRPTR)full, SC_PATHLEN) &&
            AddPart((STRPTR)full, ap->ap_Info.fib_FileName, SC_PATHLEN) && sc_ieq(full, outfull))
            continue;
        found = 1;
        rc = sum_one((const char *)ap->ap_Buf, all, algo, quiet, out, rc);
    }
    MatchEnd(ap);
    FreeVec(ap);
    if (err == ERROR_BREAK) {
        puts("***Break");
        return SC_ERROR;
    }
    if (!found) {
        printf("%s: no matching files\n", arg);
        if (rc < SC_WARN) rc = SC_WARN;
    }
    return rc;
#else
    (void)tofile;
    return sum_one(arg, all, algo, quiet, out, rc);
#endif
}

/*
 * Arguments via ReadArgs() (see Split's main()): FILE/M (/M = any number of names, the slot points to a NULL-
 * ended array), ALGO/K, TO/K (write a list file), CHECK/K (verify a list), QUIET/S.
 */
int main(void)
{
    static const char tmpl[] = "FILE/M,ALGO/K,TO/K,CHECK/K,QUIET/S,HELP/S";
    LONG args[6] = { 0, 0, 0, 0, 0, 0 };
    CmdArgs ca;
    char **files;
    int quiet, rc = SC_OK, algo = HA_SHA256, all = 0, i;
    sc_file out = 0;

    if (!ch_read(&ca, "Checksum", tmpl, args, help)) return SC_ERROR;
    if (args[5] || (!args[0] && !args[3])) { /* HELP, or nothing to do */
        ch_help(help, tmpl);
        ch_free(&ca);
        return args[5] ? SC_OK : SC_ERROR;
    }
    files = (char **)args[0];
    quiet = args[4] != 0;
    if (args[1]) {
        const char *a = (const char *)args[1];
        if (sc_ieq(a, "CRC") || sc_ieq(a, "CRC32"))
            algo = HA_CRC32;
        else if (sc_ieq(a, "MD5"))
            algo = HA_MD5;
        else if (sc_ieq(a, "SHA1") || sc_ieq(a, "SHA-1"))
            algo = HA_SHA1;
        else if (sc_ieq(a, "SHA") || sc_ieq(a, "SHA256") || sc_ieq(a, "SHA-256"))
            algo = HA_SHA256;
        else if (sc_ieq(a, "ALL"))
            all = 1;
        else {
            printf("Checksum: unknown ALGO %s (CRC, MD5, SHA1, SHA256, ALL)\n", a);
            ch_free(&ca);
            return SC_ERROR;
        }
    }
    if (args[3]) {
        rc = do_check((const char *)args[3], quiet);
        ch_free(&ca);
        return rc;
    }
    if (!files || !files[0]) {
        puts("Checksum: give FILE or CHECK");
        ch_free(&ca);
        return SC_ERROR;
    }
    if (args[2] && !(out = sc_open_w((const char *)args[2]))) {
        printf("Checksum: cannot create %s\n", (char *)args[2]);
        ch_free(&ca);
        return SC_ERROR;
    }

    for (i = 0; files[i]; i++) rc = sum_arg(files[i], all, algo, quiet, out, (const char *)args[2], rc);
    if (out) sc_close(out);
    ch_free(&ca);
    return rc;
}
