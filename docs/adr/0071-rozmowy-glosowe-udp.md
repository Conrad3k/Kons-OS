# 0071. Rozmowy głosowe: zgoda „rozmowy”, UDP w Raptor Bridge, mikrofon Discorda

- Status: Przyjęty; wdrożony w 0.14.0 (krok 4)
- Data: 2026-12-02
- Dotyczy: ADR 0043 (Raptor Bridge: łącznik w VMM, gniazda tylko u nadzorcy), ADR 0039 (sieć K1: IPv4, gniazdo otwiera
  nadzorca), ADR 0065 (mikrofon: przełącznik sesji, znak rysowany przez K1), ADR 0066 (zgody w wierszu `K1_STREFY`),
  ADR 0070 (Discord), D3 planu 0.10.0 (internet i router, bez reszty sieci domowej); plan `docs/archiwum/PLAN-0.14.0.txt`, krok 4,
  luki L14–L16, decyzje D5, T11

## Kontekst
Krok 4 planu 0.14.0: rozmowy głosowe w Discordzie. Mikrofon K1 ma od 0.13.5 (ADR 0065) — sesja przeglądarki słyszy go
tylko z włączonym przełącznikiem „Mikrofon”, a K1 rysuje znak „mikrofon włączony”. Brakowało dwóch rzeczy:
- **zgody „mikrofon” w wierszu Discorda** (krok 3 dał mu tylko internet i głośniki);
- **UDP**. Rozmowa Discorda (moduł głosu, nie przeglądarka) wysyła dźwięk datagramami UDP prosto do serwera głosu,
  którego adres dostaje w odpowiedzi bramy (WebSocket). Strefa nie ma karty sieciowej, a Raptor Bridge zna tylko TCP
  (SOCKS5 CONNECT, HTTP CONNECT — `lacznik.c`: „no BIND, no UDP”). Moduł głosu nie zna żadnego proxy — otwiera własne
  gniazda UDP, więc „UDP ASSOCIATE” w SOCKS5 nic by nie dał: program by go nie użył.

Z kodu po kroku 3: gniazda sieciowe otwiera tylko nadzorca (`strefy_siec.c`, reguła D3, limit 400 na 10 s); VMM ma porty
vsock 1 (sterowanie), 2 (połączenia), 3 (pliki); jądro strefy ma INET tylko dla pętli zwrotnej (bez kart).

## Decyzja
Właściciel (2026-12-02): **D5** — Discord dostaje zgodę „mikrofon”; przełącznik „Mikrofon” na jego karcie w Ustawienia →
Aplikacje jest **włączony po instalacji** (przeglądarka zostaje przy 0.13.5: wyłączony; Discord bierze mikrofon dopiero na
kanale głosowym, a znak K1 pokazuje, że słucha). Techniczne (T11):

1. **Nowa zgoda `ROZMOWY`** („rozmów głosowych”) — wiersz tabeli `K1_ZGODY`. UDP to osobna droga z internetu do VMM-a, więc
   osobna zgoda, a nie część `INTERNET`: przeglądarka jej nie ma (strony nie potrzebują UDP — Firefox idzie przez SOCKS5),
   Discord i strefa próbna (testy) — tak. Sprawdza ją nadzorca (gniazdo UDP tylko z nią) i drugi raz VMM (port UDP tylko
   z nią); gość dostaje kartę tylko z nią.
2. **Karta `k1udp` w strefie** (TUN; jądro strefy: `NETDEVICES`, `NET_CORE`, `TUN`). `gosc` (`rozmowy.c`) przy
   `k1.rozmowy=1` na linii poleceń (pisze ją VMM z wiersza) zakłada kartę: adres 100.64.0.2/32, MTU 1500, trasa domyślna
   przez nią — i oddaje jej deskryptor przekaźnikowi (fd 3, argument „udp”). Program w strefie otwiera zwykłe gniazdo UDP;
   pakiet trafia do przekaźnika, nie do żadnej sieci. Przekaźnik (`przekaznik/udp.c`, czyste `pakiety.c`):
   - **UDP** → ramka do VMM-a; odpowiedzi → pakiety IPv4/UDP z powrotem do strefy;
   - **wszystko inne** (TCP z pominięciem przekaźnika, inne protokoły) → od razu ICMP „communication administratively
     prohibited” (typ 3, kod 13): program dostaje „nieosiągalny” (`EHOSTUNREACH`), a nie czeka minutami;
   - fragmenty, rozgłoszenia, multicast, złe pakiety — odrzucone (liczone).
3. **Port UDP VMM-a** (vsock 4, `K1_UDP_PORT`; format `src/wspolne/k1_udp_strefy.h`, czysty, test i fuzzing): jedno
   połączenie, ramki w obie strony — nagłówek 12 B (typ, długość, adres, port, port strefy) i datagram
   (1…1472 B). `DANE` w obie strony, `ODMOWA` tylko od K1. **Przepływ** = (port strefy, adres, port). VMM (`udp.c`):
   pierwszy datagram przepływu prosi nadzorcę o gniazdo (`STREFA_POLACZ` c = `K1_STREFA_UDP`), czeka z nim najwyżej
   4 datagramy; odmowa nadzorcy → `ODMOWA` → ICMP w strefie. Gniazdo jest **połączone** z adresem przepływu — jądro K1
   przyjmuje odpowiedzi tylko od niego (nikt z internetu nie „zapuka” do strefy).
4. **Nadzorca** (`strefy_siec.c`): gniazdo UDP tylko dla wiersza z `ROZMOWY`, ta sama reguła adresu D3 co TCP (internet
   i router, nigdy reszta sieci domowej, pętla zwrotna, adresy specjalne) i ten sam limit (400 na 10 s, liczony razem
   z TCP). Odmowa ma teraz w polu b, o co chodziło (`STREFA_ODMOWA` b = c prośby) — przepływ UDP i połączenie TCP mogą mieć
   ten sam numer.
5. **Limity** (VMM): 32 przepływy naraz (`K1_STREFA_UDP_MAKS`; rozmowa używa jednego–dwóch) — nowy bierze miejsce
   najdłużej bezczynnego (co najmniej 5 s), inaczej odmowa; 4000 datagramów na sekundę w każdą stronę (rozmowa: ok. 50);
   datagram najwyżej 1472 B (większy z sieci — odrzucony); przepływ bezczynny 120 s się kończy. Ramka wbrew zasadom
   zamyka połączenie UDP (RST) — maszyna działa dalej. Datagramy wolno zgubić (pełne bufory, liczone), nigdy przestawić
   w obrębie przepływu.
6. **Mikrofon Discorda** — droga z 0.13.5 bez zmian: zgoda `MIKROFON` w wierszu, przełącznik sesji
   (`sesje_mikrofon_domyslnie`: aplikacja ze Sklepu ze zgodą — włączony; po każdej instalacji ustawiany od nowa —
   `sesja_zainstalowana`), znak „mikrofon włączony” rysuje K1. Na karcie aplikacji w Ustawienia → Aplikacje — przełącznik
   „Mikrofon” pod „Szybka grafika i filmy” (jak na kartach sesji przeglądarki); opis karty w dwóch wierszach.

## Rozważone i odrzucone
- **SOCKS5 UDP ASSOCIATE** w przekaźniku i łączniku: moduł głosu Discorda nie zna proxy — nikt by go nie użył.
- **Karta sieciowa virtio-net** dla strefy: VMM musiałby udawać sieć (ARP, DHCP, routing), a strefa „widziałaby” sieć.
  TUN w gościu daje to samo programowi w strefie, a na zewnątrz wychodzą tylko ramki portu vsock — jak przy TCP.
- **Trasa tylko dla UDP** (reguły trasowania według protokołu): więcej opcji jądra strefy i netlink w `gosc`; ICMP od
  przekaźnika robi to samo prościej — TCP z pominięciem przekaźnika kończy się od razu, jak dotąd.
- **UDP w zgodzie `INTERNET`**: przeglądarka dostałaby nową drogę z internetu do VMM-a, której nie potrzebuje.

## Konsekwencje
- Nowe części: `src/wspolne/k1_udp_strefy.{h,c}` (`test_udp_strefy`, `fuzz_udp_strefy`), `src/strefa/udp.c`,
  `src/strefa/przekaznik/udp.c`, `pakiety.c` (`test_pakiety`, `fuzz_pakiety`), `src/strefa/gosc/rozmowy.c`; `fuzz_vsock`
  obejmuje port UDP; `test-most.sh` — faza UDP (serwer echa na „routerze”), `test-sklep.sh` — aplikacja bez zgody nie
  otwiera portu UDP.
- Ryzyko nowe (`docs/RYZYKA.md`): UDP to druga droga z internetu do VMM-a — gniazda połączone, ramki sprawdzane pole po
  polu, limity, fuzzing.
- Rozmowę w prawdziwym Discordzie sprawdza właściciel na laptopie (CI nie uruchamia Discorda — ADR 0064).
- Nie w tej wersji: DNS przez UDP dla programów strefy (nie ma serwera nazw w strefie; Discord rozwiązuje nazwy przez
  proxy, adres serwera głosu dostaje jako liczby), kamera i udostępnianie ekranu (plan 0.14.0, punkt 6).
