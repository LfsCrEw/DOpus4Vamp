/* do_vamp_img.h - PORT ADDITION: pagina Immagine del Vampire Center */
#ifndef DO_VAMP_IMG_H
#define DO_VAMP_IMG_H

void        img_init(void);
void        img_fine(void);
const char *img_prova(const char *path);      /* decodifica e misura */

extern char img_esito[220];
extern char conv_esito[160];    /* esito del confronto fra i due convertitori */

#endif
