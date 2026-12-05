# Komponent: Raptor Bridge (most strefy do świata przez K1)

| | |
|---|---|
| **Status** | ZAIMPLEMENTOWANE (0.10.0 krok 2, ADR 0043; strefa pobierania — 0.10.5 krok 2, ADR 0046; UDP — 0.14.0 krok 4, ADR 0071); PRZETESTOWANE (0.10.5 krok 5; UDP — 0.14.0 krok 4, `test-most.sh`): na hoście (`test_lacznik`, `fuzz_lacznik`, `fuzz_virtq`, `fuzz_vsock` — cała droga pakietu ze stanem połączeń), w QEMU **w strefie** (`scripts/test-most.sh`: prawdziwe bajty przez cały most do serwera na „routerze”, także w emulacji bez KVM) |
| **Części** | przekaźnik `src/strefa/przekaznik/main.c` (w strefie; od 0.14.0 krok 3 też HTTP CONNECT — `http.c`; od kroku 4 UDP z karty `k1udp` — `udp.c`, `pakiety.c`) · vsock `src/strefa/vsock.c` · łącznik `src/strefa/lacznik.c` (protokoły, czyste) + `src/strefa/polaczenia.c` (stan połączeń) · nadzorca `src/nadzorca/strefy_siec.c` (zasada D3, gniazda) · reguła D3 `k1_siec_dla_strefy` (`src/wspolne/k1_siec.c`) |
| **Decyzje** | ADR 0071 (UDP: zgoda „rozmowy”, karta `k1udp`, port UDP VMM-a), ADR 0043 (łącznik w VMM, gniazda tylko u nadzorcy), ADR 0039 (sieć: IPv4, gniazdo otwiera nadzorca), D3 planu 0.10.0 (internet i router, bez reszty sieci domowej), D9 planu 0.10.5 (nazwa) |

## W skrócie
Strefa — mikro-maszyna z przeglądarką, aplikacją ze Sklepu albo z pobieraniem aktualizacji — **nie ma karty sieciowej**.
Jedyna jej droga do internetu to Raptor Bridge: program w strefie mówi „połącz mnie z taką stroną”, a K1 sprawdza, czy
wolno, sam otwiera połączenie i przenosi bajty w obie strony. Strefa nigdy nie dotyka sieci domowej (drukarki, routera
poza nim samym, innych komputerów) i nie widzi, co K1 robi dalej. K1 nie czyta treści (i tak zaszyfrowane HTTPS) — patrzy
tylko, **dokąd** strefa chce się połączyć. Każda część mostu zakłada, że strefa może być wroga: zły pakiet kończy tylko tę
jedną maszynę albo jedno połączenie, nigdy K1.

Raptor Bridge to **tylko sieć** (TCP przez SOCKS5 albo HTTP CONNECT, nazwy DNS, UDP rozmów). Grafika strefy idzie inną
drogą — virtio-gpu i pośrednikiem grafiki (`docs/komponenty/szybka-grafika.md`); pliki — portem plików vsock 3
(`docs/komponenty/strefa.md`, „Droga plików”).

## Części i kto co robi
| Część | Gdzie działa | Zadanie | Czego nie umie (celowo) |
|---|---|---|---|
| **przekaźnik** (`src/strefa/przekaznik/`) | w strefie, nasz program statyczny | SOCKS5 na 127.0.0.1:1080, HTTP CONNECT na 1081 (`http.c`), UDP z karty `k1udp` (`udp.c`, `pakiety.c`); jedno połączenie vsock na każde połączenie programu | nie zna sieci, nie rozwiązuje nazw, nie czyta bajtów — tylko je przenosi |
| **vsock** (`src/strefa/vsock.c`) | VMM strefy (UID 300 + nr) | urządzenie virtio-vsock: pakiety, porty 1–4, kredyt, kolejka odmów | nic poza STREAM; port bez połączenia → RST |
| **łącznik** (`src/strefa/lacznik.c`, czysty) | VMM | rozbiór SOCKS5 i odpowiedzi DNS, cel według zgód wiersza strefy (`lacznik_cel`) | nie otwiera gniazd |
| **stan połączeń** (`src/strefa/polaczenia.c`) | VMM | 128 miejsc, stan każdego, dwa bufory po 64 KiB, gniazda od nadzorcy | — |
| **UDP** (`src/strefa/udp.c`) | VMM | przepływy rozmów (32), limity | tylko ze zgodą `ROZMOWY` |
| **nadzorca** (`src/nadzorca/strefy_siec.c`) | root | zgoda wiersza, reguła D3 (`k1_siec_dla_strefy`, `src/wspolne/k1_siec.c`), limit 400/10 s, `socket()` + `connect()` | jedyny, kto otwiera gniazda sieciowe (ADR 0039) |

**Wątki VMM-a:** pakiety gościa (kolejki virtio-vsock) obsługuje wątek powiadomień (`powiadomienia.c`, `KVM_IOEVENTFD` —
procesor gościa nie wychodzi z KVM), gniazda i kanał do nadzorcy (fd 7) — główny wątek (`pol_deskryptory`,
`pol_obsluz`); obie strony pod jednym zamkiem `mz.zamek`. Bajty do gościa idą, gdy gość da bufory odbioru (`vsock_wyslij`).

## Jedno połączenie krok po kroku (stany w `polaczenia.c`)
| Stan | Co się dzieje | Wyjście |
|---|---|---|
| `WOLNE` | miejsce czeka; fd −1 | gość: `REQUEST` na port 2 → VMM: `RESPONSE` (z kredytem) → `POWITANIE` |
| `POWITANIE` | łącznik czeka na powitanie SOCKS5 (wersja 5, metoda „bez hasła”) | odpowiedź „metoda 0” → `PROSBA`; złe bajty → „żadna metoda” (0xFF) i koniec |
| `PROSBA` | czeka na `CONNECT` z adresem IPv4 albo nazwą | adres → `NADZORCA`; nazwa → `NAZWA`; cel poza zgodami wiersza → SOCKS 2; inne polecenie niż CONNECT → 7, inny typ adresu → 8; koniec |
| `NAZWA` | pytanie DNS (rekord A) gniazdem UDP od nadzorcy do serwera DNS z DHCP; 2 próby po 2,5 s | adres → `NADZORCA`; brak → SOCKS 4 („brak hosta”), koniec |
| `NADZORCA` | `STREFA_POLACZ` (obiekt = numer miejsca) czeka na `STREFA_GNIAZDO` albo `STREFA_ODMOWA` | gniazdo → `LACZENIE`; odmowa → SOCKS 2 (D3, brak zgody), 3 (brak sieci), 1 (limit, błąd); koniec |
| `LACZENIE` | nieblokujące `connect` u nadzorcy, VMM czeka na `POLLOUT` i `SO_ERROR` | sukces → SOCKS „0” → `JEST`; serwer odmówił → 5, inny błąd → 4; koniec |
| `JEST` | bajty w obie strony, ile pozwala kredyt i bufory | półzamknięcia, błąd, RST gościa → `KONIEC` / `WOLNE` |
| `KONIEC` | gość dostał `SHUTDOWN`; bajty od gościa nikt już nie bierze (kredyt wraca) | gość: RST albo `SHUTDOWN` w obie strony → `WOLNE` (gniazdo zamknięte) |

Odpowiedź nadzorcy dla miejsca, które w międzyczasie się zwolniło, jest zamykana (flaga `czeka_nadzorce` trzyma miejsce,
dopóki nie przyjdzie — numer nie trafi do nowego połączenia za wcześnie).

## Kredyt vsock (virtio 1.2, §5.10.6.3)
Każda strona mówi, ile ma miejsca na bajty drugiej (`buf_alloc`) i ile już z nich przekazała dalej (`fwd_cnt`). Wolno
wysłać najwyżej `buf_alloc − (wysłane − fwd_cnt)`. VMM ogłasza 64 KiB na połączenie (`POL_BUFOR`) i **liczy**: gość, który
wyśle więcej, niż mu ogłoszono, jest wrogi — maszyna kończy się. VMM sam nie wysyła ponad kredyt gościa; gdy kredyt się
kończy, bajty czekają w buforze połączenia, a gniazdo nie jest czytane (`POLLIN` wyłączony) — TCP spowalnia serwer sam.
Aktualizacja kredytu (`CREDIT_UPDATE`) i odpowiedź na połączenie to **stan miejsca**, nie pakiet w kolejce: nagłówek
z bieżącym kredytem robi się w chwili wysyłki, więc nic nie ginie pod obciążeniem (0.10.5 krok 5).

## Droga bajtu
```
 STREFA (mikro-maszyna, wroga)                     K1: VMM tej strefy (klatka, własny UID)            K1: nadzorca (root)
 ┌───────────────────────────┐                     ┌──────────────────────────────────────┐          ┌──────────────────┐
 │ Firefox / curl            │                     │ vsock.c  — pakiety, kredyt, porty    │          │ strefy_siec.c    │
 │   │ SOCKS5 127.0.0.1:1080 │                     │   │                                  │          │  reguła D3,      │
 │ przekaźnik ──────────────────── vsock, port 2 ──► polaczenia.c — stan każdego połączenia │ fd 7     │  limit 400/10 s, │
 │  (jedno połączenie vsock  │  (virtio-vsock,     │   │  lacznik.c — SOCKS5, DNS (czyste) ├─────────►│  socket()+connect│
 │   na każde połączenie)    │   kolejki w pamięci │   │                                  │ POLACZ   │                  │
 └───────────────────────────┘   gościa)           │   ◄── gniazdo TCP / UDP (DNS) ──────────────────┤ GNIAZDO / ODMOWA │
                                                   │   bajty ⇄ gniazdo ⇄ internet         │          └──────────────────┘
                                                   └──────────────────────────────────────┘
```
1. Program w strefie łączy się z przekaźnikiem (127.0.0.1:1080, SOCKS5 — Firefox ma to w zablokowanych ustawieniach,
   `strefy/przegladarka/k1.js`; curl — `--socks5-hostname`). Od 0.14.0 krok 3 (ADR 0070) także **HTTP CONNECT na
   127.0.0.1:1081** — instalator Discorda zna tylko proxy HTTP: przekaźnik czyta `CONNECT host:port HTTP/1.x`
   (`przekaznik/http.c`, czysty) i wysyła do VMM-a **to samo zapytanie SOCKS5**, które wysłałby program; po odpowiedzi
   łącznika mówi klientowi „200 Connection established” (albo 502; zwykłe `GET http://…` — 400). Strona K1 bez zmian.
2. Przekaźnik otwiera **jedno połączenie vsock** do VMM (port 2) na każde połączenie programu i przepycha bajty w obie strony,
   bez czytania ich. Łączy się bez czekania (od 0.10.5 krok 5).
3. VMM (`vsock.c`) przyjmuje połączenie w jednym ze 128 miejsc (`polaczenia.c`), każde z kredytem 64 KiB w obie strony.
4. Łącznik (`lacznik.c`) czyta SOCKS5: tylko CONNECT, adres IPv4 albo nazwa. Nazwę zamienia na adres sam (DNS, rekord A)
   przez gniazdo UDP od nadzorcy do serwera DNS z DHCP. Co wolno, mówią **zgody wiersza strefy** (od 0.14.0 krok 1, ADR 0066;
   `lacznik_cel`): `INTERNET` — każda nazwa i adres; `HOSTY` (strefa pobierania) — tylko nazwy z `K1_HOSTY_POBIERANIA` na
   porcie 443 i `pobrane.k1:1` — koniec pary do programu zapisującego (`K1_STREFA_POBRANE`); bez żadnej — nic (SOCKS 2).
5. VMM prosi nadzorcę (`STREFA_POLACZ` na fd 7) o gniazdo TCP do adresu i portu. Nadzorca sprawdza najpierw zgodę wiersza
   (bez `INTERNET` i `HOSTY` — `K1_STREFA_ODM_ZGODA`, także dla DNS), potem **regułę D3** (internet
   i router — nigdy reszta sieci domowej, pętla zwrotna, adresy specjalne), limit 400 połączeń na 10 s, otwiera gniazdo
   (nieblokujące `connect`) i oddaje deskryptor (`STREFA_GNIAZDO`) albo powód odmowy (`STREFA_ODMOWA`).
6. Gdy połączenie TCP dojdzie, łącznik odpowiada SOCKS5 „0” i od tej chwili tylko przenosi bajty: od gościa do gniazda
   i od gniazda do gościa, ile pozwala kredyt.
7. Koniec: serwer kończy wysyłanie → gość dostaje `SHUTDOWN` tylko „wysyłanie” (półzamknięcie — gość może dalej wysyłać);
   błąd gniazda albo odmowa → `SHUTDOWN` w obie strony; gość zamyka → miejsce wolne, gniazdo zamknięte.

## UDP — rozmowy głosowe (0.14.0 krok 4, ADR 0071)
Rozmowa Discorda wysyła dźwięk datagramami UDP prosto do serwera głosu i nie zna żadnego proxy. Dlatego strefa, której
wiersz ma zgodę **`ROZMOWY`** (Discord; strefa próbna w testach), dostaje jedną kartę sieciową — **`k1udp`** (TUN, adres
100.64.0.2/32, trasa domyślna) — za którą nie ma żadnej sieci, tylko przekaźnik:
```
 program w strefie ── gniazdo UDP ──► karta k1udp ──► przekaźnik (udp.c) ── vsock, port 4 ──► VMM udp.c ── STREFA_POLACZ c=UDP ─► nadzorca
   ◄── pakiet IPv4/UDP (odpowiedź) ◄──      │ TCP, inne protokoły: ICMP „zabronione” od razu      ◄── gniazdo UDP połączone z adresem (D3) ◄─┘
```
1. `gosc` (`rozmowy.c`) zakłada kartę przy `k1.rozmowy=1` (linia od VMM-a z wiersza) i daje jej deskryptor przekaźnikowi
   (fd 3, argument „udp”).
2. Przekaźnik czyta pakiety karty (`pakiety.c`, czyste): **UDP** → ramka `DANE` (`k1_udp_strefy.h`: typ, długość, adres,
   port, port strefy; datagram 1…1472 B) na jednym połączeniu vsock do portu 4; **TCP i reszta** → ICMP typ 3, kod 13
   („communication administratively prohibited”) z powrotem do strefy — program dostaje `EHOSTUNREACH` od razu; fragmenty,
   multicast, rozgłoszenia, złe pakiety — odrzucone. Odpowiedzi (`DANE` od K1) → pakiety IPv4/UDP z sumami kontrolnymi,
   `ODMOWA` → ICMP. Pełny bufor do VMM-a: karta czeka w jądrze strefy (w przekaźniku nic nie ginie).
3. VMM (`udp.c`) przyjmuje połączenie portu 4 tylko ze zgodą `ROZMOWY` (inaczej RST). **Przepływ** = (port strefy, adres,
   port); pierwszy datagram przepływu prosi nadzorcę o gniazdo (`STREFA_POLACZ` c = `K1_STREFA_UDP`, obiekt = przepływ
   1…32) i czeka z najwyżej 4 datagramami; odmowa → ramka `ODMOWA`.
4. Nadzorca: zgoda `ROZMOWY`, reguła D3 (jak TCP), limit 400 na 10 s (razem z TCP); gniazdo UDP **połączone** z adresem
   przepływu — jądro K1 przyjmuje odpowiedzi tylko od niego, nikt inny z internetu nie dotrze do strefy.
5. Limity VMM-a: 32 przepływy (nowy bierze miejsce najdłużej bezczynnego ≥ 5 s, inaczej odmowa), 4000 datagramów/s
   w każdą stronę, datagram z sieci > 1472 B — odrzucony, przepływ bezczynny 120 s — koniec. Ramka wbrew zasadom zamyka
   połączenie UDP (RST), maszyna działa dalej. Datagramy wolno zgubić (liczone), nie przestawić.
6. **Port wraca sam (0.15.0).** Do 0.14.8 przekaźnik po końcu portu 4 (zła ramka, RST od K1) odmawiał każdemu datagramowi
   aż do końca strefy — rozmowa Discorda kończyła się „Rozłączono” i nie wracała. Teraz łączy się znowu po 1 s (przerwa
   rośnie dwukrotnie do 30 s, gdy port kończy się w ciągu 30 s od gotowości); w przerwie datagramy giną jak w zatłoczonej
   sieci, więc rozmowa wraca po chwili. ICMP dla każdego datagramu tylko wtedy, gdy K1 nie przyjął samego połączenia.
   Zła ramka trafia do logu z typem i długością (bez adresu i portów); VMM wypisuje liczniki rozmów co minutę, póki płyną
   datagramy („rozmowy co minutę: …”, z liczbą połączeń portu — więcej niż 1 to powroty portu; widać je w raporcie
   z Ustawień → Informacje — wiersze przekaźnika w strefie Discorda do logu nie trafiają).

## Granice zaufania i kto co sprawdza
| Granica | Kto sprawdza | Co |
|---|---|---|
| pamięć i kolejki gościa | `virtq.c`, `mmio.c` | każdy deskryptor w pamięci gościa, bez pętli, długości (`fuzz_virtq`) |
| pakiet vsock | `vsock.c` | adresy (CID 3 → 2), typ STREAM, długość w łańcuchu i ≤ 64 KiB, **kredyt** — więcej bajtów, niż VMM ogłosił, kończy maszynę; port bez połączenia → RST; nieznany rodzaj — pominięty (`fuzz_vsock`) |
| SOCKS5 i DNS | `lacznik.c` | wersja, metoda, polecenie, typ adresu, bajt zarezerwowany, port ≠ 0, nazwa (litery, cyfry, `-`, `_`, kropki, ≤ 253), adresy nigdy do osiągnięcia (0.0.0.0, pętla zwrotna, multicast); odpowiedź DNS do naszego pytania (id, nazwa, A/IN, wskaźniki tylko wstecz) (`fuzz_lacznik`) |
| adres docelowy | nadzorca (`k1_siec_dla_strefy`) | reguła D3: router tak; sieć K1 (nawet publiczna), sieci prywatne, CGNAT, pętla, lokalne łącza, TEST-NET, multicast — nie |
| liczba połączeń | VMM (128 naraz), nadzorca (400 na 10 s) | ponad — odmowa (RST / `ODM_LIMIT`) |
| UDP (0.14.0 krok 4) | przekaźnik (`pakiety.c`), VMM (`udp.c`, `k1_udp_strefy.c`), nadzorca | pakiety karty pole po polu (`fuzz_pakiety`); ramki portu 4 pole po polu, od strefy tylko `DANE` (`fuzz_udp_strefy`, `fuzz_vsock`); port tylko ze zgodą `ROZMOWY`; 32 przepływy, 4000 datagramów/s, ≤ 1472 B; gniazdo połączone, reguła D3 |
| deskryptory | `polaczenia.c` | każde miejsce zaczyna z fd −1 (błąd „fd 0”, PR #119); gniazdo ma jednego właściciela — miejsce; zwolnienie miejsca zamyka je; odpowiedź nadzorcy dla miejsca już zwolnionego — zamknięta |

VMM nie otwiera gniazd (klatka: `shutdown`, `getsockopt SO_ERROR` — nic więcej), gniazda otwiera tylko nadzorca (ADR 0039).

## Komunikaty i porty
| Co | Kierunek | Pola |
|---|---|---|
| vsock port 1 | gość ↔ VMM | kanał sterujący (`strefa.md`; od 0.11.0 także „pelny 1/0” — pełny ekran), nie część mostu |
| vsock port 2 | gość → VMM | połączenia mostu, do 128 naraz (`K1_STREFA_POLACZENIA_MAKS`), kredyt 64 KiB (`POL_BUFOR`) |
| vsock port 3 (0.11.0 kroki 2, 3, ADR 0052) | gość ↔ VMM | **port plików**, nie część mostu: jedno połączenie agenta strefy, ramki `k1_pliki_strefy.h` (zgłoszenie pliku, bajty po zgodzie, wynik; od kroku 3 też plik z K1 do „Z K1” i jego zmieniona wersja; od kroku 4 `UPUSC` — pliki upuszczone na okno; od kroku 5 schowek: `KOPIA`, `WKLEJ`, `WKLEJONE`), kredyt 64 KiB (`K1_PS_BUFOR`) — `strefa.md`, „Droga plików” |
| vsock port 4 (0.14.0 krok 4, ADR 0071) | gość ↔ VMM | **port UDP**: jedno połączenie przekaźnika (tylko strefa ze zgodą `ROZMOWY`), ramki `k1_udp_strefy.h` (`DANE` w obie strony, `ODMOWA` od K1), kredyt 64 KiB (`K1_UDP_BUFOR`) |
| `STREFA_POLACZ` | VMM → nadzorca (fd 7) | obiekt = miejsce 1…128; TCP: a = adres, b = port, c = `K1_STREFA_TCP`; DNS: c = `K1_STREFA_DNS`; pobieranie: c = `K1_STREFA_POBRANE`; UDP (0.14.0 krok 4): obiekt = przepływ 1…32, a = adres, b = port, c = `K1_STREFA_UDP` |
| `STREFA_GNIAZDO` | nadzorca → VMM (+ deskryptor) | obiekt = miejsce (przepływ), a = rodzaj (TCP, DNS, POBRANE, UDP) |
| `STREFA_ODMOWA` | nadzorca → VMM | obiekt = miejsce (przepływ), a = `K1_STREFA_ODM_*` (adres poza D3 → SOCKS 2, brak sieci → 3, limit, błąd → 1; od 0.14.0 krok 1 brak zgody na sieć w wierszu strefy → 2; UDP — zawsze ICMP w strefie), b = o co prosił VMM (c prośby — od 0.14.0 krok 4) |

Pełne pola z zakresami — `docs/komponenty/strefa.md` („Komunikaty”).

## Limity i czasy
| | Wartość | Gdzie |
|---|---|---|
| połączenia naraz w strefie | 128 (przekaźnik ma tyle samo miejsc) | `K1_STREFA_POLACZENIA_MAKS` |
| kredyt (bufor) każdego kierunku | 64 KiB w VMM, 16 KiB w przekaźniku | `POL_BUFOR`, `BUFOR` |
| małe pakiety czekające na bufor gościa | odpowiedzi, kredyt, koniec — stan miejsca (nie giną); odmowy (RST bez połączenia) — kolejka 128, pełna gubi odmowę (licznik „odrzucone”) | `vsock.c` |
| połączenia u nadzorcy | 400 na 10 s na strefę | `strefy_siec.c` |
| DNS | 2 pytania po 2,5 s, potem „brak hosta” | `DNS_CZEKAJ` |
| łączenie TCP | limit jądra K1 (ok. 2 min); program w strefie zwykle rezygnuje wcześniej i zwalnia miejsce | — |
| łączenie przekaźnika z VMM | bez czekania; limit jądra strefy (2 s) | `przekaznik/main.c` |

## Liczniki w logu (niezmiennik 8: żadnych adresów ani nazw)
- VMM co 5 s: `K1-STREFA: liczniki: … połączenia P; vsock czeka Q, odrzucone R` (zajęte miejsca, kolejka odmów, zgubione odmowy).
- VMM na końcu strefy: `połączenia przeglądarki: N, nazwy N, odmowy N (poza listą hostów N); bez wolnego miejsca N, port
  w użyciu N, bez SOCKS5 N; najwięcej naraz N, zajęte na końcu N` — „zajęte na końcu” powinno być 0; jeśli nie, następny
  wiersz mówi, w jakim stanie zostało pierwsze takie miejsce (liczby).
- Nadzorca na końcu kanału strefy: `strefa N: połączenia N, odmowy N`; pierwsza odmowa — z numerem powodu.

## Pomiary (0.10.5 krok 5, `scripts/test-most.sh`)
Strefa próbna (1 procesor, 128 MiB), serwer na „routerze” QEMU (sieć `-netdev user`, ten sam komputer), emulacja bez KVM:
| | Wynik |
|---|---|
| jedno połączenie, 3 MiB w dół | 11–14 MiB/s |
| echo 1 MiB (w górę i w dół) | 6–9 MiB/s |
| 48 połączeń naraz (ok. 13 MiB) | 6–8 MiB/s razem |
| całe połączenie z 1 bajtem (SOCKS5, nadzorca, TCP, koniec) | ok. 40–50 ms |

W emulacji wąskim gardłem jest emulowany procesor (każdy pakiet to wyjście z maszyny); z KVM — dużo szybciej (od 0.11.2
powiadomienia kolejek bez wyjścia z KVM). Tanie poprawki — gdy pomiar na sprzęcie pokaże potrzebę (`DO_ZROBIENIA.txt`,
„Później”).

## Objaw → gdzie szukać
| Objaw | Najpierw | Potem |
|---|---|---|
| żadna strona się nie ładuje | Ustawienia → Sieć: czy K1 ma adres; raport — `strefa N: połączenia N, odmowy N` i numer pierwszej odmowy | powód 3 (brak sieci) → `docs/komponenty/siec.md`; powód 2 → zgody wiersza strefy |
| jedna strona nie działa, reszta tak | adres w sieci domowej albo „specjalny” (D3 odmawia) | strony w sieci lokalnej (drukarka, NAS) celowo nieosiągalne — D3 |
| strony stają po dłuższym czasie | `zajęte na końcu` > 0, `bez wolnego miejsca` > 0 | wiersz stanu pierwszego zajętego miejsca (liczby stanu z tabeli wyżej) |
| rozmowa Discorda „Rozłączono” | raport: „rozmowy co minutę: …” (liczba połączeń portu > 1 — powroty portu) | `udp.c` limity, `odrzucone` |
| strefa kończy się przy ruchu sieciowym | powód końca w log nadzorcy (kod VMM-a) | ponad kredyt = wrogi gość (`fuzz_vsock` odtwarza ramki) |

## Pułapki (już raz zapłacone)
- **fd 0** (PR #119): wyzerowana tablica miejsc = fd 0; pierwsze zwolnienie każdego miejsca zamykało cudze gniazdo (DNS,
  strony). Miejsca startują z fd −1 (`poczatek()` w `polaczenia.c`).
- **Firefox i stan sieci** (0.10.0 krok 2, ustalenie 7): strefa ma tylko pętlę zwrotną, więc Firefox po chwili uznawał,
  że „sieć jest wyłączona” — `network.manage-offline-status = false` (`strefy/przegladarka/k1.js`).
- **Zgubione odpowiedzi** (0.10.5 krok 5): kolejka 64 małych pakietów gubiła pod obciążeniem odpowiedzi na połączenia
  i aktualizacje kredytu (połączenie wisiało) — teraz to stan miejsca, a nagłówek (z kredytem) robi się przy wysyłce.
- **Półzamknięcie** (0.10.5 krok 5): koniec wysyłania serwera VMM zgłaszał jako koniec w obie strony — gość nie mógł już
  nic wysłać. Teraz tylko „wysyłanie”; w obie strony — przy błędzie.
- **Klient bez bajtu** (0.10.5 krok 5): połączenie z przekaźnikiem zamknięte przed SOCKS5 trzymało miejsce w VMM do końca
  strefy (po 128 takich — żadnej nowej strony). Teraz koniec wysyłania gościa przed SOCKS5 zamyka połączenie.
- **Reset urządzenia vsock** w gościu kończy wszystkie jego połączenia (`pol_wyczysc`).
- DNS sieci QEMU nie działa w kontenerze bez resolvera — test sprawdza nazwy tylko „nie ma takiej” (odpowiedź albo czas).

## Jak podłączyć nową strefę
1. Wiersz w `K1_STREFY` (`k1_uslugi.h`) — nadzorca daje każdej strefie kanał połączeń (fd 7), nic więcej nie trzeba.
2. W obrazie strefy przekaźnik `/usr/lib/k1/przekaznik` (jak w `scripts/zbuduj-strefe.sh`), pętla zwrotna włączona
   (`petla_zwrotna()` w `gosc`), program strefy ustawiony na SOCKS5 127.0.0.1:1080 z nazwami po stronie K1
   (`socks5h`, „remote DNS”) albo na proxy HTTP 127.0.0.1:1081 (`HTTPS_PROXY`, jak Discord — `gosc/aplikacja.c`) — inaczej
   będzie próbował DNS sam i nie znajdzie sieci.
3. UDP (rozmowy): zgoda `ROZMOWY` w wierszu — VMM dopisze `k1.rozmowy=1`, `gosc` założy kartę `k1udp` w sesji
   (`sesja_kompozytor`), przekaźnik ruszy z argumentem „udp”. Bez zgody strefa nie ma karty, a VMM odrzuca port 4.
4. Gdy strefa ma mieć węższy dostęp niż D3 (jak strefa pobierania) — reguła w `lacznik_cel` (tabela hostów, jak
   `K1_HOSTY_POBIERANIA`), z testem w `test_lacznik`.
5. Test: tryb gościa w `test-most.sh` albo własny scenariusz na `testy/qemu/k1qemu.py` z serwerem na „routerze”.

## Testy
| Warstwa | Co |
|---|---|
| host | `test_udp_strefy`, `fuzz_udp_strefy`, `test_pakiety`, `fuzz_pakiety` (0.14.0 krok 4: ramki portu UDP — każde pole, w częściach, dwie w buforze; pakiety karty `k1udp` — sumy kontrolne liczone niezależnie, ICMP o pakiecie i o przepływie; NEGATYWNE: fragmenty, IPv6, opcje, długości, port 0, multicast, rozgłoszenie, ICMP o ICMP); `fuzz_vsock` obejmuje port 4 · `test_przekaznik_http`, `fuzz_przekaznik_http` (0.14.0 krok 3: HTTP CONNECT w przekaźniku — zapytanie, SOCKS5 z niego, odpowiedzi łącznika; NEGATYWNE: inne metody, porty, IPv6, znaki sterujące, za długie) · `test_lacznik` (SOCKS5, DNS, D3, cele strefy pobierania), `fuzz_lacznik`, `fuzz_virtq`, **`fuzz_vsock`** (0.10.5 krok 5: pakiety gościa z dowolnymi nagłówkami, odpowiedzi nadzorcy, gniazda — para gniazd zamiast TCP, reset urządzenia; nic nie wychodzi poza bufor, miejsc nie więcej niż 128) |
| w systemie | `t_most.c` — scenariusz `test-most.sh` (dysk `k1-test-mostu`) |
| QEMU | **`scripts/test-most.sh`** (0.10.5 krok 5, T15): strefa próbna jest własnym klientem (`gosc/most.c`, `most_fazy.c`): 1 bajt, 3 MiB, echo 1 MiB, 48 naraz, półzamknięcia w obie strony, przerwane w połowie (klient, reset serwera, klient bez bajtu), odmowy D3 i łącznika obok udanych, nazwy; NEGATYWNE: zły SOCKS5 wprost do VMM, 140 połączeń na 128 miejsc, złośliwy gość vsock (ponad kredyt, cudzy adres — `gosc/zlosliwy.c`); liczniki gościa, serwera, VMM i nadzorcy zgodne; drugi przebieg po złośliwych; żadnego adresu w logu K1; od 0.14.0 krok 4 **UDP** (`gosc/most_udp.c`, serwer echa UDP na „routerze”): port 4 wprost — zła ramka zamyka połączenie, dobra wraca; przez kartę `k1udp` echo 1…1472 B, 8 przepływów po 20 datagramów; NEGATYWNE: sieć domowa (D3) i TCP z pominięciem przekaźnika — `EHOSTUNREACH` od razu, 40 przepływów na 32 miejsca — 8 odmów; datagramy u serwera = wysłane przez gościa. `test-sklep.sh` — aplikacja bez zgody `ROZMOWY`: port 4 odrzucony, brak karty. `test-aktualizacja-siec.sh` — strefa pobierania przez most (HTTPS); `test-discord.sh` (0.14.0 krok 3) — HTTP CONNECT przez przekaźnik i łącznik do serwera na „routerze” |
