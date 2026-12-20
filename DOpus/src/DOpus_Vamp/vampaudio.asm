; vampaudio.asm - PORT ADDITION: riproduzione SAGA in assembler
;
; Copiato da 5-TinyBeatbox.s (_PlayAudio) dell'esempio Apollo V4 che FUNZIONA
; su questa macchina. In C il compilatore puo' riordinare o allargare le
; scritture sui registri; qui l'ordine e' quello dell'esempio, lettera per
; lettera:
;
;   a1 = $DFF400                    base SAGA dei canali audio
;   move.l a0,(a1)                  AUDxL   = campione
;   move.l d0,$4(a1)                AUDxLEN = lunghezza (long) in coppie
;   move.w d1,$8(a1)                AUDxVOL
;   move.w d2,$c(a1)                AUDxPER
;   move.w #3,$a(a1)                AUDxCTRL = 16 bit mono, una volta
;   DMACON = $8201                  avvio canale 0 (bit9 DMAEN + bit0 AUD0)
;
; void aud_play_saga(void *buf, ULONG pairs, UWORD vol, UWORD per);

	section	code,code
	xdef	_aud_play_saga
	xdef	_aud_stop_saga

DMACON	equ	$dff096
DMACON2	equ	$dff296	; banco DMA esteso ARNE (16 bit)
CIAAPRA	equ	$bfe001
AUD0L	equ	$dff400

_aud_play_saga:
	movem.l	d1-d2/a0-a1,-(sp)
	; PORT (12/11/26): GCC m68k-amigaos senza -mregparm passa gli argomenti
	; sullo STACK, non in a0/d0/d1/d2: prima il DMA partiva da un puntatore
	; a caso. Dopo il movem (16 byte) e l'indirizzo di ritorno (4):
	;   20(sp) buf, 24(sp) pairs, 28(sp) vol (int, parola bassa a 30),
	;   32(sp) per (int, parola bassa a 34).
	move.l	20(sp),a0
	move.l	24(sp),d0
	move.w	30(sp),d1
	move.w	34(sp),d2

	movea.l	#AUD0L,a1
	move.w	#$0001,DMACON		; canale spento (banco classico)

	move.l	a0,(a1)			; AUDxL    = a0
	move.l	d0,$4(a1)		; AUDxLEN  = d0 (lunghezza, long)
	move.w	d1,$8(a1)		; AUDxVOL  = d1
	move.w	d2,$c(a1)		; AUDxPER  = d2
	move.w	#3,$a(a1)		; AUDxCTRL = 16 bit mono, una volta

	; NIENTE DMACON2 in accensione: $DFF296 si usa solo per FERMARE
	; (amiga_stop_audio.c scrive 0x020F con bit15=0 "clear"). Accenderlo
	; con $8201 dava silenzio totale: provato.
	move.w	#$8201,DMACON		; avvio canale 0

	movem.l	(sp)+,d1-d2/a0-a1
	rts


; void aud_play_saga_st(void *buf, ULONG pairs, UWORD vol, UWORD per);
; STEREO 16 bit interleaved L/R, modo 5, volume $8080: e' quello che usa il
; driver AHI "arne.audio" (disassemblato: move.w #$8080,$DFF408 / #5,$DFF40A).
	xdef	_aud_play_saga_st
_aud_play_saga_st:
	movem.l	d1-d2/a0-a1,-(sp)
	; PORT (12/11/26): GCC m68k-amigaos senza -mregparm passa gli argomenti
	; sullo STACK, non in a0/d0/d1/d2: prima il DMA partiva da un puntatore
	; a caso. Dopo il movem (16 byte) e l'indirizzo di ritorno (4):
	;   20(sp) buf, 24(sp) pairs, 28(sp) vol (int, parola bassa a 30),
	;   32(sp) per (int, parola bassa a 34).
	move.l	20(sp),a0
	move.l	24(sp),d0
	move.w	30(sp),d1
	move.w	34(sp),d2

	; SEQUENZA DI C:ApolloPlay (disassemblato), che suona su questa macchina:
	;   base $DFF440 (non $DFF400), volume $7F7F, modo 4 (16 bit stereo),
	;   lunghezza = byte/8, canale abilitato in DMACON2 ($8001) e in DMACON
	;   solo il master DMA ($8200).
	move.w	#$0001,$dff096		; ferma il canale 0 (banco classico)
	move.w	#$0001,$dff296		; ferma il canale 0 (banco esteso)

	move.l	a0,$dff440		; PTR
	move.l	d0,$dff444		; LEN  (byte/8)
	move.w	#$7f7f,$dff448		; VOL
	move.w	#5,$dff44a		; CTRL = 16 BIT stereo (bit0=16bit, bit2=stereo)
					; ApolloPlay usava 4 = stereo 8 bit: era il suo AIFF
	move.w	d2,$dff44c		; PER

	move.w	#$8001,$dff296		; abilita il canale nel banco ESTESO
	move.w	#$8200,$dff096		; master DMA

	movem.l	(sp)+,d1-d2/a0-a1
	rts

_aud_stop_saga:
	move.w	#$0001,DMACON
	move.w	#$0001,DMACON2
	; come _StopAudio dell'esempio: "il sistema ha bisogno di un attimo
	; prima che un nuovo suono possa essere impostato sullo stesso canale"
	moveq	#50,d1
settle$:
	tst.b	CIAAPRA
	dbf	d1,settle$
	rts
