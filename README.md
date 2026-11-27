# openpal4esp32s3

Native port of [SDLPAL](https://github.com/sdlpal/sdlpal) — the open-source, reverse-engineered reimplementation of the 1995 DOS RPG *仙剑奇侠传 (The Legend of Sword and Fairy)* — to the ESP32-S3.

> Status: **boots on hardware to the title screen with music, and the USB keyboard opens the main menu** (2026-11-27). The whole SDLPAL engine (game logic, script VM, battle system, RIX/OPL music, VOC sound) runs with the ILI9341 LCD, I2S audio and USB HID keyboard drivers. Gameplay (new game, battles, save/load) is not verified yet. See [docs/porting-plan.md](docs/porting-plan.md).

## How it works

SDLPAL is a C reimplementation of the original game engine, written from reverse engineering of the DOS executable (the same approach OpenDUNE took for Dune II). It runs on top of SDL. This port does **not** port SDL; it provides:

- `port/sdl/SDL.h` + `port/sdl_esp.c`: the small SDL2 subset the engine core uses (types, ticks, keyboard events, audio callback, 8bpp surfaces), about 600 lines on top of FreeRTOS / ESP-IDF.
- `port/video_esp.c`: SDLPAL's `video.h` without a renderer. The 320x200 8bpp screen is handed to the board as rectangles + an RGB565 palette.
- `overlay/font.c`: upstream `font.c` with one `ESP_PLATFORM` change, so that the 2MB Unifont table stays in flash instead of internal RAM.

Upstream SDLPAL is a git submodule and is not modified.

Board drivers in `src/esp/main/` (adapted from tiny386hen):

- `lcd_ili9341.c`: 8bpp → RGB565 in 20-line bands, two internal DMA buffers, SPI 60MHz.
- `i2s_audio.c`: a task on core 0 runs SDLPAL's mixer (RIX/OPL music + VOC sound) and writes 16-bit stereo to the I2S DAC; the game runs on core 1.
- `usb_keyboard.c`: USB HID boot keyboards (hot-plug, hubs); HID usage IDs go straight to the engine as SDL2 scancodes.

## Controls (USB keyboard)

| Key | Action |
| --- | --- |
| Arrow keys / numpad 2 4 6 8 | Walk, move the cursor |
| Enter / Space / Left Ctrl | Search, talk, confirm |
| Esc / Insert / Alt | Menu, cancel |
| PgUp / PgDn / Home / End | Scroll lists |
| A R D E W Q F S | Battle: auto, repeat, defend, use item, throw item, flee, force, status |

## Hardware

Same board as OpenDUNE4ESP32S3 / [tiny386hen](https://github.com/easymcucourse/tiny386hen) (`make/esp-ili9341`):

- ESP32-S3, 16MB flash, 8MB octal PSRAM
- ILI9341 320x240 SPI LCD (the 320x200 picture with 20-pixel black bars)
- microSD card on SDMMC 4-bit (FAT32)
- I2S DAC/amplifier
- USB host for an HID keyboard

Pins are defined in [src/esp/main/board_ili9341.h](src/esp/main/board_ili9341.h).

## Game data

SDLPAL is only the engine. You need the data files of the **DOS release of 仙剑奇侠传** (`abc.mkf`, `fbp.mkf`, `mgo.mkf`, `m.msg`, `word.dat`, `mus.mkf`, `voc.mkf`, `wor16.asc`, `wor16.fon`, …). This repository does not include or distribute them.

SD card layout:

```text
/PAL/              <- all files of the DOS release (any case)
/PAL/sdlpal.cfg    <- written on first boot with ESP32-friendly defaults; edit freely
/PAL/1.rpg ...     <- saves
```

## Repository layout

```text
refs/sdlpal/                   upstream SDLPAL (git submodule, unmodified)
src/esp/components/sdlpal/     engine as an ESP-IDF component
    port/                      SDL subset, video driver, platform config, board hooks
    overlay/                   upstream files with ESP changes (font.c)
src/esp/main/                  app_main, SD card, board pins
make/esp-ili9341/              ESP-IDF project: CMake, sdkconfig defaults, partitions
script/                        build scripts
docs/                          porting plan
copyright/                     third-party license texts and notes
```

## Build

Requirements: ESP-IDF **v5.5.1**.

```sh
git submodule update --init refs/sdlpal
```

Only `refs/sdlpal` is needed; SDLPAL's own submodules (SDL, googletest, …) are not.

### Windows PowerShell

With the Espressif Windows installer, initialize ESP-IDF with the installer script. Pass the installation id from `C:\Espressif\esp_idf.json` (`idfSelectedId`), or set `IDF_PATH` first:

```powershell
. C:\Espressif\Initialize-Idf.ps1 -IdfId <idfSelectedId>
.\script\build-ili9341.ps1
```

Options: `-Clean` (full rebuild), `-NoMerge` (skip the merged image).

### Linux / WSL / MSYS2

```sh
. /path/to/esp-idf/export.sh
./script/build-ili9341.sh
```

Options (environment variables): `CLEAN=1`, `NO_MERGE=1`.

### Output

```text
release/esp/bootloader.bin
release/esp/partition-table.bin
release/esp/openpal4esp32s3_ili9341.bin
release/esp/flash_image_ILI9341.bin    <- merged image, flash at 0x0
```

## Flash

```powershell
python -m esptool --chip esp32s3 -b 460800 write_flash 0x0 .\release\esp\flash_image_ILI9341.bin
```

## License

GPL-3.0, the same as SDLPAL. See [LICENSE](LICENSE). Source files carry `SPDX-License-Identifier` headers.

Third-party components keep their own licenses. The component list, license texts, and notes on distributing firmware are in [copyright/README.zh-CN.md](copyright/README.zh-CN.md).

## Disclaimer

This is an independent, unofficial port. It is not affiliated with or endorsed by the SDLPAL project, Softstar (大宇资讯), or the owners of the "仙剑奇侠传" trademarks, which are used here only to describe compatibility.

The game data of 仙剑奇侠传 is © Softstar Entertainment. Neither this repository nor any release firmware contains game data. Use data files from a copy of the game you own.
