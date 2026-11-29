# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

A hobby home-automation system. A **base station** (ESP8266 NodeMCU + nRF24L01 + touch TFT) talks over an RF24Network mesh to **remote stations** (Arduino Micro/Nano + nRF24L01) that drive contactors and read DHT11 sensors. Only the fish-tank pump node is actually working; the other nodes (lights, weather, cat feeder) are wired into the base code but are placeholders.

## Layout

- Root folder = base-station sketch. `ESP8266_Base_for_All.ino` is the main file; `BMP_functions.ino` (Bodmer's BMP renderer, reads from LittleFS) is concatenated into it by the Arduino build, which is why it can use the `tft` global without includes. Any new `.ino` in the root becomes part of the same sketch.
- `Fish_Tank/` = a **separate** sketch for the fish-tank remote node (AVR, Arduino Micro). It is not compiled with the base.
- `data/` = BMP screen backgrounds/buttons stored in LittleFS on the ESP8266 (drawn with `drawBmp("/name.bmp", x, y)`).
- `*.sln`, `*.vcxproj*`, `__vm/`, `Debug/`, `.vs/` are Visual Micro (Visual Studio) project/build files with absolute paths from the author's machine. Don't hand-edit them; `Debug/` folders are build output.

## Building / flashing

There is no test suite or linter; "compiles cleanly" is the check. Originally built with Visual Micro (esp8266 core 2.5.0); now built with Arduino IDE 2, whose bundled CLI can be driven from the shell using the IDE's config (so installs are shared with the IDE):

```sh
CLI="/c/Users/ricar/AppData/Local/Programs/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe"
CFG="C:/Users/ricar/.arduinoIDE/arduino-cli.yaml"
"$CLI" --config-file "$CFG" compile -b esp8266:esp8266:nodemcuv2 <sketch-dir>   # base
"$CLI" --config-file "$CFG" compile -b arduino:avr:micro <sketch-dir>/Fish_Tank # remote node
```

- Arduino requires the folder name to match the main `.ino`; the repo folder is `ESP8266_Base_for_All` (renamed from `ESP8266 Base for All` on 2026-11-29), so it compiles in place. Keep the two names in sync if either is ever renamed.
- Base: board **NodeMCU 1.0 (ESP-12E Module)**, flash layout **4MB (FS:2MB)** (`eesz=4M2M`, the default). Builds on esp8266 core 3.1.2; the only warning is a SPIFFS deprecation inside TFT_eSPI's `Smooth_font.cpp` (unused, ignore). The `data/` images live in **LittleFS** (switched from SPIFFS) and are uploaded separately from the sketch as a LittleFS image (IDE 2 "LittleFS upload" plugin, or `mklittlefs` + esptool from the esp8266 core tools). `LittleFS.begin()` auto-formats the partition if it holds no LittleFS, so images must be re-uploaded after the switch.
- Fish_Tank: board **Arduino Micro** (`arduino:avr:micro`).
- Duplicate/empty library copies were moved out of `libraries/` to `~/Documents/Arduino_libraries_backup_2026-11-29/` (2026-11-29).
- Libraries required: TFT_eSPI (display/touch pins are configured in that library's `User_Setup.h`, not in this repo), Adafruit_GFX, RF24, RF24Network, NTPClient, Time/TimeLib, DHTLib (`dht.h`, for the remote node).

## Base-station hardware

NodeMCU 1.0 (ESP-12E / ESP8266) on a protoboard, a "3.2 TFT SPI 240X320 V1.0" display (ILI9341 + XPT2046 touch; its SD slot is unused), and an nRF24L01 with a bulk capacitor on its supply. Expected pin map (from the code + TFT_eSPI `User_Setup.h`):

| Signal | NodeMCU pin (GPIO) | Connected to |
|---|---|---|
| SCK | D5 (14) | TFT SCK, T_CLK, nRF SCK |
| MISO | D6 (12) | TFT SDO(MISO), T_DO, nRF MISO |
| MOSI | D7 (13) | TFT SDI(MOSI), T_DIN, nRF MOSI |
| TFT_CS | D2 (4) | TFT CS |
| TFT_DC | D3 (0) | TFT DC |
| TOUCH_CS | D1 (5) | T_CS |
| RF24 CE | D4 (2) | nRF CE |
| RF24 CSN | D8 (15) | nRF CSN |
| TFT RESET | — | NodeMCU RST or 3V3 (`TFT_RST -1`) |

D3/D4/D8 are ESP8266 boot-strap pins (GPIO0/2 must be high and GPIO15 low at reset); if the board fails to boot or flash, suspect what's attached to them.

## Architecture

### RF24 protocol (must stay in sync across sketches)
- Channel 90; node addresses are **octal** constants: base `00`, dulce `01`, weather1 `02`, master bedroom `03`, fish `04`, ashley `05`, cat feeder `014`.
- Base → node payload: `instructions { instruction1, instruction2 }`. `instruction1` codes: `0` off, `1` on, `2` pump off with 10‑minute auto-restart (fish "feed" mode), `4` request a status update.
- Node → base payload: `contactorStationInformation` (isON, temperature °F, humidity, motion, timerLeft, plus spare F1–F5/L1–L5 fields). `isON` is tri-state on the fish node: `0` off, `1` running, `2` feeding.
- The struct is defined independently in each sketch; field order and sizes must match byte-for-byte between ESP8266 (32-bit) and AVR (8-bit). Use fixed 4-byte types (`long`/`float`) for new fields and use the spare fields before adding new ones. The struct is larger than one 32‑byte nRF24 packet, so it relies on RF24Network fragmentation.
- Remote nodes push an update every 60 s (every 10 s while feeding). The base marks a node offline when its `lastHeartBeat` is stale (`checkAvailabilities()`, `CheckHeartBeats()`); `loop()` dispatches incoming messages by `from_node` to `Handle<Node>NodeMessage()`.

### Base-station UI
- Screen state is the global `String screen` (`"main"`, `"lightsmenu"`, `"fishtankmenu"`, `"temperaturesmenu"`). `handleButtonPressed()` dispatches touches to `handleButtons<Screen>()`, which use hard-coded rectangles on a 320×240 display (rotation 1, touch calibration in `setup()`).
- Switching screens = draw the background BMP, redraw the wifi icon, clear the header bar `fillRect(40, 0, 280, 28, TFT_WHITE)`, set `screen`. Incoming node messages only redraw if their screen is active.
- The TFT/touch and nRF24 (CE 2, CSN 15) share the SPI bus; `loop()` deliberately does `SPI.end(); delay(100); SPI.begin();` after `tft.getTouch()` to keep the radio working. Be careful changing SPI usage.

### Network services (base)
- Wi‑Fi credentials are hard-coded in `setup()` via `wifiMulti.addAP`; 10 s connect timeout sets `connectedtoWIFI = false` and the web server/NTP are skipped.
- mDNS name `homeautomation`; HTTP server on port 80 with `/` and `POST /LED` (toggles fish pump), other paths served from LittleFS.
- Time comes from NTP (`time.nist.gov`, UTC‑6), refreshed every 12 h.
