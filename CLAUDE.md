# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

A hobby home-automation system. A **base station** (ESP8266 NodeMCU + nRF24L01 + touch TFT) talks over an RF24Network mesh to **remote stations** (Arduino Micro/Nano + nRF24L01) that drive contactors and read DHT11 sensors. Only the fish-tank pump node is actually working; the other nodes (lights, weather, cat feeder) are wired into the base code but are placeholders.

## Layout

- Root folder = base-station sketch. `ESP8266_Base_for_All.ino` is the main file; `BMP_functions.ino` (Bodmer's BMP renderer, reads from LittleFS) is concatenated into it by the Arduino build, which is why it can use the `tft` global without includes. Any new `.ino` in the root becomes part of the same sketch.
- `Fish_Tank/` = a **separate** sketch for the fish-tank remote node (AVR, Arduino Micro). It is not compiled with the base.
- The other remote nodes are subfolder sketches too, started from scratch on 2026-11-29 (empty `setup()`/`loop()` so far): `Light_Switch/` (one sketch for all light nodes, address set per board), `Weather_Station/`, `Cat_Feeder/`, `Garden/`, `Garage/`. Older node sketches in the sketchbook (`../ESP8266_FishTank`, `../ESP8266_Contactor`, `../Weather_*`) are superseded. A new sketch's folder name must match its `.ino`.
- Address space: RF24Network gives each node at most 5 children, and the base's direct children 01–05 are all taken, so Garden and Garage need an address under another node (e.g. 024, 034); that parent then relays for them and must stay powered (cat feeder 014 already relays through the fish node).
- `data/` = BMP screen backgrounds/buttons stored in LittleFS on the ESP8266 (drawn with `drawBmp("/name.bmp", x, y)`). They are **generated**: edit `tools/ui/build.mjs` (SVG art, layout, palette) and run `sh tools/ui/render.sh` (Node + headless Edge render, then `crop.ps1` writes 24-bit BMPs into `data/` and a `mock.png` preview). `homemenu3.bmp` is an old unused image.
- `tools/esptool.py` = wrapper that runs the esp8266 core's bundled esptool (see Flashing).
- `*.sln`, `*.vcxproj*`, `__vm/`, `Debug/`, `.vs/` are Visual Micro (Visual Studio) project/build files with absolute paths from the author's machine. Don't hand-edit them; `Debug/` folders are build output.

## Building / flashing

There is no test suite or linter; "compiles cleanly" is the check. Originally built with Visual Micro (esp8266 core 2.5.0); now built with Arduino IDE 2, whose bundled CLI can be driven from the shell using the IDE's config (so installs are shared with the IDE):

```sh
CLI="/c/Users/ricar/AppData/Local/Programs/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe"
CFG="C:/Users/ricar/.arduinoIDE/arduino-cli.yaml"
"$CLI" --config-file "$CFG" compile -b esp8266:esp8266:nodemcuv2 <sketch-dir>   # base
"$CLI" --config-file "$CFG" compile -b arduino:avr:micro <sketch-dir>/Fish_Tank # remote node
```

- **PlatformIO** also builds both sketches in place (`platformio.ini` at the root for the base, `Fish_Tank/platformio.ini` for the node; CLI `~/.platformio/penv/Scripts/pio.exe`). `pio run`, `pio run -t upload`, `pio run -t uploadfs` (LittleFS image from `data/`), `pio device monitor`; `pio run -d Fish_Tank`. Platform `espressif8266@4.2.1` = core 3.1.2, and `lib_extra_dirs` points at the Arduino sketchbook libraries, so both tools compile the same library copies. `src_dir = .` with `build_src_filter` picking the generated `<sketch>.ino.cpp`. PlatformIO does not generate prototypes for functions with `fs::` parameter types, hence the explicit declarations in `BMP_functions.ino`; declare such functions by hand.
- Arduino requires the folder name to match the main `.ino`; the repo folder is `ESP8266_Base_for_All` (renamed from `ESP8266 Base for All` on 2026-11-29), so it compiles in place. Keep the two names in sync if either is ever renamed.
- Base: board **NodeMCU 1.0 (ESP-12E Module)**, flash layout **4MB (FS:2MB)** (`eesz=4M2M`, the default). Builds on esp8266 core 3.1.2; the only warning is a SPIFFS deprecation inside TFT_eSPI's `Smooth_font.cpp` (unused, ignore). The `data/` images live in **LittleFS** (switched from SPIFFS) and are uploaded separately from the sketch as a LittleFS image (IDE 2 "LittleFS upload" plugin, or `mklittlefs` + esptool from the esp8266 core tools). `LittleFS.begin()` auto-formats the partition if it holds no LittleFS, so images must be re-uploaded after the switch.
- Fish_Tank: board **Arduino Micro** (`arduino:avr:micro`).
- Flashing the base from the shell (board on COM3): compile with `--output-dir build/`, build the FS image with the core's `mklittlefs -c data -p 256 -b 8192 -s 0x1FA000 littlefs.bin` (4M2M: FS at 0x200000–0x3FA000), then `.../tools/python3/3.7.2-post1/python3.exe tools/esptool.py --chip esp8266 --port COM3 --baud 460800 write_flash 0x0 <sketch>.bin 0x200000 littlefs.bin`. The core's python ignores PYTHONPATH, hence the wrapper.
- A full 4 MB flash backup of the pre-2026 firmware + SPIFFS images is at `~/Documents/Arduino_firmware_backups/base_station_full_flash_2026-11-29.bin` (restore with `write_flash 0 <file>`; contains the Wi‑Fi password, never commit it).
- Duplicate/empty library copies were moved out of `libraries/` to `~/Documents/Arduino_libraries_backup_2026-11-29/` (2026-11-29).
- Libraries required: TFT_eSPI (display/touch pins are configured in that library's `User_Setup.h`, not in this repo), Adafruit_GFX, RF24, RF24Network, NTPClient, Time/TimeLib, DHTLib (`dht.h`, fish node), Adafruit BME280 Library + Adafruit Unified Sensor + Adafruit BusIO (weather station).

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
- Node → base payload: `contactorStationInformation` (isON, temperature °F, humidity, motion, timerLeft, plus spare F1–F5/L1–L5 fields; the weather station (02) puts sea-level pressure in hPa in `F1`, which the web API exposes as `pressure`). `isON` is tri-state on the fish node: `0` off, `1` running, `2` feeding.
- The struct is defined independently in each sketch; field order and sizes must match byte-for-byte between ESP8266 (32-bit) and AVR (8-bit). Use fixed 4-byte types (`long`/`float`) for new fields and use the spare fields before adding new ones. The struct is larger than one 32‑byte nRF24 packet, so it relies on RF24Network fragmentation.
- Remote nodes push an update every 60 s (every 10 s while feeding). The base keeps all nodes in the `nodes[]` table (address, name, last `info`); `handleNodeMessage()` stores a message by `from_node`, and a node goes offline after `HEARTBEAT_TIMEOUT` (70 s) without one (`checkHeartBeats()`, `checkAvailabilities()`). `isOnline`/`lastHeartBeat` are in the wire struct but only meaningful on the base. A `static_assert` pins the struct at 72 bytes.

### Base-station UI
- 320×240, rotation 1, touch calibration in `setup()`. Screen state is `enum Screen`; `handleTouch()` dispatches per screen.
- Main menu (`homemenu2.bmp`) is a 3×2 grid (`touchedMenuItem()`: columns split at x 108/213, rows at y 134): Climate, Fish Tank, Lights / Garden, Garage, Add module. The bottom row are "coming soon" placeholders for planned modules.
- Lights (`lightsmenu.bmp`) and temperatures (`temperatures.bmp`) are 2×2 grids of `roomTiles[]` (`touchedQuadrant()`: split at x 160, y 134); lower right is Back. Fish tank (`FishMenu.bmp`): top row Home (x < 103) / Feed; three status cards along the bottom.
- The bitmaps hold only static art; the sketch fills live areas with `COLOR_CARD` and draws values on top. The `COLOR_*` constants must equal the palette in `tools/ui/build.mjs` (neutral greys; the ILI9341 panel tints dark blues strongly), and tile coordinates must match its layout.
- Switching screens = `showScreen()` (background BMP, wifi icon, `clearHeader()` which fills x≥42 of the 28 px header). Incoming node messages only redraw their screen if it is active (`refreshNodeOnScreen()`).
- The TFT/touch and nRF24 (CE 2, CSN 15) share the SPI bus; `loop()` deliberately does `SPI.end(); delay(100); SPI.begin();` after `tft.getTouch()` to keep the radio working. Be careful changing SPI usage.

### Network services (base)
- Wi‑Fi credentials live in `secrets.h` (git-ignored; template `secrets.example.h`, `WIFI_NETWORKS[]`, all added to `wifiMulti` in `connectWifi()`). The build stops with an `#error` if it is missing. Never put credentials in tracked files: the repo is public, and on 2026-11-29 the history was rewritten (force-pushed) to strip the old password. A pre-rewrite bundle is in `~/Documents/Arduino_firmware_backups/` (contains the password, never push it). After a 10 s timeout `connectedToWifi` stays false and the web server/NTP are skipped.
- mDNS name `homeautomation`. Web interface (`WebUI.ino`) on port 80: a static single-page app in `data/web/index.html` (LittleFS `/web/`, served for any non-API path; the TFT bitmaps in the LittleFS root are not served), plus a JSON API: `POST /api/login` (form fields username/password → `session` cookie, HttpOnly + SameSite=Strict, 7 days, max 4 sessions in RAM, so a reboot logs everyone out), `POST /api/logout`, `GET /api/status`, `POST /api/command` (`node` = index in `nodes[]`, `action` = on/off/feed/refresh). POSTs must carry `X-Requested-With: fetch`. Login is `WEB_USERNAME`/`WEB_PASSWORD` macros in `secrets.h` (build fails without `WEB_PASSWORD`); 5 wrong tries lock logins for 60 s. Plain HTTP, LAN only (use a VPN for remote access, never port-forward). The page is hand-written (not generated); after editing it re-upload the LittleFS image.
- Touch and web commands both go through `commandNode()`, which sends, updates the base's copy of the node's state and redraws the TFT if that screen is showing.
- Functions in the extra `.ino` files must use only types declared before the first function of the main `.ino` in their signatures: both the Arduino builder and PlatformIO put the generated prototypes there.
- Time comes from NTP (`time.nist.gov`, UTC‑6), refreshed every 12 h.
