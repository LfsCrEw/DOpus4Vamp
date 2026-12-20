; ammx080.asm - PORT ADDITION 1.1 (25/11/26): routine AMMX del 68080.
; Le usa la pagina AMMX del Vampire Center (prova di identita' e misura) e,
; tramite port/ammx_uso.c, DOpus stesso (audio WAV, visore IFF).
;
; Convenzione GCC: argomenti sullo stack, d0-d1/a0-a1 liberi, il resto si
; salva. Si salvano solo i 32 bit bassi dei registri D (movem): le meta' alte
; li usa solo l'AMMX e GCC non le guarda.
;
; REGOLE (ApolloKnowledgeBase + Scoperte-Amiga):
;  - il chiamante fa Forbid()/Permit() intorno: sul 3.9 le meta' alte dei
;    registri D non sono salvate ai cambi di task;
;  - nessuna sorgente AMMX relativa al PC (legge 2 byte prima);
;  - un registro usato a 64 bit si scrive SOLO con istruzioni AMMX (load):
;    move.l #imm / moveq possono azzerarne la meta' alta.
;  - buffer allineati a 8 byte (AllocMem), conteggi > 0.
;
; SkIzZoLFs / LfsCrew

        machine ac68080
        section code,code

; ------------------------------------------------------------------------
; void ammx_copia(const void *src, void *dst, ULONG nquad)
;   nquad = numero di blocchi da 8 byte, multiplo di 4.
        xdef    _ammx_copia
_ammx_copia:
        movem.l d2-d4,-(sp)             ; 12 byte
        move.l  16(sp),a0
        move.l  20(sp),a1
        move.l  24(sp),d4
        lsr.l   #2,d4
        beq.s   .fine
.giro:
        load    (a0)+,d0
        load    (a0)+,d1
        load    (a0)+,d2
        load    (a0)+,d3
        store   d0,(a1)+
        store   d1,(a1)+
        store   d2,(a1)+
        store   d3,(a1)+
        subq.l  #1,d4
        bne.s   .giro
.fine:
        movem.l (sp)+,d2-d4
        rts

; ------------------------------------------------------------------------
; void ammx_riempi(void *dst, ULONG nquad, ULONG valore)
;   nquad multiplo di 4; ogni long scritto = valore.
        xdef    _ammx_riempi
_ammx_riempi:
        move.l  4(sp),a0
        move.l  8(sp),d1
        move.l  12(sp),a1               ; valore (a1: niente scritture a 32 bit su d0)
        move.l  a1,-(sp)
        move.l  a1,-(sp)
        load    (sp),d0                 ; d0 = valore:valore (64 bit pieni)
        addq.l  #8,sp
        lsr.l   #2,d1
        beq.s   .fine
.giro:
        store   d0,(a0)+
        store   d0,(a0)+
        store   d0,(a0)+
        store   d0,(a0)+
        subq.l  #1,d1
        bne.s   .giro
.fine:
        rts

; ------------------------------------------------------------------------
; void ammx_16a8(const UBYTE *src, UBYTE *dst, ULONG n8)
;   campioni WAV 16 bit little endian -> 8 bit con segno (byte alto).
;   n8 = gruppi di 8 campioni (16 byte in, 8 byte out).
;   In little endian il byte alto e' il secondo: posizioni 1,3,5,7 di a e
;   9,B,D,F di b.
        xdef    _ammx_16a8
_ammx_16a8:
        move.l  d2,-(sp)
        move.l  8(sp),a0
        move.l  12(sp),a1
        move.l  16(sp),d1
        beq.s   .fine
.giro:
        load    (a0)+,d0
        load    (a0)+,d2
        vperm   #$13579BDF,d0,d2,d0
        store   d0,(a1)+
        subq.l  #1,d1
        bne.s   .giro
.fine:
        move.l  (sp)+,d2
        rts

; ------------------------------------------------------------------------
; void ammx_volume(const WORD *src, WORD *dst, ULONG nquad, ULONG vol)
;   campioni 16 bit big endian; uscita = (campione * vol) >> 8
;   (vol 8.8: 256 = 1,0). PMUL88 tiene i bit 23..8 del prodotto.
        xdef    _ammx_volume
_ammx_volume:
        movem.l d2-d3,-(sp)             ; 8 byte
        move.l  12(sp),a0
        move.l  16(sp),a1
        move.l  20(sp),d1
        move.w  26(sp),-(sp)            ; vol (parola bassa) x 4
        move.w  (sp),-(sp)
        move.w  (sp),-(sp)
        move.w  (sp),-(sp)
        load    (sp),d2                 ; d2 = vol:vol:vol:vol
        addq.l  #8,sp
        tst.l   d1
        beq.s   .fine
.giro:
        load    (a0)+,d0
        pmul88  d2,d0,d3
        store   d3,(a1)+
        subq.l  #1,d1
        bne.s   .giro
.fine:
        movem.l (sp)+,d2-d3
        rts

; ------------------------------------------------------------------------
; void ammx_dimezza(UBYTE *buf, LONG w, LONG righe, LONG mod)
;   dimezzamento 2x2 di righe RGBA, sul posto. w multiplo di 4, righe pari.
;   Stessa routine di SiriusTrumbs (dimezza080.s), PROVATA identica al C.
        xdef    _ammx_dimezza
_ammx_dimezza:
        movem.l d2-d7/a2-a4,-(sp)       ; 36 byte
        move.l  40(sp),a0
        move.l  44(sp),d4
        move.l  48(sp),d5
        move.l  52(sp),d6
        lsr.l   #1,d5
        beq.s   .fine
        lsr.l   #2,d4
        beq.s   .fine
        move.l  a0,a3
.riga:
        move.l  a0,a1
        lea     (a0,d6.l),a2
        move.l  a3,a4
        move.l  d4,d7
.px:
        load    (a1)+,d0
        load    (a1)+,d1
        load    (a2)+,d2
        load    (a2)+,d3
        pavgb   d2,d0,d0
        pavgb   d3,d1,d1
        vperm   #$012389AB,d0,d1,d2
        vperm   #$4567CDEF,d0,d1,d3
        pavgb   d3,d2,d2
        store   d2,(a4)+
        subq.l  #1,d7
        bne.s   .px
        add.l   d6,a0
        add.l   d6,a0
        add.l   d6,a3
        subq.l  #1,d5
        bne.s   .riga
.fine:
        movem.l (sp)+,d2-d7/a2-a4
        rts

; ------------------------------------------------------------------------
; void ammx_565a(const ULONG *argb, UWORD *dst, ULONG n4)
; void ammx_565b(const ULONG *argb, UWORD *dst, ULONG n4)
;   ARGB 32 bit -> RGB565, 4 pixel per giro. Il manuale non dice in che
;   ordine PACK3216 mette i due registri: "a" = d0,d1 e "b" = d1,d0. La
;   prova le confronta tutte e due con il C e dice quale e' giusta.
        xdef    _ammx_565a
_ammx_565a:
        move.l  d2,-(sp)
        move.l  8(sp),a0
        move.l  12(sp),a1
        move.l  16(sp),d2
        beq.s   .fine
.giro:
        load    (a0)+,d0
        load    (a0)+,d1
        pack3216 d0,d1,(a1)+
        subq.l  #1,d2
        bne.s   .giro
.fine:
        move.l  (sp)+,d2
        rts

        xdef    _ammx_565b
_ammx_565b:
        move.l  d2,-(sp)
        move.l  8(sp),a0
        move.l  12(sp),a1
        move.l  16(sp),d2
        beq.s   .fine
.giro:
        load    (a0)+,d0
        load    (a0)+,d1
        pack3216 d1,d0,(a1)+
        subq.l  #1,d2
        bne.s   .giro
.fine:
        move.l  (sp)+,d2
        rts

; ------------------------------------------------------------------------
; void ammx_p2c_riga(UBYTE *piani[8], UBYTE *out, ULONG ngruppi)
;   una riga di 8 piani -> un byte per pixel (indice di colore).
;   piani[] = inizio riga di ogni piano (per i piani che mancano il
;   chiamante passa una riga di zeri). ngruppi = pixel / 8.
;   C2P: il byte n del risultato prende il bit n di ogni byte sorgente, il
;   primo byte sorgente diventa il bit alto. Quindi la sorgente e' piano 7,
;   6, ..., 0 e il byte alto del risultato e' il pixel 0 (bit 7 dei piani).
;   Registri: a0 = piano 0 (avanza di 1), d1..d7 = distanza dei piani 1..7
;   dal piano 0, a1 = uscita, a2 = fine, a3 = 8 byte di appoggio.
        xdef    _ammx_p2c_riga
_ammx_p2c_riga:
        movem.l d2-d7/a2-a3,-(sp)       ; 32 byte
        move.l  36(sp),a3               ; piani[]
        move.l  40(sp),a1               ; out
        move.l  44(sp),d0               ; ngruppi
        beq.s   .fine
        move.l  (a3),a0                 ; piano 0
        move.l  4(a3),d1
        sub.l   a0,d1
        move.l  8(a3),d2
        sub.l   a0,d2
        move.l  12(a3),d3
        sub.l   a0,d3
        move.l  16(a3),d4
        sub.l   a0,d4
        move.l  20(a3),d5
        sub.l   a0,d5
        move.l  24(a3),d6
        sub.l   a0,d6
        move.l  28(a3),d7
        sub.l   a0,d7
        lea     (a0,d0.l),a2            ; fine del piano 0
        subq.l  #8,sp
        move.l  sp,a3
.giro:
        move.b  (a0,d7.l),(a3)
        move.b  (a0,d6.l),1(a3)
        move.b  (a0,d5.l),2(a3)
        move.b  (a0,d4.l),3(a3)
        move.b  (a0,d3.l),4(a3)
        move.b  (a0,d2.l),5(a3)
        move.b  (a0,d1.l),6(a3)
        move.b  (a0)+,7(a3)
        c2p     (a3),d0
        store   d0,(a1)+
        cmp.l   a2,a0
        bne.s   .giro
        addq.l  #8,sp
.fine:
        movem.l (sp)+,d2-d7/a2-a3
        rts

; ------------------------------------------------------------------------
; void ammx_scambia16_k(const UBYTE *src, UBYTE *dst, ULONG nquad)
;   scambia i due byte di ogni parola (WAV 16 bit little -> big endian).
        xdef    _ammx_scambia16_k
_ammx_scambia16_k:
        move.l  4(sp),a0
        move.l  8(sp),a1
        move.l  12(sp),d1
        beq.s   .fine
.giro:
        load    (a0)+,d0
        vperm   #$10325476,d0,d0,d0
        store   d0,(a1)+
        subq.l  #1,d1
        bne.s   .giro
.fine:
        rts

; ------------------------------------------------------------------------
; void ammx_segno8_k(const UBYTE *src, UBYTE *dst, ULONG nquad)
;   PCM 8 bit senza segno -> con segno (byte - 128 = byte xor $80).
        xdef    _ammx_segno8_k
_ammx_segno8_k:
        move.l  d2,-(sp)
        move.l  8(sp),a0
        move.l  12(sp),a1
        move.l  16(sp),d1
        move.l  #$80808080,-(sp)        ; costante in memoria: il listato di vasm
        move.l  #$80808080,-(sp)        ; per "load #imm" non convinceva
        load    (sp),d2                 ; d2 = $8080808080808080
        addq.l  #8,sp
        tst.l   d1
        beq.s   .fine
.giro:
        load    (a0)+,d0
        peor    d2,d0,d0
        store   d0,(a1)+
        subq.l  #1,d1
        bne.s   .giro
.fine:
        move.l  (sp)+,d2
        rts

        end
