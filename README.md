# HeadMouse · Mysz żyroskopowa

[English guide](README.en.md) · [Po polsku](#polski) · [Instrukcja po polsku](README.pl.md)

**Move the pointer with your head. Pause to click.** HeadMouse is a Bluetooth mouse for people who find it difficult to use a conventional mouse. Turn your head to move left or right, and tilt it up or down to move vertically.

**[Download the 0.9.0 source ZIP](https://github.com/michalmaciak89/mysz-zyroskopowa/archive/refs/tags/v0.9.0.zip)** · [Release notes](https://github.com/michalmaciak89/mysz-zyroskopowa/releases/tag/v0.9.0) · [Operating guide](firmware/README.en.md)

## Choose how to click

| What works for you? | How to use it |
| --- | --- |
| Head movement alone | Hold the pointer still for about 0.9 seconds. It clicks once. Move again to start another click. |
| One adaptive switch | Connect it to socket A. Press to click or hold while moving to drag. |
| Two switches | Use A for left-click and drag. Use B to right-click, pause or scroll. |

By default, plugging in a switch turns off automatic clicking. You can [change the delay or pause clicking](firmware/README.en.md#dwell-clicking) when reading.

## Build your mouse

The ZIP contains **source code** for the **Seeed Studio XIAO nRF52840 Sense**. Build the firmware on your computer before loading it onto the board. Use USB power with the battery disconnected for setup and flashing. Once paired, HeadMouse works over Bluetooth without a separate desktop app.

[Parts](README.en.md#parts) · [Wiring](README.en.md#wiring) · [Build on Windows](README.en.md#build-on-windows) · [Flash the board](README.en.md#flash-the-board) · [Troubleshooting](firmware/README.en.md#troubleshooting)

---

## Polski

**Poruszaj kursorem ruchami głowy. Zatrzymaj go, żeby kliknąć.** HeadMouse to mysz Bluetooth dla osób, którym trudno korzystać ze zwykłej myszy. Obracając głowę, przesuwasz kursor w lewo i w prawo. Pochylając ją, przesuwasz go w górę lub w dół.

**[Pobierz kod wersji 0.9.0 w pliku ZIP](https://github.com/michalmaciak89/mysz-zyroskopowa/archive/refs/tags/v0.9.0.zip)** · [Opis wydania](https://github.com/michalmaciak89/mysz-zyroskopowa/releases/tag/v0.9.0) · [Instrukcja obsługi](firmware/README.md)

### Wybierz sposób klikania

| Jak chcesz klikać? | Co zrobić |
| --- | --- |
| Samym ruchem głowy | Zatrzymaj kursor na około 0,9 sekundy. Mysz kliknie raz. Porusz kursorem, żeby kliknąć ponownie. |
| Jednym przyciskiem | Podłącz go do gniazda A. Naciśnij, żeby kliknąć, lub przytrzymaj podczas ruchu, żeby przeciągnąć element. |
| Dwoma przyciskami | A służy do klikania i przeciągania. B obsługuje prawy przycisk myszy, pauzę i przewijanie. |

Domyślnie po podłączeniu przycisku mysz wyłącza autoklik. Możesz [zmienić czas oczekiwania na kliknięcie lub włączyć pauzę](firmware/README.md) na czas czytania.

### Jak zbudować mysz

W pliku ZIP znajdziesz **kod źródłowy** dla płytki **Seeed Studio XIAO nRF52840 Sense**. Najpierw przygotuj z niego program na komputerze, a potem wgraj go na płytkę. Podczas pierwszego uruchomienia i wgrywania zasilaj płytkę przez USB, bez podłączonego akumulatora. Po sparowaniu mysz działa przez Bluetooth bez dodatkowej aplikacji na komputerze.

<a id="lista-części"></a>
<a id="połączenia"></a>
<a id="wgrywanie-firmwareu"></a>

[Lista części](README.pl.md#lista-części) · [Połączenia](README.pl.md#połączenia) · [Przygotowanie i wgrywanie programu](README.pl.md#wgrywanie-firmwareu) · [Rozwiązywanie problemów](firmware/README.md#rozwiązywanie-problemów)

## Author and license · Autor i licencja

Original author / Autor oryginału — **[Michał Maciak](https://github.com/michalmaciak89)** · [pirAACi](https://piraaci.pl/)  
Copyright © 2026 Michał Maciak (pirAACi) · [Mozilla Public License 2.0](LICENSE) (`MPL-2.0`)

If you improve HeadMouse, please [share your changes](CONTRIBUTING.md#english) so other users can benefit. This is voluntary.  
Jeśli ulepszysz mysz, proszę, [prześlij mi poprawki](CONTRIBUTING.md#po-polsku), żeby mogli z nich skorzystać inni użytkownicy. To dobrowolne.

[Report a problem / Zgłoś problem](https://github.com/michalmaciak89/mysz-zyroskopowa/issues/new/choose) · [How it works / Jak to działa](docs/ARCHITECTURE.md)

**Also from pirAACi / Zobacz też** · [Sound Radar 360 · Radar Dźwięków 360](https://github.com/michalmaciak89/radar-dzwiekow-360)
