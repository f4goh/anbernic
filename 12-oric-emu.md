# ORIC Emulator Project

## Overview

This project is a complete ORIC Atmos computer emulator written in C, ported from the RP2350-PiZero (`versionhdmi_woz`) firmware to run on:

- Desktop Linux PC (`make` -> `oric-pc`)
- ARM64 handheld devices (`make arm64` -> `oric-arm64`, Anbernic RG40XX H / muOS)

The emulator reproduces the main ORIC hardware components (including Microdisc floppy controller, Monitor / Woz MiniAssembler, and ACIA 6551 UART on PC) while providing modern input, audio, OSD configuration, and storage features.

![start](images/oricEmu/start.png)

---

# Building & Running

From `anbernic/src/oric`:

```bash
make        # Build PC version (oric-pc)
make arm64  # Build Anbernic ARM64 version (oric-arm64)
make clean  # Remove binaries
```

### Command-Line Arguments (PC)

```bash
./oric-pc                  # Standard boot (uses oric.cfg)
./oric-pc game.tap         # Atmos mode + auto-mount & CLOAD""
./oric-pc disk.dsk         # Microdisc mode + mount in drive A: & boot
```

---

# Implemented Features

## 6502 CPU Emulation

- Full MOS 6502 CPU emulation (`vrEmu6502`).
- Cycle-accurate 1 MHz real-time execution.
- IRQ (VIA, ACIA 6551, Microdisc) and NMI interrupt handling.
- `WAI` instruction support.

---

## VIA 6522 Emulation

- VIA clock synchronized with 6502 CPU cycles.
- Timer & IRQ generation.
- AY-3-8910 / keyboard matrix interface.

---

## ULA Video Emulation

- TEXT mode and HIRES graphics mode.
- Standard and alternate character sets.
- Video attributes: foreground/background color, inverse video, blink mode, double-height characters.
- 4 selectable CRT palettes: **RGB**, **Green**, **Amber**, **Mono**.
- **Exact integer scaling** in SDL2 (`2x` = `480x448` centered in `640x480` with black borders, resizable) so every character keeps uniform pixel width.

![menu](images/oricEmu/menu.png)

---

## Keyboard Support (PC & Anbernic USB / Bluetooth)

- **PC (`PLATFORM_PC`)**: Uses SDL2 window keyboard events (`SDL_KEYDOWN` / `SDL_KEYUP`) directly—no `/dev/input/eventX` configuration required.
- **Anbernic (`PLATFORM_ANBERNIC`)**: Automatically scans `/dev/input/event0..15` via `EVIOCGBIT` to detect any USB Type-C or Bluetooth keyboard (with optional `keyboard_dev=/dev/input/eventX` override in `oric.cfg`, plus SDL2 fallback).
- Selectable **AZERTY FR** / **QWERTY US** layout.
- Hotkeys:
  - `F1`: NMI
  - `F2`: Reset Oric
  - `F3`: Open Monitor & Woz MiniAssembler
  - `F4` / `F11` / `F12`: Open OSD Configuration Menu

![basic](images/oricEmu/basic.png)

---

## Anbernic & PC Gamepad Support (14 Mappable Inputs)

- **Anbernic RG40XX H**: Direct `evdev` input via `/dev/input/event1` (D-Pad, Left Analog Stick, `A`, `B`, `X`, `Y`, `L1`, `R1`, `L2`, `R2`, `SELECT`, `START`, `MENU`).
- **PC**: `SDL_GameController` + generic `SDL_Joystick` fallback (tested with **Retro Games LTD THEGamepad** `1c59:0026`).
- All **14 inputs** (`UP`, `DOWN`, `LEFT`, `RIGHT`, `A`, `B`, `X`, `Y`, `L1`, `R1`, `L2`, `R2`, `SELECT`, `START`) can be mapped to **any Oric matrix key** directly in the OSD Menu (`4:PAD`), with quick presets (**Fleches**, **ZQSD**, **WASD**, **IJKL**, **Perso**) saved in `oric.cfg` (no CSV files required).
- `MENU` button (or `SELECT + START` on PC gamepads without a dedicated Menu button) opens/closes the OSD Configuration Menu.

![mush](images/oricEmu/mush.png)

![xenon](images/oricEmu/xenon.png)

![obrick](images/oricEmu/obrick.png)

---

## OSD Configuration Menu (100% Gamepad-Navigable)

All `.TAP` / `.DSK` loading, snapshots, and settings can be operated with **just the Anbernic gamepad** (no keyboard needed):

| Action | Gamepad | Keyboard |
| --- | --- | --- |
| Move Up / Down | D-Pad / Left Stick | Up / Down |
| Change Value | D-Pad / Left Stick L/R | Left / Right |
| Switch Tab | `L1` / `R1` | `TAB` |
| Validate / Open | `A` or `START` | `Enter` / `Space` |
| Back / Cancel | `B` | `ESC` |
| Close Menu | `MENU` (or `SELECT+START`) | `F4` / `F11` / `F12` / `ESC` |

Tabs:
1. **`1:FICH`**: `.DSK` browser/mount/save/eject/boot, `.TAP` browser/mount/eject, `Auto-CLOAD ""`, `Reset + CLOAD ""`, `.BMP` screenshot, RAM & `.sna` snapshots, Monitor, Reset, Quit Emulator.
2. **`2:REGL`**: Machine mode (`Atmos Simple` / `Microdisc DSK`), Keyboard (`AZERTY` / `QWERTY`), CRT Palette, Audio Mute/Volume/DC Filter, UART 6551 (PC), Gamepad Preset, Save `oric.cfg`.
3. **`3:SYST`**: Platform, detected keyboard device, gamepad status, UART 6551 status, Microdisc & tape status.
4. **`4:PAD`**: Individual mapping for all 14 gamepad inputs + quick presets.

---

## AY-3-8910 Audio Emulation

- Cycle-synchronized AY-3-8910 (`emu2149`) sample generation at **48 kHz** locked to the 1 MHz 6502 CPU.
- Lock-free SPSC ring buffer (16,384 samples with 2,048-sample pre-buffering) to prevent audio dropouts during video presentation.
- Configurable DC-removal filter, volume (`25%`–`100%`), and mute.

---

## TAP & Microdisc DSK Storage

- **TAP files**: Streaming `.tap` reader, file browser, `CLOAD` / `CSAVE` ROM traps, and automatic `CLOAD""`.
- **Microdisc `.DSK`**: Full WD1793 floppy controller emulation (`MFM_DISK`, dual drives A:/B:, 16 KB overlay RAM, sector/track read & write, auto-save on exit/idle).

![files](images/oricEmu/files.png)

---

## Monitor, Woz MiniAssembler & Snapshots

- Built-in 40x28 Monitor (`F3`): memory dump, 6502 disassembler, single-step execution, and **Woz MiniAssembler**.
- **Snapshots**: 4 fast RAM slots + `save.sna` file save/load (CPU, VIA, PSG, 48 KB RAM) and `.BMP` screen capture.

---

## ACIA 6551 UART (PC Only)

- MOS 6551 ACIA emulation (`$031C-$031F`) bridged to POSIX serial ports (`/dev/ttyUSB0`, `/dev/ttyACM0`) on PC, selectable in `2:REGL` and saved in `oric.cfg`.
- Disabled on Anbernic (`PLATFORM_ANBERNIC`) where USB-serial kernel drivers are not present.

---

## Configuration System (`oric.cfg`)

All settings (machine mode, keyboard layout, CRT palette, audio settings, UART mode, and the 14-button gamepad mapping) are persisted in `oric.cfg` in the working directory and editable directly from the OSD Menu.

---

# Architecture

```text
                         ORIC Emulator
                              |
            +-----------------+-----------------+
            |                 |                 |
        CPU 6502          VIA 6522          Microdisc / ACIA
            |                 |                 |
            |        +--------+--------+        +---> .DSK / /dev/ttyUSB0 (PC)
            |        |                 |
            |     Input             AY PSG (48 kHz)
            |        |                 |
            |   +----+----+         SDL2 Audio
            |   |         |
            | Kbd      Gamepad (14 btns)
            | (SDL2/evdev)
            |
           ULA (4 palettes + 40x28 OSD/Monitor)
            |
       Video SDL2 (Integer Scaling)
```
