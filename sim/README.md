# Desktop simulator (`display-sim`)

Runs the **real** GaggiMate display firmware (`src/display/`) natively on your
computer, with the BLE link to the controller ESP32 (`lib/NanoPbComm`) **mocked**.
The LVGL UI renders in an SDL window, a fake controller simulates a full brew, and
the embedded WebUI is served on `localhost`. Use it for fast UI iteration,
screenshots, and validation without any hardware. (Linear: GM-107.)

## 1. Prepare your computer

macOS:

```shell
xcode-select --install     # C/C++ toolchain (clang + assembler); skip if already installed
brew install sdl2          # the windowing/graphics backend
# PlatformIO is already what you build the firmware with; the native platform
# auto-installs on the first `pio run -e display-sim`.
```

Linux (Debian/Ubuntu): `sudo apt install build-essential libsdl2-dev`.

If you want the **WebUI**, build its embedded bundle once (needs Node 22 — `nvm use`):

```shell
scripts/build_webui.sh     # generates src/display/webassets/web_ui.bin (git-ignored)
```

The sim `.incbin`s that `web_ui.bin`, so it must exist before building with WebUI.
(`build_webui.sh` is also what the device build uses.)

## 2. Build & run

```shell
pio run -e display-sim                 # build
pio run -e display-sim -t run          # build + launch (also: ./.pio/build/display-sim/program)
```

`-t run` is a custom PlatformIO target (see `scripts/sim_run.py`). In a PlatformIO
IDE (CLion/VSCode) it shows up under the `display-sim` environment as the
**Run Simulator** task, so you can build and launch the sim with one click.

- **Interact** with the mouse (it acts as the touchscreen). Keys `1` and `2` press
  and release the brew and steam inputs of the controller board (hold both for
  the combined third button, hold one for a long press).
- **WebUI**: open <http://localhost:8080/> while it runs (port 80 is remapped to
  8080 so it needs no root). Live status streams over the WebSocket just like on
  the device.
  Start with `GAGGIMATE_SIM_PORT=8090` to serve on another port when 8080 is taken.
- **Screenshot mode** (renders briefly, writes a BMP, exits — handy for
  validation/CI):

  ```shell
  ./.pio/build/display-sim/program --screenshot shot.bmp 4000   # 4000 = delay ms
  # convert to PNG on macOS: sips -s format png shot.bmp --out shot.png
  ```

- **SD card**: start with `GAGGIMATE_SIM_SD=1` to mount a simulated card backed by `sim_data/sdcard`
  (profile images, history on SD). Without it the sim behaves like a panel without a card.
- **Replay**: start with `GAGGIMATE_SIM_REPLAY=FILE` to play a recorded shot through the mock controller. The file has
  a line per sample, `ms,temperature,pressure,flow` and optionally `,weight`; other lines are skipped. While the brew
  valve is open the boiler temperature, the pressure and the pump flow come from it, by the time since the valve
  opened. With weights the simulated scale is on from the start and shows them, on past the end of the shot to the
  recording's last line. The profile is still the simulator's: give it the phases the recording was made with.
- **Bluetooth scale**: keys `3` (empty scale), `4` (empty dosing cup, 62.4 g), `5` / `6` (cup with 18.0 g / 20.5 g),
  `t` (tare) and `0` (scale off) drive a simulated scale, so weight-based features and Smart Dose can be tried.
- **AP mode**: `--ap` clears the Wi-Fi credentials, so the display falls back to
  its access point like a fresh device (setup wizard Wi-Fi step). The next run
  without it seeds the sim network again.
- **Console**: `--console` makes the simulator read one command a line from standard input and answer each with
  one line starting `sim> `. It reaches what only the touch screen can do, so a script can test it
  (`scripts/client_auth_simtest.py` does, and `scripts/web_pairing_simtest.py` drives a real browser against it):

  | Command | Does |
  |---|---|
  | `tap X Y` | taps the screen at X, Y (0 to 479) |
  | `swipe X1 Y1 X2 Y2 [MS [PAUSE [REST [HOLD]]]]` | drags a finger from X1, Y1 to X2, Y2 in a fifth of a second, or in MS milliseconds, resting PAUSE milliseconds halfway, REST milliseconds where it landed before it moves and HOLD milliseconds where it ends before it lifts (120 unless given; 0 lifts it on its last move, as a flick does) |
  | `hold X Y MS` | presses at X, Y and lifts after MS milliseconds: 600 is a long press |
  | `wait MS` | holds the next command back |
  | `shot PATH` | writes a BMP of the current frame |
  | `screen info` / `screen standby` | shows that screen |
  | `flush ask` | what a flush button on the brew screen will do: opens the flush caution (`DefaultUI::askFlush`) |
  | `standby request` | what the power button does: standby through the boiler refill (`Controller::requestStandby`) |
  | `ui` | prints the current screen, the number of tap handlers on the info screen's QR code, whether a panel is open on LVGL's top layer, whether the flush caution is open (`flushPrompt`), whether the brew page's confirm step is up (`brewConfirm`), the mode, whether a boiler refill runs (`refill`) and whether standby waits for it (`standbyFollows`), whether the screen shows the refill notice (`refillNotice`), whether a grind runs (`grind`) and how often the display asked the hardware scale to tare (`scaleTares`; a grind start asks once); and of the warning row on that screen: `valveIcon` (1 or 0 for the steam valve reminder's icon shown, -1 when the screen has no row), `valveIconColor`, `switchIcon` and `switchIconError` (the steam switch's own icon, and whether it is in its error state), and the theme's `themeText`, `themeWarn` and `themeError` colours to compare with |
  | `pairing state` | prints the pairing panel's state as JSON, including the code of an open pairing window |
  | `pairing open` / `pairing cancel` | what "Pair" and "Cancel" on the panel do |
  | `pairing revoke N` | revokes the client in slot N |
  | `pairing require on` / `off` | the "Require pairing" switch |
  | `scale GRAMS` / `scale off` | puts that weight on the simulated Bluetooth scale, connecting it, or switches it off (keys `3` to `6` and `0` in the window) |
  | `shotview` | prints the shot view's state as JSON: whether it is shown and which view, what it hid, its shot, its words and numbers, and where its stop control is |
  | `controller diagnostics on` / `off` | the mock controller's sensor reports carry boiler diagnostics, as the fork's controller firmware sends them, or none, as stock |
  | `controller error N` | the mock controller reports error N; 4 is the thermal error, which also marks the diagnostics as tripped |
  | `controller heat on` / `off` | the mock boiler heats by 1 °C a second whatever the display commands, as with the steam switch wired around the relay; its reports still say the heater is off |
  | `controller brew-switch on` / `off`, `controller steam-switch on` / `off` | the controller reports that input of its board pressed or released, as keys `1` and `2` do |
  | `controller trip` | the mock controller trips without reporting an error, as when its Error frame is lost: only the diagnostics (if on) show it |
  | `modes` | prints the mode, the screen, whether a process is active, and the modes the menu and a left or right swipe offer, as JSON |
  | `hit X Y` | prints what a press at X, Y lands on, as LVGL finds it: the area that takes the press, whether that is the screen itself, and whether the press stays with it when the finger slides off (`pressLock`) |
  | `touch` | prints the last press that travelled beyond a tap, as the display's `Swipe` log line had it: `count` (how many there have been), `verdict` (left, right, up, down, diagonal or none), `made` (what came of it), `dx`, `dy`, `ms`, `samples`, `gapMs`, `atLift` (the direction was given at the lift, from where the finger was heading), the last step (`stepDx`, `stepDy`, `stepMs`), `upMs` (from the last sample to the read that found the finger up; -1 on a line written while it was down) and `sinceLiftMs` (from the lift of the press before to this one's landing; -1 when there was none) |
  | `home` | prints the side buttons and page icons on the mode pages as JSON: which buttons are shown, live and amber and where each is, the page icons in order (`pageIcons`, as modes), where each is (`pageIconAt`), which is the shown page's (`shownPage`), whether they are dim, whether the row lies over no label or image of the page (`pageIconsClear`), and whether the brew page's two generated icons are hidden |
  | `altrelay N` | sets "Alt Relay / SSR2 Function" as the web UI does: 0 none, 1 grind, 2 steam boiler |
  | `nvs fail on` / `off` | makes every write to the simulated NVS fail, or work again |
  | `wifi state` | prints the Wi-Fi mode (1 station, 3 access point plus station), whether the station is connected, and how many joins were started |
  | `wifi misses N` | the next N joins get no address; `GAGGIMATE_SIM_WIFI_MISSES=N` does the same from the start, so the display boots into setup mode with credentials |
  | `wifi clients N` | N clients are associated with the setup access point |
  | `quit` | exits |

- **State** (settings, profiles, shot history) persists under `sim_data/`
  (git-ignored). Delete it to start fresh.

## 3. How it works

Everything simulator-only lives here in `sim/`; the firmware in `src/` is built
unchanged except for a few small `#ifndef GAGGIMATE_SIM` guards.

| Folder | Role |
|---|---|
| `sim/platform/` | Host shims for the Arduino/ESP32 APIs the firmware uses — Arduino core (vendored `String`/`Print`/`Stream`), FreeRTOS, `FS`/`LittleFS`/`SPIFFS`/`SD_MMC`, `Preferences` (NVS), `WiFi`, and the `esp_*` headers. `xTaskCreate*` is a no-op so the sim drives the firmware's loop methods cooperatively on the main thread. |
| `sim/comms/` | Mock of the `GaggiMateClient` BLE facade + a `MockController` thermal/hydraulic model that reacts to the boiler/pump/relay commands the display sends and emits sensor telemetry (temperature, pressure, flow, scale weight). |
| `sim/driver/` | `SdlDriver` — an SDL2 window wired into LVGL as the display + mouse-as-touch input, plus a screenshot helper. |
| `sim/web/` | Host shim of `ESPAsyncWebServer`/`AsyncWebSocket`/`DNSServer` over a tiny non-blocking HTTP/1.1 + WebSocket server (pumped from the main loop, so handlers never race the firmware). OTA / BLE-scale endpoints are stubbed. |
| `sim/main.cpp` | Entry point: builds the `Controller`, then runs one cooperative loop (controller + UI + web server + SDL) on the main thread. |

The PlatformIO env is `[env:display-sim]` (`platform = native`) in `platformio.ini`.

## Caveats

- **Compiled out** for the desktop: MQTT/HomeAssistant, HomeKit, mDNS, the WiFi
  watchdogs, BLE scales, and firmware OTA. The core machine + brew/steam/grind +
  profiles + settings + WebUI all run.
- The mock controller is a plausible model, not a physical one — temperatures and
  pressures are illustrative, not calibrated.
- macOS only needs the main thread for SDL, which is why the whole sim is a single
  cooperative loop.
