# Companion Deck

A touchscreen button deck for [Bitfocus Companion](https://bitfocus.io/companion). Companion draws the
keys, the deck shows them and sends your taps back. It needs Companion 4.3 or later.

It has not been tried on a real board yet. It is for one board, the **Hosyond / lcdwiki E32R40T** (ESP32-32E, 4.0" 480 x 320, resistive touch).
The deck has 5 x 3 keys and a bar at the bottom with previous page, page number and next page.

## Flash it

The file is in the [latest release](https://github.com/mdande/esp-companion-deck/releases/latest).

1. Plug the board in over USB. If no serial port appears, install the CH340 driver.
2. In Chrome or Edge, open <https://espressif.github.io/esptool-js/>, set the baud rate to 460800, click
   **Connect** and pick the port.
3. Set the flash address to `0x0`, choose `companion-deck-hosyond40-usb.bin` and click **Program**.
4. Press the board's RESET button.

If you build it yourself, the same image is `.pio/build/hosyond40/firmware.factory.bin`.

Or: `esptool --chip esp32 write-flash 0x0 companion-deck-hosyond40-usb.bin`

This replaces whatever is on the board, including its saved settings.

## Set it up

1. **Touch:** tap the four crosses. If the background is not black, press BOOT to swap the colours.
2. **Wi-Fi:** on your phone, join the network `Companion-Deck-XXXX`, pick your Wi-Fi and enter its password. You can
   enter the IP address of the computer that runs Companion there too.
3. **Companion:** if you left the address out, open Surfaces in Companion and find the deck under Discover.
4. **Page buttons:** if they do nothing, turn on "Page buttons on the deck" in the deck's surface settings.

## Updates

The deck looks for a new release shortly after it starts and once a day. When there is one, the page bar says "update
ready": tap those words, then **Install**. Your settings stay. If the new version can't get onto the Wi-Fi, the next
restart brings the old one back.

## BOOT button

- Short press: calibrate the touch again.
- Hold for 3 seconds: forget the Wi-Fi network and start the setup again.

The LED is blue while joining Wi-Fi, blinks cyan while looking for Companion, is red if Companion is too old, and is off
when all is well.

## Releases

Every push is built and tested by a GitHub Action. New code on `main` also becomes a release, numbered `VERSION` plus the
build's number, such as 0.2.7. Changes to only `.md` files don't. To go from 0.2 to 0.3, edit `VERSION`.

## Build it

`pio run -t upload` with [PlatformIO](https://platformio.org). `make -C test/host` runs the deck's code on a desktop
machine against a pretend panel and a scripted Companion (after a firmware build; needs g++, Python and Pillow).

- `include/boards/` has one file per board: pins, screen size and key grid. A second board gets its own file and its own
  env in `platformio.ini`. One that TFT_eSPI or a resistive panel does not cover also needs its own `display.cpp`
  and `touch.cpp`.
- For more keys, change `DECK_COLUMNS`, `DECK_ROWS` and `DECK_CELL`: 6 x 4 cells of 80 fills the screen, without the page bar.
