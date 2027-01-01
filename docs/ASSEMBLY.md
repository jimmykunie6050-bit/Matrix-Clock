# Assembling a Matrix Clock (v2 case)

About 20 minutes per clock, once the parts are printed. Photos are from the first v2 build.

## What you need

| Part | Qty | Notes |
|---|---|---|
| Printed case (`case/v2/print`) | 1 | Counterbore hole bridging set to *Partially bridged* in the slicer |
| Printed counter stand + 2 pegs | 1 set | Pegs glued in with CA glue before boxing |
| Printed wall template | 1 | |
| Waveshare P3 64×32 panel | 1 | Comes with its HUB75 ribbon and 5 V power lead |
| Seengreat RGB Matrix Adapter (Rev 2.2) + ESP32-DevKitC-32 | 1 | ESP32 plugged into the adapter, flashed with firmware 204 or later |
| USB-C panel-mount extension, 30 cm | 1 | Supplied screws fix the flange |
| M4 × 6 socket head screws | 4 | Adapter to case. They cut their own thread in the 3.3 mm holes |
| Magnetic feet | 4 | Come with the panel; they screw into its brass inserts |
| Plain steel washers, 11 × 1 mm | 4 | Glued into the post tops. Check each one sticks to a magnet (stainless often won't) |
| Tools | | 3 mm hex key (M4), small Phillips, thin CA glue |

## 1. Fit the USB-C socket

Feed the extension's plug end into the case through the pocket in the bottom edge, then seat the flange flush in the pocket.

![Socket going in](images/assembly/01-socket-insert.jpg)

Drive the two flange screws **gently**, stopping when snug. The plastic beside each screw is under 1 mm thick.

![Socket mounted](images/assembly/02-socket-mounted.jpg)

## 2. Route the cable

Loop the extension's cable loosely inside the case so the plug can reach the adapter's **USB IN** port.

![Cable routed](images/assembly/03-cable-routed.jpg)

## 3. Mount the adapter

Set the adapter (with the ESP32 plugged in) on its four pads and screw it down from the **back** of the case with the four M4 × 6 screws. The heads sit below the back surface. Plug the extension into the adapter's **USB IN** port, not the ESP32's own USB port.

![Adapter mounted](images/assembly/04-adapter-mounted.jpg)

> **Power path:** the adapter's USB IN feeds its 5 V rail, which powers both the panel and the ESP32. Panel current never goes through the ESP32 board.

## 4. Wire the panel

1. Plug the panel's **power lead** into the adapter's 5 V / GND header and the panel's **VCC / GND** socket.
2. Plug the **HUB75 ribbon** into the adapter's HUB75 port and the panel's **input** connector, marked `PUT_IN` (the arrows on the panel point away from it).

![Panel wiring](images/assembly/05-panel-wiring.jpg)
![Ribbon in the panel's input](images/assembly/05b-ribbon-input.jpg)
![Panel power](images/assembly/06-panel-power.jpg)

## 5. Close it up

1. Put a thin drop of CA in each post-top pocket and press a washer in flat, flush with the top.
2. Screw the four magnetic feet into the panel's corner inserts.
3. Lay the panel in, LEDs out, with the wiring tucked behind it. The magnets land on the washers and pull it down; the snug pocket keeps it from sliding, even on the wall.

No screws go into the panel, so small differences in hole spacing between panels don't matter, and the panel pops out for service.

![Washers in the post tops](images/assembly/07a-magnet-posts.jpg)
![Magnetic feet on the panel](images/assembly/07b-magnet-feet.jpg)

## 6. Power on

Plug in a 5 V USB charger (2.4 A or more). The clock shows **SETUP** and its `CLOCK-xxxx` network. From here the [quick-start guide](Quick-Start-Guide.pdf) takes over.

![First power-on](images/assembly/08-first-power-on.jpg)

## Before boxing a gift

- [ ] Panel sits fully down on all four magnets, flush with the case front
- [ ] Clock completes setup on your Wi-Fi, then factory reset (plug in and unplug 3 times, each within 5 seconds) so the recipient starts fresh
- [ ] Hangs on the stand pegs and on the wall template's screw spacing
- [ ] Box: clock, USB-C cable, stand (pegs glued), wall template, quick-start guide
