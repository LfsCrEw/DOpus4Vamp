<p align="center"><img src="docs/immagini/icona.png" alt="DOpus4Vamp icon" width="128"></p>

# Directory Opus 4 Vampire Edition

**The classic two-panel file manager of the Amiga, brought up to date.** Built from the GPL sources of Directory Opus 4.16, with the look and the behaviour of 1992 and what a modern Amiga needs.

Developed and tested on a Vampire V4 Standalone (Apollo 68080), but nothing in it needs one: there is **one package for every 68020+ Amiga**, and the program finds out by itself whether a Vampire is there.

It installs next to any other Opus: it uses its own library, `dopus4vamp.library`, and never touches `dopus.library`.

*[Italiano più sotto](#italiano)*

![Directory Opus 4 Vampire Edition with its default configuration](docs/immagini/principale.jpg)

*The default configuration, as installed. Colours, fonts, buttons and layout are all yours to change in ConfigOpus: here is one possibility.*

![The same program with another configuration](docs/immagini/personalizzato.png)

## Features

**Files and drawers**
- Archives (LhA, LZX, ZIP and every format xadmaster knows) open like drawers: Read, Show, Play and Copy work on the files inside.
- Undo for Rename, Move on the same disk, Comment, Protect and Makedir.
- Copy and paste in every text field, natural name sorting, columns resized with the mouse, keyboard cursor, files above 2 GB.
- Nothing is deleted unless it was really copied (a defect of the older versions, where Move could lose files).

**Sound**
- **Mini player** in the background: name, time, position bar, volume and list. DOpus is free at once, so you can work while the music plays.
- WAV, AIFF/AIFC, 8SVX, **MP3**, **FLAC** and **OGG** (Vorbis and Opus).
- Through AHI on every Amiga, or straight on the SAGA channels (Arne) of a Vampire V4.

![Mini player with a FLAC file](docs/immagini/player-flac.jpg) ![Mini player with an MP3 file](docs/immagini/player-mp3.jpg)

**Pictures**
- IFF (HAM6/HAM8 and 24/32 bit too), PNG, JPEG, GIF and every other datatype, in true colour: in a window on the Workbench or full screen.

**Vampire Center**
- A module with the state of the machine, diagnostics, audio, picture and AMMX settings, and speed tests of plain 68k code against AMMX. Without a Vampire its parts are switched off.

**Button panels**
- Extra buttons in windows of their own beside DOpus, as many panels as you like, each with its own grid. Every button has a left click and a right click, each with its own function and colours. Drag a file, a drawer or a program on a button to set it, or pick commands and `{f}`-style codes from explained lists. A panel can open together with DOpus and stay out when DOpus is an icon.

**Command bus**
- `DOpusCmd` drives DOpus from scripts through its ARexx port: list, select, change drawer, run functions, read and set the button panels. The AgenteIA module opens the same bus to an AI agent. It is **off** after installation, and the agent asks you before it replaces or deletes a button.

English built in; Italian, German and French complete, more languages in part. No MUI.

| Pictures in a window | Vampire Center, Audio |
|---|---|
| ![Picture viewer](docs/immagini/immagine.jpg) | ![Audio page](docs/immagini/audio.jpg) |
| **Vampire Center, AMMX** | **AgenteIA, the command bus** |
| ![AMMX page](docs/immagini/ammx.jpg) | ![AgenteIA](docs/immagini/agenteia.jpg) |

The complete list of changes is in [`pkg/DOpus4Vamp.readme`](pkg/DOpus4Vamp.readme).

## Requirements

- 68020 or better, AmigaOS 3.0 or newer (3.2 recommended).
- Optional:

| For | You need |
|---|---|
| sound | AHI (not needed with Arne on a Vampire V4) |
| pictures in a window or full screen | Picasso96 and a 15 bit or deeper Workbench |
| PNG, JPEG, GIF... | their datatypes |
| archives | `xadmaster.library` |
| MP3 | `mpega.library` |
| FLAC | `flacdec.library` |
| OGG | `tremor.library` (Vorbis), `opusfile.library` (Opus) |

Tested on a Vampire V4 Standalone with AmigaOS 3.2.3 and 3.9; the 1.1.3 test version also on an Apollo A6000. Reports from other machines are welcome.

## Download and install

Get the ready-to-use package from the [Releases](../../releases) page, unpack it and double click **Install**. An existing configuration is never touched, and the Installer asks before replacing your file types.

## Building

Cross-compiled on macOS or Linux with GCC 6.5 for m68k-amigaos (the ApolloCrossDev "GCC-6.50-Stable" toolchain) with libnix, vasm, FlexCat and Python 3:

```sh
TC=/path/to/GCC-6.50-Stable ./build-gcc.sh     # program, library and modules, in build/
./build-catalogs.sh                            # catalogs, in build/catalogs/
```

Every change to the original sources is marked with a `PORT` comment, in Italian. Notes for whoever takes code from here are in [`pkg/DOpus4Vamp-src.readme`](pkg/DOpus4Vamp-src.readme).

## Files

| Path | What it is |
|---|---|
| `DOpus/src/Program/` | main program |
| `DOpus/src/Library/` | `dopus4vamp.library` |
| `DOpus/src/Config/` | ConfigOpus, the preferences editor |
| `DOpus/src/DOpus_Vamp/` | Vampire Center |
| `DOpus/src/DOpus_Play/` | mini player |
| `DOpus/src/DOpus_Agent/` | AgenteIA, the command bus module |
| `DOpus/src/DOpus_Disk/`, `DOpus_Icon/`, `DOpus_Print/` | classic modules |
| `DOpus/src/port/` | code shared by the port |
| `DOpus/src/catalogs/` | translations |
| `tools/` | DOpusCmd, WavPlay and test tools |
| `pkg/` | Installer script, guides, icons |

## License and credits

Free software under the **GNU General Public License version 2** (see [`LICENSE`](LICENSE)). All the credits are in [`NOTICE`](NOTICE).

- Directory Opus 4: **Jonathan Potter**; GPL release and 4.16/4.17 (`dopus4-os3`): **Jacek Rzeuski** and the contributors and translators of that project
- Directory Opus 4.20 (GPL): the Split, Combine, Checksum and Hilite tools and the display of UTF-8 names are their code, nearly unchanged; the keyboard cursor started from theirs and was largely rewritten; the `.opts` file is their idea
- Archives as drawers: idea from DOpus Ultimate by tommysammy, with code of our own
- XAD headers: Dirk Stoecker. tremor and libogg headers: Xiph.Org (BSD)
- Picture in the screenshot: Fairfax (Torkel Berntsen) / Andromeda
- Vampire Edition: Copyright (C) 2026 **SkIzZoLFs / LfsCrew**, with the Vampire community: <https://apollo-vampire-lair.com/>

**A kind request:** if you use code or ideas of the Vampire Edition, please mention it in your documentation or About window, for example *Based on Directory Opus 4 Vampire Edition by SkIzZoLFs / LfsCrew*. It is a request, not a condition: it adds nothing to the GPL.

### Thanks to

- Andreas Wendorf, author of Amigent: DOpusCmd writing to the port of Directory Opus 5, and the settings left behind after removing the beta.
- Realstar: the A6000 not recognised, the command windows, Save and then Cancel in ConfigOpus and the balloons, with traces, photos and tests on the real machine.
- One B: the cursor frame, now optional, and with it the pieces it left while scrolling a lister sideways; the shifted selection in the ConfigOpus hex viewer.
- Michael_1260: the freeze at start-up of 1.0, with patient traces, and the order of the start-up drawers.
- DanyPPC: the Installer looked for only in C:.
- tommysammy (DOpus Ultimate) and the authors of Directory Opus 4.17 and 4.20, for their work, their code and their ideas.

Directory Opus, DOpus and Opus are trademarks of GPSoftware.

---

## Italiano

**Il classico file manager a due pannelli dell'Amiga, portato ai giorni nostri.** Nasce dai sorgenti GPL di Directory Opus 4.16: l'aspetto e il modo di lavorare sono quelli del 1992, con quello che serve a un Amiga di oggi.

È sviluppato e provato su una Vampire V4 Standalone (Apollo 68080), ma non la richiede: c'è **un solo pacchetto per tutti gli Amiga 68020+**, e il programma capisce da solo se c'è una Vampire.

Convive con ogni altro Opus: usa una libreria sua, `dopus4vamp.library`, e non tocca mai `dopus.library`.

Nelle schermate in alto: la prima è la configurazione originale, quella che trovi appena installato; la seconda è un esempio di come si può cambiare con ConfigOpus (colori, font, pulsanti e disposizione).

### Cosa fa

- **File e cartelle:** gli archivi (LhA, LZX, ZIP e tutti i formati di xadmaster) si aprono come cartelle. Annulla per Rename, Move sullo stesso disco, Comment, Protect e Makedir. Copia e incolla in ogni campo, ordine naturale dei nomi, colonne da allargare col mouse, cursore da tastiera, file oltre i 2 GB. Niente viene cancellato se non è stato copiato davvero.
- **Suono:** **mini player** in sottofondo con nome, tempo, barra, volume e lista, mentre DOpus resta libero. WAV, AIFF/AIFC, 8SVX, **MP3**, **FLAC** e **OGG** (Vorbis e Opus). Con AHI su ogni Amiga, o diretto sui canali SAGA (Arne) della Vampire V4.

  ![Il mini player con un FLAC](docs/immagini/player-flac.jpg) ![Il mini player con un MP3](docs/immagini/player-mp3.jpg)

- **Immagini:** IFF (anche HAM6/HAM8 e 24/32 bit), PNG, JPEG, GIF e ogni altro datatype a colori veri, in finestra sul Workbench o a schermo pieno.
- **Vampire Center:** stato della macchina, diagnostica, impostazioni di audio, immagini e AMMX, prove di velocità fra codice 68k e AMMX. Senza Vampire le sue parti restano spente.
- **Pannelli di pulsanti:** altri pulsanti in finestre a parte accanto a DOpus, quanti pannelli vuoi, ognuno con la sua griglia. Ogni pulsante ha un clic sinistro e uno destro, ognuno con la sua funzione e i suoi colori. Trascina un file, un cassetto o un programma su un pulsante per impostarlo, oppure scegli comandi e codici come `{f}` da elenchi con la spiegazione. Un pannello può aprirsi insieme a DOpus e restare fuori quando DOpus è a icona.
- **Bus di comandi:** `DOpusCmd` comanda DOpus dagli script attraverso la porta ARexx. Il modulo AgenteIA apre lo stesso bus a un agente IA. Legge e imposta anche i pannelli. Dopo l'installazione è **spento**, e l'agente chiede prima di sostituire o cancellare un pulsante.

Inglese incorporato; italiano, tedesco e francese completi, altre lingue in parte. Niente MUI. L'elenco completo delle novità è in [`pkg/DOpus4Vamp.readme`](pkg/DOpus4Vamp.readme).

### Requisiti

68020 o superiore, AmigaOS 3.0 o successivo (consigliato il 3.2). Facoltativi: AHI per il suono, Picasso96 con un Workbench a 15 bit o più per le immagini in finestra o a schermo pieno, i datatype per PNG/JPEG/GIF, `xadmaster.library` per gli archivi, `mpega.library` per gli MP3, `flacdec.library` per i FLAC, `tremor.library` e `opusfile.library` per gli OGG.

Provato su Vampire V4 Standalone con AmigaOS 3.2.3 e 3.9; la 1.1.3 di prova anche su una Apollo A6000. Le segnalazioni da altre macchine sono benvenute.

### Scaricare e installare

Il pacchetto pronto è nella pagina [Releases](../../releases): si scompatta e si fa doppio clic su **Install**. La configurazione esistente non viene mai toccata, e l'Installer chiede prima di sostituire i tuoi tipi di file.

### Compilare

Da macOS o Linux con GCC 6.5 per m68k-amigaos (toolchain ApolloCrossDev "GCC-6.50-Stable"), libnix, vasm, FlexCat e Python 3:

```sh
TC=/percorso/GCC-6.50-Stable ./build-gcc.sh
./build-catalogs.sh
```

Ogni modifica ai sorgenti originali è segnata con un commento `PORT`, in italiano.

### Licenza e ringraziamenti

Software libero sotto **GNU General Public License versione 2** (vedi [`LICENSE`](LICENSE)). Tutti i crediti sono in [`NOTICE`](NOTICE).

- Directory Opus 4: **Jonathan Potter**; rilascio GPL e 4.16/4.17 (`dopus4-os3`): **Jacek Rzeuski**, chi ha contribuito a quel progetto e i suoi traduttori
- Directory Opus 4.20 (GPL): gli strumenti Split, Combine, Checksum e Hilite e i nomi UTF-8 a video sono codice loro, quasi identico; il cursore da tastiera è partito dal loro ed è stato in gran parte riscritto; il file `.opts` è una loro idea
- Archivi come cassetti: idea di DOpus Ultimate di tommysammy, con codice nostro
- Header XAD: Dirk Stoecker. Header di tremor e libogg: Xiph.Org (BSD)
- Immagine nella schermata: Fairfax (Torkel Berntsen) / Andromeda
- Vampire Edition: Copyright (C) 2026 **SkIzZoLFs / LfsCrew**, con la comunità Vampire: <https://apollo-vampire-lair.com/>

**Una richiesta gentile:** se usi codice o idee della Vampire Edition, per favore citala nella documentazione o nella finestra About, per esempio *Based on Directory Opus 4 Vampire Edition by SkIzZoLFs / LfsCrew*. È una richiesta, non una condizione: non aggiunge niente alla GPL.

### Grazie a

- Andreas Wendorf, autore di Amigent: DOpusCmd che scriveva alla porta di Directory Opus 5, e le impostazioni rimaste dopo aver tolto la beta.
- Realstar: l'A6000 non riconosciuta, le finestre dei comandi, Salva e poi Annulla in ConfigOpus e i fumetti, con tracce, foto e prove sulla macchina vera.
- One B: la cornice del cursore, ora facoltativa, e con lei i pezzi che lasciava scorrendo un pannello di lato; la selezione spostata nel visore esadecimale di ConfigOpus.
- Michael_1260: il blocco all'avvio della 1.0, con tracce mandate con pazienza, e l'ordine delle cartelle d'avvio.
- DanyPPC: l'Installer cercato solo in C:.
- tommysammy (DOpus Ultimate) e gli autori di Directory Opus 4.17 e 4.20, per il loro lavoro, il loro codice e le loro idee.

Directory Opus, DOpus e Opus sono marchi di GPSoftware.
