---
AIGC:
    Label: "1"
    ContentProducer: 001191440300708461136T1XGW3
    ProduceID: 60c8a2fb1d1509efb339ccb22954ee67_3c148a0ef51211f187d1525400de85a5
    ReservedCode1: SRiUese/rMg11GUzl1hCnfZzv9UkOd9UkEK5Fry1kJ2ipawXf2KCVJBXcZ7Nvzgop4EWW2zE15vm29jzKOKAiTnsyHATrSo/2CEOqXQwHp4SXA1xhOksfIkt4nwwtruaHjXAQEbZJz18T5Dml89AUwBiv3qFTZlhnGGgCquW+VWX2bzDhyRGJQXBIy4=
    ContentPropagator: 001191440300708461136T1XGW3
    PropagateID: 60c8a2fb1d1509efb339ccb22954ee67_3c148a0ef51211f187d1525400de85a5
    ReservedCode2: SRiUese/rMg11GUzl1hCnfZzv9UkOd9UkEK5Fry1kJ2ipawXf2KCVJBXcZ7Nvzgop4EWW2zE15vm29jzKOKAiTnsyHATrSo/2CEOqXQwHp4SXA1xhOksfIkt4nwwtruaHjXAQEbZJz18T5Dml89AUwBiv3qFTZlhnGGgCquW+VWX2bzDhyRGJQXBIy4=
---

# Nica Controller — DIY Control Chain Footswitch for MOD Dwarf

A DIY expression footswitch / control pedal for the [MOD Dwarf](https://mod.audio/dwarf/), built around an **Arduino Nano (ATmega328P)** and speaking the **MOD Control Chain** protocol over RS-485.

Five footswitches (four wired, one spare) plus one external expression pedal input, all mapped as native Control Chain actuators that show up in the MOD web UI like any commercial controller.

> **Status — read before you build.**
> - The **enclosure STL does not match the current PCB.** The footswitch spacing on the board was wrong in the first revision and was later corrected, but the 3D model was never updated. Expect to modify the STL (or the board) to get them to fit together.
> - **Snapshots are supported as of firmware v0.2.0.** A/B/C/D now advertise Control Chain `OPTIONS`, so the host can assign them to Snapshot selection; older builds could not be assigned to Snapshots at all.
> - The PCB itself has uneven footswitch spacing by design heritage — see [Known issues](#known-issues).

<img src="docs/images/hero.jpg" alt="Assembled pedal" width="720">


---

## Why this exists

Commercial Control Chain footswitches are expensive, and the MOD ecosystem is small enough that cheap DIY alternatives are worth documenting. In China the parts cost almost nothing — the whole build is a handful of yuan in switches, an RS-485 transceiver, a Nano clone and some 3D-printed plastic.

The goal was a pedal that:

- works as a first-class Control Chain device (not a MIDI workaround),
- exposes four footswitches for regular parameter assignments,
- keeps one spare footswitch plus an expression input for a **toe-switch expression pedal**,
- fits in a printable enclosure with a hand-soldered PCB.

It meets those requirements. It is not a polished product — see [Known issues](#known-issues).

---

## Photos

| Top view | Side view |
|---|---|
| <img src="docs/images/hero.jpg" width="420"> | <img src="docs/images/side.jpg" width="420"> |

Five footswitches, six status LEDs, RS-485 on an RJ45 jack, expression input on the side. The enclosure is 3D-printed; the PCB is hand-soldered.

## Features

| Feature | Detail |
|---|---|
| Control Chain device | Registered as `Nica Controller`, protocol v0.7, firmware v0.2.0 |
| Footswitches | 5 × momentary; A/B/C/D expose `TOGGLE` / `TRIGGER` **and `OPTIONS`**, T stays `TOGGLE` / `TRIGGER` |
| Snapshots | A/B/C/D can be assigned to Snapshot selection through the `OPTIONS` list served by the host |
| Expression input | 1 × continuous actuator, `REAL` / `INTEGER`, normalized 0.0–1.0 |
| Expression calibration | Stored in on-chip EEPROM, survives power cycles, re-calibratable without reflashing |
| LED feedback | One LED per footswitch, mirrors the assignment value sent by the host |
| Assignment indicator | Onboard D13 LED lights when at least one control is assigned |
| Host sync | LEDs update on local switch presses *and* on host-side changes made in the web UI |

---

## Hardware

### Bill of materials

| Qty | Part | Notes |
|---|---|---|
| 1 | Arduino Nano (ATmega328P, 16 MHz) | Clones are fine |
| 1 | ISL83491 (or MAX3485 / SN75176) | RS-485 transceiver, 3.3 V or 5 V variant |
| 4 + 1 | Momentary footswitches | 4 wired + 1 spare for the toe switch |
| 1 | TRS / TS expression pedal input | Wired to A0 |
| 5 | LEDs + current-limiting resistors | One per footswitch |
| 1 | 3D-printed enclosure | STL under `hardware/enclosure/` — footswitch cutouts do **not** match the current PCB |
| 1 | Custom PCB | Sources and Gerbers under `hardware/pcb/` |

### Pinout

**RS-485 side**

| Nano pin | Signal | Connects to |
|---|---|---|
| D0 / RX | UART RX | ISL83491 `RO` |
| D1 / TX | UART TX | ISL83491 `DI` |
| D2 | DE (driver enable) | ISL83491 `DE` — HIGH = transmit, LOW = receive |
| — | `/RE` | Existing external control circuit on the shield |

D2 is driven HIGH only while a frame is being written, then dropped back to LOW, so the bus stays in receive mode by default.

**Controls**

| Control | Switch pin | LED pin | Actuator ID |
|---|---|---|---|
| A | D3 | D4 | 0 |
| B | D5 | D6 | 1 |
| C | D7 | D8 | 2 |
| D | D11 | D12 | 3 |
| T (spare) | D9 | D10 | 4 |
| EXP | A0 | — | 5 |
| Status | — | D13 (onboard) | — |

- All switch inputs use `INPUT_PULLUP` and are **active LOW** — wire the other leg to GND.
- All LEDs are **active LOW** as well: `LOW` = lit, `HIGH` = off.
- Actuator IDs are assigned at creation time in the order above, so `A` is always ID 0 and `EXP` always ID 5.

### Wiring notes

- D0/D1 are dedicated to the RS-485 link. **The USB serial monitor cannot be used while the pedal is connected to the Dwarf** — same pins.
- Keep the A0 input within 0–5 V. Most expression pedals are potentiometers across VCC/GND, which is safe; check yours before plugging in.
- The expression input is only an analog input, not a TRS sensing input — a toe switch is handled by the spare footswitch `T`, not detected automatically.

### PCB

The board was designed in **EasyEDA** (JLC EDA) and is a single 2-layer board carrying the Nano, the RS-485 transceiver, the five switch footprints, five status LEDs and the expression input header.

| File | Purpose |
|---|---|
| `hardware/pcb/schematic.pdf` | Full schematic, exported from EasyEDA |
| `hardware/pcb/gerber.zip` | Ready-to-order Gerber package — upload as-is to JLCPCB or any fab |
| `hardware/pcb/gerber/` | Same package unpacked, layer by layer (GTL/GBL/GTO/GBO/GTS/GBS/GKO + drill files) |

Two caveats before you order:

- **Switch spacing is uneven.** A dimensioning error in layout means the five footswitches are not evenly spaced (see [Known issues](#known-issues)). The spacing was corrected on the PCB afterwards, but **the enclosure STL was never revised to match** — the model in `hardware/enclosure/` still follows the original spacing, so the board and the printed housing do not line up perfectly. Expect to adjust one of them in your own copy. The Gerbers here are the *as-built* files.
- The EasyEDA **project source** (`.epro`) is not included in this repo yet — only the exported schematic and fabrication data. Open an issue if you need to modify the design and can't work from the PDF.

`FlyingProbeTesting.json` in the Gerber folder is a JLCPCB flying-probe test fixture config generated by the export. Harmless to keep, and useful if you order with flying-probe testing.

---

## Repository layout

```
.
├── firmware/            Arduino sketch + Control Chain stack
│   ├── Nano_CC_Register.ino   Main sketch: pins, debounce, LED sync, calibration
│   └── src/                   Control Chain protocol implementation
├── hardware/
│   ├── pcb/             schematic.pdf, gerber.zip, unpacked gerber/
│   └── enclosure/       enclosure.stl — 3D-printable housing (see caveat: not matched to current PCB)
├── docs/                Photos, original Chinese build notes
│   └── images/          hero.jpg, side.jpg
└── LICENSE
```

---

## Build and flash

1. Install the Arduino IDE and select **Arduino Nano** / **ATmega328P** (old bootloader for most clones).
2. Open `firmware/Nano_CC_Register.ino` — the `src/` folder is part of the sketch, no external libraries required.
3. Flash over USB. D0/D1 are free during upload; disconnect the RS-485 link while flashing to be safe.
4. Wire the pedal to the MOD Dwarf's Control Chain port with a standard RJ45/RS-485 cable.

No third-party libraries are used. `Wire`, `U8g2` and everything OLED-related are deliberately absent.

---

## Usage

### Assigning controls

Once the Dwarf boots, `Nica Controller` appears in the MOD web interface as a device with six actuators. Assign `A`–`D` and `T` to any switchable parameter, and `EXP` to any continuous parameter. Each actuator accepts **one** assignment.

`T` is an ordinary footswitch with identical behaviour to `A`–`D`. It is not a tap-tempo control — despite sitting where a toe switch usually goes.

### Snapshots

`A`–`D` advertise the Control Chain `OPTIONS` mode in addition to `TOGGLE` / `TRIGGER`, which is what the host requires before it will let an actuator switch Snapshots. On assignment the host pushes the list of Snapshot entries; the pedal stores the values (not the captions) and sends the selected index back when the switch is pressed.

Two constraints are deliberate, both driven by the 2 KB SRAM budget:

- Option labels are clipped to 8 bytes when stored. The value list still works; only long Snapshot names look shortened in the web UI. Truncation respects UTF-8 boundaries, so CJK names are cut cleanly instead of turning into mojibake.
- The pedal keeps at most 20 pooled option entries (four switches × five entries per frame). Snapshot lists in a normal pedalboard are well inside that.

### LED behaviour

- A footswitch LED is lit when its assignment value is above the midpoint of the assignment's min/max range.
- LEDs follow both local presses and changes made from the web UI (`CC_EV_UPDATE` and `CC_EV_HOST_UPDATE` are handled identically).
- Unassigning a control turns its LED off.
- D13 lights whenever at least one control is assigned.

### Expression pedal calibration

The raw ADC range of a real expression pedal rarely covers 0–1023, so the firmware stores a per-pedal calibration range in EEPROM.

1. **Calibrate** — power off. Hold **T (D9)** down and power on. The firmware enters calibration mode.
2. Sweep the expression pedal slowly from heel to toe several times so both extremes are sampled.
3. **Release** T, then **press it again**. The captured min/max is written to EEPROM and calibration mode exits.
4. **Normal boot** — keep T released at power-up. The saved range is loaded and A0 is mapped to 0.0–1.0.

Notes:

- A calibration is only accepted if the captured span is at least 10 ADC counts, so a bump while powering on won't wipe a good calibration.
- The press that ends calibration is deliberately swallowed — it does not fire the `T` switch.
- With no valid EEPROM data the firmware falls back to the full 0–1023 range.
- Calibration data occupies a few bytes at EEPROM address 0; nothing else in the firmware uses EEPROM.

---

## Memory budget

An ATmega328P has 2 KB of SRAM and 32 KB of flash, and a Control Chain stack is not small. Snapshot support forces the option-list machinery to be kept, which roughly doubled the SRAM pressure versus the earlier parameter-only build.

The configuration in `firmware/src/config.h` is trimmed to fit:

```c
#define CC_MAX_DEVICES          1
#define CC_MAX_ACTUATORS        6    // A B C D T + EXP
#define CC_MAX_ACTUATORGROUPS   1
#define CC_MAX_ASSIGNMENTS      1    // one assignment per actuator
#define CC_MAX_OPTIONS_ITEMS    20   // 4 switches × 5 pooled option entries
#define CC_OPTIONS_LIST_FRAME_SIZE 5
#define CC_UPDATES_FIFO_SIZE    4
#define MAX_PAGES               1
#define CC_STRING_NOT_SUPPORTED           // no protocol string storage
#define CC_ASSIGNMENT_STRINGS_NOT_STORED  // assignment captions/units parsed, discarded
#define OPTION_LABEL_TEXT_SIZE  8         // wire label fully consumed, 8 bytes kept
```

Measured with `arduino-cli compile --fqbn arduino:avr:nano:cpu=atmega328`:

| Build | Flash | SRAM (globals) | Free for stack |
|---|---|---|---|
| v0.1.0 — parameters only, no Snapshots | 11510 B (37%) | 1654 B (80%) | 394 B |
| v0.2.0 before RAM work | 13292 B (43%) | 1822 B (88%) | 226 B |
| v0.2.0 final | 13238 B (43%) | 1698 B (82%) | 350 B |

The RAM work between the last two rows is what makes Snapshots usable rather than technically-compiling:

- Option labels are stored as 8 bytes instead of 12 (`option_label_t`), cutting the 20-entry pool by 80 bytes. `msg.c` still consumes the full wire label and backs off to a UTF-8 character boundary before copying.
- `CC_UPDATES_FIFO_SIZE` cut from 8 to 4 — 4 queued updates is far more than a 5-switch pedal generates within one poll cycle, and it saves 40 bytes.
- The per-switch `switchHostMin` / `switchHostMax` pair collapsed into a single cached midpoint: the LED only needs `value > midpoint`, so 40 bytes of floats went away.

There is **also a spare I2C header on the PCB for an OLED display, and it is not used**. Enabling `Wire` + `U8g2` alongside the protocol stack does not fit comfortably in the remaining RAM on a 328P, so the display was dropped. The header stays on the board for anyone running a beefier MCU.

---

## Protocol notes

- Control Chain protocol **v0.7**, device URI `Nica Controller`.
- Framing: sync byte → address → command → 16-bit data size → payload → CRC8.
- Commands handled: chain sync, device descriptor request/ack, handshake, control page request, device control, assignment, unassignment, set value, enumeration update.
- Firmware version macros live in `firmware/src/config.h` (`0.2.0`).
- Serial is opened at **115200** in the sketch. Note that `CC_BAUD_RATE` in `control_chain.h` declares 500000 and is not actually applied — check this against your Dwarf before assuming the declared value.

The protocol implementation is derived from [Kiwooky/cc-stompbox](https://github.com/Kiwooky/cc-stompbox), extended here for five switches, an expression input and host-side LED sync.

---

## Known issues

**The enclosure STL does not match the current PCB.** The footswitch spacing was miscalculated in the original PCB layout and later corrected on the board, but the 3D model was never updated. `hardware/enclosure/enclosure.stl` therefore still reflects the old spacing and will not line up perfectly with the Gerbers in this repo. Rework either the STL or the board before printing; treat the two as a starting point, not a matched pair.

**Snapshot option labels are clipped to 8 bytes.** The value list works and switching Snapshots behaves correctly, but long Snapshot names show up shortened in the MOD web UI. The limit exists purely to keep the option pool inside the Nano's 2 KB SRAM; see [Memory budget](#memory-budget).

**PCB switch spacing is uneven.** A dimensioning mistake during PCB layout means the five footswitches are not evenly spaced. It works and feels fine underfoot, but the board is not visually symmetric.

**No OLED support.** See above — RAM, not unwillingness.

**One assignment per actuator.** Deliberate: it keeps `CC_MAX_ASSIGNMENTS` at 1. Multi-assignment would need more RAM.

**Fixed actuator IDs.** Adding or reordering actuators changes IDs and would break existing MOD pedalboards that reference this device.

---

## License

- Firmware and code: **MIT** — see `LICENSE`.
- Hardware design files (PCB, enclosure): **CC BY-SA 4.0** — see `LICENSE-hardware`.

Commercial use is fine. If you sell a revised board, share the design changes back.

---

## Acknowledgements

- [Kiwooky/cc-stompbox](https://github.com/Kiwooky/cc-stompbox) — the Control Chain slave implementation this firmware builds on.
- The MOD Devices forum, and *Whythisreason* in particular, for the practical warning about Nano RAM limits with a display attached — which is exactly why there is no screen on this build.
- Everyone in the MOD community documenting Control Chain hardware so the rest of us could copy it.

---

*Built for fun, in a cheap-parts country. If you build one, open an issue and show me.*
*（内容由AI生成，仅供参考）*
