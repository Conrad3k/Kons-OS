/* K1 strefa — fast graphics: KVM memory slots, the window and the film contexts for the bridge (gpu_mapy.c). */
#ifndef K1_STREFA_GPU_MAPY_H
#define K1_STREFA_GPU_MAPY_H

#include "gpu_most.h"

int gpu_mapuj(void *ja, uint32_t slot, uint64_t gpa, int fd, uint64_t rozmiar);
void gpu_odmapuj(void *ja, uint32_t slot, uint64_t gpa, uint64_t rozmiar);
int gpu_wyswietlacz(void *ja, const struct most_obraz *o, int fd);
void gpu_wyswietlacz_koniec(void *ja, uint32_t res);
int gpu_filmy_wspolna(void *ja, uint32_t k, uint64_t rozmiar, int *fd);
void gpu_filmy(void *ja, uint32_t k, const struct k1_kf_polecenie *p, int fd, int blad);
void gpu_filmy_koniec(void *ja, uint32_t k);
extern unsigned long gpu_mapowania; /* buffers mapped (for the log at the end) */

#endif
