# 仙剑奇侠传 DOS 版 → ESP32-S3 移植方案

> 状态：M0（2026-11-25）、M1（2026-11-26）、M2（2026-11-27）已完成：上板开机进入标题画面，音乐正常，USB 键盘可进入主菜单。游戏流程（新游戏、战斗、存读档）**尚未验证**，属于 M3。文中带「M0 实测」「M1 实测」的地方是落地时修正过的结论。
> 上游引擎：[sdlpal/sdlpal](https://github.com/sdlpal/sdlpal)（GPLv3，参考提交 `f485553`）
> 工程结构参考：OpenDUNE4ESP32S3（本机 `Documents/OpenDUNE4ESP32S3`）（同一块板子、同一套构建方式）

## 1. 路线选择：为什么用 SDLPAL，而不是自己反编译

目前流行的老游戏移植（OpenDUNE、OpenRCT2、devilutionX、re3、各种 N64 decomp）都走同一条路：先把原版可执行文件逆向成可移植的 C/C++ 源码，再给它接上新平台的图形、声音和输入。原版的游戏数据由玩家自备。

仙剑奇侠传 DOS 版的这一步已经有人做完了：**SDLPAL** 从 2009 年起（Wei Mingzhi 等人）对 DOS 版 `PAL.EXE` 做了逆向，用 C 重写了整个引擎：脚本虚拟机（`script.c`）、地图与场景（`map.c`、`scene.c`）、战斗系统（`battle.c`、`fight.c`）、YJ_1 解压（`yj1.c`）、RLE 精灵、RNG 动画、RIX 音乐（AdLib/OPL）和 VOC 音效。它能直接读取 DOS 原版的 `*.MKF` 数据，也支持 Win95 版和各种语言版本。它已经被移植到 3DS、PSP、Wii、Android、iOS、libretro 等平台。

所以本项目的定位和 OpenDUNE4ESP32S3 一样：**把已经逆向好的开源引擎原生编译到 ESP32-S3 上**，不重复逆向，也不做 x86 模拟。

| 方案 | 结论 |
|---|---|
| 自己反编译 PAL.EXE | 工作量以人年计，SDLPAL 已经做完且经过十几年验证，没有必要 |
| 在 ESP32 上跑 x86 模拟器（如 tiny386）运行 DOS 原版 | 可行但慢，且要 DOS 环境、声卡模拟；原生移植的性能和体验好得多 |
| **原生编译 SDLPAL**（本项目） | 引擎全部是 C/C++，32 位小端，与 S3 一致；只需要替换平台层 |

## 2. 为什么可行

| 项目 | 结论 |
|---|---|
| CPU | 原版要求 386/486。SDLPAL 每帧（约 10fps 的游戏节拍）只做少量 RLE 解码和 320×200 的 8bpp 合成；OPL 模拟（DOSBox 整数核心，22kHz 单声道）是最大的 CPU 开销，单核 240MHz 足够 |
| 内存 | M0 实测：引擎 `.bss` 约 920KB（14 个 64000 字节的画面缓冲、OPL 表、全局状态），全部放进 PSRAM；Unifont 可写副本 2MB 放 PSRAM；内部 DIRAM 只用 60KB。8MB PSRAM 剩余约 5MB 给运行时资源 |
| 平台抽象 | SDLPAL 的平台相关代码集中在 `video.c`（渲染器）、`input.c`（SDL 事件）、`audio.c`（SDL 音频回调）和各平台的 `pal_config.h` / `pal_utils.c` |
| 字节序 | ESP32-S3 是小端，与 x86 一致，MKF 数据和存档无需转换 |
| 画面 | 游戏画面 320×200，ILI9341 是 320×240，上下各留 20 像素黑边，无需缩放 |

## 3. 硬件基线（与 OpenDUNE4ESP32S3 相同）

| 外设 | 配置 |
|---|---|
| 模组 | ESP32-S3，16MB Flash（DIO 80M），8MB Octal PSRAM（80M） |
| LCD | ILI9341 SPI，SPI2_HOST，60MHz；CS=14 RST=13 DC=12 MOSI=11 SCLK=10 |
| SD | SDMMC 4-bit：D0=5 D1=4 D2=16 D3=15 CLK=7 CMD=6，FAT32 挂载在 `/sdcard` |
| I2S | BCLK=41 WS=42 DOUT=40 |
| USB | OTG Host，接 HID 键盘 |

引脚集中在 `src/esp/main/board_ili9341.h`。

## 4. 仓库结构

```
openpal4esp32s3/
├── refs/sdlpal/                 # git submodule → sdlpal/sdlpal（上游源码，不改动）
├── src/esp/
│   ├── components/sdlpal/       # 引擎组件（libsdlpal.a）
│   │   ├── CMakeLists.txt       # 上游源文件清单、生成 fontglyph_rom.h、编译选项
│   │   ├── linker.lf            # 把引擎的 .bss 整体放进 PSRAM
│   │   ├── overlay/font.c       # 上游 font.c 的副本，加了 ESP_PLATFORM 分支
│   │   └── port/
│   │       ├── sdl/SDL.h        # SDL2 子集（类型、键码、事件、音频、8bpp 表面）
│   │       ├── sdl_esp.c        # SDL2 子集的实现（FreeRTOS / esp_timer）
│   │       ├── video_esp.c      # 实现 video.h，替换上游 video.c
│   │       ├── pal_config.h     # 平台配置（路径、功能开关），被上游 common.h 包含
│   │       ├── pal_utils_esp.c  # UTIL_Platform_* 等平台函数
│   │       ├── stubs_esp.c      # AVI、TiMidity、TinySoundFont 的空实现
│   │       ├── sdlpal_port.h    # 引擎与板级驱动的接口
│   │       └── port_hooks.c     # 接口的弱符号默认实现
│   └── main/                    # esp_main.c、storage.c、board_ili9341.h，以及板级驱动：
│                                # lcd_ili9341.c、i2s_audio.c、usb_keyboard.c（改编自 tiny386hen）
├── make/esp-ili9341/            # ESP-IDF 工程：CMakeLists、sdkconfig.ili9341、partitions.csv
├── script/                      # build-ili9341.ps1 / .sh
└── docs/porting-plan.md         # 本文件
```

原则与 OpenDUNE4ESP32S3 相同：**上游源码不改**。CMake 直接引用 `refs/sdlpal/*.c`；必须改的上游文件复制到 `overlay/` 后加 `#if defined(ESP_PLATFORM)` 分支，CMake 用副本替换原文件。目前只有 `font.c`。

## 5. 平台层设计

### 5.1 不移植 SDL，只提供 SDL2 子集

SDLPAL 通过 `sdl_compat.h` 包含 `<SDL.h>`。完整移植 SDL2 到 ESP32 工作量大、内存占用也大，而引擎核心（去掉 `video.c` 等之后）只用到很小一部分 SDL：

| 类别 | 用到的 SDL 接口 | 实现 |
|---|---|---|
| 基础 | `Uint8`…`Sint64`、字节序宏、`SDL_strcasecmp` 等 | 宏映射到 libc |
| 时间 | `SDL_GetTicks`、`SDL_Delay`、`SDL_GetPerformanceCounter` | `esp_timer_get_time()`、`vTaskDelay()`（`CONFIG_FREERTOS_HZ=1000`） |
| 表面 | `SDL_Surface`、`SDL_Palette`、`SDL_BlitSurface`、`SDL_FillRect` | 只支持同格式（8bpp）拷贝，像素放 PSRAM |
| 输入 | `SDL_PollEvent`、`SDL_GetKeyboardState`、`SDL_GetScancodeFromKey`、键码 | 环形事件队列；**扫描码 = USB HID 用法码**（与 SDL2 相同），USB 键盘驱动可直接推送 |
| 音频 | `SDL_OpenAudioDevice`、`SDL_PauseAudioDevice`、`SDL_LockAudioDevice` | 保存回调；板级 I2S 任务调用 `SDLPAL_AudioRender()`，在递归互斥锁内执行 SDLPAL 的混音回调 |
| 其他 | `SDL_ShowMessageBox`、`SDL_SetError` | 打印到串口 |

头文件声明的版本是 SDL 2.0.22，所以 SDLPAL 走它的 SDL2 代码路径（`PAL_Shutdown` 用 `longjmp` 回到 `main` 返回，不调用 `exit()`）。

M0 实测：`audio.h` 里 SDL2 版的 `SDL_OpenAudio` 宏把失败判断写成 `(Uint32)… < 0`，永远为假（上游在桌面 SDL2 上也是如此）。所以板子没有音频输出时，引擎仍认为设备已打开，只是回调永远不会被调用，游戏静音运行，不影响流程。

### 5.2 视频 `video_esp.c`

- `gpScreen` / `gpScreenBak` 保持上游的 320×200 8bpp 表面。
- `VIDEO_UpdateScreen(rect)` 把需要更新的矩形连同 RGB565 调色板（预先字节交换以符合 SPI 大端顺序）交给 `SDLPAL_Port_DrawRect()`，帧结束时调用 `SDLPAL_Port_Present()`。不经过上游的 32 位 `gpScreenReal` 和纹理。
- 震屏（`VIDEO_ShakeScreen`）、切屏（`VIDEO_SwitchScreen`）、淡入淡出（`VIDEO_FadeScreen`、`VIDEO_CrossFadeStep`）照搬上游算法。
- 调色板变化（`VIDEO_SetPalette`）会触发整屏重绘，与上游一致；`palette.c` 的淡入淡出每步都会设一次调色板。
- 带宽：整帧 320×200×2B = 128KB，SPI 60MHz 约 17ms。SDLPAL 的游戏节拍约 100ms 一帧，整屏刷新也绰绰有余。

### 5.3 字体（M0 实测）

`fontglyph.h` 把 2MB 的 Unifont 点阵表 `unicode_font[65536][32]` 和 64KB 的 `font_width` 定义成**可写的已初始化数据**，运行时还会用 DOS 字库（`wor16.fon`）或内置简繁日字库覆盖其中的字形。ESP-IDF 只能把 `.data` 放在内部 RAM（512KB），链接时溢出 1.8MB。

做法：

1. CMake 在配置阶段从上游 `fontglyph.h` 生成 `fontglyph_rom.h`，把两个表改名为 `unicode_font_rom` / `font_width_rom` 并加上 `const`，放进 Flash。替换的文本找不到时直接报错，防止上游改动后悄悄失效。
2. `overlay/font.c` 在 `ESP_PLATFORM` 下把 `unicode_font` / `font_width` 改为指针，`PAL_InitFont()` 时在 PSRAM 分配并拷贝，其余逻辑不变。

同时关闭 `CONFIG_SPIRAM_XIP_FROM_PSRAM`（OpenDUNE4ESP32S3 打开了它）：它会把整个 3.8MB 的固件镜像（其中 3MB 是字库）复制进 PSRAM。

### 5.2.1 LCD 驱动 `lcd_ili9341.c`（M1）

- 面板初始化照搬 tiny386hen：`esp_lcd` + `espressif/esp_lcd_ili9341`，SPI2 60MHz，BGR，`swap_xy` + 双向镜像。这些参数集中在 `board_ili9341.h`（`LCD_RGB_ORDER_BGR`、`LCD_SWAP_XY`、`LCD_MIRROR_X/Y`、`LCD_INVERT_COLOR`），颜色或方向不对时改这里。
- `SDLPAL_Port_DrawRect()` 每次先把 256 项调色板拷到内部 RAM，然后按 20 行一带把 8bpp 转成 RGB565，写进两块内部 DMA 缓冲（各 12.8KB）轮流发送，CPU 转换和 SPI 传输并行。
- 缓冲归属用计数信号量管理：每块空闲缓冲一个令牌，填充前取令牌，SPI「颜色传输完成」回调里归还。传输按顺序完成、缓冲轮流使用，所以拿到令牌就说明最早的那块已经空闲。
- `SDLPAL_Port_Present()` 等待所有传输完成，保证 SDLPAL 的帧节拍和真实上屏时间一致。
- 启动时整屏清黑，游戏画面画在 y=20..219。

### 5.4 音频

- 默认音乐类型为 RIX（DOS 版的 AdLib 音乐），由 adplug 的 OPL 模拟器合成。上游默认是 44.1kHz 立体声、环绕 OPL、最高质量重采样，是为 PC 准备的。
- 首次启动时，若 `/sdcard/PAL/sdlpal.cfg` 不存在，`esp_main.c` 写入适合 S3 的默认值：`SampleRate=22050`、`OPLSampleRate=22050`（OPL 直接以输出采样率合成，省掉重采样）、`Stereo=0`、`OPLCore=DBINT`（DOSBox 整数核心）、`ResampleQuality=0`、`AudioBufferSize=512`。
- VOC 音效由 `sound.c` 解码并重采样到同一采样率，与音乐在 SDLPAL 的回调里混音。
- 板级只需要：I2S 以 22050Hz 16bit 单声道输出，任务循环中调用 `SDLPAL_AudioRender(buf, frames)`。
- M1 实现 `i2s_audio.c`：引擎调用 `SDLPAL_Port_AudioOpen()` 时按引擎给的采样率创建 I2S 标准模式通道（16bit 立体声，单声道复制到两路，`auto_clear` 防止欠载时重复上一块），在 core 0 启动优先级 10、16KB 栈的音频任务。OPL 合成在这个任务里执行，不占游戏所在的 core 1。音量由 `I2S_VOLUME_PERCENT`（默认 60%）控制。
- M1 实测（链接）：只定义钩子的驱动文件不会被链接进来，见 5.8。

### 5.5 输入

- SDLPAL 的操作全部来自键盘：方向键、Enter/Space（确认）、Esc/Insert/Alt（菜单）、PgUp/PgDn/Home/End，以及战斗快捷键 A/R/D/E/W/Q/F/S。
- USB HID 键盘报告里的用法码就是 SDL2 的扫描码，对每个按下/松开的按键调用 `SDLPAL_PushKey(usage, pressed)` 即可（任意任务都可以调用，内部用临界区保护队列）。
- M1 实现 `usb_keyboard.c`（改编自 tiny386hen 的 `usb_input.c`，去掉了鼠标和 PS/2 转换）：USB Host 库 + `espressif/usb_host_hid`，只接受 boot 协议键盘接口，支持热插拔和 Hub。每份报告和上一份比较，得出按下/松开；修饰键位映射为用法码 0xE0..0xE7；拔出时释放所有按键，防止方向键「卡住」；`ROLLOVER` 报告（按键过多）直接忽略。
- 可选：GPIO 按键或手柄映射成同样的扫描码。

### 5.6 文件与存储

- `PAL_PREFIX` 为 `/sdcard/PAL/`，游戏数据、`sdlpal.cfg` 和存档都在这里。
- FATFS 不区分大小写，定义 `PAL_FILESYSTEM_IGNORE_CASE` 跳过上游的 `scandir()` 回退（ESP-IDF 没有 `scandir`）。
- 启动前检查几个必需文件（`fbp.mkf`、`mgo.mkf`、`sss.mkf`、`data.mkf`），缺失时在串口给出提示，不启动引擎。

### 5.7 任务与内存

- 引擎任务：`xTaskCreatePinnedToCoreWithCaps(…, 64KB, prio 5, core 1, PSRAM)`。`PAL_LARGE` 定义为 `static`，大局部数组不占栈。
- `linker.lf` 把 `libsdlpal.a` 的 `.bss` 整体放进 PSRAM；SDL 子集分配的表面像素和调色板优先放 PSRAM（`heap_caps_malloc_prefer`）。
- 内部 SRAM 留给 LCD DMA 缓冲、I2S DMA、USB 和 SDMMC 驱动。

### 5.8 弱符号钩子与静态链接（M1 实测）

第一次链接 M1 时，`nm` 显示三个音频钩子仍是 `W`（弱符号默认实现）：`i2s_audio.c` 只定义钩子，没有别的符号被引用，而弱默认实现已经满足了引用，链接器就不会从 `libmain.a` 里取出这个目标文件，游戏会静默无声。

解决：每个驱动都提供一个由 `app_main` 调用的初始化函数（`lcd_init()`、`i2s_audio_init()`、`usb_keyboard_init()`），保证目标文件被链接，强符号随之覆盖弱符号。`sdlpal_port.h` 里写了这条注意事项。改动驱动后可以这样检查：

```powershell
xtensa-esp-elf-nm make/esp-ili9341/build_ili9341/openpal4esp32s3_ili9341.elf | Select-String SDLPAL_Port
```

除 `SDLPAL_Port_PollInput`（按键由 USB 任务推送，不需要轮询）外都应该是 `T`。

### 5.9 首次上板（2026-11-27，M2 实测）

板子：ESP32-S3 QFN56 rev v0.2，内置 8MB Octal PSRAM（AP，3V），16MB Flash，USB 串口 CH343（COM3）。

| 现象 | 原因 | 处理 |
|---|---|---|
| `vfs_fat: open: no free file descriptors` → `File open error: abc.mkf` → 引擎退出 | SDLPAL 整局游戏同时打开十几个 MKF 文件，`storage.c` 沿用 OpenDUNE 的 `max_files = 8` | 改为 32 |
| `External Hubs support disabled` | USB 口后面有 Hub（板载或设备自带），sdkconfig 没开 Hub 支持 | 照 tiny386hen 打开 `CONFIG_USB_HOST_HUBS_SUPPORTED` / `HUB_MULTI_LEVEL` |
| Hub 第 4 口设备 `CHECK_SHORT_DEV_DESC FAILED` | 端口复位只重试 1 次 | `CONFIG_USB_HOST_EXT_PORT_RESET_ATTEMPTS=3` 后正常枚举 |
| 串口出现空的 `W sdlpal:` 日志 | 上游把 `user_log` 定为缓冲区固定偏移，只有设置了 log prelude 时才对得上 | 改用 `full_log`，自己跳过日期和级别前缀 |

修正后：SD 卡（SDHC 40MHz 4-bit）挂载正常，数据识别为 BIG5（繁体 DOS 版），`PAL_Init()` 完成，I2S 22050Hz 单声道打开，运行无崩溃。引擎启动前内部 RAM 剩余 322KB、PSRAM 剩余 7.3MB。当时插的 USB 设备是 HID 鼠标（`056e:00e3`），被键盘驱动按设计忽略。

换上 USB 键盘后：键盘 `2b89:3632` 在开机约 2.5 秒时识别成功（`keyboard 2b89:3632 ready (addr 2, iface 0)`）。它的第二个 HID 接口（协议 2，鼠标或多媒体键）按设计忽略。在标题画面按 Enter 能进入主菜单，键盘输入链路（USB HID → `SDLPAL_PushKey` → 引擎）打通。

目测结果：开场动画后停在标题画面，颜色和方向正确（沿用 tiny386hen 的 BGR、`swap_xy`、双向镜像无需修改）；RIX 音乐从 I2S 正常播放。

## 6. 里程碑

| 编号 | 内容 | 验收标准 |
|---|---|---|
| **M0** 骨架 ✅ | submodule、CMake、sdkconfig、分区表、构建脚本；SDL2 子集、视频驱动、平台配置；字体表移出内部 RAM | `idf.py build` 通过，链接无缺失符号。实测：应用镜像 3.83MB（6MB 分区）；内部 DIRAM 用 60KB；引擎 `.bss` 920KB 在 PSRAM |
| **M1** 驱动 ✅ | LCD（带状转换 + DMA 双缓冲）、I2S 音频任务、USB HID 键盘，全部改编自 tiny386hen | 编译链接通过，钩子均为强符号；内部 DIRAM 静态占用 72KB；LCD 和 I2S 已在 M2 上板验证 |
| **M2** 上板启动 ✅ | 烧录验证：面板方向和颜色、SD 卡读取 MKF、开场动画、键盘输入 | 已验证：开场动画、标题画面、颜色方向、音乐、无崩溃、USB 键盘识别、按 Enter 进入主菜单（见 5.9） |
| **M3** 可玩与声音 | 新游戏、战斗、存档读档；RIX 音乐和 VOC 音效；测量 OPL 的 CPU 占用和帧率 | 能走到第一场战斗并存档读档；音乐节奏正确、无爆音 |
| **M4** 打磨 | 截图（8bpp BMP）、按键映射配置、缺数据时屏幕提示、帧率与内存统计、栈收紧 | 通关主线流程中无异常；连续运行 1 小时稳定 |
| **M5** 可选 | 板载按键/手柄、Win95 版数据支持评估、SDLPAL 新版合并流程 | — |

## 7. 风险与对策

| 风险 | 对策 |
|---|---|
| OPL 模拟占用 CPU 过高 | 默认 DBINT 整数核心 + 22kHz 单声道 + 关闭重采样；仍不够时把音频任务放 core 0，或降到 11kHz |
| PSRAM 访问延迟拖慢 RLE 解码 | 画面合成在 64000 字节的缓冲里进行，访问基本顺序，cache 命中率高；必要时把 `gpScreen` 放内部 RAM |
| `wchar_t` 在 xtensa 上是 16 位 | M0 实测：只产生「比较恒为真/假」的警告，与 Windows（同为 16 位）行为一致；BMP 之外的字形本来就不使用 |
| 上游更新导致生成 `fontglyph_rom.h` 的文本替换失效 | CMake 找不到目标文本时直接报错；升级 submodule 时同步检查 `overlay/font.c` |
| 栈溢出 | 64KB 栈 + canary 检测，M4 用 `uxTaskGetStackHighWaterMark` 收紧 |
| 版权 | 仓库只含 GPLv3 代码；游戏数据用户自备，`.gitignore` 排除 `*.mkf` 等 |

## 8. 许可证

- SDLPAL：GPLv3（仅第 3 版），所以本项目整体按 **GPL-3.0** 发布。
- adplug（随 SDLPAL 一起编译）：播放器部分 LGPL-2.1+，OPL 模拟核心（MAME、DOSBox、Nuked）GPL-2.0+/GPL-3.0+，均与 GPLv3 兼容。
- ESP-IDF：Apache-2.0，与 GPLv3 兼容。
- tiny386hen 驱动代码（`lcd_ili9341.c`、`i2s_audio.c`、`usb_keyboard.c` 的部分结构）：BSD-3-Clause，文件头保留 Chunhui He 的版权声明，许可证全文见 `copyright/TINY386HEN-LICENSE.txt`。
- 游戏数据（大宇资讯版权）：**不分发**。

## 9. 待确认事项

1. 开发板是否与 OpenDUNE4ESP32S3 / tiny386hen 的 ILI9341 板完全一致？
2. 输入方式：只用 USB 键盘，还是需要板载按键（仙剑只需要 4 方向 + 确认 + 取消 + 少量快捷键）？
3. 目标数据版本：DOS 简体（98 柔情版 DOS 部分）还是繁体原版？两者 SDLPAL 都支持，影响默认字库。
