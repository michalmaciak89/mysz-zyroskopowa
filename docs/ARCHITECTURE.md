# How HeadMouse works · Od ruchu głowy do kliknięcia

[English guide](../README.en.md) · [Instrukcja po polsku](../README.pl.md) · [Firmware / Kod urządzenia](../firmware/HeadMouse)

The sensor measures head movement. After calibration, the firmware translates movement into pointer updates. AUTO turns a pause into a click. JACK uses physical switches. The board sends mouse reports over Bluetooth LE.

Czujnik mierzy ruch głowy. Po połączeniu urządzenie ustala pozycję neutralną, a potem przelicza ruch na przesunięcie wskaźnika. Gdy wskaźnik się zatrzyma, tryb AUTO może wysłać kliknięcie. W trybie JACK kliknięcia pochodzą z przycisków. Komputer otrzymuje zwykłe polecenia myszy przez Bluetooth.

```mermaid
flowchart TD
    sensor["LSM6DS3 · czujnik ruchu / motion sensor"] --> imu["Imu · odczyt / sampling"]
    imu --> movement["HeadOrientation + Motion · kierunek i ruch / orientation and movement"]
    movement --> auto["AutoClick · zatrzymanie kursora / dwell"]
    jacks["A + B · przyciski / switches"] --> controls["Controls · klik, pauza, przewijanie / click, pause, scroll"]
    movement --> app["App · sterowanie / coordination"]
    auto --> app
    controls --> app
    storage["Storage · zapisane ustawienia / saved settings"] --> app
    app --> radio["Radio · Bluetooth LE HID"]
    radio --> computer["Komputer / Computer"]
```

## Code map · Gdzie szukać w kodzie

| Czynność / Task | Pliki / Files |
| --- | --- |
| Uruchomienie i główna pętla / Startup and main loop | [HeadMouse.ino](../firmware/HeadMouse/HeadMouse.ino) → [App.cpp](../firmware/HeadMouse/App.cpp), `startHeadMouse` and `serviceHeadMouse` |
| Odczyt i kalibracja / Sampling and calibration | [Imu.cpp](../firmware/HeadMouse/Imu.cpp), [HeadOrientation.cpp](../firmware/HeadMouse/HeadOrientation.cpp), [Motion.cpp](../firmware/HeadMouse/Motion.cpp) |
| Nowa pozycja neutralna / Recentering | [NeutralGesture.cpp](../firmware/HeadMouse/NeutralGesture.cpp) |
| Autoklik, przyciski i przeciąganie / Dwell, switches and dragging | [AutoClick.cpp](../firmware/HeadMouse/AutoClick.cpp), [Controls.cpp](../firmware/HeadMouse/Controls.cpp), [ClickActions.cpp](../firmware/HeadMouse/ClickActions.cpp) |
| Połączenie i wysyłanie ruchu / Connection and mouse reports | [Radio.cpp](../firmware/HeadMouse/Radio.cpp), [App.cpp](../firmware/HeadMouse/App.cpp) |
| Ustawienia i sygnały / Preferences and feedback | [Settings.h](../firmware/HeadMouse/Settings.h), [Storage.cpp](../firmware/HeadMouse/Storage.cpp), [Buzzer.cpp](../firmware/HeadMouse/Buzzer.cpp) |

## Dependencies

[Skrypt budowania / Build script](../firmware/build.ps1) downloads external components separately. The [MPL-2.0 license](../LICENSE) covers the original project files. Each third-party package keeps its own terms.

- [Seeed nRF52 Boards 1.1.13](https://github.com/Seeed-Studio/Adafruit_nRF52_Arduino) includes the board core and supporting libraries. The top-level license for the core is LGPL 2.1 or later. Bundled libraries, Nordic components and tools can have separate terms. The setup script adjusts the local board variant's battery sensing initialization.
- [Seeed Arduino LSM6DS3 2.0.8](https://github.com/Seeed-Studio/Seeed_Arduino_LSM6DS3) includes MIT-licensed sensor code with SparkFun and Seeed notices.
- [Arduino CLI](https://github.com/arduino/arduino-cli) builds the firmware. [Adafruit nrfutil](https://github.com/adafruit/Adafruit_nRF52_nrfutil) transfers a DFU archive to the board.

Przy przekazywaniu gotowego urządzenia lub programu dla płytki uwzględnij też licencje wykorzystanych bibliotek i składników producenta. Jeśli zmieniasz kod plików objętych MPL, odbiorcy powinni otrzymać informację, jak pobrać źródła odpowiednie dla przekazanej wersji.

When shipping a device or firmware binary, account for the licenses of the included libraries and vendor components. Tell recipients where to obtain the corresponding source of the MPL-covered files, including your changes.
