# Using HeadMouse 0.9.0 · Obsługa myszy żyroskopowej

[Parts, wiring and flashing](../README.en.md) · [Po polsku](README.md)

After each Bluetooth connection, release both switches and keep your head still in a comfortable position for about two seconds. HeadMouse uses that position as the centre.

## Dwell clicking

With no plugs connected, the default **AUTO** mode lets you left-click by holding the pointer still for 0.9 seconds. It clicks once. Move before starting another click. Two short tones indicate AUTO if the optional piezo is fitted.

**To read without clicking**, tilt your head about 20° to the left for one second, then return to the centre. The pointer still moves. Repeat to resume clicking. These directions assume the default right-side mounting. If the gesture is difficult, [use USB to adjust the angle and time](#adjust-the-dwell).

## Switch controls

Inserting a plug selects **JACK** and pauses automatic clicking by default. Release both switches for at least 0.3 seconds after connecting. One short tone indicates JACK if the piezo is fitted.

| Task | Action |
| --- | --- |
| Click | Press and release A. |
| Drag | Hold A while moving, then release. |
| Right-click | Tap B in pointer mode. |
| Pause all movement and clicks | Hold B for at least 0.55 seconds and release. |
| Scroll | From pause, hold B again for 0.55 seconds, then move your head up or down. |
| Return to pointing | Tap B while paused or scrolling. |

Pressing B during a drag releases the left button and pauses the mouse.

## Set a new centre

- **Without a gesture**, send `calibrate` over USB and stay still for about two seconds.
- **With the default mount**, tilt right about 20° for four seconds. After two long tones, take five seconds to find your new centre. Stay still for the last second. Two rising tones mean success. Two low tones mean the previous centre is still in use.

## USB settings

Connect a USB data cable. In the Arduino IDE serial monitor, select the running device's port, **115200 bit/s** and **LF** or **CRLF**. Send one command per line. Start with `get` and save a private copy of the `settings` line before changing anything.

| Command | What it does |
| --- | --- |
| `status` | Shows firmware version, Bluetooth, calibration, button and click state. |
| `get` | Reads the current settings and status. |
| `lock` / `unlock` | Blocks or restores pointer and switch input. Release the switches after unlocking. |
| `calibrate` | Starts sensor and centre calibration. |
| `mode auto` / `mode jack` | Forces a click mode for the current session. |
| `mode detect` | Resumes plug detection for this session. |
| `sound off` / `sound on` | Changes feedback and saves the current profile. |

### Adjust the dwell

To give yourself 1.5 seconds before a click, send the three lines below separately. This **saves the current profile** and sets all four values, including the default movement tolerance and pause gesture.

```text
lock
auto 1500 5 20 1000
unlock
```

The numbers mean dwell time (300–3000 ms), movement tolerance (1–40 mouse units), pause angle (5–30°) and hold time (200–2000 ms). To restore the four defaults, use `auto 900 5 20 1000` for the middle line.

### Change the mounting side or movement

Read the `settings` line from `get`. Count the 27 numbers **starting at 1**, skipping the word `settings`. Keep every other number unchanged.

| Setting | Positions | Values |
| --- | --- | --- |
| Right side | 1, 2, 21 | `-3`, `2`, `1` |
| Left side | 1, 2, 21 | `-3`, `-2`, `-1` |
| Click mode at startup | 22 | `0` detect plugs, `1` JACK, `2` AUTO |
| Movement | 23 | `0` direct, `1` joystick |

Direct mode stops the pointer when you stop moving. Joystick mode keeps moving the pointer while you stay tilted. Return to the centre to stop.

1. Send `lock`. In your copy, replace `settings` with `set`, change the selected numbers and send the complete line. Use a decimal point.
2. Wait for `OK`, send `unlock` and try the setting. Stay still briefly after an axis change. If you see `ERR`, read the reason and send `unlock`.
3. To keep the change across restarts, send `lock`, `save`, `unlock` separately. To restore the last saved profile, send `lock`, `reload`, `unlock`. Avoid `auto`, `profile` and `sound` while deciding, as each saves the whole profile.

## Troubleshooting

| Symptom | What to do |
| --- | --- |
| Paired but the pointer stays still | Release the switches and hold still for two seconds. In `status`, look for `link=hid`, `calibrated=1`, `armed=1` and `locked=0`. Use `unlock` if locked, or tap B in pause mode. |
| No dwell click with empty sockets | Check `selector`, `jack_a=0`, `jack_b=0` and `dwell_paused`. Repeat the pause gesture if paused. Otherwise check the [detection resistors](../README.en.md#wiring). |
| Direction is reversed or the pointer drifts | Secure the mount, confirm the mounting side and send `calibrate`. |
| No COM port | Use a data cable, close the serial monitor, quickly press RESET twice and find the bootloader port. |
| No battery percentage | Starting on USB disables Bluetooth battery reporting for that session. `battery_pct=-1` means the reading is unavailable. |
| Pairing a different computer | Only to erase the existing pairing, send `lock` then `forget`. After the board restarts, remove the old HeadMouse entry from the operating system and pair again. |

[Report a problem in English or Polish](https://github.com/michalmaciak89/mysz-zyroskopowa/issues/new/choose) · [License](../LICENSE)
