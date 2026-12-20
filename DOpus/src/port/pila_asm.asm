; pila_asm.asm - PORT ADDITION (14/11/26): cambio di stack del programma.
;
;   void pila_esegui(struct StackSwapStruct *sss, void (*funzione)(void));
;
; Passa allo stack descritto da sss, chiama funzione() e torna allo stack di
; partenza. Tutto in assembly perche' StackSwap() sposta solo l'indirizzo di
; ritorno: qualunque cosa il C avesse salvato sullo stack vecchio (registri,
; variabili) non e' piu' raggiungibile da quello nuovo. Qui l'unica cosa che
; serve dopo il cambio sta in registri che funzione() deve conservare (a2,a3,
; ABI m68k: d2-d7/a2-a6 sono a carico di chi viene chiamato).
;
; Lo stub StackSwap di libamiga NON va bene: salva a6 sullo stack vecchio e lo
; rilegge da quello nuovo.
;
; GCC senza -mregparm: argomenti sullo stack.

        xdef    _pila_esegui
        xref    _SysBase

_LVOStackSwap   equ     -732

_pila_esegui:
        movem.l d2-d7/a2-a6,-(sp)       ; 11 registri = 44 byte
        move.l  48(sp),a3               ; sss       (44 + ritorno 4)
        move.l  52(sp),a2               ; funzione
        move.l  a3,a0
        move.l  _SysBase,a6
        jsr     _LVOStackSwap(a6)       ; ora sullo stack nuovo
        jsr     (a2)                    ; funzione() conserva a2/a3
        move.l  a3,a0
        move.l  _SysBase,a6
        jsr     _LVOStackSwap(a6)       ; di nuovo sullo stack di partenza
        movem.l (sp)+,d2-d7/a2-a6
        rts
