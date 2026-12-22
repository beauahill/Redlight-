# Redlight – ESP32 goal light

Firmware to bring a dead light-tower goal light (like the Bud Light Red Light)
back to life with a **Seeed XIAO ESP32-C6**. When one of your favorite NHL
teams scores, it fires the tower's lights in sequence to make the rotating
strobe and plays a horn/siren through the original speaker. It runs on four
18650 cells that charge through the light's own power jack, so it works plugged
in or not, and there's no phone app: everything is set up from a web page the
light serves itself.

* Polls the public NHL score feed (`api-web.nhle.com`): the game's own small
  feed every 5 s while one of your teams is playing, and the all-games feed
  now and then to find the next game
* Pick any number of favorite teams
* **TV delay** setting so the light goes off when *you* see the goal, not
  30 s early
* Plays your own `horn.wav` (upload it from the browser), or a built-in
  synthesized horn + siren if none is installed
* Firmware updates over WiFi from the same web page, so the light does not
  have to come apart again
* Goals that are overturned on review are handled, and goals scored
  before power-up are ignored
* Light patterns: **Lighthouse** (default: a narrow beam sweeps around the
  tower, one bank flashing after another), **Spin** (softer, with a fading
  tail), **Chase**, **Strobe**, **Alternate**, with adjustable speed and brightness.
  Every pattern stays at three flashes a second or fewer, the usual limit for
  people with photosensitive epilepsy

  ![Lighthouse pattern](docs/lighthouse_pattern.png)
* The housing's original buttons: TEST to test/stop, VOL+ / VOL- to change the
  volume. They work with or without WiFi
* Several lights on one network: give each its own name

Hardware and wiring: **[docs/WIRING.md](docs/WIRING.md)**

## Flash from a browser (first install, over USB)

`firmware/redlight-xiao-c6-full-0x0.bin` is a ready-built image for the Seeed
XIAO ESP32-C6 (bootloader, partition table and firmware in one file).

1. Download the file, and plug the XIAO into a computer with a USB-C **data** cable.
2. In Chrome or Edge, open <https://espressif.github.io/esptool-js/>.
3. Click **Connect** and pick the XIAO's serial port ("USB JTAG/serial debug unit").
4. Set **Flash Address** to `0x0`, choose the file, and click **Program**.
5. When it finishes, unplug and replug the XIAO (or press its reset button).

The full image erases the WiFi details, the settings and the horn. If no port
shows up, or the board keeps resetting, hold the XIAO's **BOOT** button while
plugging it in.

## Update over WiFi

Once the light is on your network, later firmware goes in from its web page:

1. Download `firmware/redlight-xiao-c6-update.bin`.
2. Open the light's page (**http://goallight.local** unless you renamed it) and
   press **Install an update**. Sign in as `admin` with the light's password,
   choose the file and press **Install update**.
3. Leave the light switched on. After about a minute it restarts, and the
   page's **Installed build** line shows the new build date.

The password is one you choose, under **Password** at the bottom of the page.
Until there is one, updates over WiFi are off, so nobody else on your network
can put their own firmware on the light. Firmware from before passwords existed
doesn't ask for one.

WiFi details, settings and the horn are kept. The update is written beside the
running firmware and only takes over once it has arrived whole. If the new
firmware then cannot start up and reach WiFi, the light goes back to the
previous firmware at its next restart.

The update file is for the web page only. Over USB, always flash the full
image at `0x0`: after a WiFi update the running firmware can be in the second
slot, where a file written to `0x10000` would not be used.

A board last flashed before WiFi updates existed has the old storage layout.
Its page says so under **Firmware**; flash the full image once over USB.

The images are rebuilt by hand, so they can lag behind the source. Every push
also builds them on GitHub: under **Actions**, open the newest **Check** run and
download `redlight-xiao-c6`. Or build with PlatformIO (below).

## Build & flash

Install [PlatformIO](https://platformio.org/install) (VS Code extension or CLI), then:

```bash
pio run -e xiao_c6 -t upload     # Seeed XIAO ESP32-C6 (the board on the tower PCB)
pio run -e esp32c6 -t upload     # ESP32-C6 DevKitC-1
pio device monitor               # serial log
```

If upload won't start, hold **BOOT** while plugging in USB.

The platform and both libraries are pinned to exact versions in
`platformio.ini`, so the same source always gives the same firmware.

`tools/run_tests.sh` runs the PC tests: goal tracking against scripted games,
the buttons, the web page's passwords and uploads, the flash rate of every
pattern, the HTTP reader and the horn decoder. It needs `g++`, `ffmpeg` and one
finished build (for the ArduinoJson library).

The build uses USB-CDC for `Serial` (right for XIAO boards). On a board whose
USB goes through a UART chip, remove `-D ARDUINO_USB_CDC_ON_BOOT=1` to see logs.

## First-time setup

1. Power it up. It creates a WiFi network called **`GoalLight-Setup-`** and four
   characters that differ from light to light.
2. Join it from your phone. A captive portal opens (if not, browse to
   `192.168.4.1`). Choose your home WiFi and enter its password. If you have more
   than one light, also give this one its own name there, such as `garage`.
3. It joins your network. Open **http://goallight.local**, or the name you
   gave it (or the IP printed on the serial monitor / shown in your router).
4. Tick your teams, set the TV delay, and hit **Save**. Press **Test goal**.
5. Set a **Password** at the bottom of the page. Updates over WiFi and the WiFi
   reset ask for it.

**If the WiFi is down**, TEST, the volume buttons, the lights and the horn still
work. The light keeps trying the network it knows for two minutes, then opens
its setup network for three, and goes on taking turns until it is connected.

**To start over** (new router, forgotten password), hold **TEST** for 10 seconds.
All the lights flash three times, and the light forgets the WiFi details and the
password. Teams, settings and the horn stay.

## The horn sound

The original sound lived on the fried board, so you'll need to supply one:
a recording of a goal horn, your team's arena horn + goal song, etc. Convert
it and upload from the web page:

```bash
./tools/make_horn.sh goal-horn.mp3            # -> horn.wav, first 30 s (needs ffmpeg)
./tools/make_horn.sh goal-horn.mp3 horn.wav 45   # keep 45 s
```

The script writes a mono **IMA ADPCM** WAV, a compressed format a quarter the
size of plain 16-bit audio: about 11 KB per second at its 22 kHz. The light has
about 600 KB for the horn, so that is about 50 s. A plain **16-bit PCM** WAV
(mono or stereo, any sample rate) plays too, but only about 13 s of it fits.
Uploading a horn replaces the one that was there; a file that is too big or
isn't a WAV is refused and leaves the old one alone. The horn plays once per
goal, and the lights run for the **Light duration** setting.

## Syncing to your TV

Cable/satellite is typically 5–15 s behind the live feed and streaming
30–60 s or more. Leave the delay at 0 for one game and time how long it is
from the light going off to seeing the goal on your TV. Put that number in
**TV / stream delay**.

The light can only be as quick as the NHL's feed. Measured during a game, the
NHL's servers refresh their data about every 15 s, and the feed is then served
through a cache that can hold an answer for another 20 s. The firmware asks
past that cache while a game is on (`NHL_SKIP_CACHE` in `src/config.h`), so
the light fires within about 5 to 20 s of the goal being entered. On
cable or over-the-air TV, that can still be a few seconds after you see it.

The status box on the web page shows how the last poll went, how long it took
and the WiFi signal. Polls that often fail or take seconds point to a weak
signal where the light sits.

## Project layout

```
src/config.h      pins and defaults
src/main.cpp      startup and main loop
src/wifi_link.cpp joining WiFi and the setup network (runs in its own task)
src/buttons.cpp   TEST, VOL+, VOL-
src/nhl.cpp       NHL score polling + goal detection (runs in its own task)
src/httpget.h     the small HTTP reader the polling uses (PC test: tools/test_httpget.cpp)
src/tower.cpp     light sequencing / patterns (runs in its own task)
src/celebrate.cpp goal celebration, WAV player, synth siren
src/web.cpp       settings page, status, horn upload, firmware update
src/settings.cpp  settings stored in flash (NVS)
src/names.h       turns a typed name into a network name
src/wav.h         reads a horn file's header
src/adpcm.h       decoder for compressed (IMA ADPCM) horn files (PC test: tools/test_adpcm.cpp)
tools/make_horn.sh audio conversion helper
tools/run_tests.sh builds and runs the PC tests (tools/test_*.cpp, tools/stubs/)
cad/              circuit boards, LED strips and printed parts (each folder has a README)
docs/WIRING.md    parts list and schematic
docs/PLAN.md      build notes and decisions
```
