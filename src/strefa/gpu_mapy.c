/* K1 strefa — fast graphics: what the bridge (gpu_lacze.c) does with KVM and the window (split out of gpu_lacze.c in
 * 0.16.5): a buffer the guest maps becomes a memory slot of the machine (mapped read-write, never executable —
 * niezmiennik 1), the guest's display from a buffer of the card goes to the window (okno_bufor.c), the film contexts to
 * filmy_lacze.c. The functions of struct most_lacze (gpu_most.h); `ja` unused. */
#include <sys/ioctl.h>
#include <sys/mman.h>

#include <linux/kvm.h>

#include "filmy_lacze.h"
#include "gpu_mapy.h"
#include "okno.h"
#include "strefa.h"

static void *mapy[MOST_MAPY_MAKS];
unsigned long gpu_mapowania;

/* The buffer at guest address gpa: mapped read-write (never PROT_EXEC — the sandbox forbids it anyway), a KVM slot. */
int gpu_mapuj(void *ja, uint32_t slot, uint64_t gpa, int fd, uint64_t rozmiar)
{
    struct kvm_userspace_memory_region r = { .slot = slot, .guest_phys_addr = gpa, .memory_size = rozmiar };
    void *p = mmap(NULL, rozmiar, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    (void)ja;
    if (p == MAP_FAILED)
        return -1;
    r.userspace_addr = (uint64_t)(uintptr_t)p;
    if (ioctl(mz.vm, (int)KVM_SET_USER_MEMORY_REGION, &r) != 0) {
        munmap(p, rozmiar);
        return -1;
    }
    mapy[slot - MOST_SLOT_PIERWSZY] = p;
    gpu_mapowania++;
    return 0;
}

/* 0.10.11 step 2: the guest's display is a buffer of the card — the window hands it to ekran (okno_bufor.c) */
int gpu_wyswietlacz(void *ja, const struct most_obraz *o, int fd)
{
    uint32_t w, h;
    int r;
    (void)ja;
    zamek_wez("szybka grafika: obraz");
    okno_rozmiar(&w, &h);
    r = okno_bufor_obraz(o, fd, w, h);
    zamek_oddaj();
    return r;
}

void gpu_wyswietlacz_koniec(void *ja, uint32_t res)
{
    (void)ja;
    zamek_wez("szybka grafika: obraz koniec");
    okno_bufor_koniec(res);
    zamek_oddaj();
}

/* 0.13.2 step 3: the film contexts (filmy_lacze.c) */
int gpu_filmy_wspolna(void *ja, uint32_t k, uint64_t rozmiar, int *fd)
{
    (void)ja;
    return filmy_lacze_wspolna(k, rozmiar, fd);
}

void gpu_filmy(void *ja, uint32_t k, const struct k1_kf_polecenie *p, int fd, int blad)
{
    (void)ja;
    filmy_lacze_polecenie(k, p, fd, blad);
}

void gpu_filmy_koniec(void *ja, uint32_t k)
{
    (void)ja;
    filmy_lacze_koniec(k);
}

void gpu_odmapuj(void *ja, uint32_t slot, uint64_t gpa, uint64_t rozmiar)
{
    struct kvm_userspace_memory_region r = { .slot = slot, .guest_phys_addr = gpa, .memory_size = 0 };
    (void)ja;
    if (ioctl(mz.vm, (int)KVM_SET_USER_MEMORY_REGION, &r) != 0)
        koniec("szybka grafika: KVM nie oddał miejsca pamięci");
    munmap(mapy[slot - MOST_SLOT_PIERWSZY], rozmiar);
    mapy[slot - MOST_SLOT_PIERWSZY] = NULL;
}
