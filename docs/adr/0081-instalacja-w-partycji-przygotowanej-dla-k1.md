# 0081. Instalacja w partycji przygotowanej dla K1

- Status: Przyjęty; wdrożony w 0.16.0
- Data: 2026-12-05
- Dotyczy: ADR 0076 (instalacja obok innego systemu, okno zapisu — tu korekta pkt 1: K1 może zająć partycję zrobioną dla
  niego), ADR 0072 (mapa dysku, rodzaje części), ADR 0018 (instalator); zgłoszenie właściciela z 2026-12-05 („wydzieliłem
  17 GB jako »Nowy K« i K1 go nie widzi w ramach jednego dysku, tylko widzi cały”)

## Kontekst
Właściciel przygotował miejsce na K1 tak, jak robi się to dla każdego drugiego systemu w Windowsie: w Zarządzaniu dyskami
zmniejszył wolumin i **zrobił z wolnego miejsca nową partycję** (NTFS, etykieta „Nowy K”, 17 GB). Instalator K1 z 0.14.8
(ADR 0076) bierze tylko **nieprzydzielone** miejsce. Partycja NTFS to dla mapy dysku rodzaj „Windows” (`K1_CZ_WINDOWS`),
a K1 nigdy nie zmienia cudzych partycji (D4) — więc „Obok innych systemów” było wyszarzone, a zostawał tylko „Cały dysk”
(usunięcie Windowsa). Dla użytkownika wygląda to tak, jakby K1 nie widział partycji.

Druga droga („usuń wolumin w Windowsie, zostaw nieprzydzielone”) działa, ale jest nieintuicyjna i nigdzie jej nie
podpowiadaliśmy dość jasno.

## Decyzja
1. **Nowe miejsce w „Gdzie zainstalować K1?”: „W partycji przygotowanej dla K1”.** K1 zajmie wskazaną partycję (i wolne
   miejsce tuż obok niej) — wszystko na tej partycji znika; Windows i inne partycje zostają. Potwierdzenie jak przy
   „Cały dysk”: ekran „Na pewno?” z wpisaniem USUŃ, przycisk „Usuń partycję i zainstaluj” (nigdy domyślny).
2. **Która partycja może być „przygotowana dla K1” — jedna czysta reguła** `k1_okno_partycja` (`src/wspolne/k1_okno_zapisu.c`),
   wspólna dla okna Instalatora (podpowiedź), nadzorcy (okno zapisu) i programu zapisującego:
   - rodzaj „Windows” (NTFS, FAT, exFAT — partycja danych Microsoftu) albo „dane” (partycja danych Linuksa);
   - **bez BitLockera** (zaszyfrowanej nigdy);
   - na dysku **bez K1** (jeden K1 na dysk — tam jest „Od nowa w miejscu K1”);
   - partycja Windowsa **nie pierwsza** z partycji Windowsa na dysku (pierwsza to zwykle C:) i **mniejsza od innej**
     partycji Windowsa (partycja z systemem nie pasuje nigdy; partycja danych Linuksa — bez tych dwóch warunków);
   - razem z wolnym miejscem tuż obok — co najmniej 16 GiB (`K1_OKNO_MIN_MIB`, jak „Obok”).
   Okno Instalatora proponuje **najmniejszą** pasującą partycję (zwykle ta zrobiona przed chwilą). EFI, MSR, odzyskiwanie
   i partycje innych systemów nie pasują nigdy (inne rodzaje mapy).
3. **Okno zapisu** (ADR 0076 pkt 2) obejmuje tę partycję i wolne miejsce obok niej (`k1_okno_wybierz` → `zastap` = 2).
   Obie warstwy zostają: nadzorca buduje urządzenie „k1-okno” tylko z tych sektorów i sprawdza je z tym, co wie jądro
   (partycja w oknie musi się zgadzać z częścią mapy co do sektora); program zapisujący sprawdza każdy zapis.
4. **Tablica:** program zapisujący usuwa z tablicy dokładnie ten jeden wpis (`k1_gpt_usun_obcy`: tylko wpis rodzaju
   „Windows” albo „dane”, nie K1, o początku i końcu z mapy co do sektora), zeruje pierwszy MiB dawnej partycji (żaden
   system nie rozpozna tam już NTFS) i dopisuje K1-EFI i K1-DANE jak przy „Obok” — K1-EFI zwykle w zwolnionym wpisie.
   Wszystkie inne bajty tablicy jak były.
5. **Podpowiedź przy braku miejsca** mówi teraz obie drogi: „Zmniejsz wolumin (zostaw je nieprzydzielone)” — a jeśli
   partycja już jest, Instalator ją pokaże.

## Skutki
- Instalacja obok Windowsa działa też po „Nowy wolumin” w Windowsie — tak, jak przygotowuje się miejsce dla innych systemów.
- Ryzyko: użytkownik wybierze partycję z ważnymi plikami. Ograniczają je: tylko partycja mniejsza od innej partycji
  Windowsa i nie pierwsza, jej rodzaj i rozmiar w oknie (i na mapie dysku), czerwone ostrzeżenie i wpisanie USUŃ.
  Nazwa partycji z dysku (np. „Nowy K”) nigdy nie wychodzi z klatki — okno pokazuje rodzaj i rozmiar (ADR 0072).
- Testy: `test_gpt_obok` (reguła, BitLocker, większe D:, okno, `k1_gpt_usun_obcy`, tablica po zmianie — `sfdisk --verify`),
  `podglad_instalatora` (ekrany „partycja” i „partycja-potwierdz”), `scripts/test-obok.sh` faza 5 „partycja” (dysk jak
  u właściciela: Windows i „Nowy K” bajt w bajt poza oknem, K1-EFI w miejscu „Nowego K”, wpis startowy).
