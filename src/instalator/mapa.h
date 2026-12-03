/* K1 instalator — the mode K1_INST_MAPA: the map of the disks (mapa.c). */
#ifndef K1_INST_MAPA_H
#define K1_INST_MAPA_H

/* The map of `n` disks (fd 5…) into the memfd of nadzorca's question (fd 4). 0 or K1_INST_BLAD_*. */
int mapa_zadanie(int n);

#endif
