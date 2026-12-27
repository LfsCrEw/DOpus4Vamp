/*

Directory Opus 4
Original GPL release version 4.12
Copyright 1993-2000 Jonathan Potter

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

All users of Directory Opus 4 (including versions distributed
under the GPL) are entitled to upgrade to the latest version of
Directory Opus version 5 at a reduced price. Please see
http://www.gpsoft.com.au for more information.

The release of Directory Opus 4 under the GPL in NO WAY affects
the existing commercial status of Directory Opus 5.

*/

void KPrintF (char *,...);
void kprintf(char *,...);

/* assembly */

void lsprintf (char *,char *,...);
/* void Keyhandler(void); */
int countlines(register struct ViewData * __asm("a0"));
int smartcountlines(register struct ViewData * __asm("a0"));
int ansicountlines(register struct ViewData * __asm("a0"));
void removetabs(register struct ViewData * __asm("a0"));
int getusage(void);
void dprintf (char *,char *,...);
int filteroff(void);
void filteron(void);

/* about.c */

void about(void);
void give_version_info(void);

/* arbiter.c */

int install_arbiter(void);
void remove_arbiter(void);
int arbiter_command(int,APTR,int);
void __saveds arbiter_process(void);
struct Screen *open_subprocess_screen(char *,struct TextFont *,struct DOpusRemember **,short *);

/* archive.c */

int readarchive(struct DirectoryWindow *,int);
int entra_archivio(int,char *,char *);
void entra_archivio_selezionato(void);
int archivio_sola_lettura(int);
extern UWORD dopus_clic_qual;
void freearchive(struct DirectoryWindow *);
BOOL unarcfiledir(const struct DirectoryWindow *, const char *, char *, const char
*);

/* buffers.c */

void allocdirbuffers(int);
int bringinbuffer(char *,int,int);
void findemptybuffer(int);
void startgetdir(int,int);
void incrementbuf(int,int,int);
void copydirwin(struct DirectoryWindow *,struct DirectoryWindow *,int);
void swapdirwin(void);
void advancebuf(int,int);
void clearbuffers(void);
struct DirectoryWindow *findbuffer(char *,int,int,int);
void renamebuffers(char *,char *);
int replacepart(char *,char *,char *);
void dolistbuffers(int);
int checkcurrentbuffer(int);
void userentrymessage(struct DirectoryWindow *,struct Directory *,int);
void makespecialdir(int,char *);
void check_old_buffer(int);
void refreshwindow(int,int);
void go_to_buffer(int,struct DirectoryWindow *);

/* main.c */

void main(int,char **);
int SetUp(int);
void setupdisplay(int);
void drawscreen(void);
struct TextFont *getfont(char *,int *,int);
void allocstrings(void);
char *astring(int);
void allocdragbuffers(void);
void freedragbuffers(void);
void load_palette(struct Screen *,ULONG *);
void get_palette(struct Screen *,ULONG *);
struct Library *open_dopus_library(char *,int);
void read_configuration(int);
void read_data_files(int);
int get_data_file(char *,char *,int);
void get_config_file(char *,char *);
void setup_draw_info(void);
struct Library *OpenXFDlib(void);
struct Library *OpenXADlib(void);

/* main1.c */

int readsetup(char *);
int savesetup(void);
void getdefaultconfig(void);
void fixcstuff(struct ConfigStuff *);
void cstufffix(struct ConfigStuff *);

/* main2.c */

void freedir(struct DirectoryWindow *,int);
int getdir(struct DirectoryWindow *,int,int);
void displaydir(int);
void fixprop(int);
void fixvertprop(int);
void fixhorizprop(int);
int doposprop(int);
void doposhprop(int);
void checkdir(char *,struct Gadget *);
void verticalscroll(int,int);
void horizontalscroll(int,int);
void findfirstsel(int,int);
void findfirstchar(int,char);
void doinfodisplay(struct Directory *,int);
void nodayseedate(struct DateStamp *,char *);
void display_entry(struct Directory *,int,int,int);
void entry_text(struct RastPort *,struct Directory *,char *,int,int,int);
void builddisplaystring(struct Directory *,char *,int);
void setdispcol(struct Directory *,int);
void displaydirgiven(int,struct Directory *,char);
void endfollow(int);

/* main3.c */

int doparent(char *);
int doroot(char *);
int addfile(struct DirectoryWindow *,int,char *,long long,int,
          struct DateStamp *,char *,int,int,int,char *,struct Directory *,UWORD,UWORD);
int namesort(char *,char *);
int inter_sort(char *,char *);
char *getstrafternum(char *);
void removefile(struct Directory *,struct DirectoryWindow *,int,int);
int dorun(char *,int,int);
void busy(void);
void unbusy(void);
void flushidcmp(void);
void setnullpointer(struct Window *);
void free_file_memory(struct Directory *);

/* main4.c */

void makedir(int);
int iconwrite(int,char *);
int copyicon(char *,char *,int *);
char *isicon(char *);
char *getarexxpath(int,int,int,int);
int readfile(char *,char **,int *);
int getnewprot(int,int,int);
int dateformat(int);
int larghezza_data(void);
void dosound(int);
int checkscreenmode(int);
void doarrowgadgets(struct Gadget *,int);
void makermbgad(struct RMBGadget *,struct Gadget *,int);
void dolittlegads(struct Gadget *,char *,int);
void rectfill(struct RastPort *,int,int,int,int);
int isinwindow(int,int);
int ispathbar(int,int);  /* PORT 1.1 */
int iconwin_mostra(struct Screen *,const char *);  /* PORT 1.1, iconwin.c */
int isvalidwindow(int);

/* main5.c */

int copyfile(char *,char *,int *,/*int,*/char *,int);
struct Directory *checktot(struct DirectoryWindow *);
struct Directory *checkdirtot(struct DirectoryWindow *);
struct Directory *checkdevtot(struct DirectoryWindow *);
struct Directory *checkalltot(struct DirectoryWindow *);
struct Directory *findfile(struct DirectoryWindow *,char *,int *);
int delfile(char *,char *,char *,int,int);
int getwildrename(char *,char *,char *,char *);
void filloutcopydata(struct Directory *);
void filloutcopydatafile(char *);
void update_buffer_stamp(int,int);
int check_key_press(struct dopusfunction *,USHORT,USHORT);

/* main6.c */

void get_printdir_data(struct PrintDirData *);
void startnotify(int);
void endnotify(int);
void startnotifies(void);
void endnotifies(void);
int dormbgadget(int,int,struct newdopusfunction *,struct newdopusfunction *);
int gadgetfrompos(int,int);
int isvalidgad(struct newdopusfunction *);
int getpal(void);
void quickfixmenus(void);
void sendmouseevent(UBYTE,UWORD,int,int);
int getdummypath(char *,int);
char *getfiledescription(char *,int);
void fixhlen(int);
char *get_our_pubscreen(void);
void change_port_name(char *);

/* main7.c */

int showpic(char *,int);
int readicon(char *,int);
void drawrecaround(struct RastPort *,int,int,int,int,int,int,int,int);
int doplay8svx(char *,int);
void kill8svx(void);
void handle8svxerror(int);
int playmod(char *);
char DUnpack(char *,int,char *,char);
int check_is_module(char *);
int EnvoyPacket(char *,ULONG,ULONG,UWORD,APTR);

/* main8.c */

int checkexec(char *);
void newcli(void);
void getprot(int,char *);
int getprotval(char *);
int checkexistreplace(char *,char *,struct DateStamp *,int,int);
int lockandexamine(char *,struct FileInfoBlock *);
void layoutcenter(int);
void fix_rmb_gadgets(void);
void dosizedirwindows(int);
void sizedirwindow_gfx(int);
void fix_requester(struct RequesterBase *,char *);
void fix_stringex(struct StringExtend *);
struct Gadget *addreqgadgets(struct RequesterBase *,struct TagItem **,int,int *);
void set_reqobject_text(struct TagItem *,char *);
void set_reqobject(struct TagItem *,ULONG,ULONG);
void FadeRGB32(struct Screen *,ULONG *,int,int,int);
void FadeRGB4(struct Screen *,UWORD *,int,int,int);
void removewindowgadgets(struct Window *);

/* main9.c */

#ifdef __SASC__
bigint bytes(char *,bigint *,int *);
#else
long long bytes(char *,long long *,int *);
#endif
void get_colour_table(void);
void free_colour_table(void);
void SetDrawModes(struct RastPort *,char,char,char);
void do3dbox(struct RastPort *,int,int,int,int);

/* main10.c */

void initdatetime(struct DOpusDateTime *,char *,char *,int);
void doarexx(int);
void setcurdir(int);
void dodevicelist(int);
int huntfile(char *,char *,int *);
void getcurdir(char *);
void checksize(int);
void centerwindow(struct NewWindow *);
char *parsedatetime(char *,char *,char *,int *);
void copy_datestamp(struct DateStamp *,struct DateStamp *);
void readkeys(APTR);
ULONG clone_screen(struct Screen *,struct ExtNewScreen *);
int copy_string(char *,char **,struct DOpusRemember **);
char *strstri(char *,char *);
struct MsgPort *CreateUniquePort(char *,char *,int *);
int identify_and_load(int,int);

/* main11.c */

void iconify(int,int,int);
void remiclock(void);
int getmaxmem(ULONG,ULONG);
void iconstatustext(char *,int);
void cleanupiconify(void);

/* main12.c */

void setupchangestate(void);
void dodiskinfo(char *);
void get_device_task(BPTR,char *,struct MsgPort *);
#ifdef __SASC__
void getsizestring(char *,bigint);
#else
void getsizestring(char *,unsigned long long);
#endif
void getfloatstr(double,char *);

/* main13.c */

void seedate(struct DateStamp *,char *,int);
int setdate(char *,struct DateStamp *);
void seename(int);
void displayname(int,int);
void relabel_disk(int,char *);
int getroot(char *,struct DateStamp *);
BPTR getrootlock(BPTR);
void strtostamp(char *,char *,struct DateStamp *);

/* main14.c */

void doassign(int);
int checkdest(int);
int checksame(char *,char *,int);
int expand_path(char *,char *);

/* main15.c */

void ftype_doubleclick(char *,char *,int);
int filesearch(char *,int *,int);
int checkisfont(char *,char *);
void initclock(void);
int internal_function(int,int,char *,char *);
void do_parent_root(int);
int checklastsaved(void);
int checkdefaults(void);
int checknewconfig(void);
void dragcompgad(int,int);

/* main16.c */

int showfont(char *,int,int);
int setupfontdisplay(int,UWORD *);
void cleanup_fontdisplay(void);
void readhelp(char *);
void doreadhelp(char *);
void dohelp(char *,char *,int,int,char *);
void checkstringgads(int);
void setdirsize(struct Directory *,long long,int);
char *num64(char *,long long);   /* PORT 1.1.1: numero a 64 bit in testo */
long long misura_vera(char *);                                   /* PORT 1.1.1: bigsize.c */
long long misura_fib(char *,char *,struct FileInfoBlock *);     /* PORT 1.1.1: bigsize.c */
/* PORT 1.1.1 (30/11/26): cursore da tastiera e DirectoryOpus.opts (cursore.c) */
extern struct Directory *kb_cursore[2];
extern int kb_opt_visore_colori,kb_opt_utf8;
void kb_init(void);
void kb_report(void);
int  kb_tasto(int,UWORD,int *);
int  kb_colore_nome(char *);
void cursore_cornice_se(struct RastPort *,struct Directory *,int);
void cursore_dimentica(struct Directory *);
void cursore_valida(int);
void cursore_rifai_riga(int);
void cursore_ridisegna_tutti(void);
void cursore_ricorda_parent(int);
void cursor_set(int,struct Directory *);
int  cursore_lettera(int,char);
void cursore_path_esc(int);
char *cursore_bersaglio(char *,int);
int  toggleselect(int,int,struct Directory *);
int  activate_entry(int,struct Directory *,int);
int  utf8_to_latin1(const char *,char *,int);   /* PORT 1.1.1: utf8.c */
int  hilite_guess(const char *,const char *,int);        /* PORT 1.1.1: hilite_prog.c */
long hilite_run(const char *,long,int,char **);          /* PORT 1.1.1: hilite_prog.c */

/* main17.c */

int rexxdisp(struct RexxMsg *,struct CommandList *,char *);
int parse(char *);
void changebuffer(int);
char *dosstatus(int,char *,char *);
void dopustofront(void);
void dopustoback(void);
int checkkeyword(char **,int,int);
void removeargstring(int);
void modify(char *);
void rexx_return(struct RexxMsg *,int);

/* main18.c */

int recursedir(char *,char *,int,int);
int addrecurse(struct DOpusRemember **,char *,char *,int,APTR,APTR,BPTR,struct FileInfoBlock *,struct Directory *,struct DirectoryWindow *);
int copymakedir(struct DOpusRemember **,struct makedirlist **,char *,struct FileInfoBlock *);

/* main19.c */

int checkshift(void);
void makereselect(struct DirWindowPars *,int);
void doreselect(struct DirWindowPars *,int);
void shutthingsdown(int);
void setupwindreq(struct Window *);
void hilite_req_gadget(struct Window *,USHORT);
int simplerequest (char *,...);
int whatsit(char *,int,char *,char *);
struct dopusfiletype *checkfiletype(char *,int,int);
int checkfiletypefunc(char *,int);
int dochecktype(struct dopusfiletype *,char *,int,struct FileInfoBlock *);
int checktypechars(int,unsigned char *,int);
int typesearch(int,char *,int,char *,int);
int dorequest(struct DOpusSimpleRequest *,char *,char **,int *,struct Window *);
int searchbuffer(char *,int,char *,int,int);

/* main20.c */

void quit(void);
void remclock(void);
void removehotkeys(void);
void freefont(int);
void freehelp(void);
void freedynamiccfg(void);
int checkwindowquit(void);
void dotaskmsg(struct MsgPort *,int,int,int,char *,int);
void closedisplay(void);
void testcommand(void);

/* main21.c */

void fixdrivegadgets(void);
void nextdrives(void);
void setupgadgets(void);
void allocate_borders(void);
void add_gadget_borders(struct DOpusRemember **,struct Gadget *,int);
void create_gadget_borders(struct DOpusRemember **,int,int,struct Border **,struct Border **,int);
void fill_out_border_data(short *,short *,int,int);
void fill_out_border(struct Border *,int,int,short *,short *);
void drawgadgets(int,int);
void fix_gadget_highlight(struct newdopusfunction *,struct Gadget *,int);
void init_menus(void);
void layout_menus(void);
int maxgadwidth(struct TextFont *,char **,int);
int gettextlength(struct TextFont *,char *,int *,int);
int dotextlength(struct RastPort *,char *,int *,int);
void doposdriveprop(void);
void doposgadgetprop(int);
void fixgadgetprop(void);
int makeusstring(char *,char *,int *);
void drawgadgetcorner(struct RastPort *,int,int);
void drawcornerimage(struct RastPort *,int,int,int,int,int);
void get_bar_item(struct MenuItem *,struct MenuItem *,struct Image *);
struct Image *get_bar_image(int,int,int);

/* main22.c */

int dofilefunction(int,int,char *,char *,int,int,int);

/* custom.c */

void defaultpar(struct dopusfuncpar *);
void dofunctionstring(char *,char *,char *,struct dopusfuncpar *);
int handlefunctionss(char *,char *,char *,struct dopusfuncpar *,struct function_data *);
int getfunction(char *,char **);
int customthing(char *,char *,char *,struct dopusfuncpar *,struct function_data *);
int buildcustfunc(unsigned char *,int,char *,int *,int,int,int,struct function_data *);
int addfilename(char *,char *,char *,int);
void parserunline(char *,unsigned char *);
void custunselect(struct Directory *,int,struct function_data *);
void doreloadfiles(struct function_data *);
struct Directory *reload_file(int,char *);
int openscriptfile(struct dopusfuncpar *,struct function_data *);
int closescriptfile(struct dopusfuncpar *,int,struct function_data *);
int getdummyfile(struct Directory *,char *,struct DOpusFileReq *);
int filloutdummy(char *,struct Directory *);
int dirrequester(struct DOpusFileReq *,char *,char *);
void do_title_string(char *,char *,int,char *);
void addreqfilename(char *,int);
struct Directory *custgetfirst(struct function_data *);
void custnextsel(struct Directory **);
int check_dest_path(struct function_data *);
void build_default_string(char *,char *,char *,char *,char *);

/* cycling.c */

void __saveds colourcycle(void);
int initcycle(struct ViewPort *,UWORD *,int,struct C_Range *,int);
void stopcycle(void);
void togglecycle(void);
int checkcycling(void);

/* doerror.c */

int doerror(int);
int geterrorstring(char *,int);
void dostatustext(char *);
void okay(void);
void myabort(void);
void dofilename(char *);
void geterrorhelp(int);
int checkerror(char *,char *,int);

/* doidcmp.c */

void doidcmp(void);
struct IntuiMessage *getintuimsg(void);

/* iffload.c */

int LoadPic(char *);
int checkiff(void);
struct BitMap *getbitmap(int,int,int);
void freebitmap(struct BitMap *,int,int);
void cleanupbitmap(void);
void rletobuffer(unsigned char *,int,int,struct BitMap *,char,char);
void readpic(struct BitHeader *,unsigned char *,struct BitMap *);
void decoderle(struct RLEinfo *);
void doanimframe(void);
void doriff(unsigned char *,struct BitMap *,int,int,int);
void doriff7(unsigned char *,struct BitMap *,int,int);
void decode_riff_xor(unsigned char *,char *,int,int);
void decode_riff_set(unsigned char *,char *,int,int);
void decode_riff_short(USHORT *,unsigned char *,int,int);
void decode_riff_long(ULONG *,unsigned char *,int,int);
void decode_riff7_short(USHORT *,unsigned char *,unsigned char *,int,int);
void decode_riff7_long(ULONG *,unsigned char *,unsigned char *,int,int);
int WaitForMouseClick(int,struct Window *);
int chunkread(void *,ULONG);
void getcolstring(char *);
void dotitle(void);
void gfxprint(struct Window *,struct RastPort *,int,int,int,int,int);
int InitDHIRES(int);
void getviewmodes(char *);
int initsham(void);
void docheckrasscroll(struct Screen *);
void iffinfotxt(struct RastPort *,char *,int,int);
void build_palettes(unsigned char *,int,UWORD *,ULONG *);

/* rexx.c */

void rexx_dispatch(int);
struct RexxMsg *send_rexx_command(char *,int (*)(),struct RexxMsg *);
void rexx_msg_reply(struct RexxMsg *);
struct RexxMsg *rexx_command(char *,struct RexxMsg *);
void rexx_set_return(struct RexxMsg *,int,char *);
void close_rexx_port(void);

/* protectdata.c */

int getprotectdata(int *,int *);
void do_prot_display(int,Object_Border *,struct Gadget *);

/* renamedata.c */

int getrenamedata(char *,char *);

/* select.c */

void doselection(int,int);
void dormbscroll(int);
int select(int,int);
int unselect(int,struct Directory *);
void defselect(int,int,int);
void globalselect(int,int);
void globaltoggle(int);
void doselect(int);
void wildselect(char *,int,int);
void dateselect(struct DateStamp *,struct DateStamp *,int,int);
void getprotselvals(char *,int *);
void getseldatestamps(char *,struct DateStamp *,struct DateStamp *);
void protselect(int,int,int,int);
void wildselectthisone(struct Directory *,int,int);
void doselinfo(int);
void updateselectinfo(struct Directory *,int,int);
int makeactive(int,int);
int doactive(int,int);
void unbyte(int);
void checkselection(struct Directory *);

/* selectdata.c */

int getselectdata(char **,int *);
void makemultigad(struct Gadget *,char **,int);
void makeseldobuffer(char **);
void centergadtext(struct Window *,struct Gadget *,char *);

/* tasks.c */

void __saveds hotkeytaskcode(void);
void add_hotkey_objects(CxObj *,struct MsgPort *,int);
CxObj *set_dopus_filter(CxObj *,struct MsgPort *,char *,USHORT,USHORT,int,int);
void set_hotkey(CxObj *,USHORT,USHORT);
void dummy_idcmp(struct MsgPort *,ULONG,USHORT,APTR,int,int);
void __saveds clocktask(void);
struct InputEvent *__saveds keyhandler(register struct InputEvent * __asm("a0"),register APTR __asm("a1"));
void openprogresswindow(char *,int,int,int);
void progresstext(int,int,int,char *);
void progressbar(int,int,int,int);

/* view.c */

int viewfile(char *,char *,int,char *,struct ViewData *,int,int);
void __saveds view_file_process(void);
void cleanupviewfile(struct ViewData *);
void view_display(struct ViewData *,int,int);
void view_displayall(struct ViewData *);
void view_print(struct ViewData *,char *,int,int);
void view_update_status(struct ViewData *);
void view_pensrp(struct ViewData *);
void view_penrp(struct ViewData *);
void view_pageup(struct ViewData *);
void view_pagedown(struct ViewData *);
void view_gotop(struct ViewData *);
void view_gobottom(struct ViewData *);
void view_search(struct ViewData *,int);
void view_busy(struct ViewData *);
void view_unbusy(struct ViewData *);
void view_doscroll(struct ViewData *,int,int);
int view_lineup(struct ViewData *);
int view_linedown(struct ViewData *);
void view_status_text(struct ViewData *,char *);
void view_printtext(struct ViewData *,int);
void view_checkprint(struct ViewData *,int);
void view_makeuphex(struct ViewData *,char *,unsigned char *,int);
void view_sel_togli(struct ViewData *);
void vsel_dimentica_disegno(struct ViewData *);
void vsel_libera(struct ViewData *);
int view_sel_traccia(struct ViewData *,UWORD);
void view_sel_copia(struct ViewData *);
void view_togglescroll(struct ViewData *);
void view_setupscreen(struct ViewData *);
void view_viewhilite(struct ViewData *,int,int,int,int);
void view_clearhilite(struct ViewData *,int);
void view_fix_scroll_gadget(struct ViewData *);
void view_clearsearch(struct ViewData *);
void view_readkeys(struct IOStdReq *,APTR);
int view_simplerequest (struct ViewData *,char *,...);
int view_whatsit(struct ViewData *,char *,int,char *);


/* launchexternal.c */

int start_external(struct dopus_func_start *);
int close_external(struct dopus_func_start *,int);
int set_wb_arg(struct WBArg *,char *,BPTR,int);
void doconfig(void);
void dopus_diskop(int,int,int);
void __saveds launch_diskop(void);
void dopus_print(int,struct DOpusArgsList *,int,char *,struct ViewData *);
int dopus_iconinfo(char *);
void dopus_vampire(void);        /* PORT: Vampire Center (DOpus_Vamp) */
void dopus_agent(void);          /* PORT (11/11/26): modulo Agente */

/* agent.c - PORT (11/11/26): bus di sola lettura per C:DOpusCmd.
   Argomenti `void *` per non tirare dentro <dopus/agent.h> anche qui. */
void agent_fill_status(void *);
void agent_fill_list(void *);
void agent_do_select(void *);
void agent_do_func(void *);
void agent_do_cd(void *);          /* PORT (12/11/26): bus v2 */
void agent_do_active(void *);
void agent_esegui(void);
void agent_kick(void);
void agent_icona(int);             /* PORT 1.1.5 */
int  agent_e_suo(struct dopushotkey *);
int  agent_close_viewers(void);
int  agent_enabled(void);

/* ahiaudio.c - PORT: riproduzione via ahi.device (Vampire), con ripiego */
int ahi_open(void);
void ahi_close(void);
int ahi_start(UBYTE *, ULONG, ULONG, UWORD);
int ahi_finished(void);
void ahi_abort(void);
struct MsgPort *ahi_get_port(void);
int ahi_play_typed(APTR, ULONG, ULONG, UWORD, ULONG);
int ahi_play_wait(int loop);
int ahi_wav_play(UBYTE *, ULONG);
int ahi_wav_play_file(const char *, int);
void ahi_mp3_interruttore(void);   /* PORT 1.1.1 (30/11/26) */
int uscita_su_dopus(void);  /* PORT 1.1.3: custom.c */
int play_fuori(char *path,int loop,int primo);  /* PORT 1.1.2: playfuori.c */
int play_lascia();    /* (struct Screen *): col prototipo completo questo gcc cade su hilite_prog.c */
int ahi_e_suono(const char *path);  /* PORT 1.1.2 (20/12/26) */
void ahi_flac_interruttore(void);  /* PORT 1.1.2 (20/12/26) */
int ahi_mp3_acceso(void);
int ahi_mp3_versione(char *, int);
void setup_externals(void);
void fill_out_visinfo(struct VisInfo *,struct Screen *);

/* strings.c */

void readstrings(char *);
int getkeyshortcut(const char *);

/* searchdata.c */

int get_search_data(char *,int *,struct Window *,struct TextFont *);

/* complete.c */

void do_path_completion(int,USHORT);

/* remember.c */

void do_remember_config(struct RememberData *);
void do_restore_config(struct RememberData *);

/* parentmulti.c */

int do_parent_multi(char *);
int get_multi_volume(BPTR,char **,struct DOpusRemember **);

/* dirtree.c */

void dotree(int);
int build_tree(struct RecursiveDirectory *);
void draw_dirtree_gfx(struct RastPort *,int,int,int);



/* PORT: tracce del percorso di lancio moduli esterni (Program/launchexternal.c) */
void lxtrace(char *);
void lxtracehex(char *, ULONG);
void lxtrace_reset(void);

/* PORT: ordinamento veloce della lista di una directory (port/sortdir.c) */
extern int bulk_sorting;
extern struct Directory *bulk_tail;
void dir_sort_by_name(struct DirectoryWindow *, int, int);

/* PORT: confronto case-insensitive veloce (port/faststr.c) */
int fast_stricmp(char *, char *);

/* PORT: marcatore di passo visibile nel titolo (port/diagmark.c) */
void diagmark(const char *);
/* PORT (14/11/26): build diagnostica -DDOpus_DIAG, vedi port/diagmark.c */
void diagvis(const char *);
void diagclk(const char *);
void diaghk(const char *);

/* PORT: traccia comune (port/dopustrace.c -> port/trace.c, ENV:DOpusTrace) */
void dtrace(const char *);
void dtrace_reset(void);
void dtracehex(const char *, ULONG);
void uquadtostr(char *, unsigned long long);  /* PORT: era implicita in main13.c */
/* PORT (13/11/26): fumetto con il nome completo (fumetto.c) */
void fumetto_tick(void);
void fumetto_chiudi(void);
void fumetto_ferma(int azzera);
/* PORT 1.1 (25/11/26): larghezza colonne col mouse (colonne.c) */
int colonne_trascina(int win, int x);
/* PORT (13/11/26): rotellina su drive e pulsanti (main21.c) */
void ruota_drive(int dir);
void ruota_bancate(int dir);
/* PORT (13/11/26): MakeLink (makelinkdata.c, da dopus4-os3 4.17) */
int makelink(int rexx);
int getmakelinkdata(char *namebuf, char *destbuf, int *type);
void ahi_imposta_pan(ULONG pos);   /* PORT (13/11/26): ahiaudio.c */

int nome_su_disco(char *percorso, char *vero, int max);   /* PORT 1.1, main4.c */

/* PORT 1.1 (26/11/26): annulla.c (comando Undo) */
void annulla_nuovo(void);
LONG annulla_rename(char *, char *);
LONG annulla_commento(char *, char *);
LONG annulla_protezione(char *, ULONG);
void annulla_cartella(char *);
void annulla_esegui(void);

/* PORT 1.1.5 (26/12/26): tasti.c (pannelli di pulsanti), menuvamp.c, playfuori.c */
struct TastoDati;
void tasti_apri(char *nome);
void tasti_avvio(void);
void tasti_mostra(void);
int  tasti_nascondi(void);
void tasti_a_icona(int si);
struct Window *tasti_sotto(int,int);
void tasti_lascia(struct Window *,int,int,int,struct Directory *);
void tasti_esci(void);
void tasti_bus(void *);
int  agent_accoda_tasto(struct TastoDati *,char *);
void agent_accoda_apri(char *);
int  avvia_modulo_fuori(char *modulo,char *porta,char *arg);
void nome_schermo(struct Screen *scr,char *out,int max);
void menuvamp_offri(void);
