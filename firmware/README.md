# Using HeadMouse · Obsługa myszy żyroskopowej

[English operating guide](README.en.md) · [Wróć do listy części, montażu i wgrywania](../README.pl.md)

## Jak kliknąć, zatrzymać ruch i przewijać

Przy domyślnych ustawieniach urządzenie wybiera sposób klikania po wykryciu wtyku. Jeśli zamontowano piezo, **dwa krótkie sygnały** oznaczają AUTO, a **jeden krótki sygnał** oznacza JACK.

### AUTO — bez przycisków

Przesuń wskaźnik na wybrany element i zatrzymaj go na **0,9 sekundy**. Mysz wykona jeden lewy klik. Pozostawienie kursora w tym samym miejscu nie powtórzy kliknięcia. Porusz kursorem, aby rozpocząć kolejne odliczanie.

**Pauza autokliku** pozwala czytać lub oglądać stronę bez przypadkowych kliknięć. Przy domyślnym mocowaniu przechyl głowę w lewo o około 20°, przytrzymaj przez sekundę i wróć do pozycji neutralnej. Kursor nadal będzie się poruszał. Powtórz gest, aby wznowić autoklik.

### JACK — z przyciskami

Po włożeniu choć jednego wtyku autoklik domyślnie się wyłącza. Oba przyciski powinny być zwolnione przez co najmniej 0,3 s po podłączeniu.

| Chcę… | Co zrobić |
|---|---|
| Kliknąć lewym przyciskiem | Naciśnij i zwolnij A. |
| Przeciągnąć element | Przytrzymaj A, przesuń kursor i puść A. |
| Kliknąć prawym przyciskiem | Krótko naciśnij i zwolnij B podczas wskazywania. |
| Zatrzymać ruch i kliknięcia | Przytrzymaj B przez co najmniej 0,55 s, po czym go zwolnij. |
| Przewijać stronę | Z pauzy jeszcze raz przytrzymaj B przez 0,55 s. Poruszaj głową w górę lub w dół. |
| Wrócić do wskazywania | Podczas pauzy lub przewijania krótko naciśnij B. |

Naciśnięcie B w trakcie przeciągania zwalnia lewy przycisk i włącza pauzę.

## Ustawienie pozycji neutralnej

Przy każdym połączeniu przez Bluetooth przyjmij wygodną pozycję i pozostań w bezruchu przez około dwie sekundy. Jeśli po zmianie ułożenia głowy chcesz ustalić nowy środek, masz dwie możliwości.

- **Gest** przy domyślnym mocowaniu polega na stabilnym przechyleniu głowy w prawo o około 20° przez cztery sekundy. Po dwóch dłuższych sygnałach masz pięć sekund na przyjęcie nowej pozycji. Przez ostatnią sekundę pozostań w bezruchu. Dwa rosnące tony oznaczają powodzenie. Dwa niskie tony oznaczają zachowanie poprzedniej pozycji.
- **Polecenie USB** pozwala ustawić środek bez wykonywania gestu. Wyślij `calibrate` zgodnie z instrukcją poniżej i utrzymaj wygodną pozycję przez około dwie sekundy.

## Ustawienia przez USB

Podłącz przewód USB z transmisją danych. W Arduino IDE otwórz monitor portu szeregowego na porcie działającej myszy. Wybierz **115200 bit/s** oraz zakończenie linii **LF** lub **CRLF**. Wysyłaj po jednym poleceniu, zatwierdzając każde klawiszem Enter.

| Polecenie | Wynik |
|---|---|
| `status` | Pokazuje m.in. wersję w polu `firmware`, stan Bluetooth, kalibrację, tryb klikania i wykryte wtyki. |
| `get` | Odczytuje ustawienia oraz stan urządzenia. Przed zmianami zachowaj kopię wiersza `settings`. |
| `lock` | Blokuje ruch i przyciski do czasu odblokowania lub restartu. |
| `unlock` | Zwalnia blokadę. Puść przyciski, aby urządzenie mogło ponownie je włączyć. |
| `calibrate` | Rozpoczyna ponowną kalibrację czujnika i pozycji neutralnej. |
| `mode auto` / `mode jack` | Tymczasowo wymusza wybrany tryb klikania. |
| `mode detect` | Przywraca wykrywanie wtyków na czas bieżącej sesji. |
| `sound off` / `sound on` | Wyłącza albo włącza dźwięk i zapisuje bieżący zestaw ustawień w pamięci. |

### Przykład 1. Dłuższy czas na zatrzymanie kursora

Jeśli mysz klika zbyt szybko, możesz wydłużyć czas oczekiwania do 1,5 s. Poniższe polecenia zapiszą jednocześnie domyślną tolerancję ruchu, kąt gestu pauzy i czas jego przytrzymania.

```text
lock
auto 1500 5 20 1000
unlock
```

Pierwsza liczba to czas w milisekundach od 300 do 3000. Druga to tolerancja ruchu od 1 do 40 jednostek myszy. Trzecia określa kąt przechyłu od 5 do 30 stopni, a czwarta czas przytrzymania od 200 do 2000 ms. Aby przywrócić wartości domyślne, w środkowym wierszu użyj `auto 900 5 20 1000`. Komenda `auto` od razu zapisuje bieżący profil.

### Przykład 2. Zmiana strony noszenia lub sposobu ruchu

Odczytaj `get`. W wierszu `settings` znajduje się 27 liczb. **Licz je od 1**, bez słowa `settings`. Zachowaj wszystkie wartości poza tymi, które chcesz zmienić.

| Ustawienie | Pozycje wśród 27 liczb | Wartości |
|---|---|---|
| Noszenie po prawej stronie | 1, 2 i 21 | Odpowiednio `-3`, `2`, `1` |
| Noszenie po lewej stronie | 1, 2 i 21 | Odpowiednio `-3`, `-2`, `-1` |
| Tryb klikania po starcie | 22 | `0` wykrywa wtyki, `1` wymusza JACK, `2` wymusza AUTO |
| Sposób ruchu | 23 | `0` oznacza ruch bezpośredni, `1` włącza joystick |

W trybie bezpośrednim kursor zatrzymuje się po zatrzymaniu ruchu głowy. W trybie joysticka wychylenie głowy podtrzymuje ruch, a powrót do środka zatrzymuje kursor.

1. Wyślij `lock`.
2. W kopii wiersza zamień słowo `settings` na `set`, wprowadź wybrane zmiany i wyślij całą linię. Używaj kropki dziesiętnej. Poczekaj na `OK`.
3. Wyślij `unlock` i wypróbuj ustawienie. Po zmianie osi pozostań przez chwilę w bezruchu.
4. Aby zachować zmianę po restarcie, wyślij kolejno `lock`, `save` i `unlock`. Aby wrócić do ostatniego zapisu, użyj `lock`, `reload` i `unlock`.

Jeśli pojawi się `ERR`, przeczytaj przyczynę i wyślij `unlock`, żeby zakończyć blokadę. Przed zatwierdzeniem zmian nie używaj komend `auto`, `profile` ani `sound`, bo również zapisują cały profil.

## Rozwiązywanie problemów

| Objaw | Co zrobić |
|---|---|
| Brak portu COM podczas wgrywania | Użyj przewodu z transmisją danych. Zamknij monitor portu, szybko naciśnij RESET dwa razy i odczytaj nowy numer COM. |
| Mysz jest sparowana, ale kursor się nie porusza | Zwolnij przyciski i poczekaj nieruchomo około dwóch sekund. W `status` szukaj `link=hid`, `calibrated=1`, `armed=1` i `locked=0`. Przy `locked=1` wyślij `unlock`. W trybie `mode=pause` krótko naciśnij B. |
| Brak autokliku mimo pustych gniazd | Odczytaj `selector`, `jack_a`, `jack_b` i `dwell_paused`. Puste gniazda powinny dać `jack_a=0` i `jack_b=0`. Przy błędnym odczycie wróć do [połączeń D6 i D7](../README.pl.md#połączenia). Przy `dwell_paused=1` powtórz gest pauzy. |
| Kursor dryfuje lub przesuwa się w złą stronę | Ustabilizuj mocowanie, wybierz właściwą stronę noszenia i wyślij `calibrate`. |
| Windows nie pokazuje poziomu baterii | Po starcie z USB usługa Bluetooth Battery Service pozostaje wyłączona do następnego uruchomienia. W `status` wartość `battery_pct=-1` oznacza brak wiarygodnego odczytu. |
| Chcę sparować inny komputer | Mysz pamięta pierwsze parowanie. Tylko jeśli chcesz je usunąć, wyślij przez USB `lock`, a następnie `forget`. Po restarcie usuń stary wpis HeadMouse w systemie i dodaj urządzenie ponownie. |

[Wróć do strony projektu](../README.md) · [Zasady korzystania](../LICENSE) · [Platforma piraaci.pl](https://piraaci.pl)
