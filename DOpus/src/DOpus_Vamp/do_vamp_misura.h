/* do_vamp_misura.h - PORT ADDITION: misure dal vivo del Vampire Center */
#ifndef DO_VAMP_MISURA_H
#define DO_VAMP_MISURA_H

void misura_init(void);
void misura_fine(void);
void misura_tutte(const char *dir);

extern char r_exall[110], r_cmp[130], r_sort[130], r_note[150];

#endif
