/*

Combine - put the pieces made by Split (or by 7-Zip volumes / HJSplit / any NAME.001 NAME.002 ... set) together again.

    Combine FROM/A [TO] [DELETE/S] [FORCE/S] [QUIET/S]

    FROM     the first piece (any piece will do), or NAME.split, or just the name without .001
    TO       output file or directory (default: beside the pieces, original name taken from NAME.split)
    DELETE   delete the pieces afterwards (only when the result was verified against NAME.split)
    FORCE    replace an existing output file

Checks all pieces first (missing / wrong size), writes to NAME.combine and renames at the very end after the CRC32 matched.

*/

#include <dos/rdargs.h>
#include "../Split/splitcore.h"
#include "../Split/cmdhelp.h"

/* PORT 1.1.1 (30/11/26): da DOpus 4.20 (GPL), compilato per DOpus4 Vampire */
static const char ver_combine[] __attribute__((used)) = "$VER: Combine 1.1.1 (30.11.2026) DOpus4 Vampire";

static const char help[] =
    "Combine - put the pieces made by Split (or 7-Zip volumes, HJSplit, any NAME.001 NAME.002 ...) together\n"
    "\n"
    "  FROM     any piece, or NAME.split, or the name without .001\n"
    "  TO       output file or directory (default: beside the pieces, name from NAME.split)\n"
    "  DELETE   delete the pieces afterwards (only if the result was verified)\n"
    "  FORCE    replace an existing output file\n"
    "  QUIET    no progress output\n"
    "\n"
    "All pieces are checked first; nothing is written if one is missing or the CRC32 does not match.\n"
    "Examples:  Combine RAM:big.lha.001\n"
    "           Combine DF0:big.lha.002 RAM: DELETE\n";

/* Read the arguments with ReadArgs() (see Split's main() for how templates work) and run sc_combine(). */
int main(void)
{
    static const char tmpl[] = "FROM/A,TO,DELETE/S,FORCE/S,QUIET/S,HELP/S";
    LONG args[6] = { 0, 0, 0, 0, 0, 0 };
    CmdArgs ca;
    CombineOpts o;
    int rc;

    if (!ch_read(&ca, "Combine", tmpl, args, help)) return SC_ERROR;
    if (args[5]) {
        ch_help(help, tmpl);
        ch_free(&ca);
        return SC_OK;
    }
    o.from = (const char *)args[0];
    o.to = (const char *)args[1];
    o.del = args[2] != 0;
    o.force = args[3] != 0;
    o.quiet = args[4] != 0;
    rc = sc_combine(&o);
    ch_free(&ca);
    return rc;
}
