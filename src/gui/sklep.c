/* K1 gui — the applications from the Sklep on the desktop (0.14.0 step 2a, the owner's D2: B — "też na pasku, ale da się
 * ją odpiąć; w menu Start też — jak każda aplikacja"). nadzorca tells us each one's state (fd 5: STREFA_STAN obiekt
 * K1_STREFA_STAN_SKLEP, after it read what skarbiec holds — sklep_okno.c): its Start-menu line shows only while it is
 * installed; when an install ends it goes onto the bar (once — the user unpins it like any other); when it is gone, off
 * the bar and the desktop. Part of gui (gui.h). */
#include "gui.h"
#include "k1_log.h"

static int32_t stany[K1_STREFY_MAKS + 1];

int sklep_w_menu(int nr)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    return z != NULL && (z->zrodlo != K1_OBRAZ_SKLEP || stany[nr] == K1_SKLEP_ZAINSTALOWANA || stany[nr] == K1_SKLEP_USUWA);
}

void sklep_stan(const struct k1_komunikat *m)
{
    int nr = m->a, bylo = stany[nr]; /* checked: a zone from the Sklep */
    uint32_t klucz = ROZM_STREFA + (uint32_t)nr;
    stany[nr] = m->b;
    if (bylo == K1_SKLEP_POBIERA && m->b == K1_SKLEP_ZAINSTALOWANA && rozm_na_pasku(&rozm, klucz) < 0) {
        rozm_przypnij(&rozm, klucz);
        rozm_zmienione("sklep: zainstalowana aplikacja na pasku");
    } else if (!sklep_w_menu(nr) && (rozm_na_pasku(&rozm, klucz) >= 0 || rozm_ikona(&rozm, klucz) >= 0)) {
        rozm_odepnij(&rozm, klucz);
        rozm_usun_ikone(&rozm, klucz);
        rozm_zmienione("sklep: aplikacji nie ma — zdjęta z paska i pulpitu");
    }
    menu.brudna = 1;
}
