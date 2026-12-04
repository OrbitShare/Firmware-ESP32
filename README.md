# Journey partner beacon (ESP32 iBeacon)

A small ESP32 board at a partner shop or in a partner driver's car. It only
advertises an iBeacon; the Journey app hears it and decides whether to show
"you're near …, tap to check in". Proof of a visit is still the QR / GPS check.

- UUID (the app listens for this one only): `BFCEF934-17AC-436D-AA93-853E926C3984`
- **major / minor**: which unit. Pilot: shop = major 1 minor 1, car = major 2 minor 1.
- TX power levels: −20 (car, ~1–2 m) · −12 · −6 (shop default, ~8–15 m) · 0 · +9 dBm

## Boards

| env | board | BOOT button | LED |
|---|---|---|---|
| `esp32-c3` (default) | ESP32-C3 SuperMini / C3 DevKitM | GPIO9 | GPIO8 |
| `esp32-c6` | ESP32-C6 DevKitC | GPIO9 | GPIO8 (RGB on some boards: may not blink) |
| `esp32dev` | classic ESP32 WROOM-32 | GPIO0 | GPIO2 |

Not usable: ESP8266, ESP32-S2 (no Bluetooth).

## Build and flash

```sh
pip3 install --user platformio          # once
pio run -e esp32-c3                      # build
pio run -e esp32-c3 -t upload            # plug the board in by USB-C, then flash
pio device monitor -e esp32-c3           # serial console (115200)
```

If upload cannot find the board on a C3 SuperMini: hold BOOT, tap RST, release BOOT, upload again.

## Set a unit up (serial console)

```
show
set kind car          # or shop
set major 2
set minor 1
set power -20
```

On a board with a screen, put the partner's name under the bunny (after `set kind` and `set code`; macOS, needs pyserial and Pillow). A long name takes two lines, `|` picks where:

```sh
python3 tools/set_name.py /dev/cu.usbserial-XXXX "ครัวยายแก้ว"
```

`set measured -59` sets the signal a phone should get at 1 m, which phones use to guess distance (`auto` = TX power − 68 dB, the default). Car units notify only when the phone guesses "near": if a phone beside the board stays quiet, lower it (e.g. −65).

Settings are kept across power cuts. `reset` = back to defaults (major 1, minor 1, shop, −6 dBm).

**BOOT button** (while running): next power level. The LED blinks 1–5 times = level −20 / −12 / −6 / 0 / +9.

## Field test sheet

| unit | power (dBm) | phone (model, iOS/Android) | app state (open / background / swiped away / locked) | distance it first notified (m) | seconds until notified | notified someone outside? (car: people beside the car) |
|---|---|---|---|---|---|---|
| | | | | | | |

Check also: the driver's own phone never notifies; a second approach within the cooldown (shop: same day, car: 3 h) stays quiet.
