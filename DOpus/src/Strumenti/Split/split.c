/*

Split - cut a file (typically an archive) into pieces of an exact size, to be transferred separately and put together again with Combine.

    Split FROM/A [TO] [SIZE/K] [PARTS/K/N] [FORCE/S] [QUIET/S] [NOCHECK/S]

    FROM     file to split
    TO       destination directory (default: beside FROM)
    SIZE     bytes per piece: 880K, 1440K, 1.44M, 700000, 2G ... (K/M/G = 1024 based); every piece has exactly this size except the last
    PARTS    instead of SIZE: number of (nearly) equal pieces
    FORCE    replace existing pieces
    NOCHECK  do not check for free space on the destination first

Pieces are called NAME.001, NAME.002 ... (the same convention as 7-Zip volumes and HJSplit) plus NAME.split, a small text file with the
total size and a CRC32 that Combine uses to verify the result.  Combine is also happy without NAME.split.

*/

#include <dos/rdargs.h>
#include "splitcore.h"
#include "cmdhelp.h"

/* PORT 1.1.1 (30/11/26): da DOpus 4.20 (GPL), compilato per DOpus4 Vampire */
static const char ver_split[] __attribute__((used)) = "$VER: Split 1.1.2 (20.12.2026) DOpus4 Vampire";

static const char help[] =
    "Split - cut a file into pieces of an exact size (put together again with Combine)\n"
    "\n"
    "  FROM     file to split\n"
    "  TO       destination directory (default: beside FROM)\n"
    "  SIZE     bytes per piece: 880K, 1440K, 1.44M, 700000, 2G (K/M/G = 1024 based)\n"
    "  PARTS    instead of SIZE: number of (nearly) equal pieces\n"
    "  FORCE    replace existing pieces\n"
    "  QUIET    no progress output\n"
    "  NOCHECK  do not check the free space on the destination first\n"
    "\n"
    "Pieces: NAME.001, NAME.002 ... (as 7-Zip volumes / HJSplit) + NAME.split (size, CRC32 for Combine).\n"
    "Examples:  Split RAM:big.lha SIZE=1440K\n"
    "           Split Work:video.avi DH1:parts PARTS=3\n";

/*
 * The standard way to read Shell arguments on the Amiga: ReadArgs() with a TEMPLATE string. Each keyword gets a
 * slot in args[] (filled in this order); the modifiers say what is allowed: /A = required, /K = must be given
 * with its keyword ("SIZE 1440K"), /N = a number (the slot then holds a POINTER to a LONG), /S = a switch (slot
 * non-zero if present). "Split ?" prints the template - every Amiga command supports that for free (and "?" again the description, see cmdhelp.h). FreeArgs()
 * frees what ReadArgs() allocated. The return value becomes the Shell's return code: 0 OK, 5 WARN, 10 ERROR, 20
 * FAIL.
 */
int main(void)
{
    static const char tmpl[] = "FROM/A,TO,SIZE/K,PARTS/K/N,FORCE/S,QUIET/S,NOCHECK/S,HELP/S";
    LONG args[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    CmdArgs ca;
    SplitOpts o;
    int rc;

    if (!ch_read(&ca, "Split", tmpl, args, help)) return SC_ERROR;
    if (args[7]) {
        ch_help(help, tmpl);
        ch_free(&ca);
        return SC_OK;
    }
    o.from = (const char *)args[0];
    o.to = (const char *)args[1];
    o.partsize = 0;
    o.parts = 0;
    if (args[2]) {
        o.partsize = sc_parsesize((const char *)args[2]);
        if (!o.partsize) {
            printf("Split: bad SIZE %s\n", (char *)args[2]);
            ch_free(&ca);
            return SC_ERROR;
        }
    }
    if (args[3]) o.parts = (unsigned)*(LONG *)args[3];
    o.force = args[4] != 0;
    o.quiet = args[5] != 0;
    o.nocheck = args[6] != 0;
    if (!o.partsize && !o.parts) {
        puts("Split: give SIZE or PARTS");
        ch_free(&ca);
        return SC_ERROR;
    }
    if (o.partsize && o.parts) {
        puts("Split: give SIZE or PARTS, not both");
        ch_free(&ca);
        return SC_ERROR;
    }
    if (args[3] && *(LONG *)args[3] < 1) {
        puts("Split: PARTS must be at least 1");
        ch_free(&ca);
        return SC_ERROR;
    }
    rc = sc_split(&o);
    ch_free(&ca);
    return rc;
}
