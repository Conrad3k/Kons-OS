# 0076. Instalacja obok innego systemu: okno zapisu, wolne miejsce, „Usuń K1 z tego dysku”

- Status: Przyjęty; wdrożony w 0.14.8 (krok 2 planu 0.14.8)
- Data: 2026-12-03
- Dotyczy: ADR 0072 (mapa dysku, wpis startowy — tu wpis według D1), ADR 0018 (instalator), ADR 0015 (skarbiec na
  K1-DANE), ADR 0007 (klatki), ADR 0050 (dm-verity — ta sama obsługa device-mapper); plan `docs/archiwum/PLAN-0.14.8.txt`, krok 2,
  luki L7–L11, decyzje D1, D3, D4, T3–T5

## Kontekst
Do 0.14.7 Instalator umiał tylko jedno: K1 na cały dysk. Na laptopie z Windowsem znaczyło to „Windows znika”. Krok 1
(ADR 0072) dał mapę dysku (partycje i wolne miejsce, bez czytania obcych tablic przez nadzorcę) i wpis startowy „Kons K1”.
Krok 2 ma dopisać K1 do dysku z innym systemem tak, żeby **żaden bajt cudzych partycji się nie zmienił** — a pomyłka tutaj
to utrata cudzych danych, więc ochrona nie może zależeć tylko od poprawności naszego kodu.

Z kodu (przed krokiem): program zapisujący dostawał cały dysk (`O_RDWR | O_EXCL`) i pisał nową tablicę od zera
(`k1_gpt_zbuduj`); nie było dopisywania wpisów do istniejącej tablicy (L7), usuwania K1 (L9), urządzenia device-mapper
innego niż dm-verity (L10); przy dwóch dyskach z K1-DANE skarbiec nie dostawał żadnego (L11).

## Decyzja
1. **Wybór miejsca (D3 „A”, D4 „A”).** Na dysku z innym systemem (mapa: GPT przeczytana w całości, bez flag) Instalator
   pyta „Gdzie zainstalować K1?”: **„Obok innych systemów”** — K1 bierze całe największe wolne miejsce, najmniej
   **16 GiB** (`K1_OKNO_MIN_MIB`; K1-EFI 3 GiB na początku, K1-DANE reszta, wyrównane do MiB), albo **„Cały dysk”** (jak
   dotąd, z wpisaniem USUŃ). Mniej niż 16 GiB — „Obok” wyszarzone z podpowiedzią „Zrób więcej w Windowsie: Zarządzanie
   dyskami → Zmniejsz wolumin”. **K1 nigdy nie zmienia cudzych partycji** (nie zmniejsza, nie przesuwa — D4). [korekta: ADR 0081 — od 0.16.0 K1 może zająć partycję przygotowaną dla niego, po wpisaniu USUŃ] Dysk z MBR,
   z uszkodzoną tablicą albo z jedną złą kopią GPT — tylko „Cały dysk”. **Jeden K1 na dysk**: na dysku z K1 obok innego
   systemu okno daje „Od nowa w miejscu K1” (K1-EFI, K1-DANE i wolne miejsce tuż obok nich), „Usuń K1 z tego dysku” albo
   „Cały dysk”. Jedna reguła wyboru dla okna, nadzorcy i programu zapisującego: `k1_okno_wybierz` (czysta,
   `src/wspolne/k1_okno_zapisu.c`).
2. **Okno zapisu (T3) — dwie warstwy.** Okno zapisu to jedyne sektory dysku, które dane zadanie może zmienić: od LBA 1
   do pierwszej części mapy (tablica główna; **nigdy LBA 0** — MBR ochronny zostaje), wybrane miejsce, od końca ostatniej
   części do końca dysku (kopia tablicy).
   - **Jądro:** nadzorca nie daje programowi zapisującemu dysku. Daje urządzenie device-mapper „k1-okno” tak duże jak
     dysk: cel „linear” (te same sektory dysku) nad częściami okna, cel „error” wszędzie indziej
     (`src/nadzorca/inst_okno.c`, `k1_dm_utworz` w `k1_verity.c`). Zapis albo odczyt cudzej partycji to błąd wejścia/
     wyjścia od jądra, cokolwiek zrobi program zapisujący. `linear` i `error` są częścią `dm-mod` (`drivers/md/Makefile`:
     `dm-mod-y` z `dm-linear.o`, `dm-target.o`) — **nowa opcja jądra niepotrzebna** (L10 z planu się nie potwierdziła).
   - **Przed utworzeniem** nadzorca sprawdza okno z tym, co o partycjach dysku wie **jądro** (sysfs: początek i rozmiar
     każdej partycji): żadna nie może leżeć w oknie poza partycjami K1 w miejscu K1. Mapa, która kłamie (gdyby program
     zapisujący był przejęty), nie poszerzy okna na inny system.
   - **Kod:** program zapisujący liczy okno sam (z tablicy przeczytanej przez okno) i sprawdza każdy zapis przed
     `pwrite` (`pisz_cel` → `k1_okno_pozwala`).
   - **Tablica z pominięciem pamięci podręcznej (`O_DIRECT`).** Jądro czyta urządzenie blokowe stronami po 4 KiB: odczyt
     LBA 1 przez pamięć podręczną czyta też LBA 0 (poza oknem — błąd), a na końcu dysku strona kopii tablicy może zawierać
     ostatnie sektory cudzej partycji (partycja odzyskiwania Windowsa kończy się zwykle tuż przed kopią). Dlatego tablicę
     program zapisujący czyta i pisze całymi sektorami przez wyrównany bufor z `O_DIRECT` — granica okna jest co do
     sektora. Miejsce K1 zaczyna się i kończy na pełnym MiB, więc kopia systemu idzie zwykłą drogą.
   - Test w systemie (`t_okno`, obraz testowy, komunikat `TEST_OKNO`): zapis w oknie wraca, zapis LBA 0, cudzej partycji,
     przez krawędź okna i za nim — `EIO` od jądra.
3. **Zapis (T4).** Program zapisujący (`src/instalator/obok.c`, tryb `K1_INST_OBOK`): czyta mapę i tablicę przez okno
   (obie kopie nagłówka poprawne i zgodne, wpisy obu kopii równe — inaczej `K1_INST_BLAD_TABLICA`, nic nie zapisane),
   zeruje pierwszy MiB K1-DANE, kopiuje K1-EFI (jak dotąd: odczyt i porównanie, pliki startowe), a **na końcu** tablica:
   dwa nowe wpisy w pierwszych wolnych miejscach tablicy, **wszystkie inne bajty bez zmian** (te same GUID-y dysku
   i nagłówki poza CRC), sprawdzenie zakresu i nakładania; kolejność: wpisy kopii, nagłówek kopii, `fdatasync`, wpisy
   główne, nagłówek główny, `fdatasync` (`src/instalator/gpt_obok.c`). Przerwanie przed nagłówkiem głównym: tablica główna
   jak dawniej (K1 niewidoczny, inny system nietknięty); po nim — obie kopie nowe. Jądro czyta nową tablicę (`BLKFLSBUF`,
   `BLKRRPART`), gdy urządzenie okna już zniknęło — K1 nie montuje cudzych partycji, więc dysk jest wolny (zamiast
   `BLKPG_ADD_PARTITION` z planu: jedno wywołanie, ten sam stan co po starcie).
4. **Wpis startowy według D1 („A”).** Ekran „K1 obok innych systemów” ma przełącznik **„Uruchamiaj K1 domyślnie”
   (wyłączony)**: wyłączony — `Boot####` „Kons K1” na **końcu** `BootOrder` (komputer startuje jak dotąd, K1 z menu
   startowego F12/Esc/F8); włączony — pierwszy. Instalacja na cały dysk — pierwszy, jak w kroku 1. „Od nowa w miejscu K1”
   zostawia wpis tam, gdzie był.
5. **„Usuń K1 z tego dysku” (L9).** Z pendrive'a, z wpisaniem USUŃ: tryb `K1_INST_USUN` — przez okno zapisu (miejsce K1
   bez wolnego obok) zerowany pierwszy MiB K1-EFI i K1-DANE (nagłówek skarbca z kluczem — dane nie do odczytania), oba
   wpisy usunięte (tablica wraca **bajt w bajt** do stanu sprzed instalacji — test na hoście i `test-obok`), potem nadzorca
   kasuje wpisy „Kons K1” tej partycji (`efivarfs`, `unlink`) i usuwa je z `BootOrder` (`k1_efi_kolejnosc_bez`). Miejsce
   wraca jako wolne („Rozszerz wolumin” w Windowsie).
6. **Dane otwarte (K1 z pendrive'a, K1-DANE dysku u skarbca).** „Od nowa w miejscu K1” i „Usuń K1” idą tą samą drogą co
   instalacja od nowa na całym dysku (ADR 0018, `od_nowa.c`): sesje stref kończą się, skarbiec oddaje partycję (dane
   w pamięci), potem zadanie — tryb i miejsce zapamiętane.
7. **K1 na dysku dzielonym (L8, L11).** Aktualizacja (pendrive, sieć) pisze tylko w K1-EFI (otwieranej po nazwie) — układ
   K1 na dysku dzielonym jest taki sam jak na całym dysku, więc bez zmian. **Dwa dyski wewnętrzne z K1-DANE:** skarbiec
   dostaje K1-DANE dysku, z którego K1 wystartował (`BootCurrent` → wpis → `PARTUUID` jego partycji → dysk;
   `efi_dysk_startu`); start, którego wpisu nie da się odczytać — jak dotąd: żadnego (dane tylko w pamięci). Powiększanie
   K1-DANE (ADR 0033) działa tylko na pendrivie — dysku dzielonego nie dotyczy.
8. **BitLocker (T5).** Mapa ma znak BitLockera (ADR 0072). Gdy jest, ekran „K1 obok innych systemów” mówi: „Najpierw
   zapisz klucz odzyskiwania BitLockera” i gdzie go znaleźć w Windowsie. Ze źródeł (NIEPEWNE — sprawdzić na sprzęcie):
   domyślny profil TPM BitLockera to PCR 7 + 11 (z Secure Boot) albo 0, 2, 4, 11 (bez); tablica partycji (PCR 5) i sama
   zmiana `BootOrder` (PCR 1) w nich nie są, a z wyłączonym przełącznikiem firmware ładuje ten sam Menedżer rozruchu
   Windows. Klucz może być potrzebny przy zmianie ustawień firmware (np. Secure Boot dla K1) — stąd ostrzeżenie zawsze.
   „Szybkie uruchamianie” Windowsa nie przeszkadza (K1 nie czyta NTFS) — tylko w README.

## Bezpieczeństwo
- Dwie niezależne warstwy: jądro (device-mapper „error” poza oknem, okno sprawdzone z partycjami jądra) i kod (każdy
  zapis sprawdzony). Program zapisujący nigdy nie dostaje deskryptora dysku, tylko urządzenie okna.
- Nazwy partycji z dysku dalej nie wychodzą z klatki (log ma tylko liczby — `test-obok`, negatywny).
- Cudze wpisy tablicy: zmieniane są wyłącznie wpisy K1 rozpoznane po typie **i** nazwie; usunięcie cudzego wpisu, K1
  nachodzący na cudzą partycję albo drugi K1 — odmowa (`test_gpt_obok`, `fuzz_gpt`).
- Zmienne UEFI: kasowane są tylko wpisy „Kons K1” z GUID-em usuwanej partycji K1-EFI.

## Rozważone i odrzucone
- **Zmniejszanie Windowsa przez K1** (D4) — wymaga zapisu w NTFS; robi to Windows.
- **Wybór dowolnego z kilku wolnych miejsc** — okno proponuje największe (prościej, jedna liczba); nadzorca i program
  zapisujący przyjęłyby każde wystarczające (ta sama reguła).
- **Okno zapisu tylko w kodzie** — błąd albo przejęty program zapisujący zniszczyłby cudze dane; jądro musi pilnować.
- **Nowa tablica od zera z przepisanymi cudzymi wpisami** — zmieniłaby GUID dysku i kolejność; dopisujemy do istniejącej.

## Konsekwencje
- K1 da się zainstalować obok Windowsa (i Linuksa) bez ruszania go; usunąć — bez śladu w tablicy.
- Testy: `test-obok.sh` (instalacja obok udawanego Windowsa z wzorem w partycjach i sumami przed i po, start z wpisu przy
  dwóch dyskach z K1, odtworzenie wpisu, usunięcie K1 z danymi otwartymi), `t_okno` w `test-m1`, na hoście
  `test_gpt_obok` (obrazy z `sfdisk`, sektor 4096 B, negatywne), `fuzz_gpt`, `test_efi_wpis`, `test_inst_prawa`,
  `test_komunikat`. Nie sprawdzone testem: przerwanie w trakcie zapisu tablicy (kolejność zapisów jest w kodzie, `obok.c`) i aktualizacja
  przez sieć na dysku dzielonym (pisze tylko K1-EFI — `test-aktualizacja-siec`).
- Zrzuty wzorcowe okna Instalatora (lista — nowy tekst nagłówka; nowe: „Gdzie zainstalować K1?”, „K1 obok innych
  systemów”) — po „OK” właściciela.
