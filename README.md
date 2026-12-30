# SEQTRAK display

A small touch screen for the Yamaha SEQTRAK. It connects over Bluetooth, shows what the SEQTRAK is doing, and lets you
edit synth and DX sounds in depth, without a phone or a computer.

![Render of the screen in its case, standing behind the knobs of a SEQTRAK](docs/images/case.png)

*Computer render of the case on a SEQTRAK, with a picture from the program on the screen.*

![Four screens: a synth sound, its filter, the DX editor and the synth editor](docs/images/overview.png)

It runs on a ready-made board, the ESP32-2432S028R, so there is nothing to solder. This repository has the program, its
source, and a 3D printable case that sits on the back edge of the SEQTRAK, with room for a battery.

- [Features](#features)
- [What you need](#what-you-need)
- [Install the program](#install-the-program)
- [Connect the SEQTRAK](#connect-the-seqtrak)
- [Print and build the case](#print-and-build-the-case)
- [How to use it](docs/manual.md) (every screen and setting explained)
- [How it works](#how-it-works)
- [If something goes wrong](#if-something-goes-wrong)
- [Build it yourself](#build-it-yourself)

## Features

- **Always in view:** the active track, its sound, its volume, tempo, and whether the SEQTRAK is playing.
- **The four Sound Design knobs:** what each one changes right now, its value, and a small drawing of the filter,
  envelope, EQ and so on. It follows the page you choose on the SEQTRAK.
- **Sound category map:** which drum key selects which category of sounds.
- **DX editor:** all four operators, algorithm, LFO and pitch envelope.
- **Synth editor:** up to eight layers per sound, each with its own waveform (2024 to choose from), tuning, filters,
  envelopes, LFO and EQ.
- **SAVE:** stores a changed sound as a new sound under FAVORITE.
- **Track type:** changes a drum track to a drum, drum kit or synth track.
- **Mute sign:** a crossed speaker when the active track is muted.

These all work on a real board with a real SEQTRAK. Two details are less certain: [the manual](docs/manual.md) says which.

## What you need

A Yamaha SEQTRAK (changing the type of a track needs SEQTRAK OS 2.00 or later) and the screen. The case and the battery
are optional: the screen also runs from any USB phone charger.

Shop pages were checked on 30 December 2026. Prices and stock change, and none of the links earn anything.

### The screen

| | |
|---|---|
| Model | **ESP32-2432S028R**, also sold as "Cheap Yellow Display" or CYD |
| Screen | 2.8 inch, 320 x 240 pixels, resistive touch |
| Processor | ESP32-WROOM-32 with Bluetooth, 4 MB flash |
| Power | 5 V over USB |
| Size | about 86 x 50 mm |
| Where to buy | [Nettigo](https://nettigo.eu/products/cheap-yellow-display-2-8-lcd-esp32-wroom-32-ready-to-use-module-gui-esp32-2432s028r) (Poland, about €18, in stock when checked), or search any large shop for "ESP32-2432S028R" |

Check these before you buy:

- The name must end in **R**, for resistive touch. The version ending in C has another kind of touch screen and will not work.
- Take the 2.8 inch board with the plain ESP32. The same shops sell 2.4 and 3.5 inch boards that look alike.
- Some boards have one micro-USB port, others have micro-USB and USB-C. The Nettigo one has both. The program recognises
  both kinds of screen used on these boards, but was only tried on one board. On boards with USB-C, use a USB-A to USB-C
  cable: [USB-C to USB-C often gives no power](https://www.atomic14.com/esp32/boards/esp32-2432s028r/).

### The battery board (optional)

| | |
|---|---|
| Model | **18650 Battery Shield V3**, for one cell |
| Output | 5 V on a full-size USB-A port, with an on/off switch |
| Charging | micro-USB, 5 V, about 0.5 A |
| Size | about 105 x 30 mm; **99.3 x 29.5 mm** after snapping off the narrow strips at both ends |
| Where to buy | [AliExpress](https://www.aliexpress.com/item/32996504176.html) (about €2.50, available when checked) or [Christians Technikshop](https://www.christians-shop.de/en/power-supply-batteries/18650-battery-shield-v3-charging-module-5v-3v-arduino-esp32) (Germany, €2.73, out of stock when checked) |

- The battery sled in the case only fits the version for **one** cell, without pins soldered on. Compare the size: boards
  with the same name for two or four cells, and the V8 and V9, are different.
- You also need one 18650 lithium-ion cell from a shop you trust.

> **Take care with the cell.** Look at the + and - marks on the board before you put it in: the wrong way round destroys the
> board and can be dangerous. Use one cell, never a damaged one, and do not leave it charging unattended. The switch only
> turns off the USB port; the 5V and 3V solder points stay live. Take the cell out if you store it for a long time.

### For the case

- About 125 g of PETG
- 4 M3x16 screws (screen) and 4 **M3x6** screws (battery board; longer ones stick out and jam the sled)
- 3 self-adhesive rubber feet, 10 x 3 mm
- Thin double-sided tape
- A USB-A cable of about 30 cm that fits the screen's USB port

## Install the program

This replaces whatever program is on the board now. You need a computer with Chrome or Edge.

1. Download [seqtrak-display.bin](firmware/seqtrak-display.bin) (open the link, then press the download button).
2. Connect the board to the computer with a USB cable that carries data. Some cables only charge.
3. Open <https://espressif.github.io/esptool-js/>.
4. Set the baud rate to 460800, press **Connect** and choose the USB serial port. On a Mac its name has "usbserial" or
   "wchusbserial" in it. If it does not connect, hold the BOOT button on the board while you press Connect.
5. Set the flash address to **0x0** and choose `seqtrak-display.bin`.
6. Press **Program**. When it is done, press RST on the board.

To update later, do the same again.

## Connect the SEQTRAK

1. Close the SEQTRAK app on your phone or tablet. The SEQTRAK takes one Bluetooth connection at a time.
2. On the SEQTRAK, hold **ALL** and press **SWING**. Do this each time you switch it on.
3. The display finds it by itself.

If the SEQTRAK does not send its values, the display switches on up to two of its MIDI settings: sending SysEx, and sending
Control Change / Bank Select / Program Change, both over Bluetooth.

## Print and build the case

![The five parts of the case](docs/images/case-parts.png)

The case stands behind KICK and SNARE and leaves all buttons and knobs free. Under the screen is a sled for the battery
board, which slides out to the left.

![Render of the back, with the battery sled under the screen and the levelling foot](docs/images/case-back.png)

*Render of the back: the battery sits under the screen, the levelling foot is at the other end.*

- [seqtrak-screen-case.3mf](case/seqtrak-screen-case.3mf): all five parts, laid out on the plate. Print this one.
- [seqtrak-battery-sled.3mf](case/seqtrak-battery-sled.3mf): only the battery sled, the same as in the file above, for a reprint.

Print in PETG, without supports. The files suggest walls and infill for each part. They were laid out for a Bambu Lab P2S.

1. Stick two rubber feet under the clip bracket and one under the levelling foot, in the round recesses.
2. Lay the screen between the front frame and the back shell, with its USB port at the opening. Fix them to the bracket with
   the four M3x16 screws.
3. Snap the narrow strips off both ends of the battery board. Fix the board on the sled with the four M3x6 screws. Two of
   the holes are short slots, because these boards differ a little.
4. Slide the sled into the base from the left, with the USB-A port on the left and the switch and charging port at the back.
   Hold the sled when you plug in the cable.
5. Put the bracket on the back edge of the SEQTRAK, behind KICK and SNARE, and the levelling foot at the other end so that
   it does not rock. Fix both with thin double-sided tape: they fit snugly, but there is no edge for them to click onto.
   Keep the tape off ports, vents and labels.
6. Connect the battery board to the screen with the short USB cable and switch it on.

**Good to know**

- Never lift the SEQTRAK by the screen.
- The case has been printed, and its clips and battery sled fit. The SEQTRAK's body is 25.8 mm high at the back edge.
- There is room for about 23 mm from the underside of the battery board to the top of the cell. Boards differ, so measure
  yours first.
- The strength was only estimated on a computer. The case holds a lithium cell, so look it over critically before you rely on it.

## How it works

The board behaves like the phone app: it opens a Bluetooth MIDI connection and exchanges messages with the SEQTRAK.

- Turning a knob makes the SEQTRAK send a MIDI message, which the display shows at once.
- Things that it does not announce, such as the name of the sound, are read with SysEx questions, many times a second, and
  mostly about what is on the screen.
- In the editors the display sends the new value and then reads it back. The line under the value turns green when the
  SEQTRAK took it, and red when it kept its own.
- The names of the factory sounds and waveforms are stored in the program.

## If something goes wrong

- **It keeps looking or hangs at "Connecting":** charge the SEQTRAK, switch it off and on, close every app that uses it, hold
  ALL and press SWING, and restart the display with RST. A low SEQTRAK battery may have been the cause once.
- **The program cannot be installed:** try another USB cable, and hold BOOT while you press Connect.
- **Something else:** the board writes a status line every five seconds on its serial port, at 115200 baud. The installation
  page shows it under Console. Add a few lines when you open an issue here.

## Build it yourself

Only needed if you want to change the program. On Linux (x86-64) with curl, git, unzip, Python 3 and g++:

```
firmware/setup.sh ~/esp              # downloads the tools, about 1 GB
firmware/build.sh ~/esp ~/esp/out    # makes ~/esp/out/merged.bin, to flash at 0x0
firmware/test/run.sh ~/esp           # runs the tests against a simulated SEQTRAK
```

`firmware/src` is the program. `gen_presets.py` and `gen_waves.py` make its lists of sounds and waveforms from the tables in
seqtrak-docs. It uses Arduino-ESP32 3.3.13, NimBLE-Arduino 2.6.1 and LovyanGFX 1.3.2.

## Licence

The display's own code, the case and the documentation: [MIT](LICENSE), Copyright (c) 2026 PieterDes. The work of others keeps its own
licence, listed below.

## Thanks and licences of others

- [seqtrak-docs](https://github.com/jaeggerr/seqtrak-docs) (MIT, Copyright (c) 2026 Jaeger): how the SEQTRAK's messages work, and
  the lists of factory sounds and waveforms.
- [seqtrak-sidecar](https://github.com/VNAelectro/seqtrak-sidecar): the idea for the layout, and the pictures of the DX
  algorithms in its manual. None of its code is used.
- [SEQTRAK Studio](https://github.com/zzliu-coder/seqtrak-studio): showed that a sound can be saved over MIDI. None of its code is used.
- The program file contains [Arduino-ESP32](https://github.com/espressif/arduino-esp32) (LGPL 2.1, with Espressif's ESP-IDF
  libraries), [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) (Apache 2.0) and
  [LovyanGFX](https://github.com/lovyan03/LovyanGFX) (FreeBSD licence). Their licence texts are in [licenses](licenses).

Not affiliated with or endorsed by Yamaha. SEQTRAK is a trademark of Yamaha Corporation. Use this at your own risk, and save
your project on the SEQTRAK before you edit.
