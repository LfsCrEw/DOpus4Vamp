/* potgor.c - PORT ADDITION: sonda per capire cosa dice POTGOR su questa macchina.
   Gli altri esempi Apollo leggono $DFF016 e mascherano con #$fe; qui si stampa
   il valore GREZZO, piu' POTGO e i registri Apollo, per non tirare a indovinare.
*/
#include <exec/types.h>
#include <proto/exec.h>
#include <proto/dos.h>

#define RW(a) (*(volatile UWORD *)(a))

int main(void)
{
    UWORD pot  = RW(0x00DFF016);        /* POTGOR  */
    UWORD potgo= RW(0x00DFF034);        /* POTGO   */
    UWORD vamp = RW(0x00DFF3FC);        /* VAMPIRE VERSION */
    UWORD core = RW(0x00DFF3EA);        /* CORE REVISION   */

    Printf((CONST_STRPTR)"POTGOR=%04lx  POTGO=%04lx  POTGOR&fe=%04lx  VAMP=%04lx  CORE=%04lx\n",
           (long)pot, (long)potgo, (long)(pot & 0xFE), (long)vamp, (long)core);
    return 0;
}
