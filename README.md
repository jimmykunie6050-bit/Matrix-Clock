# Matrix Clock

**A Kunie Homelab Products build.** An ESP32 drives a 64×32 RGB LED matrix as a desk or wall clock with live local weather. It sets itself up from a phone, finds its own location and time zone, and can update itself from this repo's releases.

![Clock face](docs/images/clock-face.png)

> The quick-start guide that ships with each clock is in [`docs/Quick-Start-Guide.pdf`](docs/Quick-Start-Guide.pdf). Building one? See the [assembly guide](docs/ASSEMBLY.md).

---

## What it does

- **Time and date**, 12 or 24 hour, with a blinking colon.
- **Live weather** from [Open-Meteo](https://open-meteo.com) (free, no API key): animated condition icon, current temperature, today's high/low and a one-word condition. The temperature turns cyan at freezing or below and orange at 85 °F or above.
- **No personal settings in the firmware.** Every clock runs the same build:
  - Wi-Fi is entered on a phone through a captive portal.
  - Location comes from the internet connection (IP lookup), or from a city or ZIP typed on the setup page.
  - Time zone and daylight saving come from the weather service for that location, re-checked every 10 minutes, so DST changes need no update.
  - Units, 12/24 h, day and night brightness, and night hours are set on the same page.
- **Remote updates.** Once a day the clock checks this repo's latest release and installs a newer firmware by itself.
- **Factory reset** without opening the case: plug in and unplug 3 times, each within 5 seconds.

## How it works

```
               ┌──────────────── ESP32-DevKitC (38-pin) ────────────────┐
 Phone ──Wi-Fi─▶ WiFiManager captive portal (first setup / settings page) │
               │                                                         │
 Internet ◀────┤ ip-api.com ........ approximate location (if no ZIP set)│
               │ Open-Meteo geocode . city/ZIP → lat/lon                 │
               │ Open-Meteo forecast  weather + UTC offset (DST aware)   │
               │ pool.ntp.org ....... time                               │
               │ GitHub releases .... version.txt / firmware.bin (daily) │
               │                                                         │
               │ I2S DMA, double-buffered ──▶ HUB75 adapter ──▶ 64×32 P3 │
               └─────────────────────────────────────────────────────────┘
```

The display library streams the frame buffer to the panel over I2S DMA, so redraws never stall the network code. Settings live in ESP32 flash (`Preferences`), so a power cut loses nothing.

## Hardware

| Part | Notes |
|---|---|
| ESP32-DevKitC-32, 38-pin, USB-C | Any classic ESP32 with enough GPIO. |
| ESP32 HUB75 matrix adapter (Seengreat-style, "V2" pin map) | The ESP32 plugs straight in; no hand wiring. |
| Waveshare P3 64×32 RGB matrix | 192 × 96 mm. Other 64×32 HUB75 panels should work, but the case is sized for this one. |
| USB-C panel-mount extension (female flange, 30 cm) | Power input on the v2 case; the male end plugs into the adapter's USB-C port. |
| 5 V USB charger, 2.4 A or more | Supplied by the recipient. |
| Screws | M4 × 6 socket head (adapter to case, ×4), the two M3 screws for the USB-C flange. |
| Panel mount | The panel's 4 magnetic feet, plus 4 plain steel washers, 11 × 1 mm, glued into the post tops. |

**Adapter pin map (V2):** R1 18, G1 17, B1 19, R2 21, G2 23, B2 27, A 26, B 16, C 25, D 4, E 22, LAT 2, OE 32, CLK 33.

**Power path.** Inside the case, the USB-C extension plugs into the **adapter's own USB-C power port**, not the ESP32's. The adapter puts that 5 V straight onto its rail, which feeds both the panel (up to about 2 A at full white) and the ESP32. That keeps the panel current out of the ESP32 board's USB input, which isn't built for it.

- Tested: the adapter's port powers up from both USB-C to USB-C and USB-A to C charger cables.
- When flashing over the ESP32's own USB port, unplug the adapter's power first, so two supplies aren't feeding the board at once.

## Building the firmware

1. Install **Arduino IDE 2.x** and the **esp32 board package** (tested with 3.3.12). On Windows, install the Silicon Labs **CP210x** USB driver if the board doesn't show up as a COM port.
2. Library Manager:
   - *ESP32 HUB75 LED MATRIX PANEL DMA Display* by mrcodetastic (3.x), choose **Install All**
   - *ArduinoJson* by Benoit Blanchon (7.x)
   - *WiFiManager* by tzapu (2.0.17 or newer)
3. Open `firmware/matrix_clock/matrix_clock.ino`.
4. **Copy `secrets.example.h` to `secrets.h`** in the same folder and set your own network-upload password. `secrets.h` is git-ignored, and the sketch refuses to build without it.
5. Tools menu: Board **ESP32 Dev Module**, Partition Scheme **Minimal SPIFFS (1.9MB APP with OTA)**. The default partition is too small and leaves no room for updates.
6. Upload. If it stalls at `Connecting...`, hold the **BOOT** button until writing starts.

Build settings at the top of the sketch:

| Setting | Meaning |
|---|---|
| `FW_VERSION` | Integer compared with the release's `version.txt`. Bump it for every release. |
| `UPDATE_BASE` | Where the clock looks for updates. Points at this repo's latest release. |
| `PANEL_CLKPHASE` | `false` for the Waveshare P3. Flip it if the image is shifted by one pixel or speckled. |
| `ADAPTER_REV` | `2` for the V2 adapter pin map. |

After the first USB flash you can also upload over Wi-Fi: pick the `matrix-clock` network port in the Arduino IDE. Windows Firewall may need to allow `espota.exe`.

## Releasing an update

The clocks download `…/releases/latest/download/version.txt` and, if that number is higher than their own `FW_VERSION`, `…/releases/latest/download/firmware.bin`.

1. Bump `FW_VERSION` (for example 202 → 203) and build.
2. **Sketch → Export Compiled Binary.** Rename `matrix_clock.ino.bin` (not the `.bootloader` or `.partitions` file) to **`firmware.bin`**.
3. Make a text file **`version.txt`** holding only the number, e.g. `203`.
4. On GitHub, **Releases → Draft a new release**, tag `v203`, attach both files and publish it as the latest release.

Every clock picks it up within a day. The screen shows `UPDATE / DOWNLOADING / DO NOT UNPLUG`, then restarts.

> Test each release on your own clock first. A bad build would reach every clock at once.

## The case (v2)

Print files are in [`case/v2/print`](case/v2/print). The 3MF files carry the settings: case 3 walls 20 % infill, stand 3 walls 25 %, pegs 100 %, template 2 walls 15 %. PLA or PETG, no supports. In Bambu Studio, select your printer after opening so the per-part settings load.

| Part | Prints | Notes |
|---|---|---|
| Case | back down | 7.88 × 4.10 × 2.07 in. The panel's own magnetic feet sit on steel washers (11 × 1 mm) glued into four short flared posts at the insert spacing, 172.88 × 59.41 mm; adapter screws to four pads with M4 heads counterbored flush. USB-C flange sits flush in a pocket on the bottom edge. |
| Counter stand | on its base | Leans the clock back 12°. The opening at the bottom lets the USB-C cable pass behind it. |
| Hanging pegs (×2) | standing on their heads | Glue into the stand's two holes with CA glue; the step on each peg sets the depth. The clock's keyholes hang on them. |
| Wall template | flat | Hold it level, arrow up, and mark through the two holes. The screws end up 5½ in apart. |

`case/v2/source` holds the parametric model (Partdown, from Claude's 3D Builds). `case/v1` is the original barrel-jack case, generated with `make_case.py` (Python + manifold3d).

Known limits of v2:
- Counterbores start on the bed, so the step into each screw hole is an overhang. In Bambu Studio, set Quality → Bridging → **Counterbore hole bridging** to *Partially bridged* for clean holes.
- The USB-C socket's own screw spacing leaves about 0.85 mm of plastic between each screw and the opening for the socket body. Drive those screws gently; a drop of CA glue on the flange adds insurance.
- The opening for the socket body has only 0.1 mm clearance per side. If the socket won't go in, raise `body_clear` to 0.15 mm.

## Home Assistant sensor display (side project)

[`ha-sensor-display`](ha-sensor-display) is an ESPHome config that turns the same hardware into a rotating display of Home Assistant sensors (indoor, outdoor and pool temperatures, color-coded). **Not yet tested on hardware.** Secrets use ESPHome's `!secret`.

## Troubleshooting

| Symptom | Fix |
|---|---|
| `SETUP` shows after it was working | It can't reach the saved Wi-Fi. Join the `CLOCK-xxxx` network and use Configure WiFi. |
| Setup page doesn't open | Browse to `192.168.4.1` while joined to the clock's network. |
| `LOCATION NOT FOUND` | The typed place wasn't found, so it fell back to automatic. Try a ZIP code. |
| Image shifted one pixel, specks | Flip `PANEL_CLKPHASE`. |
| Flicker or restarts at high brightness | Use a stronger charger, or lower day brightness. |
| Upload: `Wrong boot mode` | Hold BOOT through `Connecting...`. |

## Security notes

- No Wi-Fi passwords, keys or locations are in this repo. The network-upload password lives only in your local `secrets.h`.
- The update download doesn't verify GitHub's TLS certificate (`setInsecure`). Someone able to tamper with a recipient's network traffic could push firmware. Pinning GitHub's root certificate is a possible future improvement.

## License

[MIT](LICENSE): free to use, change and share, with the copyright notice kept.

---

*Kunie Homelab Products*
