#include <proto/exec.h>
#include "dopus.h"
#include "view.h"


void stuffChar(register char c __asm("d0"), register char ** buf __asm("a3"))
{
    *(*buf) ++ = c;
}

void lsprintf(char *str, char *fmt, ...)
{
    RawDoFmt(fmt,&fmt+1,stuffChar, &str);
}

int countlines(register struct ViewData *vd __asm("a0"))
{
    register int charcount, linecount;
    register int size, tabsize;

    register int max_line_length;

    register char *buf;

    register char *lws; // Last whitespace character (for wordwrap)

    size = vd->view_file_size;
    lws = NULL;

    max_line_length = vd->view_max_line_length;
    tabsize = vd->view_tab_size;
    buf = vd->view_text_buffer;

    charcount = linecount = 0;

    do
    {
        charcount ++;
        if (charcount < max_line_length)
        {
            // skip1

            // Not max length yet
            if (*buf == 10)
            {
                // EOL
                lws = NULL;
                linecount ++;
                charcount = 0;

            }
            else if (*buf == 9)
            {
                // skip2

                // TAB

                charcount += tabsize - (charcount % tabsize);
                lws = buf;
            }
        }
        else
        {
            if (lws)
            {
                // We restart from last whitespace

                size += (int)buf - (int)lws;
                buf = lws;
            }

            // notlastspace
            *buf = 10;
            linecount ++;

            charcount = 0;
            lws = NULL;
        }

        // skip3
        if (32 == *buf) lws = buf;

        // notspace

        if (--size) buf ++;

    }
    while (size);

    // endcountlines
    if (10 != *buf) linecount ++;

    // lastlf

    return linecount;
}

int smartcountlines(register struct ViewData *vd __asm("a0"))
{
    unsigned int d1_size, d7_sizebak;

    char *a0_buf, *a1_lws;

    unsigned int d0_linecount;
    unsigned int d3_charcount;
    unsigned int d4_hexcount;

    unsigned int d2_max_line_length/*, d5_mll_p*/;
    BOOL d6_last_was_escape;

    d1_size = vd->view_file_d1_size;
    d7_sizebak = d1_size;
    a0_buf = vd->view_text_a0_buffer;
    d2_max_line_length = vd->view_d2_max_line_length;

    d0_linecount = 0;
    d3_charcount = 0;
    d4_hexcount = 0;
//    d5_mll_p = d2_max_line_length - 10;
    d6_last_was_escape = FALSE;

    do {
        d3_charcount ++;
        if (d2_max_line_length > d3_charcount) {
            BOOL is_hex = TRUE;
            /* askip1 */

            if (*a0_buf < -33) {
                is_hex = FALSE;
            } else if (*a0_buf <= -1) {
                is_hex = TRUE;
            } else if (*a0_buf < 9) {
                is_hex = TRUE;
            } else if (*a0_buf < 14) {
                is_hex = FALSE;
            } else if (*a0_buf < 32) {
                is_hex = TRUE;
            } else if (((unsigned char)*a0_buf) <= 127) {
                is_hex = FALSE;
            } else if (((unsigned char)*a0_buf) > 160) {
                is_hex = FALSE;
            }

            if (is_hex)
            {
                /* aishex */

                if (d7_sizebak < 6) return -1;
                d4_hexcount++;
                if (d4_hexcount >= 6) return -1;
                if (*a0_buf == 27) d6_last_was_escape = TRUE;
            }
            else {
                /* aokay */
                d4_hexcount = 0;

                if (d6_last_was_escape)
                {
                    if (*a0_buf == '[') return -2; /* isansi */
                    d6_last_was_escape = FALSE;
                }
            }

            /* aokay1 */
            if (*a0_buf == 10)
            {
                a1_lws = 0;
                d0_linecount++;
                d3_charcount = 0;
            }
            else if (*a0_buf == 9)
            {
                // TAB

                d3_charcount += vd->view_tab_size - (d3_charcount % vd->view_tab_size);
                a1_lws = a0_buf;
            }


        } else  {

            if (a1_lws) {
                d1_size += (int)a0_buf - (int)a1_lws;
                a0_buf = a1_lws;
            }

            /* nolastspace1 */
            *a0_buf = 10;

            a1_lws = 0;
            d0_linecount ++;
            d3_charcount = 0;

        }

        /* askip2 */
        if (*a0_buf == 32)
        {
            a1_lws = a0_buf;
        }

        /* notspace1 */

        if (--d1_size) a0_buf++;

    } while (d1_size);

    if (*a0_buf != 10) d0_linecount++;

    return d0_linecount;
}

            //   XDEF _ansicountlines
            //
            //tabsize:  dc.l 0
            //
            //_ansicountlines:
                //movem.l d2-d7/a2,-(sp)

int ansicountlines( register struct ViewData *viewdata __asm("a0") )
{
  register char *a0_buf, *a1_lws;
  int d0_linecount, d1_size, d2_mll, d3_charcount;
  int d5_wrap;
  int tabsize;
  BOOL last_was_esc;

  tabsize = viewdata->view_tab_size;
  if (tabsize < 1) tabsize = 8;     /* PORT 1.1.1: mai una divisione per zero */
  d1_size = viewdata->view_file_size;
  d2_mll = viewdata->view_max_line_length;
  a0_buf = viewdata->view_text_a0_buf;

  d0_linecount = 0L;
  d3_charcount = 0L;
  d5_wrap = d2_mll - 10L;
  last_was_esc = FALSE;
  a1_lws = NULL;

  //nloop:
  for(; d1_size; a0_buf++, d1_size--)
   {
    if ((*a0_buf >= ' ') || (*a0_buf < 0) || (*a0_buf == '\t' ) || (*a0_buf == 10 ) || (*a0_buf == 27 ))
     {
      //  notillegal:
      if( (*a0_buf) == 27 )
       {
        last_was_esc = TRUE;
        continue;
       }
      else
       {
        //  notescape:
        if( last_was_esc )
         {
          /* PORT 1.1.1 (30/11/26): le cifre sono i CARATTERI '0'..'9' (prima
             si confrontava con i numeri 0..9: "ESC[31m" finiva alla prima
             cifra e "31m" si contava come testo, righe spezzate prima) */
          if( (*a0_buf != '[' ) && (*a0_buf != ';' ) && ((*a0_buf < '0') || (*a0_buf > '9')))
            //  endansi:
            last_was_esc = FALSE;
          continue;
         }
        else
         {
          //  notansi:
          if( (*a0_buf) == 9 )
           {
            /* PORT 1.1.1 (30/11/26): fino al prossimo punto di tabulazione,
               come countlines(). Prima, con il testo gia' su un punto di
               tabulazione, il TAB aggiungeva 0 colonne. */
            d3_charcount += tabsize - (d3_charcount % tabsize);
            goto notnexttab;
           }
         }
       }
     }
    else *a0_buf = ' ';

    //nottab:
    d3_charcount ++;

notnexttab:
    if( d3_charcount < d2_mll )
     {
      //nskip1:
      if( (*a0_buf) == 10 )
       {
        a1_lws = NULL;
        d0_linecount ++;
        d3_charcount = 0;
        last_was_esc = FALSE;
       }
     }
    else
     {
      if( a1_lws )
       {
        d1_size += a0_buf - a1_lws;
        a0_buf = a1_lws;
       }
      //nnolastspace:
      (*a0_buf) = 10;
      d0_linecount ++;
      d3_charcount = 0;
      last_was_esc = FALSE;
      a1_lws = NULL;
     }
    //nskip2:
    if( (*a0_buf == 32 ) || (*a0_buf == 9) a1_lws = a0_buf;

    //nnotspace:
    //  addq.l #1,a0
    //  subq.l #1,d1
    //  cmpi.l #0,d1
    //  bgt nloop
   }
  return(d0_linecount);
}

/*
void removetabs(struct ViewData *vd)
{
    int size;
    char *buf;

    size = vd->view_file_size;
    buf = vd->view_text_buffer;


    while (size --) {

        if (9 == *buf) {
            *buf = ' ';
        }
        buf ++;
    }

}
*/



    //;-- referenced from Program/main7.c

                            //XDEF _filteroff
/*
int filteroff(void)             //_filteroff:   ;int
{
  char *filter_register = (char *)0xBFE001L;

  if( (*filter_register) & 2 )            //  btst.b #1,$bfe001
    return(0);              //  bne alreadyon

  (*filter_register) |= 2;            //  bset.b #1,$bfe001
  return(1);                    //  moveq.l #1,d0
                            //  rts
                        //alreadyon:
                            //  moveq.l #0,d0
                        //  rts
}

void filteron(void)                //  XDEF _filteron
{                       //_filteron:    ;void

  char *filter_register = (char *)0xBFE001L;

  (*filter_register) &= (~2);           //  bclr.b #1,$bfe001

  return;                   //  rts
}
*/
