# Komponent: posrednik (pośrednik grafiki — szybka grafika strefy przez most „native context”)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE (0.10.9 krok 5: usługa, format próśb mostu, pytanie przy starcie, linia w Ustawieniach; krok 6: konteksty gościa, pośrednik strefy uruchamiany z jej VMM-em przy włączonym przełączniku, strona strefy — `docs/komponenty/strefa.md`, „Szybka grafika”); PRZETESTOWANE na hoście (`test_posrednik`, `fuzz_posrednik`, `test_gpu_most`, `fuzz_gpu_most`), w systemie w QEMU (`t_posrednik`: silnik testowy, prośby i odpowiedzi, złośliwe prośby, drugi kontekst gościa, pamięć, zawieszenie) i z wnętrza strefy próbnej (`test-strefa.sh`, tryby 16 i 17). Praca na prawdziwej karcie Intela (Firefox rysuje kartą) — do sprawdzenia przez właściciela na IdeaPadzie (QEMU nie udaje karty Intela). 0.14.8 krok 5: karty AMD (rodzina amdgpu) — ZAIMPLEMENTOWANE, PRZETESTOWANE na hoście (`test_posrednik_amd`, `fuzz_posrednik_amd`, `test_karty`, `test_gpu_most`); na Radeonie sprawdza właściciel (Zephyrus) |
| **Pliki** | `src/posrednik/main.c` (kanał, okno, pamięć wspólna, udostępnianie i zwalnianie buforów), `wysylka.c` (kolejka do klienta, 0.16.5), `prosby.c` (prośby mostu: kopia, sprawdzenie, wykonanie, odpowiedzi), `plot.c` (płoty: kiedy karta skończyła paczkę pracy, zawieszenie), `karta.c` (karta przez węzeł render; co umie karta), `testowy.c` (silnik testowy: karty nie ma), `amd.c` + `amd_cs.c` (rodzina amdgpu, 0.14.8), `posrednik.h` (tabela rodzin: `struct rodzina`); `src/wspolne/k1_posrednik.{h,c}` (format próśb, tabele `K1_POSR_PROSBY` i `K1_POSR_IOCTLE`, sprawdzanie pole po polu, tabela buforów), `k1_posr_amd.{h,c}` (prośby amdgpu, sprawdzanie pole po polu), `k1_karty.{h,c}` (`K1_RODZINY_KART`, `k1_karta_grafiki`), `k1_kom_posrednik.c` (komunikaty); `src/nadzorca/posrednik.c` (pytanie przy starcie, pośrednik strefy), `karta.c` (węzeł render — wspólne z dekoderem filmów), `profile.c` (`KLATKA_POSREDNIK`); Ustawienia `przegladarka.c` (linia o szybkiej grafice) |
| **Przewodnik po całości** | `docs/komponenty/szybka-grafika.md` — od Firefoksa w strefie do płaszczyzny ekranu |
| **Decyzje** | ADR 0049 (pkt 2, 7; plan 0.10.9 T10–T15, S36–S41, S44), ADR 0079 (karty AMD; plan 0.14.8 T12, T13) |

## Cel
Przeglądarka w strefie ma móc rysować kartą graficzną laptopa (płynne przewijanie, WebGL) — a strefa nadal nie dotyka
karty. W strefie działa prawdziwy sterownik karty (Mesa, iris z `intel-virtio`, krok 6) i sam przygotowuje pracę; przez
most do K1 idą tylko proste prośby: utwórz bufor, udostępnij go, wykonaj paczkę pracy, powiedz, kiedy skończona. Mały,
zamknięty w klatce proces K1 sprawdza każdą prośbę pole po polu i dopiero wtedy przekazuje ją karcie. To most
„native context” (T10) — wybrany zamiast mostu na poleceniach rysowania (virgl, Venus: K1 musiałby rozumieć cały język
grafiki) i zamiast oddania karty strefie (VFIO: laptop ma jedną kartę, obraz zostaje u `ekranu`).

## Granica zaufania
Klient (VMM strefy — w nim działa obcy kod przeglądarki i sterownika karty gościa) jest wrogi. Pośrednik:
- przyjmuje komunikaty tylko od UID swojego klienta (VMM swojej strefy; nadzorca i program testowy — UID 0);
- strumień próśb z okna najpierw **kopiuje** do własnej pamięci, dopiero potem go sprawdza (klient może zmieniać okno
  w każdej chwili); do pamięci wspólnej mostu tylko pisze (odpowiedź buduje u siebie i przepisuje co najwyżej tyle
  bajtów, ile gość tam przewidział);
- sprawdza każdą prośbę (`k1_posr_sprawdz`): nagłówek (długość, wyrównanie, miejsce odpowiedzi), rodzaj z tabeli
  `K1_POSR_PROSBY`, każde pole w zakresie, a **żadnego wskaźnika gościa nie używa** — każdy wskaźnik, który czyta
  jądro, buduje sam z pól, które przeszły sprawdzenie (łańcuchy rozszerzeń od nowa, numery zasobów gościa → uchwyty
  karty, a uchwyty nigdy nie wracają do gościa);
- przepuszcza **mniej niż virglrenderer** (wzór, nie biblioteka — T11): bez relokacji (iris używa tylko przypiętych
  adresów), bez płotów gościa (`FENCE_IN`, `FENCE_ARRAY`, `USE_EXTENSIONS` — wskaźniki), bez `SECURE`, bez parametrów
  kontekstu spoza listy (`SSEU`, `PROTECTED_CONTENT` do ustawienia…), bez kontekstu, którego nie da się zablokować
  (`BANNABLE` = 1), bez rozszerzenia bufora `PROTECTED_CONTENT` (`SET_PAT` — od 0.10.11 krok 3 tak, tylko po „regionach”:
  Mesa dodaje je na Meteor / Arrow Lake; indeks ≤ 4, ADR 0051 — uzupełnienie), bez zapytań o liczniki
  wydajności (`PERF_CONFIG`), tylko jeden rejestr do odczytu (zegar karty — jak lista jądra);
- liczy pamięć buforów strefy i odmawia, zanim zapyta kartę (T14).

Kartę od pracy innych stref i ekranu K1 oddziela sama karta: każdy klient węzła render ma własną przestrzeń adresów
karty (pełne PPGTT) i własne rejestry kontekstu. Na karcie bez tego pośrednik nie startuje (`K1_POSR_NIE_*`) — X230
(Ivy Bridge, tylko „aliasing PPGTT”) szybkiej grafiki nie ma (ADR 0049 pkt 7, D8). Sterownik karty w jądrze K1 jest mimo
to w zasięgu sprawdzonych próśb strefy — to ryzyko (RYZYKA R100) i dlatego przełącznik będzie domyślnie wyłączony (D5).

Jeden pośrednik na strefę (Bank nie dzieli go z Ogólną), każdy z własnym UID i cgroup. Awaria pośrednika albo
zawieszenie karty przez kontekst strefy kończy **szybką grafikę tej strefy** — K1, ekran i inne strefy żyją; restartu
nie ma (do następnego otwarcia sesji — T15).

## Uprawnienia
| Proces | UID | seccomp (poza bazą) | Landlock | cgroup i limity | deskryptory |
|---|---|---|---|---|---|
| pytanie przy starcie (wiersz `POSREDNIK`) | 110 | nic; `ioctl` tylko typu DRM (`'d'`) | brak ścieżek | `posrednik`: `K1_POSR_PAMIEC` (768 MiB) + 32 MiB, 1 proces, `RLIMIT_FSIZE` 0, 1024 deskryptory (0.16.5) | fd 3: kanał do nadzorcy, fd 4: węzeł render karty |
| pośrednik strefy *nr* | 410 + *nr* | jak wyżej | brak ścieżek | `posrednik-<nr>`, jak wyżej | fd 3: kanał do klienta, fd 4: węzeł render (silnik testowy: `/dev/null`), amdgpu: fd 5–12 — węzeł render jeszcze raz dla każdego kontekstu gościa; potem okno, pamięć wspólna (zmapowane), płoty partii |

Pośrednik nie ma `open`, `memfd_create` ani `socket`: okno i pamięć wspólną daje mu klient, bufor dla VMM-a to dma-buf
z karty (`PRIME_HANDLE_TO_FD`, ioctl DRM), kopia dma-bufu w kolejce do klienta — `fcntl(F_DUPFD_CLOEXEC)` (baza). Węzeł render otwiera tylko
nadzorca (`karta.c`, wspólne z dekoderem filmów): dekoder filmów — tylko karty **i915**, pośrednik — karty ze znanych
rodzin (**i915** albo **amdgpu**, 0.14.8): od 0.15.5 najpierw karty ekranu (jej bufor idzie na warstwę karty bez kopii
przez PCIe — ADR 0080), potem mocniejszej; dostają go wyłącznie dekoder filmów
i pośrednik grafiki — nigdy ekran, aplikacje ani VMM (skill kons-dev §4 p. 7, ADR 0049 pkt 2). Węższa lista numerów
ioctl w seccomp (dziś: cały typ `'d'`, jak ekran i dekoder filmów) — „opakowanie” z T15 (RYZYKA R100).

## Prośby mostu — jedna tabela (`K1_POSR_PROSBY`, `k1_posrednik.h`)
Układ każdej prośby jest bajt w bajt ten z virglrenderera 1.3.0 (jego pliki i915_proto.h i drm_hw.h, katalog drm), bo
pisze je Mesa w strefie; `_Static_assert` pilnuje rozmiarów i przesunięć, a `src/posrednik/prosby.c` — zgodności
z układami jądra (`i915_drm.h`).

| Prośba | Co robi | Co K1 sprawdza (poza nagłówkiem) | Odpowiedź |
|---|---|---|---|
| `IOCTL` | jeden z prostych ioctl z tabeli `K1_POSR_IOCTLE` | numer z tabeli, długość argumentu = jego rozmiar; pola: zegar karty (jedyny rejestr), tiling ≤ Y, domeny CPU/GTT/WC, `flags` i `pad` struktur jądra = 0 (`pad` prośby mostu — nieczytany, niżej), parametry kontekstu z listy (rozmiar 0, priorytet −1023…0), przestrzeń adresów bez rozszerzeń; numer zasobu gościa → uchwyt karty | `ret` (+ argument, gdy jądro go zapisuje) |
| `GETPARAM` | parametr karty | numer 1…59 | `ret`, wartość (wersja mapowania GTT ≥ 5 → 4, jak virglrenderer) |
| `QUERY` | zapytanie o kartę (topologia, silniki, regiony pamięci…) | rodzaj z listy (bez liczników wydajności), `flags` = 0 (podplastry: silnik rysowania), ≤ 64 KiB | `ret`, długość, dane |
| `GEM_CREATE` | bufor nazwany numerem blob gościa | rozmiar 1 B…512 MiB, blob ≥ 1, pamięć strefy (T14) | — |
| `GEM_CREATE_EXT` | to samo z regionami pamięci | jak wyżej + jedno rozszerzenie „regiony” (1…4, system albo urządzenie), po nim najwyżej „PAT” (indeks 0…4, zarezerwowane = 0; Meteor / Arrow Lake, 0.10.11) | — |
| `KONTEKST` | kontekst karty z parametrami | do 8 parametrów z listy (priorytet, przechwytywanie błędów, `BANNABLE` = 1, odzyskiwalny, przestrzeń adresów, trwałość, silniki 1…8 znanych klas), `ctx_id` = 0, ≤ 64 kontekstów strefy | `ret`, numer kontekstu |
| `EXECBUFFER` | paczka pracy | flagi z listy (silnik, `NO_RELOC`, `HANDLE_LUT`, `BATCH_FIRST`), 1…4096 buforów bez relokacji, flagi bufora z listy (bez `PAD_TO_SIZE`), `rsvd` = 0, wyrównanie potęgą 2; płot wyjścia prosi K1 | `ret` |
| `MMAP_MODE` | jak gość mapuje bufor | tryb GTT…FIXED | — |
| `BUSY` | czy karta pracuje na buforze | zasób | `ret`, zajęty |

Strumień idzie prośba po prośbie. Odmowa jądra (np. `EINVAL` dla nieznanego zasobu w paczce) wraca do gościa w odpowiedzi
(`ret` = errno). **Od 0.15.7 tak samo odmowa K1:** prośba, która nie przejdzie sprawdzenia albo której pośrednik nie wykona
(nic z niej nie zostało zrobione), dostaje w odpowiedzi odmowę jak od jądra (i915: `ret` = `EINVAL`, amdgpu: `−EINVAL`,
w stałej części odpowiedzi, jeśli prośba ją ma i mieści się w obszarze), a strumień idzie dalej; `POSR_WYNIK` b = pierwsza
odmowa (`K1_POSR_BLAD_*`), c = ile zrobiono, log podaje numer polecenia (`polecenie N`). Do 0.15.5 odmowa była ciszą —
a Mesa czeka na każdą prośbę z odpowiedzią, więc Firefox czekał bez końca (IdeaPad, „Uruchamiam…”). Zatrzymuje strumień
tylko zły nagłówek (nie wiadomo, gdzie zaczyna się następna prośba). Po każdej prośbie — wykonanej albo z odmową —
pośrednik wpisuje jej numer (`seqno`) do pamięci wspólnej.

**Pola `pad` próśb mostu (`K1_POSR_PAD`, 0.15.7):** `pad` w strukturach samego mostu (`IOCTL`, `QUERY`, `GEM_CREATE`,
`GEM_CREATE_EXT`, `BUSY`) nie jest czytany — Mesa 26.2.6 buduje te prośby na stosie i go nie ustawia
(`i915_virtio_ccmd.c`), virglrenderer też go nie czyta. K1 żądał tam zera i odrzucał pierwsze zapytanie Firefoksa o kartę.
Pola struktur jądra w prośbie (np. `pad` w argumencie ioctl, regiony pamięci) dalej muszą być zerem — Mesa je zeruje.

## Bufory (T12, T14)
Gość tworzy bufor (`GEM_CREATE`) pod numerem blob; gdy w strefie powstaje z niego zasób virtio-gpu, VMM mówi
`POSR_BLOB` (zasób, blob, rozmiar — musi się zgadzać) i od tej chwili prośby wskazują bufor numerem zasobu.
`POSR_BUFOR` daje VMM-owi bufor jako dma-buf (do odczytu i zapisu; VMM zmapuje go do pamięci gościa jako miejsce pamięci
KVM — **nigdy wykonywalnie**, niezmiennik 1; krok 6) i sposób mapowania (`K1_POSR_MAPA_*`). `POSR_ZWOLNIJ` — zasób
odchodzi, uchwyt karty też. Wszystkie bufory strefy razem najwyżej `K1_POSR_PAMIEC` (768 MiB; liczone przed
utworzeniem — `K1_POSR_BLAD_PAMIEC`, gość dostaje błąd prośby, Firefox wraca do rysowania procesorem). Bufory liczą się
do cgroup procesu, który je wypełnia (`mm/shmem.c`): pośrednika, gdy kartę z nimi wiąże, VMM-a, gdy gość pisze przez
mapowanie. Rozdzielacz pamięci (ADR 0044) dolicza pamięć pośrednika do strefy (`posrednik_pamiec_mib`). Jądro przy
braku pamięci zabija pośrednika strefy przed usługą K1 (`oom_score_adj` jak VMM w tle). Bufory utworzone, ale nigdy
nieprzypięte (do `K1_POSR_CZEKAJACE_MAKS` = 512), żyją do końca pośrednika — ograniczone limitem pamięci.

## Płoty i zawieszenie (T15, S39)
Każda paczka pracy daje płot wyjścia (sync_file jądra); pośrednik trzyma ostatni każdej osi (1 + silnik paczki, jak
`drm_timeline` virglrenderera). `POSR_PLOT` (oś, numer) — odpowiedź `POSR_PLOT_GOTOWY`, gdy ostatnia paczka tej osi się
skończy (pusta oś: od razu). Od 0.16.5 (raport GPU K2, S3) płot jest **przenoszony** do czekających (jak
`drm_timeline` — nie kopiowany), a odpowiedzi jednej osi idą **w kolejności pytań**: jądro gościa bierze odpowiedź za
wszystkie wcześniejsze płoty tej osi, więc pytanie bez nowej paczki czeka za poprzednimi (kolejka osi; `poll` tylko na
pierwszym płocie każdej osi). Więcej niż `K1_POSR_PLOTY_MAKS` (256) pytań naraz: pośrednik czeka na najstarszy płot (gość
i tak na niego czeka) — dawniej kończył się. amdgpu: gdy syncobja nie da się wydać jako sync_file (brak deskryptora),
pośrednik czeka na paczkę na miejscu (`SYNCOBJ_WAIT`), żeby jej płot nie przyszedł za wcześnie. Gdy płot się skończy, pośrednik pyta kartę, czy kontekst tej paczki był winny resetu
(`GET_RESET_STATS`: `batch_active`); i915 przy zawieszeniu resetuje sam silnik, oznacza winny kontekst i go blokuje
(`gt/intel_reset.c`), więc następna paczka dostaje `EIO`. Jedno i drugie = **zawieszenie**: bit kontekstu w
`banned_ctx_mask` pamięci wspólnej, pośrednik kończy się kodem `K1_POSR_KONIEC_ZAWIESZENIE` (3), nadzorca loguje powód
„kontekst strefy zawiesił kartę — koniec szybkiej grafiki tej strefy”. Obrazu ekranu reset silnika nie dotyka (S39 —
sprawdza właściciel na sprzęcie).

## Kanał do klienta (0.16.5, raport GPU K1, W2)
Gniazdo do VMM-a ma ograniczony bufor, a VMM nie zawsze czyta od razu. Komunikat, którego gniazdo nie przyjęło
(`EAGAIN`), czeka w kolejce pośrednika (`wysylka.c`, 1024 miejsca, po kolei; dma-buf — kopia deskryptora) i idzie przy
`POLLOUT`; pełna kolejka — pośrednik czeka na klienta. Nic nie ginie (dawniej: wpis w logu i komunikat wyrzucony — zgubione
`POSR_PLOT_GOTOWY` zostawiało Mesę w strefie czekającą bez końca). Pośrednik czyta do 16 komunikatów na obrót pętli.
VMM (`gpu_lacze.c`, `do_posrednika`) przy pełnym gnieździe czeka na miejsce do 10 s i w tym czasie czyta pośrednika
(odpowiedzi płotów od razu oddaje gościowi) — dawniej uznawał to za koniec pośrednika. Słowa pamięci wspólnej, które gość
czyta w trakcie (seqno, `banned_ctx_mask`, `async_error` amdgpu), pośrednik pisze jednym zapisem atomowym
(`posr_zapisz32_naraz`, `release` — odpowiedź przed numerem). Na końcu log podaje liczby: czekania na miejsce, najwięcej
w kolejce, płoty bez miejsca.

## Przebieg
**Pytanie przy starcie** (nadzorca `posrednik.c`): bez węzła render i915 od razu „brak karty”. Z węzłem — 4 s po starcie
pulpitu (sekundę po dekoderze filmów) nadzorca uruchamia pośrednika `POSREDNIK` (argument 0), ten sprawdza kartę
(`karta.c`: sterownik i915, pełne PPGTT, izolacja kontekstów, przypięte adresy, płoty wyjścia), odpowiada `POSR_UMIE`
i kończy. Nadzorca podaje wynik Ustawieniom (`POSR_KARTA`); pośrednik zakończony bez odpowiedzi → stan „błąd” z kodem.

**Pośrednik strefy** (`posrednik_dla_strefy`): nadzorca uruchamia go dla strefy *nr* (karta: tylko gdy pytanie dało
„umie”), klient dostaje drugi koniec kanału. Od kroku 6 razem z VMM-em strefy, gdy jej sesja ma włączony przełącznik
„Szybka grafika” (VMM: fd 10), koniec z VMM-em (`posrednik_strefa_koniec`); prosi o niego też program testowy
(`TEST_POSREDNIK`; strefa próbna w trybach 16 i 17 — silnik testowy). Pośrednik kończy się, gdy klient zamknie kanał
(bufory wracają do karty z zamknięciem węzła render).

**Konteksty gościa** (krok 6): każdy proces strefy, który otworzy kartę (Firefox: test GL przy starcie, proces GPU; Mesa:
jeden kontekst virtio-gpu na otwarcie), to po stronie gościa osobny kontekst — VMM numeruje je 1…`K1_POSR_GOSCIE` (8).
Każdy ma swoją pamięć wspólną mostu (`POSR_WSPOLNA` obiekt = kontekst gościa), swoje numery blobów (każdy proces liczy od 1),
swoje osie płotów; strumień próśb mówi, którego jest (`POSR_PROSBY` obiekt). Konteksty i przestrzenie adresów karty
pamiętają, który kontekst gościa je utworzył; `POSR_GOSC_KONIEC` (proces zamknął kartę) niszczy je, zamyka jego bufory
bez numeru zasobu i jego płoty (czekające — od razu „gotowe”), odmapowuje jego pamięć wspólną. Zasoby są strefy (numeruje
je jądro gościa dla całego urządzenia) — zostają do `POSR_ZWOLNIJ`.

1. Pośrednik → klient: `POSR_UMIE` (czy karta oddziela strefy; numer karty i wersja sterownika — VMM poda je gościowi
   w zbiorze możliwości DRM virtio-gpu, krok 6). Karta, która nie oddziela — pośrednik kończy się zaraz po nim.
2. Klient → pośrednik: `POSR_OKNO` + memfd dokładnie `K1_POSR_OKNO` (1 MiB) i dla każdego kontekstu gościa
   `POSR_WSPOLNA` + memfd pamięci wspólnej mostu (jego blob 0, 4 KiB…1 MiB) — wszystkie z pieczęciami „bez zmniejszania
   i powiększania”.
3. `POSR_PROSBY` (kontekst gościa, długość strumienia w oknie) → `POSR_WYNIK` (c = ile zrobiono); odpowiedzi w pamięci
   wspólnej tego kontekstu.
4. `POSR_BLOB`, `POSR_BUFOR` (→ `POSR_DMABUF` + dma-buf), `POSR_ZWOLNIJ`, `POSR_PLOT` (→ `POSR_PLOT_GOTOWY`),
   `POSR_GOSC_KONIEC`.
Komunikat, który nie przejdzie sprawdzenia, jest odrzucany bez odpowiedzi (liczony w logu, najwyżej linia na 100).

## Komunikaty
| Typ | Kierunek | Pola |
|---|---|---|
| `POSR_OKNO` | klient → posrednik | wszystko 0; + memfd okna |
| `POSR_WSPOLNA` | klient → posrednik | obiekt = kontekst gościa 1…8 (krok 6), a = rozmiar 4096…1 MiB (wielokrotność 4096); + memfd pamięci wspólnej |
| `POSR_PROSBY` | klient → posrednik | obiekt = kontekst gościa, a = długość strumienia 16 B…1 MiB (wielokrotność 4) |
| `POSR_BLOB` | klient → posrednik | obiekt = zasób 1…16383, a = blob ≥ 1 (numer kontekstu gościa d), b, c = rozmiar 1 B…512 MiB, d = kontekst gościa |
| `POSR_BUFOR` | klient → posrednik | obiekt = zasób |
| `POSR_ZWOLNIJ` | klient → posrednik | obiekt = zasób |
| `POSR_PLOT` | klient → posrednik | obiekt = oś 0…64, a, b = numer płotu, c = kontekst gościa (jego osie) |
| `POSR_GOSC_KONIEC` | klient → posrednik | obiekt = kontekst gościa, reszta 0 — proces strefy zamknął kartę (odpowiedź `POSR_WYNIK`) |
| `POSR_UMIE` | posrednik → klient | a = `K1_POSR_KARTA_BRAK`/`NIE`/`UMIE`, b = powód (`K1_POSR_NIE_*`, tylko NIE) albo rodzina karty (`K1_POSR_RODZINA_I915` 1 / `_AMDGPU` 2, tylko UMIE; 0.14.8), c = numer karty PCI, d = rewizja, e = wersja sterownika (c–e tylko UMIE) |
| `POSR_AMD` | posrednik → klient | tylko amdgpu, zaraz po `POSR_UMIE`: a = górne 32 bity adresów 32-bitowych karty (`address32_hi` do capsetu), reszta 0 (0.14.8, ADR 0079) |
| `POSR_WYNIK` | posrednik → klient | obiekt = zasób albo 0, a = typ prośby, b = 0 albo `K1_POSR_BLAD_*`, c = ile próśb zrobiono (`POSR_PROSBY`) |
| `POSR_DMABUF` | posrednik → klient | obiekt = zasób, a = `K1_POSR_MAPA_*`, b, c = rozmiar; + dma-buf |
| `POSR_PLOT_GOTOWY` | posrednik → klient | obiekt = oś, a, b = numer płotu, c = kontekst gościa |
| `POSR_KARTA` | nadzorca → Ustawienia (fd 4) | a = `K1_POSR_KARTA_*` (też `SPRAWDZA`, `BLAD`), b = kod (NIE: powód; BLAD: kod wyjścia albo 128 + sygnał) |
| `TEST_POSREDNIK` | program testowy → nadzorca | a = strefa, b = 0 karta / 1 silnik testowy → `TEST_GNIAZDO` + kanał klienta |

## Karty AMD (0.14.8 krok 5, ADR 0079)
**Rodziny kart — jedna tabela.** `K1_RODZINY_KART` (`k1_karty.h`): rodzina, sterownik w sysfs, siła. Pośrednik wybiera
swoją rodzinę po nazwie sterownika (`DRM_IOCTL_VERSION`); `struct rodzina` (`posrednik.h`) mówi, co jest inne: długość
nagłówka pamięci wspólnej (i915 16 B, amdgpu 88 B), sprawdzenie i wykonanie próśb, koniec kontekstu gościa, zwolnienie
zasobu, winny kontekst, zawieszenie. Okno, pamięć wspólna, tabela buforów, dma-bufy i płoty są wspólne.

**Która karta.** Nadzorca (`karta.c`, czysta reguła `k1_karta_grafiki`) bierze kartę ze znanej rodziny: silniejszą
(amdgpu przed i915), potem z większą własną pamięcią (`mem_info_vram_total` — Radeon osobny przed Radeonem procesora),
potem niższy numer. Zephyrus: RX 6700S.

**Izolacja.** amdgpu daje każdemu otwarciu węzła render osobną przestrzeń adresów karty (VM), a radeonsi sam wybiera
adresy buforów — więc pośrednik strefy dostaje węzeł 9 razy: fd 4 (bufory, z których robi dma-bufy) i fd 5–12 — po
jednym na kontekst gościa. Bufor powstaje w pliku kontekstu gościa (`GEM_CREATE`), przechodzi do fd 4 (PRIME) i tam żyje;
uchwyty w plikach kontekstów gości powstają na żądanie (mapowanie, paczka). Bez tych plików — `K1_POSR_NIE_PLIKI`.
Warunki startu: amdgpu 3.40 lub nowszy, `ACCEL_WORKING`, `DEV_INFO`.

**Prośby (`k1_posr_amd.h`, układ bajt w bajt z virglrenderera 1.3.0 `amdgpu_virtio_proto.h` = Mesa 26.2.6):**

| Prośba | Co robi | Co K1 sprawdza (poza nagłówkiem) | Odpowiedź |
|---|---|---|---|
| `QUERY_INFO` | zapytanie o kartę | rodzaj z listy `K1_POSR_AMD_ZAPYTANIA` (20), argumenty zapytania (rejestry: 1…128, długość = 4 × liczba), odpowiedź 1 B…64 KiB | `ret`, dane |
| `GEM_NEW` | bufor nazwany numerem blob | rozmiar 1 B…512 MiB, wyrównanie potęgą 2 do 1 GiB, domeny GTT/VRAM (albo sama OA ≤ 16 B), flagi z białej listy — bez `VM_ALWAYS_VALID`, `ENCRYPTED`, `CP_MQD`, `PREEMPTIBLE`, `COHERENT`, `UNCACHED`; pamięć strefy | — (błąd: `async_error` + 1) |
| `BO_VA_OP` | mapowanie bufora w przestrzeni adresów kontekstu gościa | operacja 1…4, flagi z listy, adres, przesunięcie, długość w stronach 4 KiB; zakres rzadki (PRT) tylko bez zasobu; bufor już zwolniony przez strefę — `−EINVAL` bez `async_error` (0.16.5, jak virglrenderer) | `ret` |
| `CS_SUBMIT` | paczka pracy | kontekst tego kontekstu gościa, oś 1…64, do 128 kawałków w granicach prośby (0.16.5; jak virglrenderer): IB (32 B, do 16; GFX, obliczenia, SDMA; instancja 0), lista buforów (jedna, do 4096 — także pusta, 0.16.5; priorytet ≤ 32), płot użytkownika (zasób), zależności (wielokrotność 24 B, razem do 64); co najmniej jeden IB; kawałki składa pośrednik, płot wyjścia (syncobj → sync_file) — on sam | `ret` |
| `SET_METADATA` | metadane bufora (tiling) | zasób, metadane do 256 B (wielokrotność 4) | `ret` |
| `BO_QUERY_INFO` | o buforze | zasób | `ret`, 312 B (rozmiar, domeny, flagi, metadane) |
| `CREATE_CTX` | kontekst karty albo jego koniec | priorytet −1023…0; koniec — tylko kontekst tego kontekstu gościa | `ret`, numer kontekstu |

Kolejki użytkownika (prośby 8–10, `AMD_USERQ`) — odmowa. Odmowa jądra wraca w `ret` (od 0.18.0 też w logu, same liczby,
wiersz na 100: „jądro odmówiło: polecenie N, błąd E”), a przy prośbach bez odpowiedzi —
`async_error` (radeonsi traktuje kontekst jak utracony i robi nowy). Zawieszenie: `CS` z `ECANCELED` i stan kontekstu
„winny” (`AMDGPU_CTX_OP_QUERY_STATE2`) = koniec pośrednika kodem 3, jak i915. Uwaga: amdgpu przy zawieszeniu potrafi
zresetować całą kartę (RYZYKA R128). VMM podaje gościowi capset 592 B z `context_type` 2 (`most_amd`).

## Ustawienia → Przeglądarka
Druga cicha linia pod listą sesji (pod linią o filmach): „Karta graficzna tego komputera obsługuje szybką grafikę.”,
„Ten komputer nie obsługuje szybkiej grafiki: karta nie oddziela pracy stref.” (X230), „Ten komputer nie obsługuje
szybkiej grafiki.” (maszyna wirtualna, inna karta), „Pośrednik grafiki nie uruchomił się (kod N). Strony rysuje procesor.”
albo, przez pierwsze sekundy po starcie, „Sprawdzam, czy karta graficzna obsługuje szybką grafikę…”. Przy karcie, która
„umie”, każda sesja ma przełącznik „Szybka grafika i filmy” (od kroku 6; aplikacje ze Sklepu — Ustawienia → Aplikacje) —
opis w `docs/komponenty/szybka-grafika.md`, „Przełącznik i ustawienia”.

## Silnik testowy (S44)
QEMU nie udaje karty Intela, więc drogę pośrednika (okno, pamięć wspólna, sprawdzanie, odpowiedzi, pamięć, koniec po
zawieszeniu) testuje `testowy.c`: odpowiada jak karta Skylake, która oddziela strefy; bufor to tylko numer, a „pamięć
karty” to jeden rzadki memfd od nadzorcy (512 MiB, na fd 4 zamiast węzła render) — `POSR_BUFOR` daje go jako każdy bufor
(krok 6: VMM strefy próbnej mapuje go jak dma-buf, gość pisze i czyta „swój bufor”); paczka nie daje płotu, a paczka
o długości `K1_POSR_TEST_ZAWIESZENIE` „zawiesza kartę” (`EIO`). Wybiera go nadzorca tylko na prośbę programu testowego
(`TEST_POSREDNIK` b = 1, strefa próbna w trybach 16 i 17 — kanał testowy i strefa próbna są tylko w obrazie testowym),
nigdy dla sesji przeglądarki: niczego nie rysuje, więc i tak nie zastąpiłby karty.

## Pomiar (0.10.11 krok 1)
Od 0.10.11 krok 2 (ADR 0051) dma-buf bufora (`POSR_BUFOR`) VMM bierze też, gdy strefa pokaże bufor jako swój wyświetlacz
(`SET_SCANOUT_BLOB`) — i podaje go ekranowi K1 (nigdy strefie); pośrednik nie robi nic nowego. VMM mierzy każdą prośbę mostu (`POSR_PROSBY`) tam i z powrotem i liczy rodzaje mapowań buforów (`POSR_DMABUF` a: WB,
UC, WC) — wiersz `pomiar VMM` co 10 s (`docs/komponenty/strefa.md`, „Pomiar drogi obrazu”). Pośrednik sam nic nie loguje
więcej.

## Testy
| Test | Rodzaj |
|---|---|
| host `test_posrednik`: każda prośba, jak pisze ją Mesa, przechodzi; każde pole poza listą (relokacje, płoty gościa, wskaźniki w rozszerzeniach, ioctl i parametry spoza listy, inny rejestr, zapytania o wydajność, `BANNABLE` 0, nieznane klasy silników), złe długości, odpowiedź, która się nie mieści — odmowa; „PAT” po „regionach” przyjęty, „PAT” bez nich, z indeksem ponad 4, z polami zarezerwowanymi albo ucięty — odmowa; odczyt `PROTECTED_CONTENT` kontekstu przyjęty, ustawienie — odmowa; każdy ucięty kawałek prośby odrzucony bez czytania poza nim; prośby ze śmieciami tam, gdzie Mesa ich nie ustawia (`pad` mostu, wartość `GETPARAM`), przechodzą (0.15.7); tabela buforów (blob, zasób, rozmiar, pamięć strefy, limit czekających); komunikaty `POSR_*`, `TEST_POSREDNIK` | jednostkowy / negatywny |
| `fuzz_posrednik` (strumień próśb + rozmiar miejsca na odpowiedzi) | fuzzing |
| host `test_plot` (0.16.5): płoty prawdziwego `plot.c` (płot = rura): odpowiedzi jednej osi w kolejności pytań, choć późniejsza paczka skończyła pierwsza; pytanie bez paczki czeka za poprzednimi; osie gości osobno; płot przeniesiony, nie skopiowany, zamknięty po odpowiedzi; zastąpiony płot zamknięty; koniec gościa odpowiada wszystkim; zawieszenie; 257 pytań przy 256 miejscach — czeka na najstarszy, nie kończy się | jednostkowy / negatywny |
| host `test_posrednik_amd` (0.14.8): każda prośba amdgpu, jak pisze ją Mesa (radeonsi), przechodzi; zapytania spoza listy, flagi bufora spoza listy (`VM_ALWAYS_VALID`, `ENCRYPTED`), domena OA z inną, adresy poza stronami, PRT z buforem, kawałki paczki poza prośbą, nieznane kawałki, za dużo IB i zależności (razem), metadane za długie, priorytet ponad normalny, kolejki użytkownika (8–10), druga lista buforów, pół wpisu listy — odmowa; pusta lista buforów przyjęta (0.16.5); każdy ucięty kawałek prośby odrzucony; `address32_hi` jak libdrm | jednostkowy / negatywny |
| `fuzz_posrednik_amd` (strumień próśb amdgpu + rozmiar miejsca na odpowiedzi) | fuzzing |
| host `test_karty` (0.14.8): karta szybkiej grafiki — Radeon przed kartą w procesorze i przed Intelem, nieznany sterownik nigdy | jednostkowy |
| w systemie `t_posrednik` (QEMU): bez karty Intela nadzorca nie daje pośrednika z kartą; silnik testowy strefy próbnej: `POSR_UMIE`, klatka (UID 411, cgroup `posrednik-1`, seccomp, tylko przekazane deskryptory), okno złej wielkości odrzucone, strumień trzech próśb z odpowiedziami w pamięci wspólnej, bufor → zasób, paczka pracy, płot; relokacje, ioctl spoza listy, płot gościa, wskaźnik w rozszerzeniu, ucięty strumień — odrzucone; nieznany zasób w paczce → `EINVAL` dla gościa; komunikaty poza zakresem — odrzucone, pośrednik żyje; odrzucona prośba gościa dostaje odmowę (`EINVAL`), nie ciszę (0.15.7, `test-strefa`); bufory ponad limit — odmowa; „zawieszenie karty” kończy pośrednika, kontekst zablokowany, ekran i nadzorca żyją | funkcjonalny / negatywny |
| w systemie `t_proby`: próby w klatkach `posrednik` i `posrednik-1`…`posrednik-5` | negatywny |
| `test-m4` (QEMU): Ustawienia → Przeglądarka — linia „nie obsługuje szybkiej grafiki” (stan 1 w logu) | funkcjonalny |
| sprzęt (właściciel, obraz USB z PR-a): linia w Ustawieniach na IdeaPadzie („obsługuje”) i X230 („nie oddziela pracy stref”) | ręczny |
