/*

hilitecore - syntax colouring and Markdown rendering of text as ANSI escape sequences.  Shared by the Hilite tool (hilite.c) and by the
DirectoryOpus viewer (Program/hilite_prog.c includes this file), so it only uses exec/libc.

    int  hilite_guess(name,first,strict)        language of a file from its name (and first line); strict: 0 if unknown (the viewer), else SCRIPT
    long hilite_run(src,len,lang,&out)          convert; OUT is allocated with AllocVec (FreeVec it); returns its length, or -1 (no memory)

Languages: C (also C++ / Java style), JS, ASM (68k: labels, mnemonics, registers, directives, $hex), SCRIPT (AmigaDOS / shell: comments, .key
dot directives, $variables, <args>, commands), REXX (block comments, both quote styles, keywords), PYTHON, MD (headings, lists, quotes, code
fences, **bold**, *italic*, `code`, [links](url), tables, rules), HTML/XML.  Not parsers: line oriented with a little state, good enough to read.

*/

#include <exec/types.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <string.h>
#include <ctype.h>
#include <strings.h>

#ifndef HILITE_CORE_ONCE
#define HILITE_CORE_ONCE

#define H_NORM "\033[0m"
#define H_COM  "\033[32m"
#define H_STR  "\033[33m"
#define H_KEY  "\033[36m"
#define H_NUM  "\033[35m"
#define H_PRE  "\033[34m"
#define H_REG  "\033[31m"
#define H_BOLD "\033[1m"
#define H_ITAL "\033[3m"
#define H_UL   "\033[4m"

enum { L_C = 1, L_ASM, L_SCRIPT, L_PY, L_MD, L_HTML, L_JS, L_REXX };

struct HOut {
    char *p;
    long len, cap;
    int fail;
};

/* Output helper: append text to the output buffer (it grows as needed). */
static void ho_mem(struct HOut *o, const char *s, long n)
{
    if (o->fail || n <= 0) return;
    if (o->len + n + 1 > o->cap) {
        long nc = o->cap ? o->cap * 2 : 8192;
        char *np;
        while (nc < o->len + n + 1) nc *= 2;
        if (!(np = (char *)AllocVec(nc, MEMF_ANY))) {
            o->fail = 1;
            return;
        }
        if (o->p) {
            memcpy(np, o->p, o->len);
            FreeVec(o->p);
        }
        o->p = np;
        o->cap = nc;
    }
    memcpy(o->p + o->len, s, n);
    o->len += n;
    o->p[o->len] = 0;
}
/* Output helper: append a 0-terminated string. */
static void ho_s(struct HOut *o, const char *s)
{
    ho_mem(o, s, strlen(s));
}
/* Output helper: append one character. */
static void ho_c(struct HOut *o, char c)
{
    ho_mem(o, &c, 1);
}

static const char *c_kw[] = { "auto",      "break",  "case",     "char",      "const",      "continue",  "default",
                              "do",        "double", "else",     "enum",      "extern",     "float",     "for",
                              "goto",      "if",     "int",      "long",      "register",   "return",    "short",
                              "signed",    "sizeof", "static",   "struct",    "switch",     "typedef",   "union",
                              "unsigned",  "void",   "volatile", "while",     "class",      "public",    "private",
                              "protected", "new",    "delete",   "this",      "template",   "namespace", "using",
                              "bool",      "true",   "false",    "inline",    "virtual",    "try",       "catch",
                              "throw",     "final",  "abstract", "interface", "implements", "extends",   "import",
                              "package",   "null",   "byte",     "boolean",   NULL };
static const char *js_kw[] = { "var",       "let",     "const",  "function", "return",     "if",       "else",  "for",
                               "while",     "do",      "switch", "case",     "break",      "continue", "new",   "this",
                               "class",     "extends", "import", "export",   "from",       "async",    "await", "try",
                               "catch",     "finally", "throw",  "typeof",   "instanceof", "in",       "of",    "null",
                               "undefined", "true",    "false",  "default",  NULL };
static const char *py_kw[] = { "def",   "class",  "return",   "if",     "elif",   "else",    "for",
                               "while", "in",     "not",      "and",    "or",     "is",      "import",
                               "from",  "as",     "with",     "try",    "except", "finally", "raise",
                               "pass",  "break",  "continue", "lambda", "yield",  "None",    "True",
                               "False", "global", "nonlocal", "assert", "del",    "self",    NULL };
static const char *asm_kw[] = { "move", "movea",   "moveq", "movem", "movep", "lea",  "pea",  "add",  "adda", "addq",
                                "addi", "addx",    "sub",   "suba",  "subq",  "subi", "subx", "mulu", "muls", "divu",
                                "divs", "and",     "andi",  "or",    "ori",   "eor",  "eori", "not",  "neg",  "negx",
                                "clr",  "cmp",     "cmpa",  "cmpi",  "cmpm",  "tst",  "tas",  "bra",  "bsr",  "beq",
                                "bne",  "bcc",     "bcs",   "bpl",   "bmi",   "bge",  "bgt",  "ble",  "blt",  "bhi",
                                "bls",  "bvc",     "bvs",   "jmp",   "jsr",   "rts",  "rte",  "rtr",  "rtd",  "dbra",
                                "dbf",  "dbeq",    "dbne",  "dbt",   "scc",   "scs",  "seq",  "sne",  "lsl",  "lsr",
                                "asl",  "asr",     "rol",   "ror",   "roxl",  "roxr", "swap", "ext",  "exg",  "btst",
                                "bset", "bclr",    "bchg",  "trap",  "trapv", "chk",  "nop",  "link", "unlk", "reset",
                                "stop", "illegal", NULL };
static const char *asm_dir[] = { "section", "xdef", "xref", "include", "incbin", "dc",     "ds",     "dcb",    "equ",
                                 "set",     "org",  "even", "cnop",    "macro",  "endm",   "if",     "else",   "endc",
                                 "ifd",     "ifnd", "ifeq", "ifne",    "rsset",  "rs",     "fail",   "public", "code",
                                 "data",    "bss",  "end",  "opt",     "idnt",   "list",   "nolist", "xdef",   "near",
                                 "far",     "text", "base", "module",  "entry",  "global", NULL };
static const char *sh_kw[] = {
    "if",     "then",     "else",   "elseif",  "endif",  "skip",  "lab",    "endskip",  "echo",    "set",    "setenv",
    "unset",  "unsetenv", "run",    "execute", "assign", "path",  "cd",     "copy",     "delete",  "rename", "makedir",
    "list",   "dir",      "ask",    "fi",      "for",    "do",    "done",   "while",    "case",    "esac",   "function",
    "return", "exit",     "export", "alias",   "stack",  "wait",  "failat", "resident", "version", "say",    "call",
    "quit",   "endcase",  "endif",  "not",     "warn",   "error", "fail",   "eq",       "gt",      "ge",     "val",
    "exists", "protect",  "type",   "more",    "avail",  "info",  "which",  "join",     "sort",    "search", "filenote",
    "date",   "newshell", "endcli", "newcli",  "loadwb", "ed",    "edit",   NULL
};
static const char *rx_kw[] = { "do",        "end",       "if",      "then",    "else",    "select",    "when",
                               "otherwise", "return",    "exit",    "call",    "signal",  "procedure", "expose",
                               "parse",     "arg",       "pull",    "push",    "queue",   "say",       "address",
                               "options",   "interpret", "iterate", "leave",   "nop",     "to",        "by",
                               "for",       "while",     "until",   "forever", "upper",   "var",       "value",
                               "with",      "numeric",   "trace",   "drop",    "address", NULL };
static const char *asm_regs[] = { "sp", "pc", "sr", "ccr", "usp", "a7", "fp", NULL };

/* Is the word at P (length N) a keyword of the current language? */
static int iskw(const char *w, int n, const char **tab, int nocase)
{
    int i;
    for (i = 0; tab[i]; i++)
        if ((int)strlen(tab[i]) == n && (nocase ? strncasecmp(w, tab[i], n) : strncmp(w, tab[i], n)) == 0) return 1;
    return 0;
}
/* Is the word at P a 68k register name (d0-d7, a0-a7, sp, pc)? Used for assembler sources. */
static int isreg(const char *w, int n) /* d0-d7 a0-a7 sp pc ... */
{
    if (n == 2 && (w[0] == 'd' || w[0] == 'D' || w[0] == 'a' || w[0] == 'A') && w[1] >= '0' && w[1] <= '7') return 1;
    return iskw(w, n, asm_regs, 1);
}

static int incomment; /* inside a block comment / HTML comment / code fence */

/* inline Markdown: **bold**, *italic*, _italic_, `code`, [text](url) */
/* Markdown inline formatting inside a line: `code`, **bold**, *italic*, [links](...). */
static void md_inline(struct HOut *o, const char *p)
{
    const char *inizio = p;   /* PORT 1.1.1: per non leggere prima della riga */
    while (*p) {
        if (p[0] == '*' && p[1] == '*') {
            const char *e = strstr(p + 2, "**");
            if (e) {
                ho_s(o, H_BOLD);
                ho_mem(o, p + 2, e - p - 2);
                ho_s(o, H_NORM);
                p = e + 2;
                continue;
            }
        }
        else if ((*p == '*' || *p == '_') && p[1] && p[1] != ' ') {
            const char *e = strchr(p + 1, *p);
            if (e && e > p + 1 && e[-1] != ' ' && (*p == '*' || p == inizio || !isalnum((unsigned char)p[-1]))  /* PORT 1.1.1: era "|| p == p", sempre vero */) {
                ho_s(o, H_ITAL);
                ho_mem(o, p + 1, e - p - 1);
                ho_s(o, H_NORM);
                p = e + 1;
                continue;
            }
        }
        else if (*p == '`') {
            const char *e = strchr(p + 1, '`');
            if (e) {
                ho_s(o, H_STR);
                ho_mem(o, p + 1, e - p - 1);
                ho_s(o, H_NORM);
                p = e + 1;
                continue;
            }
        }
        else if (*p == '[') {
            const char *e = strchr(p + 1, ']');
            if (e && e[1] == '(') {
                const char *u = strchr(e + 2, ')');
                if (u) {
                    ho_s(o, H_UL H_KEY);
                    ho_mem(o, p + 1, e - p - 1);
                    ho_s(o, H_NORM);
                    ho_s(o, H_COM " <");
                    ho_mem(o, e + 2, u - e - 2);
                    ho_s(o, ">" H_NORM);
                    p = u + 1;
                    continue;
                }
            }
        }
        ho_c(o, *p++);
    }
}

/* Colour one Markdown line (headings, lists, quotes, code blocks, tables). */
static void do_md(struct HOut *o, const char *s)
{
    const char *p = s;
    int n;
    if (!strncmp(s, "```", 3) || !strncmp(s, "~~~", 3)) {
        incomment = !incomment;
        ho_s(o, H_PRE);
        ho_s(o, incomment ? "--- " : "---");
        ho_s(o, s + 3);
        ho_s(o, H_NORM "\n");
        return;
    }
    if (incomment) {
        ho_s(o, H_STR "  ");
        ho_s(o, s);
        ho_s(o, H_NORM "\n");
        return;
    }
    if (*s == '#') {
        for (n = 0; s[n] == '#'; n++);
        p = s + n;
        while (*p == ' ') p++;
        ho_s(o, n == 1 ? H_BOLD H_UL H_KEY : n == 2 ? H_BOLD H_KEY : H_KEY);
        md_inline(o, p);
        ho_s(o, H_NORM "\n");
        return;
    }
    if ((s[0] == '-' || s[0] == '*' || s[0] == '_') && (s[1] == s[0]) && (s[2] == s[0])) { /* horizontal rule */
        for (n = 0; s[n] == s[0] || s[n] == ' '; n++);
        if (!s[n]) {
            ho_s(o, H_COM "------------------------------------------------------------" H_NORM "\n");
            return;
        }
    }
    {
        int ind = 0;
        while (s[ind] == ' ') ind++;
        p = s + ind;
        if ((*p == '-' || *p == '*' || *p == '+') && p[1] == ' ') {
            ho_mem(o, s, ind);
            ho_s(o, H_NUM "\xB7" H_NORM " ");
            md_inline(o, p + 2);
            ho_c(o, '\n');
            return;
        }
        if (isdigit((unsigned char)*p)) {
            const char *q = p;
            while (isdigit((unsigned char)*q)) q++;
            if (*q == '.' && q[1] == ' ') {
                ho_mem(o, s, ind);
                ho_s(o, H_NUM);
                ho_mem(o, p, q - p + 1);
                ho_s(o, H_NORM);
                md_inline(o, q + 1);
                ho_c(o, '\n');
                return;
            }
        }
    }
    if (*s == '>') {
        ho_s(o, H_COM);
        ho_s(o, s);
        ho_s(o, H_NORM "\n");
        return;
    }
    if (*s == '|') { /* table row: the bars in another colour */
        for (p = s; *p; p++) {
            if (*p == '|')
                ho_s(o, H_PRE "|" H_NORM);
            else
                ho_c(o, *p);
        }
        ho_c(o, '\n');
        return;
    }
    md_inline(o, s);
    ho_c(o, '\n');
}

/* Colour one HTML/XML line (tags, attributes, strings, comments). */
static void do_html(struct HOut *o, const char *p)
{
    while (*p) {
        if (incomment) {
            const char *e = strstr(p, "-->");
            ho_s(o, H_COM);
            if (e) {
                ho_mem(o, p, e + 3 - p);
                ho_s(o, H_NORM);
                p = e + 3;
                incomment = 0;
            }
            else {
                ho_s(o, p);
                ho_s(o, H_NORM);
                p += strlen(p);
            }
        }
        else if (!strncmp(p, "<!--", 4))
            incomment = 1;
        else if (*p == '<') {
            ho_s(o, H_KEY);
            while (*p && *p != '>') {
                if (*p == '"' || *p == '\'') {
                    char q = *p;
                    ho_s(o, H_STR);
                    ho_c(o, *p++);
                    while (*p && *p != q) ho_c(o, *p++);
                    if (*p) ho_c(o, *p++);
                    ho_s(o, H_KEY);
                }
                else
                    ho_c(o, *p++);
            }
            if (*p) ho_c(o, *p++);
            ho_s(o, H_NORM);
        }
        else if (*p == '&') {
            ho_s(o, H_NUM);
            while (*p && *p != ';' && *p != ' ') ho_c(o, *p++);
            if (*p == ';') ho_c(o, *p++);
            ho_s(o, H_NORM);
        }
        else
            ho_c(o, *p++);
    }
    ho_c(o, '\n');
}

/*
 * Colour one line of a programming language: comments, strings, numbers, keywords; the state carries multi-line
 * comments into the next line.
 */
static void do_line(struct HOut *o, const char *s, int lang)
{
    const char *p = s;
    const char **kw = (lang == L_C)      ? c_kw
                      : (lang == L_JS)   ? js_kw
                      : (lang == L_PY)   ? py_kw
                      : (lang == L_ASM)  ? asm_kw
                      : (lang == L_REXX) ? rx_kw
                                         : sh_kw;
    int nocase = (lang == L_ASM || lang == L_SCRIPT || lang == L_REXX);
    int blockcom = (lang == L_C || lang == L_JS || lang == L_REXX);
    int seenop = 0;

    if (lang == L_MD) {
        do_md(o, s);
        return;
    }
    if (lang == L_HTML) {
        do_html(o, s);
        return;
    }
    if (lang == L_SCRIPT && *s == '.' &&
        isalpha((unsigned char)s[1])) { /* .key .bra .ket .def  (AmigaDOS script header) */
        ho_s(o, H_PRE);
        ho_s(o, s);
        ho_s(o, H_NORM "\n");
        return;
    }
    if (lang == L_ASM && *s && !isspace((unsigned char)*s) && *s != ';' && *s != '*') { /* a label in column 1 */
        ho_s(o, H_BOLD);
        while (*p && !isspace((unsigned char)*p) && *p != ';') ho_c(o, *p++);
        ho_s(o, H_NORM);
    }
    while (*p) {
        if (incomment) {
            const char *e = strstr(p, "*/");
            ho_s(o, H_COM);
            if (e) {
                ho_mem(o, p, e + 2 - p);
                ho_s(o, H_NORM);
                p = e + 2;
                incomment = 0;
            }
            else {
                ho_s(o, p);
                ho_s(o, H_NORM);
                p += strlen(p);
            }
            continue;
        }
        if (blockcom && p[0] == '/' && p[1] == '*') {
            incomment = 1;
            ho_s(o, H_COM);
            ho_s(o, "/*");
            p += 2;
            ho_s(o, H_NORM);
            continue;
        }
        if ((lang == L_C || lang == L_JS) && p[0] == '/' && p[1] == '/') {
            ho_s(o, H_COM);
            ho_s(o, p);
            ho_s(o, H_NORM);
            break;
        }
        if ((lang == L_ASM || lang == L_SCRIPT) && *p == ';') {
            ho_s(o, H_COM);
            ho_s(o, p);
            ho_s(o, H_NORM);
            break;
        }
        if (lang == L_ASM && p == s && *p == '*') {
            ho_s(o, H_COM);
            ho_s(o, p);
            ho_s(o, H_NORM);
            break;
        }
        if ((lang == L_PY || lang == L_SCRIPT) && *p == '#') {
            ho_s(o, (p == s && lang == L_SCRIPT && p[1] == '!') ? H_PRE : H_COM);
            ho_s(o, p);
            ho_s(o, H_NORM);
            break;
        }
        if (lang == L_C && *p == '#' && p == s + (strspn(s, " \t"))) {
            ho_s(o, H_PRE);
            ho_s(o, p);
            ho_s(o, H_NORM);
            break;
        }
        if (lang == L_SCRIPT &&
            (*p == '$' || (*p == '<' && isalpha((unsigned char)p[1])) || *p == '{')) { /* $var  <arg>  {var}  */
            const char *e = p + 1;
            if (*p == '<' || *p == '{') {
                char close = (*p == '<') ? '>' : '}';
                while (*e && *e != close && *e != ' ') e++;
                if (*e == close)
                    e++;
                else {
                    ho_c(o, *p++);
                    continue;
                }
            }
            else
                while (isalnum((unsigned char)*e) || *e == '_' || *e == '{' || *e == '}') e++;
            ho_s(o, H_NUM);
            ho_mem(o, p, e - p);
            ho_s(o, H_NORM);
            p = e;
            continue;
        }
        if (*p == '"' || (*p == '\'' && lang != L_SCRIPT && lang != L_ASM)) {
            char q = *p;
            ho_s(o, H_STR);
            ho_c(o, *p++);
            while (*p && *p != q) {
                if (*p == '\\' && p[1] && lang != L_SCRIPT) ho_c(o, *p++);
                ho_c(o, *p++);
            }
            if (*p) ho_c(o, *p++);
            ho_s(o, H_NORM);
            continue;
        }
        if (isdigit((unsigned char)*p) ||
            (lang == L_ASM && (*p == '$' || *p == '%') && isxdigit((unsigned char)p[1])) ||
            (lang == L_ASM && *p == '#' && (isdigit((unsigned char)p[1]) || p[1] == '$' || p[1] == '%'))) {
            ho_s(o, H_NUM);
            if (*p == '#') ho_c(o, *p++);
            if (!isdigit((unsigned char)*p)) ho_c(o, *p++);
            while (isalnum((unsigned char)*p) || *p == '.') ho_c(o, *p++);
            ho_s(o, H_NORM);
            continue;
        }
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char *w = p;
            int n;
            while (isalnum((unsigned char)*p) || *p == '_' || (lang == L_ASM && *p == '.')) p++;
            n = (int)(p - w);
            if (lang ==
                L_ASM) { /* the first word of a line (after a label) is the mnemonic / directive: move.l  dc.b  section */
                int bn = n, first = !seenop;
                if (bn >= 3 && w[bn - 2] == '.' && strchr("bwlsBWLS", w[bn - 1])) bn -= 2; /* size suffix */
                if (isreg(w, n)) {
                    ho_s(o, H_REG);
                    ho_mem(o, w, n);
                    ho_s(o, H_NORM);
                }
                else if (w == s || (w > s && w[-1] == '.' && !first))
                    ho_mem(o, w, n);
                else if (first && (iskw(w, bn, kw, 1) || iskw(w, bn, asm_dir, 1))) {
                    ho_s(o, H_KEY);
                    ho_mem(o, w, n);
                    ho_s(o, H_NORM);
                }
                else
                    ho_mem(o, w, n);
                seenop = 1;
                continue;
            }
            if (iskw(w, n, kw, nocase)) {
                ho_s(o, H_KEY);
                ho_mem(o, w, n);
                ho_s(o, H_NORM);
            }
            else
                ho_mem(o, w, n);
            continue;
        }
        ho_c(o, *p++);
    }
    ho_c(o, '\n');
}

/* the language of a file. STRICT: return 0 when nothing says what it is (the viewer then shows the plain text) */
/*
 * Guess the language from the file name extension; without one, from the first line (an ARexx script starts
 * with a slash-star comment containing "rexx", a shell script with "#!", an AmigaDOS script with ";" or ".key")
 * or from well-known names such as Startup-Sequence.
 */
int hilite_guess(const char *name, const char *first, int strict)
{
    const char *e = strrchr(name, '.'), *b = strrchr(name, '/'), *c = strrchr(name, ':');
    if (c && (!b || c > b)) b = c;
    if (e && b && e < b) e = NULL;
    if (e) {
        e++;
        if (!strcasecmp(e, "c") || !strcasecmp(e, "h") || !strcasecmp(e, "cpp") || !strcasecmp(e, "cc") ||
            !strcasecmp(e, "hpp") || !strcasecmp(e, "java"))
            return L_C;
        if (!strcasecmp(e, "js") || !strcasecmp(e, "json") || !strcasecmp(e, "ts")) return L_JS;
        if (!strcasecmp(e, "asm") || !strcasecmp(e, "s") || !strcasecmp(e, "i") || !strcasecmp(e, "a") ||
            !strcasecmp(e, "mac"))
            return L_ASM;
        if (!strcasecmp(e, "py")) return L_PY;
        if (!strcasecmp(e, "md") || !strcasecmp(e, "markdown")) return L_MD;
        if (!strcasecmp(e, "html") || !strcasecmp(e, "htm") || !strcasecmp(e, "xml") || !strcasecmp(e, "svg"))
            return L_HTML;
        if (!strcasecmp(e, "rexx") || !strcasecmp(e, "rx") || !strcasecmp(e, "arexx")) return L_REXX;
        if (!strcasecmp(e, "sh") || !strcasecmp(e, "script") || !strcasecmp(e, "bat") || !strcasecmp(e, "cmd"))
            return L_SCRIPT;
    }
    if (first && first[0] == '/' && first[1] == '*' && strstr(first, "rexx"))
        return L_REXX; /* a first line like: slash-star rexx star-slash */
    if (first && first[0] == '#' && first[1] == '!') return L_SCRIPT;
    if (first && (first[0] == ';' || (first[0] == '.' && !strncasecmp(first, ".key", 4)))) return L_SCRIPT;
    if (b) {
        const char *n = b + 1;
        if (!strcasecmp(n, "startup-sequence") || !strcasecmp(n, "user-startup") || !strcasecmp(n, "shell-startup"))
            return L_SCRIPT;
    }
    return strict ? 0 : L_SCRIPT;
}

/* convert LEN bytes of SRC; returns the length of the ANSI text in *OUT (AllocVec), or -1 */
/* Colour a whole text buffer; returns the size of the coloured result. */
long hilite_run(const char *src, long len, int lang, char **out)
{
    struct HOut o;
    const char *p = src, *end = src + len;
    char *line; /* on the heap: the viewer's process has a small stack */

    if (!(line = (char *)AllocVec(1024, MEMF_ANY))) return -1;
    o.p = NULL;
    o.len = o.cap = 0;
    o.fail = 0;
    incomment = 0;
    while (p < end && !o.fail) {
        const char *eol = p;
        long n;
        while (eol < end && *eol != '\n') eol++;
        n = eol - p;
        if (n > 0 && eol[-1] == '\r') n--;
        if (n > 1023) n = 1023; /* an absurdly long line is cut (it is only for reading) */
        memcpy(line, p, n);
        line[n] = 0;
        do_line(&o, line, lang);
        p = eol + 1;
    }
    FreeVec(line);
    if (o.fail) {
        if (o.p) FreeVec(o.p);
        return -1;
    }
    *out = o.p;
    return o.len;
}
#endif
