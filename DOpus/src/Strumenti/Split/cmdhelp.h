/*
 * cmdhelp.h - argument reading with help for the small Shell tools (Split, Combine, Checksum)
 *
 * Amiga convention: "Command ?" prints the template and waits for the arguments; typing "?" once more at that
 * prompt prints a longer description. ReadArgs() does both by itself when RDA_ExtHelp of a pre-allocated RDArgs
 * points to that description. In addition every tool accepts HELP, and a call without arguments (or with wrong
 * ones) prints the description instead of only "required argument missing".
 */

#ifndef CMDHELP_H
#define CMDHELP_H

#include <stdio.h>

#ifdef HOST /* host (Linux) test builds of the tools: no AmigaDOS argument reading */
typedef struct {
    int unused;
} CmdArgs;
static void ch_help(const char *help, const char *tmpl)
{
    printf("%s\nTemplate: %s\n", help, tmpl);
}
static int ch_read(CmdArgs *c, const char *name, const char *tmpl, long *args, const char *help)
{
    (void)c, (void)name, (void)args;
    ch_help(help, tmpl);
    return 0;
}
static void ch_free(CmdArgs *c)
{
    (void)c;
}
#else
#include <dos/dos.h>
#include <dos/rdargs.h>
#include <proto/dos.h>

typedef struct {
    struct RDArgs *rda; /* what ReadArgs() returned */
    int own;            /* rda was allocated by us (AllocDosObject) and must be freed with FreeDosObject() */
} CmdArgs;

/* Is the command line empty or just "HELP" (any case)? GetArgStr() = the raw arguments after the command name. */
static int ch_bare(void)
{
    const char *s = (const char *)GetArgStr();
    const char *h = "HELP";

    if (!s) return 1;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == '\n' || *s == 0) return 1;
    while (*h && (*s & 0xdf) == *h) ++s, ++h;
    if (*h) return 0;
    while (*s == ' ' || *s == '\t') ++s;
    return (*s == '\n' || *s == 0);
}

/* Print the description: "<help>\nTemplate: <tmpl>". */
static void ch_help(const char *help, const char *tmpl)
{
    printf("%s\nTemplate: %s\n", help, tmpl);
}

/*
 * ReadArgs() with extended help. Returns 0 (after printing the reason and the description) if the arguments
 * cannot be read.
 */
static int ch_read(CmdArgs *c, const char *name, const char *tmpl, LONG *args, const char *help)
{
    struct RDArgs *pre;
    LONG err;

    if ((pre = (struct RDArgs *)AllocDosObject(DOS_RDARGS, NULL))) pre->RDA_ExtHelp = (STRPTR)help;
    c->own = pre != NULL;
    if ((c->rda = ReadArgs((STRPTR)tmpl, args, pre))) return 1;
    err = IoErr();
    if (pre) FreeDosObject(DOS_RDARGS, pre);
    if (!ch_bare()) {
        PrintFault(err, (STRPTR)name);
        Flush(Output());
    }
    ch_help(help, tmpl);
    return 0;
}

/* Free what ch_read() allocated. */
static void ch_free(CmdArgs *c)
{
    if (c->rda) {
        FreeArgs(c->rda);
        if (c->own) FreeDosObject(DOS_RDARGS, c->rda);
        c->rda = NULL;
    }
}

#endif /* HOST */
#endif
