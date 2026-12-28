# HeadMouse · Mysz żyroskopowa

[English guide](README.en.md) · [Strona projektu](README.md#polski) · [Obsługa po polsku](firmware/README.md) · [Zgłoś problem](https://github.com/michalmaciak89/mysz-zyroskopowa/issues/new/choose)

**HeadMouse** pozwala sterować kursorem za pomocą ruchów głowy. Obrót głowy przesuwa wskaźnik w bok, a pochylenie w górę lub w dół przesuwa go w pionie. Osoba, która nie korzysta z przycisków, może kliknąć, zatrzymując kursor nad wybranym miejscem. Do płytki można też podłączyć jeden lub dwa przyciski dostępności.

Mysz jest częścią większego projektu rozwijanego w ramach platformy **[piraaci.pl](https://piraaci.pl)**, która pomaga osobom z niepełnosprawnościami pokonywać bariery w codziennym korzystaniu z technologii.

To repozytorium zawiera **firmware HeadMouse 0.9.0** dla płytki **Seeed Studio XIAO nRF52840 Sense** oraz instrukcję jego przygotowania. Po sparowaniu komputer rozpoznaje urządzenie jako mysz Bluetooth. Do podstawowego sterowania nie trzeba instalować dodatkowej aplikacji.

[Pobierz źródła ZIP](https://github.com/michalmaciak89/mysz-zyroskopowa/archive/refs/heads/main.zip) · [Lista części](#lista-części) · [Połączenia](#połączenia) · [Wgrywanie](#wgrywanie-firmwareu) · [Obsługa i rozwiązywanie problemów](firmware/README.md) · [Licencja](LICENSE)

> **Autor oryginału — Michał Maciak (pirAACi)**  
> Możesz zbudować mysz, dostosować ją do własnych potrzeb, pomagać innym i sprzedawać urządzenia na warunkach [Mozilla Public License 2.0](LICENSE). Jeśli przekazujesz urządzenie z tym programem, zapewnij odbiorcy dostęp do kodu plików objętych licencją wraz ze swoimi zmianami. Zachowaj informacje o autorstwie i licencji. [Jak przesłać poprawkę autorowi](CONTRIBUTING.md)

## Lista części

### Wariant podstawowy z autoklikiem

| Ile | Element | Do czego służy |
|---|---|---|
| 1 | [Seeed Studio XIAO nRF52840 Sense](https://wiki.seeedstudio.com/XIAO_BLE/), standardowy wariant Sense, SKU `102010469` | Ma wbudowany żyroskop, akcelerometr i Bluetooth Low Energy. Wersja bez oznaczenia Sense nie ma wymaganego czujnika ruchu. |
| 2 | Rezystory 100 kΩ | Ustalają stan wejść D6 i D7, dzięki czemu mysz rozpoznaje brak wtyków. |
| 1 | Przewód USB-C z transmisją danych | Zasilanie, wgrywanie firmware’u i zmiana ustawień. |
| 1 | Stabilny uchwyt, np. na zausznik okularów lub opaskę | Utrzymuje czujnik w stałej pozycji względem głowy. |
| 1 | Komputer z obsługą Bluetooth Low Energy i myszy HID | Odbiera ruch kursora i kliknięcia. Instrukcja wgrywania poniżej dotyczy Windows. |
| Według potrzeb | Przewody, izolacja, lutownica i cyna | Połączenia i zabezpieczenie odsłoniętych styków. |

### Wyposażenie opcjonalne

| Ile | Element | Kiedy się przyda |
|---|---|---|
| 1 lub 2 | Gniazda mono JACK 3,5 mm TS ze stykiem rozwiernym `TIP SW` | Pozwalają automatycznie wykryć podłączenie przycisku. |
| 1 lub 2 | Chwilowe przyciski zwierne, normalnie otwarte (NO), z wtykiem mono 3,5 mm TS | A obsługuje lewy przycisk myszy, B obsługuje prawy przycisk, pauzę i przewijanie. |
| 1 zestaw | Pasywny przetwornik piezo o wysokiej impedancji do sterowania z 3,3 V i rezystor 1 kΩ | Potwierdza dźwiękiem zmianę trybu, pauzę i ustawienie pozycji neutralnej. |

## Połączenia

Przed lutowaniem odłącz zasilanie. Oznaczenia D0, D1, D3, D6, D7, 3V3 i GND znajdziesz na [rysunku wyprowadzeń producenta](https://wiki.seeedstudio.com/XIAO_BLE/). Do wejść przycisków podłączaj wyłącznie styki bez własnego zasilania.

### Bez gniazd JACK

Podłącz dwa oddzielne rezystory. Każdy z nich łączy jedno wejście z wyprowadzeniem **3V3**.

```text
D6 ─── 100 kΩ ─── 3V3
D7 ─── 100 kΩ ─── 3V3
```

D0 i D1 pozostaw wolne. Możesz teraz [przejść do wgrywania](#wgrywanie-firmwareu). Jeżeli montujesz tylko jedno gniazdo, zachowaj powyższe połączenie przy drugim, niewykorzystanym wejściu.

### Z gniazdami JACK

Dla każdego zamontowanego gniazda zastosuj połączenia z tabeli **zamiast** połączenia jego rezystora z 3V3. W tym wariancie rezystor prowadzi do **GND**.

| Gniazdo | Czubek wtyku `TIP` | Masa `SLEEVE` | Styk rozwierny `TIP SW` | Rezystor 100 kΩ |
|---|---|---|---|---|
| A | D0 | GND | D6 | między D6 i GND |
| B | D1 | GND | D7 | między D7 i GND |

Przy pustym gnieździe styk `TIP SW` łączy się z `TIP`. Włożenie wtyku rozłącza te styki. Rozmieszczenie nóżek zależy od modelu gniazda, więc kieruj się jego kartą katalogową. Naciśnięcie zewnętrznego przycisku powinno zwierać `TIP` z `SLEEVE`.

### Sygnały dźwiękowe

Jeśli używasz piezo, podłącz je szeregowo z rezystorem. Umieść otwór dźwiękowy z dala od ucha. Przy montażu bez piezo pozostaw D3 wolne.

```text
D3 ─── 1 kΩ ─── piezo ─── GND
```

### Zasilanie

Pierwsze uruchomienie i programowanie wykonaj **z USB, bez podłączonego akumulatora**. Do pracy przy zasilaniu USB nadal potrzebujesz Bluetooth do przesyłania ruchu myszy.

Skrypt projektu ustawia linię P0.14 używaną do pomiaru baterii podczas startu aplikacji. Ta zmiana nie obejmuje resetu ani trybu programowania płytki. Przed ewentualnym dołączeniem ogniwa trzeba zweryfikować tor pomiaru BAT również w tych stanach dla posiadanej rewizji płytki. Zobacz [zalecenia Seeed dotyczące baterii](https://wiki.seeedstudio.com/XIAO_BLE/) i [schemat płytki](https://files.seeedstudio.com/wiki/XIAO-BLE/Seeed_Studio_XIAO_nRF52840_PDF.pdf#page=3).

## Wgrywanie firmware’u

### 1. Przygotuj narzędzia

1. Zainstaluj [Arduino CLI](https://docs.arduino.cc/arduino-cli/installation/) lub Arduino IDE 2 z dołączonym `arduino-cli.exe`. Zainstaluj [Python 3 dla Windows](https://www.python.org/downloads/windows/) z dostępem do polecenia `python`.
2. [Pobierz projekt](https://github.com/michalmaciak89/mysz-zyroskopowa/archive/refs/heads/main.zip) i rozpakuj go. Otwórz folder, w którym obok tego pliku README znajduje się katalog `firmware`.
3. Otwórz w tym folderze PowerShell. Poniższe polecenia uruchamiaj w tym samym oknie.

### 2. Zbuduj plik dla płytki

```powershell
.\firmware\build.ps1 setup
.\firmware\build.ps1 compile -Release 0.9.0
```

Pierwsze polecenie wymaga internetu. Pobiera do lokalnego katalogu `.arduino` pakiet [Seeed nRF52 Boards 1.1.13](https://github.com/Seeed-Studio/Adafruit_nRF52_Arduino) i bibliotekę [Seeed Arduino LSM6DS3 2.0.8](https://github.com/Seeed-Studio/Seeed_Arduino_LSM6DS3). Skrypt przygotowuje też właściwy sposób inicjalizacji pomiaru baterii. Jeśli masz Arduino CLI w innym miejscu, dodaj do obu poleceń parametr `-Cli 'C:\narzedzia\arduino-cli.exe'` ze swoją ścieżką.

Drugie polecenie kompiluje [kod płytki](firmware/HeadMouse) dla `Seeeduino:nrf52:xiaonRF52840Sense`. Wynikiem jest **`build\0.9.0\HeadMouse.ino.zip`**. Pozostaw ten plik spakowany. Do tego momentu płytka może być odłączona.

### 3. Przełącz płytkę w tryb programowania

1. Podłącz płytkę przewodem USB-C do komputera. Zamknij monitor portu szeregowego i programy korzystające z tego portu.
2. Naciśnij szybko dwa razy przycisk **RESET**. Płytka uruchomi program rozruchowy. Na udostępnionym przez nią dysku odczytaj `INFO_UF2.TXT` i upewnij się, że masz właściwy wariant XIAO nRF52840 Sense. Pakiet projektu jest przeznaczony dla stosu Bluetooth S140 7.3.0.
3. W **Menedżerze urządzeń → Porty (COM i LPT)** znajdź numer portu płytki w trybie programowania. Może być inny niż przy zwykłej pracy.

### 4. Prześlij firmware

**Wpisz własny port zamiast `COM7`.** Polecenie zastąpi program na wybranej płytce. Używa narzędzia [Adafruit nrfutil](https://github.com/adafruit/Adafruit_nRF52_nrfutil) dostarczonego z pakietem Seeed.

```powershell
$port = 'COM7'
$dfu = '.\.arduino\data\packages\Seeeduino\hardware\nrf52\1.1.13\tools\adafruit-nrfutil\win32\adafruit-nrfutil.exe'
& $dfu dfu serial -pkg '.\build\0.9.0\HeadMouse.ino.zip' -p $port -b 115200 --singlebank
```

Poczekaj na zakończenie przesyłania i ponowne uruchomienie płytki. Nie odłączaj przewodu podczas zapisu. Pakiet ZIP służy do przesyłania przez port COM. Kopiowanie go na dysk bootloadera nie uruchomi aktualizacji.

## Pierwsze użycie

1. Zamocuj płytkę stabilnie. Domyślne ustawienia odpowiadają noszeniu po prawej stronie głowy. Ułóż przewód tak, aby nie poruszał uchwytem.
2. W Windows otwórz **Ustawienia → Bluetooth i urządzenia → Dodaj urządzenie → Bluetooth** i wybierz **HeadMouse**.
3. Przyjmij wygodną pozycję, zwolnij przyciski i przez około dwie sekundy trzymaj głowę nieruchomo. Urządzenie zapamięta pozycję neutralną.
4. Przesuń kursor na pusty obszar pulpitu. W trybie **AUTO** zatrzymaj go na około **0,9 s**, by wykonać pojedyncze kliknięcie. Do kolejnego kliknięcia potrzebny jest nowy ruch.
5. Po włożeniu wtyku przycisku mysz domyślnie przechodzi w tryb **JACK** i wyłącza autoklik. Przycisk A klika, a jego przytrzymanie pozwala przeciągać.

[Przejdź do instrukcji obsługi](firmware/README.md), aby zmienić czas autokliku, ustawić pauzę, ponownie wyznaczyć pozycję neutralną lub sparować mysz z innym komputerem.

## Jak działa HeadMouse

Ruch głowy wpływa na położenie kursora, a o kliknięciu decyduje zatrzymanie wskaźnika lub użycie przycisku. [Schemat działania programu](docs/ARCHITECTURE.md) pokazuje, gdzie kod odczytuje czujnik, ustala środek, rozpoznaje gesty i wysyła polecenia przez Bluetooth.

[Zgłoś problem lub barierę w obsłudze](https://github.com/michalmaciak89/mysz-zyroskopowa/issues/new/choose). Wystarczy opisać czynność, tryb klikania i zachowanie kursora. Nie podawaj informacji o zdrowiu ani danych osobowych.

Zobacz też [Radar Dźwięków 360](https://github.com/michalmaciak89/radar-dzwiekow-360), drugi projekt [pirAACi](https://piraaci.pl/), który pokazuje kierunki dźwięków w grach.

## Autor i licencja

Copyright © 2026 Michał Maciak (pirAACi) · [@michalmaciak89](https://github.com/michalmaciak89)

[MPL-2.0](LICENSE) obejmuje własny kod urządzenia, skrypt budowania i dokumentację w tej wersji repozytorium. Zewnętrzne [biblioteki i narzędzia](docs/ARCHITECTURE.md#dependencies) mają własne licencje.

Jeśli udało Ci się ułatwić obsługę myszy lub poprawić instrukcję, proszę, [prześlij mi poprawkę](CONTRIBUTING.md). Dzięki temu inni użytkownicy też będą mogli z niej skorzystać. Przesłanie zmian do tego repozytorium jest dobrowolne.
