# HeadMouse · Mysz żyroskopowa

[Project overview](README.md) · [Po polsku](README.pl.md) · [Download source](https://github.com/michalmaciak89/mysz-zyroskopowa/archive/refs/heads/main.zip) · [Using HeadMouse](firmware/README.en.md) · [Firmware architecture](docs/ARCHITECTURE.md) · [License](LICENSE)

**HeadMouse is a Bluetooth mouse controlled by head movement.** Turn your head to move the pointer left or right. Look up or down to move it vertically. Hold the pointer still to click. If you prefer physical controls, plug in one or two adaptive switches.

This repository contains **HeadMouse firmware 0.9.0** for the **Seeed Studio XIAO nRF52840 Sense**. The computer sees a Bluetooth LE HID mouse. Once it is paired, basic pointing and clicking work without a desktop application. USB provides power, programming and configuration. Mouse input travels over Bluetooth.

## Choose a way to click

| What you want to do | Setup |
| --- | --- |
| Click without a switch | Use AUTO. By default a 0.9 second dwell produces one left click. Move again to start a new dwell. |
| Click and drag | Plug a normally open switch into jack A. Hold it while moving, then release. |
| Right-click, pause or scroll | Add a switch on jack B. [See the short and long presses](firmware/README.en.md#switch-controls). |

By default, inserting either plug disables dwell clicking. If you use only jack B, you will need another way to left-click.

## Parts

- One [Seeed Studio XIAO nRF52840 Sense](https://wiki.seeedstudio.com/XIAO_BLE/), standard Sense model, SKU `102010469`. The basic board without the Sense sensor does not have the required IMU.
- Two 100 kΩ resistors, including for a switch-free build.
- A USB-C data cable, a computer with Bluetooth LE HID support and a stable mount for a glasses arm or headband. The instructions below use Windows.
- Wire, soldering tools and insulation as needed.
- Optional switches require one or two mono 3.5 mm TS sockets with a normally closed tip contact (`TIP SW`) and matching normally open momentary switches.
- Optional audio cues use a passive, high-impedance piezo element suitable for 3.3 V and a 1 kΩ series resistor.

## Wiring

Disconnect power before soldering. Use the [manufacturer's pinout](https://wiki.seeedstudio.com/XIAO_BLE/) and follow the socket manufacturer's contact diagram. Use only unpowered switch contacts.

**Without sockets**, connect D6 to 3V3 through one 100 kΩ resistor and D7 to 3V3 through a separate 100 kΩ resistor. Leave D0 and D1 open.

**With sockets**, replace the connection for each fitted socket with the row below. Its resistor now goes to ground. Keep the 3V3 connection through the resistor for any unused detection input.

| Socket | Tip | Sleeve | Normally closed tip contact | 100 kΩ resistor |
| --- | --- | --- | --- | --- |
| A | D0 | GND | D6 | D6 to GND |
| B | D1 | GND | D7 | D7 to GND |

The tip and switched contact are connected when empty. Inserting a plug separates them. Pressing the external switch connects tip to sleeve.

**Optional feedback.** Wire D3 → 1 kΩ → piezo → GND, with the sound opening away from the ear. Leave D3 open if unused.

> **Use USB power with the battery disconnected for setup and flashing.** The build script adjusts P0.14 at application startup only. Before considering a battery, check the measurement circuit for your exact board revision during reset and in the bootloader as well. See [Seeed's battery guidance](https://wiki.seeedstudio.com/XIAO_BLE/) and the [board schematic, page 3](https://files.seeedstudio.com/wiki/XIAO-BLE/Seeed_Studio_XIAO_nRF52840_PDF.pdf#page=3).

## Build on Windows

Install [Arduino CLI](https://docs.arduino.cc/arduino-cli/installation/) or Arduino IDE 2 with its bundled CLI, and [Python 3](https://www.python.org/downloads/windows/) with the `python` command available. Extract the source archive. Open PowerShell in the folder containing `firmware`.

```powershell
.\firmware\build.ps1 setup
.\firmware\build.ps1 compile -Release 0.9.0
```

Setup downloads Seeed nRF52 Boards 1.1.13 and Seeed Arduino LSM6DS3 2.0.8 into the project's `.arduino` directory. For a custom CLI location add `-Cli 'C:\tools\arduino-cli.exe'` to both commands. The build targets `Seeeduino:nrf52:xiaonRF52840Sense`. Keep the resulting `build\0.9.0\HeadMouse.ino.zip` intact.

## Flash the board

1. Connect the board over USB. Close the serial monitor and any other application using the port.
2. Quickly press **RESET** twice. Open `INFO_UF2.TXT` on the bootloader drive. Confirm the standard Sense model and the expected S140 7.3.0 Bluetooth stack before continuing.
3. Find the bootloader's COM port in **Device Manager → Ports (COM & LPT)**. It can differ from the port shown during normal operation.
4. **Replace COM7** below with that port. This replaces the firmware on the selected board. Keep USB connected until the transfer finishes and the board restarts.

```powershell
$port = 'COM7'
$dfu = '.\.arduino\data\packages\Seeeduino\hardware\nrf52\1.1.13\tools\adafruit-nrfutil\win32\adafruit-nrfutil.exe'
& $dfu dfu serial -pkg '.\build\0.9.0\HeadMouse.ino.zip' -p $port -b 115200 --singlebank
```

This ZIP is a serial DFU package. Copying it onto the bootloader drive will not install it.

## First use

1. Mount the sensor securely. The default profile is for the right side of the head. Route the USB cable so that it does not pull on the mount.
2. In Windows, open **Settings → Bluetooth & devices → Add device → Bluetooth** and choose **HeadMouse**.
3. Release the switches and hold a comfortable, steady position for about two seconds while the mouse calibrates.
4. Start over an empty part of the desktop. Move a little, then pause. In AUTO, one click should occur after about 0.9 seconds.

[Adjust the dwell time, pause or recalibrate](firmware/README.en.md) · [Report a barrier](https://github.com/michalmaciak89/mysz-zyroskopowa/issues/new/choose) · [Send a patch](CONTRIBUTING.md)

## Author and license

**Michał Maciak** is the original author and maintainer ([@michalmaciak89](https://github.com/michalmaciak89)). Copyright © 2026 Michał Maciak (pirAACi).

The original firmware, build script and documentation in this revision are available under the [Mozilla Public License 2.0](LICENSE) (`MPL-2.0`). Commercial use is allowed. Keep the applicable notices and make the source of covered files, including changes to those files, available to recipients when distributing binaries. See [third-party components](docs/ARCHITECTURE.md#dependencies).

If you improve the firmware or instructions, please [send a pull request](CONTRIBUTING.md) so others can benefit. This is voluntary.

Also from pirAACi · [Radar Dźwięków 360](https://github.com/michalmaciak89/radar-dzwiekow-360) turns game audio into visible directions.
