/* wavinfo.c - PORT ADDITION (11/11/26)
 *
 * Legge l'header di un file WAV e stampa i campi che decidono se il nostro
 * motore lo sa suonare: formato (PCM / IEEE float / EXTENSIBLE), canali,
 * frequenza, bit per campione, e se ci sono chunk che non conosciamo.
 *
 *   WavInfo <file.wav>
 */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>

static char *args[2];
static char  argbuf[300];
static int   nargs;

static void put(const char *s) { if (s && s[0]) Write(Output(), (APTR)s, strlen(s)); }
static void putn(long v)
{
    char b[16], o[18];
    int i = 0, j = 0;
    ULONG u = (v < 0) ? (ULONG)-v : (ULONG)v;

    do { b[i++] = (char)('0' + (u % 10)); u /= 10; } while (u);
    if (v < 0) o[j++] = '-';
    while (i) o[j++] = b[--i];
    o[j] = 0;
    put(o);
}
static void putx(ULONG v)
{
    char o[12];
    char *hex = "0123456789ABCDEF";
    int i;

    o[0] = '0'; o[1] = 'x';
    for (i = 0; i < 8; i++) o[2 + i] = hex[(v >> (28 - i * 4)) & 0xF];
    o[10] = 0;
    put(o);
}
static ULONG le32(UBYTE *p) { return (ULONG)p[0]|((ULONG)p[1]<<8)|((ULONG)p[2]<<16)|((ULONG)p[3]<<24); }
static UWORD le16(UBYTE *p) { return (UWORD)((UWORD)p[0]|((UWORD)p[1]<<8)); }

static void read_args(void)
{
    char *p;
    int i = 0, ofs = 0;

    nargs = 0;
    if (!(p = (char *)GetArgStr())) return;
    while (*p && nargs < 2) {
        int start;

        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (!*p) break;
        start = ofs;
        if (*p == '"') { ++p; while (*p && *p != '"' && ofs < 290) argbuf[ofs++] = *p++; if (*p == '"') ++p; }
        else while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && ofs < 290) argbuf[ofs++] = *p++;
        argbuf[ofs++] = 0;
        args[nargs++] = &argbuf[start];
        i++;
    }
}

int main(void)
{
    BPTR f;
    UBYTE hdr[12];
    UBYTE ck[8];
    UBYTE fmt[40];
    long size;
    int found_fmt = 0;

    read_args();
    if (nargs < 1 || !args[0]) { put("uso: WavInfo <file.wav>\n"); return(10); }
    if (!(f = Open((CONST_STRPTR)args[0], MODE_OLDFILE))) { put("non apro: "); put(args[0]); put("\n"); return(20); }

    Seek(f, 0, OFFSET_END); size = Seek(f, 0, OFFSET_BEGINNING); Seek(f, 0, OFFSET_BEGINNING);
    put("file: "); put(args[0]); put("   "); putn(size); put(" byte\n");

    if (Read(f, hdr, 12) != 12) { Close(f); put("file troppo corto\n"); return(20); }
    put("RIFF id: "); put((char *)hdr);            /* 'RIFF' + NUL? no: 4 byte */
    put("  size="); putn((long)le32(&hdr[4]));
    put("  tipo=");
    { char t[5]; CopyMem(&hdr[8], t, 4); t[4] = 0; put(t); put("\n"); }

    /* scorre i chunk: ci interessa 'fmt ' */
    for (;;) {
        long int len;

        if (Read(f, ck, 8) != 8) { put("nessun altro chunk\n"); break; }
        len = (long)le32(&ck[4]);
        put("chunk '"); { char t[5]; CopyMem(ck, t, 4); t[4] = 0; put(t); } put("' len="); putn(len); put("\n");

        if (!memcmp(ck, "fmt ", 4)) {
            long n = len; if (n > (long)sizeof(fmt)) n = sizeof(fmt);
            if (Read(f, fmt, (ULONG)n) != n) { put("fmt corto\n"); break; }
            found_fmt = 1;
            put("  formato=");      putn((long)le16(&fmt[0]));    put(" (1=PCM 3=float 0xFFFE=extensible)\n");
            put("  canali=");       putn((long)le16(&fmt[2]));    put("\n");
            put("  frequenza=");    putn((long)le32(&fmt[4]));    put(" Hz\n");
            put("  byte/sec=");     putn((long)le32(&fmt[8]));    put("\n");
            put("  blockalign=");   putn((long)le16(&fmt[12]));   put("\n");
            put("  bit=");          putn((long)le16(&fmt[14]));   put("\n");
            if (le16(&fmt[0]) == 0xFFFE && n >= 40) {
                put("  subformato="); putx(le32(&fmt[24])); put("\n");
            }
            if (len & 1) Seek(f, 1, OFFSET_CURRENT);
        }
        else if (!memcmp(ck, "data", 4)) {
            put("  data: "); putn(len); put(" byte");
            if (found_fmt) put(" -> e' qui il suono, il campo lo dice sopra\n");
            else put("\n");
            break;                      /* il resto non ci serve */
        }
        else {
            Seek(f, (len & 1) ? len + 1 : len, OFFSET_CURRENT);
        }
    }

    Close(f);
    return(0);
}
