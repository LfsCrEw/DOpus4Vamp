/* cursore.c - PORT 1.1.1 (30/11/26): cursore da tastiera nella lista e file
 * di opzioni DirectoryOpus.opts. Idea e buona parte della logica da
 * DOpus 4.20 (cursor.c e keys.c, GPL), riscritti per la nostra versione.
 *
 * IL CURSORE
 *  - Ogni lista (0 sinistra, 1 destra) ha UNA voce cursore, kb_cursore[win]:
 *    solo un puntatore nella lista mostrata (dopus_curwin[win]); la riga si
 *    ricava scorrendo la lista quando serve, cosi' riordinare o rileggere non
 *    lascia numeri vecchi.
 *  - Si disegna come una cornice di 1 pixel da entry_text() (main2.c), solo
 *    nella lista attiva. La cornice fa parte dei pixel della riga: ogni
 *    ridisegno normale la comprende.
 *  - Sicurezza dei puntatori: kb_cursbuf[win] ricorda di quale lista e' il
 *    puntatore; se la lista mostrata e' un'altra il puntatore si butta.
 *    free_file_memory() (main3.c) lo azzera se la voce viene liberata.
 *  - TRAPPOLA DELLO SCORRIMENTO: displaydir() scorre COPIANDO le righe e
 *    ridisegna solo quella nuova. Una cornice ancora a video verrebbe copiata
 *    e lascerebbe doppioni: cursore_vai() ridisegna la riga vecchia senza
 *    cornice PRIMA di cambiare l'offset.
 *
 * TASTI (predefiniti, si cambiano in DirectoryOpus.opts):
 *   su/giu' = cursore     Shift+su/giu' = pagina    Ctrl+su/giu' = inizio/fine
 *   Spazio = seleziona e scende   Shift+Spazio = seleziona e sale
 *   Ctrl+Spazio = seleziona dall'ultima voce segnata fino al cursore
 *   Ctrl+Invio o Shift+Invio = come il doppio clic (entra, lancia)
 *   Invio = campo del percorso (come prima)   Backspace = Parent
 *   Esc = esce dalla lista dei device/buffer; nel campo percorso annulla
 *   Tab = l'altra lista   tastierino 8/2/7/1/9/3 = su/giu'/inizio/fine/pagina
 *   una lettera = salta alla prossima voce che comincia cosi' (anche cartelle);
 *   lettere scritte in fretta formano l'inizio del nome da cercare.
 *  NOTA: prima Spazio passava all'altra lista; ora lo fa solo Tab.
 *
 * COMANDI SENZA SELEZIONE: se nella lista non c'e' nulla di selezionato, un
 * pulsante/menu che lavora sui file (Read, Copy, Rename, Comment...) agisce
 * sulla riga del cursore. DELETE NO: cancella solo i file selezionati (scelta
 * nostra, piu' prudente della 4.20).
 *
 * FILE DirectoryOpus.opts (PROGDIR: poi S:), letto all'avvio e dopo ConfigOpus:
 *   [options]
 *   profile = amiga            ; o commander (Shift+cursore seleziona, PagSu/PagGiu')
 *   find.timeout = 1500        ; ms fra due lettere della ricerca
 *   cursor.acts.on.commands = yes
 *   cursor.frame = keys        ; cornice: always | keys (solo usando i tasti) | never
 *   cursor.pen = 0             ; penna della cornice (0 = invertita)
 *   letter.jump = all          ; all | files (vecchia regola: minuscola = solo file)
 *   path.esc = cancel          ; Esc nel campo percorso: cancel | leave | apply
 *   viewer.highlight = yes     ; visore: colori per sorgenti, script, Markdown
 *   utf8.names = no            ; nomi UTF-8 mostrati come ISO-8859-1
 *   [keys]
 *   cursor.pagedown = shift+down, pagedown   ; "none" = nessun tasto
 *   [colours]
 *   *.c = 6                    ; nomi che corrispondono: penna 1..15 (file non selezionati)
 */

#include "dopus.h"
#include <ctype.h>

/* ------------------------------------------------------------------ opzioni */

int kb_opt_trova_ms = 1500;
int kb_opt_cursore_comandi = 1;
int kb_opt_penna = 0;
static int kb_opt_cornice = 1;  /* cursor.frame: 0 always, 1 keys, 2 never */
static int kb_da_tasti;         /* l'ultimo spostamento e' stato con la tastiera */
int kb_opt_solo_file = 0;
int kb_opt_path_esc = 0;        /* 0 annulla 1 lascia 2 applica */
int kb_opt_visore_colori = 1;
int kb_opt_utf8 = 0;
static int profilo_commander;

#define MAXREGOLE 48
static struct { char pat[32]; UBYTE pen; } regola[MAXREGOLE];
static int nregole;

static char kb_msg[100];        /* primo problema del file, mostrato una volta */

/* azioni */
enum { KA_NONE=0, KA_UP, KA_DOWN, KA_PGUP, KA_PGDN, KA_FIRST, KA_LAST,
       KA_XUP, KA_XDOWN, KA_XPGUP, KA_XPGDN, KA_XFIRST, KA_XLAST,
       KA_TOGGLE, KA_TOGGLEUP, KA_RANGE, KA_ACTIVATE, KA_PATH, KA_PARENT,
       KA_ESCAPE, KA_SWITCH, KA_DEVICELIST, KA_BUFPREV, KA_BUFNEXT };

static const struct { const char *nome; int act; } nomi_azioni[] = {
    {"cursor.up",KA_UP}, {"cursor.down",KA_DOWN}, {"cursor.pageup",KA_PGUP},
    {"cursor.pagedown",KA_PGDN}, {"cursor.first",KA_FIRST}, {"cursor.last",KA_LAST},
    {"extend.up",KA_XUP}, {"extend.down",KA_XDOWN}, {"extend.pageup",KA_XPGUP},
    {"extend.pagedown",KA_XPGDN}, {"extend.first",KA_XFIRST}, {"extend.last",KA_XLAST},
    {"select.toggle",KA_TOGGLE}, {"select.toggle.up",KA_TOGGLEUP}, {"select.range",KA_RANGE},
    {"activate",KA_ACTIVATE}, {"pathgadget",KA_PATH}, {"parent",KA_PARENT},
    {"escape",KA_ESCAPE}, {"lister.switch",KA_SWITCH}, {"devicelist",KA_DEVICELIST},
    {"buffer.prev",KA_BUFPREV}, {"buffer.next",KA_BUFNEXT}, {NULL,0} };

static const struct { const char *nome; UBYTE code; } nomi_tasti[] = {
    {"up",0x4C}, {"down",0x4D}, {"right",0x4E}, {"left",0x4F}, {"return",0x44},
    {"enter",0x43}, {"space",0x40}, {"tab",0x42}, {"backspace",0x41}, {"esc",0x45},
    {"del",0x46}, {"help",0x5F}, {"insert",0x47}, {"pageup",0x48}, {"pagedown",0x49},
    {"home",0x70}, {"end",0x71}, {"kp0",0x0F}, {"kp1",0x1D}, {"kp2",0x1E},
    {"kp3",0x1F}, {"kp4",0x2D}, {"kp5",0x2E}, {"kp6",0x2F}, {"kp7",0x3D},
    {"kp8",0x3E}, {"kp9",0x3F}, {"f1",0x50}, {"f2",0x51}, {"f3",0x52},
    {"f4",0x53}, {"f5",0x54}, {"f6",0x55}, {"f7",0x56}, {"f8",0x57},
    {"f9",0x58}, {"f10",0x59}, {NULL,0} };

#define KM_SHIFT 1
#define KM_CTRL  2
#define KM_ALT   4
#define MAXLEGAMI 96
static struct { UBYTE code, mods, act; } legame[MAXLEGAMI];
static int nlegami;

static int simile(char *pat,char *s)      /* * e ?, senza maiuscole */
{
    for (;*pat;pat++,s++) {
        if (*pat=='*') {
            while (pat[1]=='*') pat++;
            if (!pat[1]) return 1;
            for (;*s;s++) if (simile(pat+1,s)) return 1;
            return 0;
        }
        if (!*s) return 0;
        if (*pat!='?' && ToLower(*pat)!=ToLower(*s)) return 0;
    }
    return !*s;
}

/* penna per il nome di file NOME secondo [colours], 0 = colore normale */
int kb_colore_nome(char *nome)
{
    int i;
    for (i=0;i<nregole;i++) if (simile(regola[i].pat,nome)) return regola[i].pen;
    return 0;
}

static void kb_errore(int riga,const char *cosa,const char *arg)
{
    if (!kb_msg[0]) lsprintf(kb_msg,"DirectoryOpus.opts riga %ld: %s %s",(long)riga,cosa,arg?arg:"");
}

static void togli_tasto(int code,int mods)
{
    int i;
    for (i=0;i<nlegami;i++)
        if (legame[i].code==code && legame[i].mods==mods) { legame[i]=legame[--nlegami]; i--; }
}

static void togli_azione(int act)
{
    int i;
    for (i=0;i<nlegami;i++)
        if (legame[i].act==act) { legame[i]=legame[--nlegami]; i--; }
}

static int leggi_tasto(char *spec,int *code,int *mods)
{
    char tok[16];
    int m=0,n,i;

    for (;;) {
        char *piu=strchr(spec,'+');
        n=piu?(int)(piu-spec):(int)strlen(spec);
        if (n<1 || n>=(int)sizeof(tok)) return 0;
        strncpy(tok,spec,n); tok[n]=0;
        for (i=0;tok[i];i++) tok[i]=ToLower(tok[i]);
        if (piu) {
            if (!strcmp(tok,"ctrl") || !strcmp(tok,"control")) m|=KM_CTRL;
            else if (!strcmp(tok,"shift")) m|=KM_SHIFT;
            else if (!strcmp(tok,"alt")) m|=KM_ALT;
            else return 0;
            spec=piu+1;
            continue;
        }
        for (i=0;nomi_tasti[i].nome;i++)
            if (!strcmp(tok,nomi_tasti[i].nome)) { *code=nomi_tasti[i].code; *mods=m; return 1; }
        return 0;
    }
}

static char *pulisci(char *s)
{
    char *e;
    while (*s && isspace((unsigned char)*s)) s++;
    e=s+strlen(s);
    while (e>s && isspace((unsigned char)e[-1])) *--e=0;
    return s;
}

static int azione_tasti(char *azione,char *lista,int riga)
{
    int act=0,i,code,mods;
    char *p;

    for (i=0;nomi_azioni[i].nome;i++)
        if (!Stricmp((STRPTR)nomi_azioni[i].nome,(STRPTR)azione)) { act=nomi_azioni[i].act; break; }
    if (!act) { kb_errore(riga,"azione sconosciuta",azione); return 0; }
    togli_azione(act);
    if (!Stricmp((STRPTR)pulisci(lista),(STRPTR)"none")) return 1;
    for (p=lista;p && *p;) {
        char *virgola=strchr(p,','),*spec;
        if (virgola) *virgola=0;
        spec=pulisci(p);
        if (*spec) {
            if (!leggi_tasto(spec,&code,&mods)) kb_errore(riga,"tasto sconosciuto",spec);
            else if (nlegami<MAXLEGAMI) {
                togli_tasto(code,mods);
                legame[nlegami].code=code; legame[nlegami].mods=mods; legame[nlegami].act=act;
                nlegami++;
            }
        }
        p=virgola?virgola+1:NULL;
    }
    return 1;
}

static void lega(const char *azione,const char *tasti)
{
    char a[40],t[80];
    strcpy(a,azione); strcpy(t,tasti);
    azione_tasti(a,t,0);
}

/* tabella predefinita, scritta come testo e letta con lo stesso codice del file */
static void kb_predefiniti(void)
{
    nlegami=0;
    lega("cursor.up","up, kp8");
    lega("cursor.down","down, kp2");
    lega("cursor.first","ctrl+up, home, kp7");
    lega("cursor.last","ctrl+down, end, kp1");
    lega("select.toggle","space");
    lega("select.toggle.up","shift+space");
    lega("select.range","ctrl+space");
    lega("activate","ctrl+return, shift+return, ctrl+enter, shift+enter");
    lega("pathgadget","return, enter");
    lega("parent","backspace");
    lega("escape","esc");
    lega("lister.switch","tab");
    lega("devicelist","alt+return");
    lega("buffer.prev","alt+left");
    lega("buffer.next","alt+right");
    if (profilo_commander) {
        lega("extend.down","shift+down");      lega("extend.up","shift+up");
        lega("cursor.pagedown","pagedown, kp3"); lega("cursor.pageup","pageup, kp9");
        lega("extend.pagedown","shift+pagedown"); lega("extend.pageup","shift+pageup");
        lega("extend.first","shift+home");     lega("extend.last","shift+end");
    }
    else {
        lega("cursor.pagedown","shift+down, pagedown, kp3");
        lega("cursor.pageup","shift+up, pageup, kp9");
    }
}

static int si_no(char *v)
{
    return !Stricmp((STRPTR)v,(STRPTR)"yes") || !Stricmp((STRPTR)v,(STRPTR)"on") ||
           !Stricmp((STRPTR)v,(STRPTR)"true") || !strcmp(v,"1") ||
           !Stricmp((STRPTR)v,(STRPTR)"si");
}

static void opzione(char *k,char *v,int riga)
{
    int n;
    if (!Stricmp((STRPTR)k,(STRPTR)"profile")) ;      /* letta prima */
    else if (!Stricmp((STRPTR)k,(STRPTR)"find.timeout")) {
        n=atoi(v);
        if (n>=200 && n<=10000) kb_opt_trova_ms=n;
        else kb_errore(riga,"find.timeout fuori misura (200-10000):",v);
    }
    else if (!Stricmp((STRPTR)k,(STRPTR)"cursor.acts.on.commands")) kb_opt_cursore_comandi=si_no(v);
    else if (!Stricmp((STRPTR)k,(STRPTR)"cursor.frame")) {
        if (!Stricmp((STRPTR)v,(STRPTR)"always")) kb_opt_cornice=0;
        else if (!Stricmp((STRPTR)v,(STRPTR)"keys")) kb_opt_cornice=1;
        else if (!Stricmp((STRPTR)v,(STRPTR)"never")) kb_opt_cornice=2;
        else kb_errore(riga,"cursor.frame always|keys|never:",v);
    }
    else if (!Stricmp((STRPTR)k,(STRPTR)"cursor.pen")) {
        n=atoi(v);
        if (n>=0 && n<=15) kb_opt_penna=n; else kb_errore(riga,"cursor.pen 0..15:",v);
    }
    else if (!Stricmp((STRPTR)k,(STRPTR)"letter.jump")) kb_opt_solo_file=!Stricmp((STRPTR)v,(STRPTR)"files");
    else if (!Stricmp((STRPTR)k,(STRPTR)"path.esc")) {
        if (!Stricmp((STRPTR)v,(STRPTR)"cancel")) kb_opt_path_esc=0;
        else if (!Stricmp((STRPTR)v,(STRPTR)"leave")) kb_opt_path_esc=1;
        else if (!Stricmp((STRPTR)v,(STRPTR)"apply")) kb_opt_path_esc=2;
        else kb_errore(riga,"path.esc cancel|leave|apply:",v);
    }
    else if (!Stricmp((STRPTR)k,(STRPTR)"viewer.highlight")) kb_opt_visore_colori=si_no(v);
    else if (!Stricmp((STRPTR)k,(STRPTR)"utf8.names")) kb_opt_utf8=si_no(v);
    else kb_errore(riga,"opzione sconosciuta",k);
}

/* legge DirectoryOpus.opts (all'avvio e dopo ConfigOpus) */
void kb_init(void)
{
    static const char *file[]={"PROGDIR:DirectoryOpus.opts","S:DirectoryOpus.opts",NULL};
    BPTR fh=0;
    char *buf=NULL,*p,*dopo;
    LONG size=0;
    int i,riga=0,sezione=0;

    kb_msg[0]=0;
    kb_opt_trova_ms=1500; kb_opt_cursore_comandi=1; kb_opt_penna=0; kb_opt_solo_file=0;
    kb_opt_cornice=1;   /* PORT 1.1.3: solo coi tasti, col mouse sembrava un resto di disegno */
    kb_opt_path_esc=0; kb_opt_visore_colori=1; kb_opt_utf8=0;
    profilo_commander=0; nregole=0;
    for (i=0;file[i] && !fh;i++) fh=Open((STRPTR)file[i],MODE_OLDFILE);
    if (fh) {
        Seek(fh,0,OFFSET_END);
        size=Seek(fh,0,OFFSET_BEGINNING);
        if (size>0 && size<=32768 && (buf=AllocVec(size+2,MEMF_ANY))) {
            if (Read(fh,buf,size)==size) buf[size]=0;
            else { FreeVec(buf); buf=NULL; }
        }
        Close(fh);
    }
    /* prima passata: solo il profilo, che decide i tasti predefiniti */
    if (buf) {
        for (p=buf;*p;p=dopo) {
            char riga_t[80],*eq;
            int n;
            dopo=strchr(p,'\n');
            n=dopo?(int)(dopo-p):(int)strlen(p);
            if (n>79) n=79;
            strncpy(riga_t,p,n); riga_t[n]=0;
            dopo=dopo?dopo+1:p+strlen(p);
            if ((eq=strchr(riga_t,';'))) *eq=0;
            if ((eq=strchr(riga_t,'=')) && !Strnicmp((STRPTR)pulisci(riga_t),(STRPTR)"profile",7)) {
                char *v=pulisci(eq+1);
                if (!Stricmp((STRPTR)v,(STRPTR)"commander")) profilo_commander=1;
            }
        }
    }
    kb_predefiniti();
    if (!buf) return;
    for (p=buf;*p;p=dopo) {
        char *eq,*c;
        ++riga;
        dopo=strchr(p,'\n');
        if (dopo) *dopo++=0; else dopo=p+strlen(p);
        if ((c=strchr(p,';'))) *c=0;
        p=pulisci(p);
        if (!*p || *p=='#') continue;
        if (*p=='[') {
            if (!Strnicmp((STRPTR)p,(STRPTR)"[options]",9)) sezione=1;
            else if (!Strnicmp((STRPTR)p,(STRPTR)"[keys]",6)) sezione=2;
            else if (!Strnicmp((STRPTR)p,(STRPTR)"[colours]",9) || !Strnicmp((STRPTR)p,(STRPTR)"[colors]",8)) sezione=3;
            else { sezione=0; kb_errore(riga,"sezione sconosciuta",p); }
            continue;
        }
        if (!(eq=strchr(p,'='))) { kb_errore(riga,"manca chiave = valore:",p); continue; }
        *eq=0;
        {
            char *k=pulisci(p),*v=pulisci(eq+1);
            if (sezione==1) opzione(k,v,riga);
            else if (sezione==2) azione_tasti(k,v,riga);
            else if (sezione==3) {
                int pen=atoi(v);
                if (pen<1 || pen>15 || strlen(k)>31) kb_errore(riga,"regola colore sbagliata:",k);
                else if (nregole<MAXREGOLE) { strcpy(regola[nregole].pat,k); regola[nregole].pen=pen; nregole++; }
            }
            else kb_errore(riga,"voce fuori da [options]/[keys]/[colours]:",k);
        }
    }
    FreeVec(buf);
}

void kb_report(void)
{
    if (kb_msg[0]) { dostatustext(kb_msg); kb_msg[0]=0; }
}

/* ------------------------------------------------------------------ cursore */

struct Directory *kb_cursore[2];
static struct DirectoryWindow *kb_cursbuf[2];
static struct Directory *kb_ancora[2];       /* inizio della selezione a intervallo */
static struct Directory *kb_ancora_est[2];   /* inizio dell'estensione stile Shift+cursore */
static int trova_len;

static int cornice_visibile(void)
{
    return kb_opt_cornice==0 || (kb_opt_cornice==1 && kb_da_tasti);
}

/* chiamata da entry_text(): disegna la cornice se ENTRY e' il cursore di
   questa lista e la lista e' quella attiva. Y e' la linea di base del testo. */
void cursore_cornice_se(struct RastPort *rp,struct Directory *entry,int y)
{
    int win,x0,x1,top,y1;

    if (!entry || status_iconified || !cornice_visibile()) return;
    if (rp==&dir_rp[0]) win=0;
    else if (rp==&dir_rp[1]) win=1;
    else return;
    if (win!=data_active_window || entry!=kb_cursore[win] || kb_cursbuf[win]!=dopus_curwin[win]) return;
    top=y-scrdata_font_baseline;
    x0=scrdata_dirwin_xpos[win];
    x1=x0+scrdata_dirwin_width[win]-1;
    y1=top+scrdata_font_ysize-1;
    if (kb_opt_penna>0) { SetDrMd(rp,JAM1); SetAPen(rp,screen_pens[kb_opt_penna].pen); }
    else SetDrMd(rp,COMPLEMENT);
    if (scrdata_font_ysize<=9) {
        /* PORT 1.1.5: con un carattere piccolo (topaz 8) le lettere arrivano al
           bordo della riga e la cornice piena le copriva: sopra e sotto si
           tratteggia (un punto ogni quattro), i lati restano pieni */
        SetDrPt(rp,0x1111);
        Move(rp,x0+1,top); Draw(rp,x1-1,top);
        Move(rp,x0+1,y1); Draw(rp,x1-1,y1);
        SetDrPt(rp,0xFFFF);
        Move(rp,x0,top); Draw(rp,x0,y1);
        Move(rp,x1,top); Draw(rp,x1,y1);
    }
    else {
        Move(rp,x0,top); Draw(rp,x1,top); Draw(rp,x1,y1); Draw(rp,x0,y1); Draw(rp,x0,top+1);
    }
    SetDrMd(rp,JAM2);
}

/* free_file_memory() sta liberando ENTRY */
void cursore_dimentica(struct Directory *entry)
{
    int w;
    for (w=0;w<2;w++) {
        if (kb_cursore[w]==entry) kb_cursore[w]=NULL;
        if (kb_ancora[w]==entry) kb_ancora[w]=NULL;
        if (kb_ancora_est[w]==entry) kb_ancora_est[w]=NULL;
    }
}

static struct Directory *voce_n(int win,int idx)
{
    struct Directory *e=dopus_curwin[win]->firstentry;
    while (e && idx-->0) e=e->next;
    return e;
}

static int indice_di(int win,struct Directory *x)
{
    struct Directory *e=dopus_curwin[win]->firstentry;
    int i=0;
    if (!x) return -1;
    for (;e;e=e->next,i++) if (e==x) return i;
    return -1;
}

/* dopo Parent il cursore va sulla cartella da cui si e' usciti */
static char lasciata_nome[2][108];
static char lasciata_da[2][256];

void cursore_ricorda_parent(int win)
{
    char *p=str_pathbuffer[win];
    int len=strlen(p),i;

    lasciata_nome[win][0]=0;
    while (len>0 && p[len-1]=='/') --len;
    if (len<1 || p[len-1]==':') return;
    for (i=len;i>0 && p[i-1]!='/' && p[i-1]!=':';i--);
    if (len-i<1 || len-i>=(int)sizeof(lasciata_nome[0])) return;
    strncpy(lasciata_nome[win],p+i,len-i);
    lasciata_nome[win][len-i]=0;
    strncpy(lasciata_da[win],dopus_curwin[win]->directory,255);
    lasciata_da[win][255]=0;
}

static void trova_lasciata(int win)
{
    struct DirectoryWindow *d=dopus_curwin[win];
    struct Directory *e;
    int idx=0;

    if (!lasciata_nome[win][0] || d->total<1 || !Stricmp((STRPTR)d->directory,(STRPTR)lasciata_da[win])) return;
    for (e=d->firstentry;e;e=e->next,idx++)
        if (!Stricmp((STRPTR)e->name,(STRPTR)lasciata_nome[win])) break;
    lasciata_nome[win][0]=0;
    if (!e) return;
    kb_cursore[win]=e;
    if (idx<d->offset || idx>=d->offset+scrdata_dispwin_lines) {
        d->offset=idx-scrdata_dispwin_lines/2;
        if (d->offset>d->total-scrdata_dispwin_lines) d->offset=d->total-scrdata_dispwin_lines;
        if (d->offset<0) d->offset=0;
        fixvertprop(win);
    }
}

/* rende valido il puntatore per la lista mostrata ora */
void cursore_valida(int win)
{
    struct DirectoryWindow *d=dopus_curwin[win];

    if (kb_cursbuf[win]!=d) {
        kb_cursbuf[win]=d;
        kb_cursore[win]=NULL;
        kb_ancora[win]=kb_ancora_est[win]=NULL;
    }
    else if (kb_cursore[win] && indice_di(win,kb_cursore[win])<0) kb_cursore[win]=NULL;
    if (d->total>0) {
        trova_lasciata(win);
        if (!kb_cursore[win]) kb_cursore[win]=voce_n(win,d->offset);
    }
}

static void ridisegna(int win,struct Directory *e,int idx)
{
    int o=idx-dopus_curwin[win]->offset;
    if (!e || status_iconified || o<0 || o>=scrdata_dispwin_lines) return;
    display_entry(e,win,scrdata_dirwin_xpos[win],
        scrdata_font_baseline+(scrdata_font_ysize*o)+scrdata_dirwin_ypos[win]);
}

/* da displaydir(), dopo uno scorrimento laterale parziale */
void cursore_rifai_riga(int win)
{
    if (win<0 || win>1 || win!=data_active_window || !cornice_visibile()) return;
    ridisegna(win,kb_cursore[win],indice_di(win,kb_cursore[win]));
}

/* tastiera (1) o mouse (0): con cursor.frame=keys la cornice appare o sparisce */
static void cornice_modo(int tasti)
{
    if (kb_da_tasti==tasti) return;
    kb_da_tasti=tasti;
    if (kb_opt_cornice==1) cursore_ridisegna_tutti();
}

/* ridisegna la riga del cursore delle due liste (cambio di lista attiva) */
void cursore_ridisegna_tutti(void)
{
    int w;
    for (w=0;w<2;w++) {
        if (!dopus_curwin[w] || kb_cursbuf[w]!=dopus_curwin[w]) continue;
        ridisegna(w,kb_cursore[w],indice_di(w,kb_cursore[w]));
    }
}

static void cursore_info(int win)
{
    struct Directory *e=kb_cursore[win];
    char buf[MAXDISPLAYLENGTH],pbuf[10],dbuf[30];

    if (win!=data_active_window || status_iconified) return;
    if (!e || ENTRYTYPE(e->type)==ENTRY_CUSTOM || ENTRYTYPE(e->type)==ENTRY_DEVICE) { dostatustext(""); return; }
    getprot(e->protection,pbuf);
    nodayseedate(&(e->date),dbuf);
    lsprintf(buf,"%s  %s %s ",e->name,pbuf,dbuf);
    if (e->comment) strncat(buf,e->comment,sizeof(buf)-strlen(buf)-1);
    buf[MAXDISPLAYLENGTH-1]=0;
    dostatustext(buf);
}

/* indice del cursore, portato dentro le righe visibili (puo' essere uscito con
   la rotellina o la barra); -1 se la lista e' vuota */
static int cursore_fissa(int win)
{
    struct DirectoryWindow *d=dopus_curwin[win];
    int idx,vecchio,righe=scrdata_dispwin_lines;
    struct Directory *oe;

    cursore_valida(win);
    if (d->total<1) return -1;
    cornice_modo(1);      /* qui si passa solo dalla tastiera */
    idx=vecchio=indice_di(win,kb_cursore[win]);
    if (idx<0) idx=d->offset;
    if (idx<d->offset) idx=d->offset;
    else if (idx>=d->offset+righe) idx=d->offset+righe-1;
    if (idx>=d->total) idx=d->total-1;
    if (idx!=vecchio) {
        oe=kb_cursore[win];
        kb_cursore[win]=voce_n(win,idx);
        if (vecchio>=0) ridisegna(win,oe,vecchio);
        ridisegna(win,kb_cursore[win],idx);
    }
    return idx;
}

/* porta il cursore alla voce IDX, scorrendo se serve (vedi la TRAPPOLA) */
static void cursore_vai(int win,int idx)
{
    struct DirectoryWindow *d=dopus_curwin[win];
    struct Directory *oe;
    int vecchio,vecchio_off=d->offset,righe=scrdata_dispwin_lines,maxoff;

    if (d->total<1) return;
    cursore_valida(win);
    vecchio=indice_di(win,kb_cursore[win]);
    if (idx<0) idx=0;
    if (idx>=d->total) idx=d->total-1;
    oe=kb_cursore[win];
    kb_cursore[win]=voce_n(win,idx);
    if (idx<d->offset) d->offset=idx;
    else if (idx>=d->offset+righe) d->offset=idx-righe+1;
    maxoff=d->total-righe;
    if (maxoff<0) maxoff=0;
    if (d->offset>maxoff) d->offset=maxoff;
    if (d->offset<0) d->offset=0;
    if (d->offset!=vecchio_off) {
        if (vecchio>=0 && oe!=kb_cursore[win]) {
            int nuovo=d->offset;
            struct Directory *nc=kb_cursore[win];
            d->offset=vecchio_off;
            kb_cursore[win]=NULL;            /* la riga vecchia SENZA cornice */
            ridisegna(win,oe,vecchio);
            kb_cursore[win]=nc;
            d->offset=nuovo;
        }
        fixvertprop(win);
        displaydir(win);
        ridisegna(win,kb_cursore[win],idx);
    }
    else if (oe!=kb_cursore[win]) {
        if (vecchio>=0) {
            struct Directory *nc=kb_cursore[win];
            kb_cursore[win]=NULL;
            ridisegna(win,oe,vecchio);
            kb_cursore[win]=nc;
        }
        ridisegna(win,kb_cursore[win],idx);
    }
    cursore_info(win);
}

/* il mouse ha cliccato ENTRY: il cursore va li' (senza scorrere) */
void cursor_set(int win,struct Directory *entry)
{
    struct Directory *oe;
    int vecchio;

    if (win<0 || win>1 || !entry) return;
    cursore_valida(win);
    cornice_modo(0);
    oe=kb_cursore[win];
    if (oe==entry) return;
    vecchio=indice_di(win,oe);
    kb_cursore[win]=entry;
    kb_ancora_est[win]=NULL;
    kb_ancora[win]=entry;
    if (vecchio>=0) {
        kb_cursore[win]=NULL;
        ridisegna(win,oe,vecchio);
        kb_cursore[win]=entry;
    }
    ridisegna(win,entry,indice_di(win,entry));
}

#define CM_UP 0
#define CM_DOWN 1
#define CM_PGUP 2
#define CM_PGDN 3
#define CM_FIRST 4
#define CM_LAST 5

static int meta(int win,int idx,int tipo)
{
    int n=dopus_curwin[win]->total,righe=scrdata_dispwin_lines;
    switch (tipo) {
        case CM_UP: idx-=1; break;
        case CM_DOWN: idx+=1; break;
        case CM_PGUP: idx-=righe; break;
        case CM_PGDN: idx+=righe; break;
        case CM_FIRST: idx=0; break;
        case CM_LAST: idx=n-1; break;
    }
    if (idx>=n) idx=n-1;
    if (idx<0) idx=0;
    return idx;
}

static void cursore_muovi(int win,int tipo)
{
    int idx=cursore_fissa(win);
    trova_len=0;
    kb_ancora_est[win]=NULL;
    if (idx<0) return;
    cursore_vai(win,meta(win,idx,tipo));
}

static int selezionabile(struct Directory *e)
{
    return e && (ENTRYTYPE(e->type)!=ENTRY_CUSTOM ||
                 (e->subtype==CUSTOMENTRY_USER && (e->size&CUSTENTRY_CANSELECT)));
}

static void metti_sel(int win,struct Directory *e,int i,int stato)
{
    if (!e || (e->selected?1:0)==stato || !selezionabile(e)) return;
    e->selected=stato?TRUE:FALSE;
    updateselectinfo(e,win,0);
    ridisegna(win,e,i);
}

/* Shift+cursore (profilo commander): seleziona dall'ancora al cursore;
   tornando indietro verso l'ancora deseleziona */
static void cursore_estendi(int win,int tipo)
{
    struct DirectoryWindow *d=dopus_curwin[win];
    struct Directory *e;
    int idx=cursore_fissa(win),ai=-1,i,nw,olo,ohi,nlo,nhi,lo,hi;

    trova_len=0;
    if (idx<0) return;
    if (kb_ancora_est[win]) ai=indice_di(win,kb_ancora_est[win]);
    if (ai<0) {
        ai=idx;
        kb_ancora_est[win]=kb_cursore[win];
        metti_sel(win,kb_cursore[win],idx,1);
    }
    nw=meta(win,idx,tipo);
    olo=(ai<idx)?ai:idx; ohi=(ai<idx)?idx:ai;
    nlo=(ai<nw)?ai:nw;   nhi=(ai<nw)?nw:ai;
    lo=(olo<nlo)?olo:nlo; hi=(ohi>nhi)?ohi:nhi;
    for (e=d->firstentry,i=0;e && i<=hi;e=e->next,i++) {
        int in_v,in_n;
        if (i<lo) continue;
        in_v=(i>=olo && i<=ohi); in_n=(i>=nlo && i<=nhi);
        if (in_n && !in_v) metti_sel(win,e,i,1);
        else if (in_v && !in_n) metti_sel(win,e,i,0);
    }
    doselinfo(win);
    cursore_vai(win,nw);
}

static void cursore_attiva(int win)
{
    int idx=cursore_fissa(win);
    trova_len=0;
    kb_ancora_est[win]=NULL;
    if (idx<0) return;
    busy();
    dopus_clic_qual=0;              /* come un doppio clic senza Ctrl */
    activate_entry(win,kb_cursore[win],1);
    unbusy();
}

static void cursore_seleziona(int win,int su)
{
    int idx=cursore_fissa(win);
    struct Directory *e;

    trova_len=0;
    kb_ancora_est[win]=NULL;
    if (idx<0) return;
    e=kb_cursore[win];
    kb_ancora[win]=e;
    if (selezionabile(e)) {
        toggleselect(win,idx-dopus_curwin[win]->offset,e);
        doselinfo(win);
    }
    if (su?idx>0:idx<dopus_curwin[win]->total-1) cursore_vai(win,su?idx-1:idx+1);
    else { ridisegna(win,e,idx); cursore_info(win); }
}

static void cursore_intervallo(int win)
{
    struct DirectoryWindow *d=dopus_curwin[win];
    struct Directory *e;
    int idx=cursore_fissa(win),ai=-1,i,lo,hi;

    trova_len=0;
    kb_ancora_est[win]=NULL;
    if (idx<0) return;
    if (kb_ancora[win]) ai=indice_di(win,kb_ancora[win]);
    if (ai<0) ai=idx;
    lo=(ai<idx)?ai:idx; hi=(ai<idx)?idx:ai;
    for (e=d->firstentry,i=0;e && i<=hi;e=e->next,i++) {
        if (i<lo || e->selected || !selezionabile(e)) continue;
        e->selected=TRUE;
        updateselectinfo(e,win,0);
        ridisegna(win,e,i);
    }
    kb_ancora[win]=kb_cursore[win];
    doselinfo(win);
}

/* ---- ricerca mentre si scrive: lettere scritte in fretta formano l'inizio
   del nome; la prima lettera cerca dalla riga DOPO il cursore (premendola di
   nuovo si passa alla prossima), le altre dalla riga del cursore. */
static char trova_buf[40];
static int trova_win=-1;
static ULONG trova_sec,trova_micro;

static int trova_attiva(int win)
{
    LONG dt;
    if (trova_len<1 || trova_win!=win) return 0;
    dt=((LONG)time_current_sec-(LONG)trova_sec)*1000+((LONG)time_current_micro-(LONG)trova_micro)/1000;
    return dt>=0 && dt<kb_opt_trova_ms;
}

static void trova_stato(int win,int niente)
{
    char buf[80];
    lsprintf(buf,"Cerca: %s%s",trova_buf,niente?"   (nessuna)":"");
    dostatustext(buf);
    trova_win=win;
    trova_sec=time_current_sec;
    trova_micro=time_current_micro;
}

static int trova_cerca(int win,int da)
{
    struct DirectoryWindow *d=dopus_curwin[win];
    struct Directory *e;
    int i,n=d->total,k,solo_file;

    solo_file=kb_opt_solo_file && !isupper((unsigned char)trova_buf[0]);
    if (n<1) return 0;
    k=da%n;
    e=voce_n(win,k);
    for (i=0;i<n && e;i++) {
        int j;
        for (j=0;trova_buf[j] && ToLower(e->name[j])==ToLower(trova_buf[j]);j++);
        if (!trova_buf[j] && (!solo_file || ENTRYTYPE(e->type)==ENTRY_FILE)) {
            cursore_vai(win,k);
            return 1;
        }
        e=e->next; k++;
        if (!e) { e=d->firstentry; k=0; }
    }
    return 0;
}

/* lettera scritta: 1 se gestita, 0 = una sola lettera senza voce che comincia
   cosi' (si usa la vecchia regola "nome piu' vicino") */
int cursore_lettera(int win,char c)
{
    int idx;

    /* ora corrente: la ricerca usa l'ora dell'ultimo evento */
    CurrentTime(&time_current_sec,&time_current_micro);
    idx=cursore_fissa(win);
    if (idx<0) return 0;
    if (!trova_attiva(win)) trova_len=0;
    if (trova_len<(int)sizeof(trova_buf)-2) { trova_buf[trova_len++]=c; trova_buf[trova_len]=0; }
    if (trova_cerca(win,(trova_len==1)?idx+1:idx)) { trova_stato(win,0); return 1; }
    if (trova_len==1) { trova_len=0; return 0; }
    trova_stato(win,1);
    return 1;
}

static int trova_indietro(int win)
{
    CurrentTime(&time_current_sec,&time_current_micro);
    if (!trova_attiva(win)) { trova_len=0; return 0; }
    trova_buf[--trova_len]=0;
    if (trova_len<1) { dostatustext(""); return 1; }
    trova_cerca(win,cursore_fissa(win));
    trova_stato(win,0);
    return 1;
}

static int trova_annulla(int win)
{
    CurrentTime(&time_current_sec,&time_current_micro);
    if (!trova_attiva(win)) { trova_len=0; return 0; }
    trova_len=0;
    dostatustext("");
    return 1;
}

/* Esc nel campo del percorso: rimette la cartella vera (annulla quello scritto) */
void cursore_path_esc(int win)
{
    if (win<0 || win>1) return;
    if (kb_opt_path_esc==1) return;                  /* lascia il testo */
    if (kb_opt_path_esc==2) {                        /* come Invio */
        makeactive(win,0);
        startgetdir(win,SGDFLAGS_CANMOVEEMPTY);
        return;
    }
    strncpy(str_pathbuffer[win],dopus_curwin[win]->directory,255);
    str_pathbuffer[win][255]=0;
    checkdir(str_pathbuffer[win],&path_strgadget[win]);
}

/* ------------------------------------------------------------- tasti */

static int cerca_legame(int code,UWORD qual)
{
    int mods=0,i;
    if (qual&IEQUALIFIER_ANYSHIFT) mods|=KM_SHIFT;
    if (qual&IEQUALIFIER_CONTROL) mods|=KM_CTRL;
    if (qual&(IEQUALIFIER_LALT|IEQUALIFIER_RALT)) mods|=KM_ALT;
    for (i=0;i<nlegami;i++)
        if (legame[i].code==code && legame[i].mods==mods) return legame[i].act;
    return KA_NONE;
}

/* da doidcmp.c, DOPO i tasti dell'utente (pulsanti, menu, drive) e le
   scorciatoie con Amiga: 1 = tasto gestito (*function puo' essere impostata) */
int kb_tasto(int code,UWORD qual,int *function)
{
    int act,win=data_active_window;

    if (status_iconified || !(act=cerca_legame(code,qual))) return 0;
    switch (act) {
        case KA_UP:     cursore_muovi(win,CM_UP); break;
        case KA_DOWN:   cursore_muovi(win,CM_DOWN); break;
        case KA_PGUP:   cursore_muovi(win,CM_PGUP); break;
        case KA_PGDN:   cursore_muovi(win,CM_PGDN); break;
        case KA_FIRST:  cursore_muovi(win,CM_FIRST); break;
        case KA_LAST:   cursore_muovi(win,CM_LAST); break;
        case KA_XUP:    cursore_estendi(win,CM_UP); break;
        case KA_XDOWN:  cursore_estendi(win,CM_DOWN); break;
        case KA_XPGUP:  cursore_estendi(win,CM_PGUP); break;
        case KA_XPGDN:  cursore_estendi(win,CM_PGDN); break;
        case KA_XFIRST: cursore_estendi(win,CM_FIRST); break;
        case KA_XLAST:  cursore_estendi(win,CM_LAST); break;
        case KA_TOGGLE: cursore_seleziona(win,0); break;
        case KA_TOGGLEUP: cursore_seleziona(win,1); break;
        case KA_RANGE:  cursore_intervallo(win); break;
        case KA_ACTIVATE: cursore_attiva(win); break;
        case KA_PATH:   ActivateStrGad(&path_strgadget[win],Window); break;
        case KA_PARENT:
            if (!trova_indietro(win)) *function=FUNC_PARENT;
            break;
        case KA_ESCAPE:
            if (trova_annulla(win)) break;
            if (dopus_curwin[win]==dopus_specialwin[win]) incrementbuf(win,-1,1);
            break;
        case KA_SWITCH: makeactive(1-win,1); break;
        case KA_DEVICELIST: *function=FUNC_DEVICELIST; break;
        case KA_BUFPREV: incrementbuf(win,-1,1); break;
        case KA_BUFNEXT: incrementbuf(win,1,1); break;
        default: return 0;
    }
    return 1;
}

/* ------------------------------------------- comandi sulla riga del cursore */

static int vuole_file(int f)
{
    switch (f) {
        case FUNC_READ: case FUNC_HEXREAD: case FUNC_ANSIREAD: case FUNC_SMARTREAD:
        case FUNC_SHOW: case FUNC_PLAY: case FUNC_LOOPPLAY: case FUNC_PRINT:
        case FUNC_COPY: case FUNC_COPYAS: case FUNC_MOVE: case FUNC_MOVEAS:
        case FUNC_RENAME: case FUNC_COMMENT: case FUNC_COMMENTREC: case FUNC_PROTECT:
        case FUNC_DATESTAMP: case FUNC_ICONINFO: case FUNC_ADDICON: case FUNC_ENCRYPT:
        case FUNC_CLONE: case FUNC_RUN: case FUNC_AUTO: case FUNC_AUTO2:
        case FUNC_AUTO3: case FUNC_AUTO4: case FUNC_BYTE: case FUNC_CHECKFIT:
            return 1;
        /* FUNC_DELETE no: si cancella solo quello che e' selezionato */
    }
    return 0;
}

/* la stringa della funzione (pezzi separati da '|') lavora sui file? E c'e'
   Delete dentro? (allora niente cursore) */
static int stringa_vuole_file(char *func)
{
    char pezzo[256],*p,*fp;
    int n=0,f,vuole=0;

    for (;;) {
        if (*func=='|' && func[1]!='|') n=-1;
        else if (*func && n<255) pezzo[n++]=*func;
        if (n<0 || !*func) {
            if (n<0) n=0;
            pezzo[n]=0;
            for (p=pezzo;*p && isspace((unsigned char)*p);p++);
            if (*p==FC_INTERNAL && (f=getfunction(p,&fp))!=-1) {
                if (f==FUNC_DELETE) return 0;
                if (vuole_file(f)) vuole=1;
            }
            for (p=pezzo;*p;p++)
                if (*p=='{' && (p[1]=='o' || p[1]=='O' || p[1]=='f' || p[1]=='F')) vuole=1;
            if (!*func) break;
            n=0;
        }
        func++;
    }
    return vuole;
}

/* dofunctionstring(): nulla selezionato. Se FUNC lavora sui file, il nome
   della voce del cursore (la funzione la usa come "file singolo"), o NULL */
char *cursore_bersaglio(char *func,int win)
{
    struct Directory *e;

    /* cornice nascosta: niente comandi su una riga che l'utente non vede */
    if (!kb_opt_cursore_comandi || !cornice_visibile() || !func || win<0 || win>1 || status_iconified ||
        dopus_curwin[win]->total<1) return NULL;
    cursore_valida(win);
    e=kb_cursore[win];
    if (!e || indice_di(win,e)<0) return NULL;
    if (ENTRYTYPE(e->type)!=ENTRY_FILE && ENTRYTYPE(e->type)!=ENTRY_DIRECTORY) return NULL;
    if (!stringa_vuole_file(func)) return NULL;
    return e->name;
}
