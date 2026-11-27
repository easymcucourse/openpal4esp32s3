# 版权和许可证说明

## 本项目

- 项目：openpal4esp32s3
- 许可证：**GNU GPL-3.0**（全文见根目录 `LICENSE`，与 `SDLPAL-LICENSE.txt` 相同）
- 本项目把 SDLPAL 引擎（GPL-3.0）移植到 ESP32-S3。引擎和本项目代码链接成同一个固件，所以本项目自己写的代码也以 GPL-3.0 发布。
- 源文件头部用 `SPDX-License-Identifier` 标明各自的许可证。

本项目是独立的第三方移植项目，与 SDLPAL 官方项目、大宇资讯（Softstar），以及「仙剑奇侠传」商标的持有人都没有从属、维护、背书或官方发布关系。「仙剑奇侠传」是其所有者的商标，本项目只用它说明兼容对象。

## 第三方组件

第三方组件仍然遵循各自的原始许可证，本项目的 GPL-3.0 不改变它们的授权条款。

| 组件 | 路径 / 来源 | 许可证 | 许可证副本 | 状态 |
| --- | --- | --- | --- | --- |
| SDLPAL | `refs/sdlpal`（submodule，`f485553`） | GPL-3.0 | `SDLPAL-LICENSE.txt` | 已使用 |
| SDLPAL `font.c`（修改版） | `src/esp/components/sdlpal/overlay/font.c` | GPL-3.0 | `SDLPAL-LICENSE.txt` | 已使用，改动见文件头 |
| SDLPAL `video.c` 的屏幕特效算法 | `src/esp/components/sdlpal/port/video_esp.c` | GPL-3.0 | `SDLPAL-LICENSE.txt` | 已使用，文件头保留 SDLPAL 版权 |
| GNU Unifont 字形（经 SDLPAL `fontglyph.h`） | `refs/sdlpal/fontglyph.h` → 构建时生成 `fontglyph_rom.h` | GPL-2.0+ with font embedding exception / SIL OFL（随 Unifont 版本） | 见 Unifont 项目 | 已使用 |
| adplug（RIX 播放器、binio 等） | `refs/sdlpal/adplug` | LGPL-2.1+ | 见各源文件头 | 已使用 |
| OPL 模拟核心（MAME、DOSBox、Nuked OPL3） | `refs/sdlpal/adplug/{mame,dosbox}`、`nuked_opl.c` | GPL-2.0+ / GPL-3.0+ | 见各源文件头 | 已使用 |
| ESP-IDF v5.5.1 | 构建环境（Espressif） | Apache-2.0 | `ESP-IDF-LICENSE.txt` | 已使用 |
| FreeRTOS Kernel | ESP-IDF `components/freertos` | MIT | `FREERTOS-LICENSE.txt` | 已使用 |
| tiny386hen 驱动（LCD / I2S / USB） | [easymcucourse/tiny386hen](https://github.com/easymcucourse/tiny386hen) → `src/esp/main/lcd_ili9341.c`、`i2s_audio.c`、`usb_keyboard.c`（改编） | BSD-3-Clause | `TINY386HEN-LICENSE.txt` | 已使用，文件头保留原版权 |
| espressif/esp_lcd_ili9341、espressif/usb_host_hid | ESP 组件仓库（构建时下载到 `managed_components/`） | Apache-2.0 | 见各组件 | 已使用 |

ESP-IDF 中其他被链接进固件的组件（newlib、esp_lcd 等）各自的许可证，以 ESP-IDF 源码树中的声明为准。

Apache-2.0 与 GPL-3.0 兼容，所以本项目不存在 OpenDUNE4ESP32S3（GPL-2.0）那样的 Apache-2.0 兼容性灰色地带。

## 游戏数据

仙剑奇侠传的游戏数据（`*.MKF`、`M.MSG`、`WORD.DAT` 等）由大宇资讯拥有版权。

- 本仓库、release 固件和合并镜像**都不包含**任何游戏数据。
- 用户需要自备正版仙剑奇侠传 DOS 版的数据文件。
- `.gitignore` 已经排除 `*.mkf`、`*.msg`、`word.dat`、存档和 `PAL/`，防止误提交。

## 借用或引入第三方代码时

1. 保留原文件的版权声明和许可证头，在下面加一行说明本项目做了哪些修改。
2. 把原许可证全文放进本目录，并更新上面的表格。
3. 只接受与 GPL-3.0 兼容的许可证（BSD、MIT、zlib、Apache-2.0、LGPL-2.1+、GPL-2.0+、GPL-3.0 等）。GPL-2.0-only 的代码不能并入。

## 分发固件时（GPL-3.0 第 6 条）

- 每次发布都对应一个 git tag，Release 页面写明这个 tag，或附上源码链接。
- 仓库通过子模块锁定上游 commit，再配合 `script/` 中的构建脚本，可以复现同样的固件。
- 分发时附上本目录和根目录 `LICENSE`。
