# Elyssa Air Mouse

A wireless **Bluetooth LE mouse** made with [Elyssa](https://github.com/moovma), Moovma's
ESP32-S3 board. Wave it to move the arrow, press **BOOT** to click, slide a finger along the
pins **IO0 to IO6** to scroll. No extra parts, no receiver, no driver.

![How to use the Elyssa air mouse](docs/images/how_to_use.gif)

*Real photo of Elyssa; the screen and finger are drawn.*

| Action | How |
|---|---|
| Move the arrow | turn your wrist left/right and up/down |
| Left click / drag | press / hold **BOOT** |
| Scroll | slide a finger along **IO0 ... IO6** |

LED: blue breathing = waiting for Bluetooth, green = connected, white = clicking,
purple = scrolling, red = sensor error.

## Install
1. Download this project (**Code > Download ZIP**) and unzip it.
2. Arduino IDE: install the Moovma boards, then **Tools > Board > Moovma > Elyssa**.
3. Open `elyssa_air_mouse/elyssa_air_mouse.ino` and click **Upload**. No libraries to install.
4. After the upload, keep Elyssa **still** and **do not touch the pins** for 2 seconds (the
   yellow LED): the sensors calibrate.
5. On your computer or phone: Bluetooth settings > **Add device** > **Elyssa Mouse**.

Hold Elyssa like a TV remote: antenna towards the screen, chips facing up.

## How it works

```
gyroscope --> One Euro filter --> deadzone + acceleration --> sub-pixel memory --\
BOOT button --> debounce --> left button                                          >-- BLE HID
touch pads IO0..IO6 --> interpolation --> One Euro filter --> wheel + glide -----/
```

- **One Euro filter:** a low-pass filter that smooths strongly when you move slowly (hides hand
  shake) and weakly when you move fast (no lag).
- **Sub-pixel memory:** a mouse only sends whole pixels, so fractions are kept for later.
- **Interpolation:** the finger position is the weighted average of the strongest touch pad and
  its two neighbours, so it moves continuously between pads.
- **Glide:** after you lift your finger, the page keeps scrolling a little, like on a phone.
- **Click freeze:** the arrow stops for 150 ms around a click, so pressing does not move it.

## Tune it
Change the values under `SETTINGS` at the top of the sketch:

| Problem | Change |
|---|---|
| Arrow too slow / too fast | `POINTER_SPEED` |
| Arrow moves when you hold still | raise `DEADZONE_DPS` |
| Directions reversed | `INVERT_X`, `INVERT_Y`, `INVERT_SCROLL` |
| Scroll too slow / too fast | `SCROLL_SPEED` |
| Scroll does not react / reacts alone | lower / raise `TOUCH_THRESHOLD` |

## Notes
- Holding BOOT while powering on or resetting puts the board in upload mode.
- If jumper JP3 is bridged, IO6 measures the battery: set `PAD_COUNT` to 6.
- To pair again after uploading a different program, remove "Elyssa Mouse" from your Bluetooth
  devices first.

## License
MIT, see [LICENSE](LICENSE). Made with Elyssa by Moovma.
